//! A gun taken aim with: its sights on a line with an eye, its stock in the hollow of the shoulder and the cheek on
//! it, or held out before the face when it has none. The back, the shoulder and the neck each give a little until the
//! three meet, found by going down hill from how one stands easily.

use super::super::math::{axis, inv, norm, qmul, turn, Trs, Q};
use super::super::moved::plain;
use super::super::{globals, grip, holds, motion};
use super::doll::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// How a body gives to a gun: pelvis turned, chest leant, turned and tipped, the shoulder up and ahead, the head down,
/// turned and tipped, and where the stock is in the shoulder, in centimetres to its left and up.
type Way = [f32; 11];

struct Aim<'a> {
    d: &'a Doll<'a>,
    k: usize,
    set: Set,
    /// From the wrist, at rest: the eye's place, and the middle of the stock's end with half how high it is.
    sight: V3,
    butt: Option<(V3, f32)>,
    /// How far a hand is from its shoulder when there is no stock, in lengths of the arm.
    out: f32,
    eye: (usize, V3),
    /// Skin of the shoulder's hollow and of the face on that side.
    hollow: Vec<usize>,
    face: Vec<usize>,
    /// And of the trunk, that arms stay out of.
    trunk: Vec<usize>,
    thing: Option<grip::Thing>,
    /// Points of all of it, at rest, that the other arm stays out of.
    of_it: Vec<V3>,
    /// Its own space to that of the hand at rest, from the wrist.
    own: V3,
}

/// The right side's gun, as all of a stance is told, or the left's when both hands are on that.
pub fn along(d: &Doll, s: &mut Set, feet: &mut [[f32; 3]; 2], fingers: &mut [&str; 2]) -> bool {
    let k = usize::from(d.two != Some(0));
    let own = if k == 0 { s.mirrored() } else { *s };
    let Some(mut a) = Aim::of(d, k, own) else { return false };
    let set = a.solve();
    *s = if k == 0 { set.mirrored() } else { set };
    if a.butt.is_some() { *feet = [[1.2, 0.20, 4.], [1.3, -0.20, 34.]] }
    if d.two.is_none() {
        // In one hand: half side on, the other arm at its side.
        *feet = [[1.0, -0.14, 58.], [1.1, 0.16, 8.]];
        s.arm[0] = [EASY.arm[0][0].max(d.beside[0]), -78., 0.95, 10.];
        s.wrist[0] = EASY.wrist[0];
        s.aim[0][4] = 0.;
        fingers[0] = "relaxed";
    }
    true
}

impl<'a> Aim<'a> {
    fn of(d: &'a Doll<'a>, k: usize, set: Set) -> Option<Aim<'a>> {
        let f = d.f;
        let hold = f.holds.iter().find(|h| h.hand.side == k && h.on.as_ref().is_some_and(|o| o.sight.is_some()))?;
        let on = hold.on.as_ref()?;
        let arm = d.arms[k]?;
        let wrist = d.rest[arm[2]].t;
        let mesh = holds::hung(f, on.joint)?;
        let size = d.size;
        // Its end toward the shoulder, unless it ends at the hand. At rest it points ahead of the hand.
        let h = &d.hands[k];
        let back = h.edge;
        let up = unit(sub(h.blade, mul(back, dot(h.blade, back))));
        let at = |p: V3| sub(p, wrist);
        let far = mesh.positions.iter().map(|p| -dot(at(*p), back)).fold(f32::MIN, f32::max);
        let end: Vec<V3> = mesh.positions.iter().map(|p| at(*p)).filter(|p| -dot(*p, back) > far - 0.012).collect();
        let high = end.iter().map(|p| dot(*p, up)).fold([f32::MAX, f32::MIN], |e, x| [e[0].min(x), e[1].max(x)]);
        let sight = on.sight?;
        let side = cross(up, back);
        let butt = (far > 0.10 * size && high[1] - high[0] > 0.05).then(|| {
            (add(add(mul(back, -far), mul(up, (high[0] + high[1]) / 2.)), mul(side, dot(sight, side))), (high[1] - high[0]) / 2.)
        });
        let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
        let head = *d.neck.last()?;
        let side_of = SIGN[k];
        let eye = match find(["eye_l", "eye_r"][k]) { Some(j) => (head, d.rest[j].t), None => (head, add(d.rest[head].t, [0.032 * size * side_of, -0.085 * size, 0.075 * size])) };
        // The hollow is inside the shoulder's joint and a little below it, on the front.
        let top = d.rest[arm[0]].t;
        let mid = [top[0] - 0.050 * size * side_of, 0., top[2] - 0.055 * size];
        let trunk = |v: usize| !motion::under(f, f.skin[v][0].0 as usize, arm[1]) && !motion::under(f, f.skin[v][0].0 as usize, head);
        let every = |mut v: Vec<usize>, n: usize| { let s = v.len().div_ceil(n).max(1); v = v.into_iter().step_by(s).collect(); v };
        let p = &f.mesh.positions;
        let hollow: Vec<usize> = (0..p.len()).filter(|v| (p[*v][0] - mid[0]).abs() < 0.045 * size && (p[*v][2] - mid[2]).abs() < 0.085 * size && p[*v][1] < top[1] - 0.01 * size && trunk(*v)).collect();
        let both = |v: usize| trunk(v) && !d.arms.iter().flatten().any(|a| motion::under(f, f.skin[v][0].0 as usize, a[0]));
        let body: Vec<usize> = every((0..p.len()).filter(|v| p[*v][2] > d.mid[2] && p[*v][2] < top[2] - 0.05 * size && both(*v)).collect(), 260);
        // Only its front: what is within a little of the foremost near it.
        let front = |v: usize| hollow.iter().filter(|o| (p[**o][0] - p[v][0]).hypot(p[**o][2] - p[v][2]) < 0.02 * size).map(|o| p[*o][1]).fold(f32::MAX, f32::min);
        let hollow = every(hollow.iter().copied().filter(|v| p[*v][1] < front(*v) + 0.006 * size).collect(), 90);
        let e = eye.1;
        let face: Vec<usize> = every((0..p.len()).filter(|v| { let q = p[*v]; motion::under(f, f.skin[*v][0].0 as usize, head) && q[0] * side_of > -0.02 * size && q[2] < e[2] - 0.012 * size && q[2] > e[2] - 0.125 * size && q[1] < d.rest[head].t[1] + 0.02 * size }).collect(), 60);
        // One held by its front too is nearer the body than one in two hands together.
        let ahead = mesh.positions.iter().map(|p| dot(at(*p), back)).fold(f32::MIN, f32::max);
        let out = if d.two.is_some() && ahead > 0.30 * size { 0.50 } else { 0.90 };
        Some(Aim { d, k, set, sight, butt, out, eye, hollow, face, trunk: body, thing: grip::Thing::new(&mesh), of_it: mesh.positions.iter().copied().step_by(mesh.positions.len().div_ceil(500).max(1)).collect(), own: wrist })
    }

    fn set_of(&self, w: &Way) -> Set {
        let (mut s, m, k) = (self.set, -SIGN[self.k], self.k);
        // Told of a gun on its right; `m` turns that for the other side.
        s.pelvis = [s.pelvis[0], w[0] * m, 0.];
        s.chest = [w[1], w[2] * m, w[3] * m];
        s.shoulder[k] = [w[4], w[5]];
        s.head = [w[6], w[7] * m, w[8] * m];
        s
    }

    /// The trunk and the head in a set, no arms and no legs.
    fn body(&self, s: &Set) -> Vec<Trs> {
        let d = self.d;
        let mut o = d.f.rest();
        let x = |a: V3, v: f32| axis(a, v.to_radians());
        let q = qmul(x([0., 0., 1.], s.pelvis[1]), qmul(x([0., 1., 0.], s.pelvis[2]), x([1., 0., 0.], s.pelvis[0])));
        d.borne(&mut o, [s.hips[0] * d.leg, s.hips[1] * d.leg, d.mid[2] + s.hips[2] * d.leg], q, s.chest, s.shoulder);
        d.gaze(&mut o, norm(qmul(x([0., 0., 1.], s.head[1]), qmul(x([0., 1., 0.], s.head[2]), x([1., 0., 0.], s.head[0])))));
        globals(&d.f.joints, &o)
    }

    fn skin(&self, moved: &[Trs], v: usize) -> V3 {
        self.d.f.skin[v].iter().filter(|h| h.1 > 0.).fold([0.; 3], |s, h| add(s, mul(moved[h.0 as usize].point(self.d.f.mesh.positions[v]), h.1)))
    }

    /// How the hand is turned from rest: the barrel level and straight ahead.
    fn turned(&self) -> Q {
        let h = &self.d.hands[self.k];
        norm(qmul(aimed([0., 0., 1.], [0., -1., 0.]), inv(aimed(h.blade, h.edge))))
    }

    /// Where the wrist is for that, and how far it all is from right.
    fn at(&self, w: &Way, close: bool) -> (V3, f32) {
        let d = self.d;
        let size = d.size;
        let g = self.body(&self.set_of(w));
        let moved: Vec<Trs> = g.iter().zip(&d.rest).map(|(g, r)| g.then(&Trs::HERE.from(r))).collect();
        let q = self.turned();
        let eye = moved[self.eye.0].point(self.eye.1);
        let to = turn(q, self.sight);
        let from = g[d.arms[self.k].map_or(0, |a| a[0])].t;
        let mut off = 0f32;
        let wrist = match self.butt {
            Some((b, half)) => {
                let b = turn(q, b);
                let m = -SIGN[self.k];
                let top = g[d.arms[self.k].map_or(0, |a| a[0])].t;
                let (x, z) = (top[0] + (0.044 * size + w[9] * 0.01) * m, top[2] - 0.062 * size + w[10] * 0.01);
                // As far ahead as the skin it lies on.
                let mut y = f32::MAX;
                for v in &self.hollow { let p = self.skin(&moved, *v); if (p[0] - x).abs() < 0.022 * size && (p[2] - z).abs() < half.max(0.03) { y = y.min(p[1]) } }
                if y == f32::MAX { y = top[1] - 0.06 * size; off += 20. }
                sub([x, y + 0.013 * size, z], b)
            }
            None => {
                // Straight before the eye, as far as the arm likes.
                let far = self.out * d.long(self.k);
                let p = sub(eye, to);
                let (x, z) = (p[0] - from[0], p[2] - from[2]);
                [p[0], from[1] - (far * far - x * x - z * z).max(0.04 * far * far).sqrt(), p[2]]
            }
        };
        let s = add(wrist, to);
        off += (((s[0] - eye[0]) / 0.003).powi(2) + ((s[2] - eye[2]) / 0.003).powi(2)) / (size * size);
        if self.butt.is_some() { off += (((s[1] - eye[1]).abs() - 0.025).max(0.) / 0.012 / size).powi(2) }
        // Not in the face, but for the cheek that gives.
        if let (true, Some(t)) = (close, &self.thing) {
            let back = inv(q);
            for v in &self.face {
                let p = add(turn(back, sub(self.skin(&moved, *v), wrist)), self.own);
                if let Some(x) = t.far(p, 0.02) { off += ((-x - 0.006 * size).max(0.) / 0.004 / size).powi(2) * 0.6 }
            }
        }
        (wrist, off)
    }

    fn solve(&mut self) -> Set {
        let long = self.butt.is_some();
        // How it is easiest, and how far each of it goes as readily as the rest.
        let easy: Way = if self.d.two.is_none() { [34., 5., 8., 0., 2., 6., 2., 0., -2., 0., 0.] } else if long { [-22., 10., -4., -2., 6., 10., 12., -4., -9., 0., 0.] } else if self.out < 0.7 { [-28., 17., -8., 4., 12., 6., 24., -6., -20., 0., 0.] } else { [-8., 8., 0., 0., 3., 9., 5., 0., -3., 0., 0.] };
        let give: Way = [12., 6., 8., 5., 6., 7., 8., 7., 7., 1.2, 1.4];
        let most: Way = [26., 12., 16., 12., 16., 14., 20., 18., 22., 3.5, 5.5];
        let cost = |w: &Way, close: bool| self.at(w, close).1 + (0..11).map(|i| ((w[i] - easy[i]) / give[i]).powi(2)).sum::<f32>() * 0.25;
        let mut w = easy;
        for close in [false, true] {
            if close && !long { break }
            let mut c = cost(&w, close);
            let mut step = 0.8f32;
            while step > 0.02 {
                let was = w;
                for i in 0..11 { for way in [step, -step] {
                    let mut v = w;
                    v[i] = (v[i] + way * give[i]).clamp(easy[i] - most[i], easy[i] + most[i]);
                    let x = cost(&v, close);
                    if x < c - 1e-4 { (w, c) = (v, x); break }
                } }
                // On along the way it has just gone.
                if w != was {
                    let v: Way = std::array::from_fn(|i| (w[i] * 2. - was[i]).clamp(easy[i] - most[i], easy[i] + most[i]));
                    let x = cost(&v, close);
                    if x < c { (w, c) = (v, x) }
                } else { step *= 0.5 }
            }
        }
        let d = self.d;
        let k = self.k;
        let (wrist, _) = self.at(&w, false);
        let mut s = self.set_of(&w);
        let g = self.body(&s);
        let q = self.turned();
        // The arm to there, the hand turned just so, the elbow swung to where the wrist has it easiest.
        let put = |k: usize, to: V3, q: Q, told_: f32, near: &[V3], s: &mut Set| {
            let Some(a) = d.arms[k] else { return };
            let mut best = f32::MAX;
            // The shoulder of an arm that comes to it gives a little too; that of one with a stock in it is where it is.
            let easy = s.shoulder[k];
            let gives: &[f32] = if k == self.k { &[0.] } else { &[0., -5., 5., -10., 10., -15.] };
            for give in gives {
            let mut so = *s;
            so.shoulder[k][1] = easy[1] + give;
            let g = if *give == 0. { g.clone() } else { self.body(&so) };
            let moved: Vec<Trs> = g.iter().zip(&d.rest).map(|(g, r)| g.then(&Trs::HERE.from(r))).collect();
            let trunk: Vec<V3> = self.trunk.iter().map(|v| self.skin(&moved, *v)).collect();
            let v = sub(to, g[a[0]].t);
            let [az, el] = told(k, v);
            let far = (len(v) / d.long(k)).clamp(0.3, 0.985);
            for i in 0..=88 {
                let elbow = -60. + 2. * i as f32;
                let Some(w) = d.held_so(k, [az, el, far, elbow], q) else { return };
                let c = strain(w, k == self.k || !long) + ((d.elbow_out(k, az, el, elbow) - told_) / 40.).powi(2) + (give / 16.).powi(2);
                if c >= best { continue }
                let c = c + d.crowded(k, g[a[0]].t, [az, el, far, elbow], &trunk);
                if c >= best { continue }
                let c = c + d.beside_it(k, g[a[0]].t, [az, el, far, elbow], near);
                if c < best { best = c; s.shoulder[k] = so.shoulder[k]; s.arm[k] = [az, el, far, elbow]; s.wrist[k] = w; s.aim[k][4] = 0. }
            }
            }
        };
        put(k, wrist, q, 0., &[], &mut s);
        // The other hand where it is on it.
        if let Some(h) = d.f.holds.iter().find(|h| h.hand.side != k && h.on.as_ref().is_some_and(|o| o.follows)) {
            if let Some(on) = &h.on {
                let now = Trs { t: sub(wrist, turn(q, self.own)), r: q, s: [1.; 3] };
                let to = grip::hand_at(&h.hand, &on.grip.held, &now);
                // What of it is clear of the hand itself, like a magazine.
                let near: Vec<V3> = if long { self.of_it.iter().map(|p| now.point(*p)).filter(|p| len(sub(*p, to.t)) > 0.12 * d.size).collect() } else { vec![] };
                put(1 - k, to.t, norm(qmul(to.r, inv(h.hand.rest.r))), if long { -25. } else { 0. }, &near, &mut s);
            }
        }
        s
    }
}

/// How little a wrist likes to be bent to the palm, leant to the thumb and turned palm down so, all in degrees: bent back some
/// twenty as it closes on something, and never near where it would not go. One that holds a handle leans to the little finger
/// before it bends back: its elbow then hangs under it, near the body, and is not out at the side.
fn strain([flex, dev, roll]: [f32; 3], handle: bool) -> f32 {
    let over = |x: f32, lo: f32, hi: f32, by: f32| ((lo - x).max(x - hi).max(0.) / by).powi(2);
    let (bends, leans, least) = if handle { (16., 20., -31.) } else { (25., 13., -18.) };
    ((flex + 18.) / bends).powi(2) + ((dev + 4.) / leans).powi(2) + (roll / 70.).powi(2) + over(flex, -42., 25., 5.) + over(dev, least, 12., 5.) + over(roll, -75., 65., 9.)
}

impl Doll<'_> {
    /// How far an elbow is swung out from hanging, for an arm told so.
    fn elbow_out(&self, k: usize, az: f32, el: f32, elbow: f32) -> f32 {
        let d = way(k, az, el);
        let out = self.pole(k, d, elbow, &super::super::math::STILL);
        let down = sub([0., 0., -1.], mul(d, -d[2]));
        if len(down) < 1e-3 { return 0. }
        let down = unit(down);
        (dot(cross(d, down), out) * SIGN[k]).atan2(dot(down, out)).to_degrees()
    }

    /// Where an elbow and its hand are, for an arm told so.
    fn elbow_at(&self, a: [usize; 3], k: usize, from: V3, arm: [f32; 4]) -> [V3; 2] {
        let d = way(k, arm[0], arm[1]);
        let (la, lb) = (len(sub(self.rest[a[1]].t, self.rest[a[0]].t)), len(sub(self.rest[a[2]].t, self.rest[a[1]].t)));
        let far = (la + lb) * arm[2];
        let along = (la * la - lb * lb + far * far) / (2. * far);
        let out = self.pole(k, d, arm[3], &super::super::math::STILL);
        [add(from, add(mul(d, along), mul(out, (la * la - along * along).max(0.).sqrt()))), add(from, mul(d, far))]
    }

    /// How much of a forearm, sleeve and all, is in what hangs under a gun.
    fn beside_it(&self, k: usize, from: V3, arm: [f32; 4], of_it: &[V3]) -> f32 {
        let (Some(a), false) = (self.arms[k], of_it.is_empty()) else { return 0. };
        let [elbow, hand] = self.elbow_at(a, k, from, arm);
        let v = sub(hand, elbow);
        // How much too near the nearest point of it is, for an arm that is thinner on toward the hand.
        let most = of_it.iter().map(|p| {
            let u = (dot(sub(*p, elbow), v) / dot(v, v)).clamp(0., 1.);
            (0.085 - 0.020 * u) * self.size - len(sub(*p, add(elbow, mul(v, u))))
        }).fold(0f32, f32::max);
        (most / (0.008 * self.size)).powi(2)
    }

    /// How much of an arm from the elbow on is in the trunk, whose skin is where `trunk` says.
    fn crowded(&self, k: usize, from: V3, arm: [f32; 4], trunk: &[V3]) -> f32 {
        let (Some(a), false) = (self.arms[k], trunk.is_empty()) else { return 0. };
        let [elbow, hand] = self.elbow_at(a, k, from, arm);
        let mid = mul(trunk.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / trunk.len() as f32);
        [0f32, 0.2, 0.4, 0.6].iter().map(|u| {
            let p = add(elbow, mul(sub(hand, elbow), *u));
            let near = trunk.iter().copied().min_by(|a, b| len(sub(*a, p)).total_cmp(&len(sub(*b, p)))).unwrap_or(p);
            // Out of it is away from its middle, at that height.
            let away = [near[0] - mid[0], near[1] - mid[1], 0.];
            let gap = len(sub(p, near)) * dot(sub(p, near), away).signum();
            (((0.052 - 0.014 * u) * self.size - gap).max(0.) / (0.017 * self.size)).powi(2)
        }).sum()
    }

    /// How a wrist is bent, leant and rolled for the hand to be turned so from rest, at the end of an arm that is so.
    fn held_so(&self, k: usize, arm: [f32; 4], q: Q) -> Option<[f32; 3]> {
        let a = self.arms[k]?;
        let [az, el, reach, elbow] = arm;
        let d = way(k, az, el);
        let (la, lb) = (len(sub(self.rest[a[1]].t, self.rest[a[0]].t)), len(sub(self.rest[a[2]].t, self.rest[a[1]].t)));
        let far = (la + lb) * reach;
        let along = (la * la - lb * lb + far * far) / (2. * far);
        let out = self.pole(k, d, elbow, &super::super::math::STILL);
        let joint = add(mul(d, along), mul(out, (la * la - along * along).max(0.).sqrt()));
        let r = qmul(inv(self.easy(k, unit(sub(mul(d, far), joint)), out)), q);
        // Rolled about the hand's own way, then leant, then bent: read back off how its three ways lie.
        let h = &self.hands[k];
        let s = dot(cross(h.ahead, h.palm), h.thumb).signum();
        let (x, y, z) = (turn(r, h.ahead), turn(r, h.palm), turn(r, h.thumb));
        let lean = (s * dot(h.ahead, z)).clamp(-1., 1.).asin();
        let bent = (-s * dot(h.ahead, y)).atan2(dot(h.ahead, x));
        let roll = (-s * dot(h.palm, z)).atan2(dot(h.thumb, z));
        let m = SIGN[k];
        Some([-bent.to_degrees() * m, lean.to_degrees() * m, -roll.to_degrees() * m])
    }
}
