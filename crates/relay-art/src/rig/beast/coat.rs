//! What a beast is covered with, said of each place on it: which way its hair or its scales lie,
//! how long and how thick they are. Paint, tufts and strands of fur all read it here, so that they
//! lie the same way.

use super::build::{place, BeastRecipe, Plan};
use super::kinds::Foot;
use super::head::{ease, Head};
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};

/// The hair at a place, in metres. `way` lies in the skin.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Hair {
    pub way: V3,
    /// From root to tip.
    pub long: f32,
    /// How far the coat stands out over the skin.
    pub thick: f32,
}

/// Where on a beast a place is: what its pattern goes by.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct Whereabouts {
    /// -1 under it, 1 on top; on a leg its inner side and its outer.
    pub over: f32,
    /// Down a leg: 0 at the elbow or the stifle, 1 at the wrist or the hock, 2 at the knuckle, 3 at
    /// the toes; under 0 on the body.
    pub down: f32,
    /// 0 at the tail's root, 1 at its tip; under 0 on the body.
    pub tail: f32,
    /// How far along from the nose, on over the back, down the legs and the tail, in heights.
    pub along: f32,
    /// 1 on the head, 0 on the neck's middle and on.
    pub head: f32,
}

impl Whereabouts {
    fn mix(self, o: Whereabouts, k: f32) -> Whereabouts {
        Whereabouts { over: self.over + o.over * k, down: self.down + o.down * k, tail: self.tail + o.tail * k, along: self.along + o.along * k, head: self.head + o.head * k }
    }
}

/// A line that hair runs along.
struct Line {
    from: V3,
    to: V3,
    /// Which way it is drawn off the line at its sides, down or out.
    off: V3,
    /// What is over: up, or out on a leg.
    over: V3,
    at: [Whereabouts; 2],
}

/// Hair that hangs, where it grows: a mane's, a forelock's, a horse's tail's. In metres.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Long {
    /// How much grows there, 0 to 1.
    pub much: f32,
    pub long: f32,
    /// The way it leaves the skin.
    pub first: V3,
    /// How far it goes before it falls, and how far it may lie off what is under it.
    pub stiff: f32,
    pub gap: f32,
    /// Which way it falls where it does not follow a tail.
    pub fall: V3,
    pub tail: bool,
}

pub struct Hide {
    pub plan: Plan,
    pub head: Head,
    /// Metres at the withers.
    pub size: f32,
    lines: Vec<Line>,
}

impl Hide {
    /// How much of what lies under this skin is its coat, by how far that pushed it out.
    pub fn fluff(&self, at: &[V3], tris: &[[u32; 3]]) -> f32 {
        tris.iter().map(|t| {
            let [a, b, c] = t.map(|v| at[v as usize]);
            let mid = std::array::from_fn(|k| (a[k] + b[k] + c[k]) / 3.);
            relay_mesh::math::len(relay_mesh::math::cross(sub(b, a), sub(c, a))) / 2. * self.plan.stuffed(mid, self.head.of_place(mid))
        }).sum()
    }

    pub fn new(r: &BeastRecipe) -> Result<Hide, String> {
        let p = r.plan()?;
        let h = Head::new(&p);
        let mut lines: Vec<Line> = Vec::new();
        let up = [0., 0., 1.];
        let body = Whereabouts { down: -1., tail: -1., ..Default::default() };
        // From the nose back over the skull, down the neck to the shoulders, along the trunk.
        let mut run = |far: f32, [a, b]: [V3; 2], off: V3, over: V3, head: [f32; 2]| -> f32 {
            let next = far + len(sub(b, a));
            lines.push(Line { from: a, to: b, off, over, at: [Whereabouts { along: far, head: head[0], ..body }, Whereabouts { along: next, head: head[1], ..body }] });
            next
        };
        let mut far = run(0., [h.p(0., 1., 0.), h.p(0., 0.05, 0.)], [0., 0., -0.15], h.up, [1., 1.]);
        let neck = super::body::neck_line(&p);
        for (i, w) in neck.windows(2).rev().enumerate() {
            let k = |i: usize| (1. - i as f32 * 2. / (neck.len() - 1) as f32).max(0.);
            let d = sub(w[1], w[0]);
            far = run(far, [w[1], w[0]], [0., 0.15, -0.55], unit([0., d[2], -d[1]]), [k(i), k(i + 1)]);
        }
        let withers = far;
        for w in p.trunk.windows(2).rev() { far = run(far, [place(w[1][0], w[1][1], 0.), place(w[0][0], w[0][1], 0.)], [0., 0.25, -0.75], up, [0.; 2]) }
        let rump = far;
        // One whose arms are its wings has no foreleg to be coloured as one.
        for (leg, from, start) in [(&p.fore, 1, withers), (&p.hind, 0, rump - 0.2)].into_iter().skip(!p.arms() as usize) {
            let mut far = start;
            for (i, w) in leg[from..].windows(2).enumerate() {
                let (a, b) = (place(w[0][0], w[0][1], w[0][2]), place(w[1][0], w[1][1], w[1][2]));
                let next = far + len(sub(b, a));
                lines.push(Line { from: a, to: b, off: [0.; 3], over: [0.9, 0., 0.45], at: [Whereabouts { down: i as f32 - 1., along: far, ..body }, Whereabouts { down: i as f32, along: next, ..body }] });
                far = next;
            }
        }
        let n = (p.tail.len() - 1) as f32;
        let mut far = rump;
        for (i, w) in p.tail.windows(2).enumerate() {
            let (a, b) = (place(w[0][0], w[0][1], 0.), place(w[1][0], w[1][1], 0.));
            let next = far + len(sub(b, a));
            let over = unit([0., a[2] - b[2], b[1] - a[1]]);
            lines.push(Line { from: a, to: b, off: [0., 0., -0.2], over, at: [Whereabouts { tail: i as f32 / n, along: far, ..body }, Whereabouts { tail: (i + 1) as f32 / n, along: next, ..body }] });
            far = next;
        }
        if h.ear_long() > 0. { let e = h.ear_root(); let w = Whereabouts { head: 1., along: 0.1, ..body }; lines.push(Line { from: e, to: add(e, mul(h.ear_axes()[0], h.ear_long())), off: [0.; 3], over: up, at: [w; 2] }) }
        for w in p.wing.iter().flat_map(|w| w.arm().windows(2).map(|w| [w[0], w[1]]).collect::<Vec<_>>()) { let x = Whereabouts { along: withers, ..body }; lines.push(Line { from: w[0], to: w[1], off: [0.; 3], over: up, at: [x; 2] }) }
        Ok(Hide { plan: p, head: h, size: r.height as f32, lines })
    }

    /// Which way hair lies at a place, in heights at the withers, whose skin faces `n`, and where that is.
    pub fn lie(&self, q: V3, n: V3) -> (V3, Whereabouts) {
        let side = if q[0] < 0. { -1. } else { 1. };
        let q = [q[0].abs(), q[1], q[2]];
        let n = [n[0] * side, n[1], n[2]];
        let mut near = f32::MAX;
        let off: Vec<(f32, f32, V3)> = self.lines.iter().map(|l| {
            let (d, e) = (sub(l.to, l.from), sub(q, l.from));
            let t = (dot(e, d) / dot(d, d).max(1e-9)).clamp(0., 1.);
            let o = sub(e, mul(d, t));
            let far = len(o);
            near = near.min(far);
            (far, t, o)
        }).collect();
        let (mut sum, mut at, mut all) = ([0.; 3], Whereabouts::default(), 0.);
        for (l, (far, t, o)) in self.lines.iter().zip(&off) {
            let k = (far - near) / 0.022;
            if k > 9. { continue }
            let k = (-k).exp();
            // On its sides hair falls off the line; on top and under it, it follows it.
            sum = add(sum, mul(add(unit(sub(l.to, l.from)), mul(l.off, n[0].abs())), k));
            let w = Whereabouts::default().mix(l.at[0], 1. - t).mix(l.at[1], *t);
            at = at.mix(Whereabouts { over: dot(*o, l.over) / far.max(1e-6), ..w }, k);
            all += k;
        }
        // Over and under go softly from one line to the next, and the top of a leg is still the body's side.
        let (mut of, mut weigh) = ([0f32; 2], [1e-9f32; 2]);
        for (l, (far, t, o)) in self.lines.iter().zip(&off) {
            let leg = l.at[0].down > -1. || l.at[1].down > -1.;
            let k = (-(far - near) / 0.045).exp();
            let i = usize::from(leg);
            let _ = t;
            of[i] += k * dot(*o, l.over) / far.max(1e-6);
            weigh[i] += k;
        }
        let flat = sub(sum, mul(n, dot(sum, n)));
        let flat = if len(flat) < 1e-4 { sub([0., 0., -1.], mul(n, -n[2])) } else { flat };
        let w = unit(flat);
        let mut at = Whereabouts::default().mix(at, 1. / all.max(1e-9));
        let leg = ease((at.down + 0.75) / 0.65);
        let (body, out) = (of[0] / weigh[0], of[1] / weigh[1]);
        // What bulges out at a shoulder or a haunch is its side, however low it lies.
        let bulge = ease(2. * weigh[1] / (weigh[0] + weigh[1]) - 0.4);
        let body = body + (body.max(0.35 * out) - body) * bulge;
        at.over = body * (1. - leg) + out * leg;
        ([w[0] * side, w[1], w[2]], at)
    }

    /// The hair at a place of the body as it was made, in metres, whose skin faces `n`.
    pub fn hair(&self, p: V3, n: V3) -> Hair {
        let q = mul(p, 1. / self.size);
        // In an ear it stands up from the root and across the hollow, off the skin; round its edge it is a fringe.
        let ear = if matches!(self.plan.foot, Foot::Paw { .. }) { self.head.in_ear(q) } else { 0. };
        // As high over the skin as the coat was meant to be, which the skin lies deeper in. No hair of a paw's owner lies flat on it.
        let high = 2. * self.thick(q) - self.plan.stuffed(q, self.head.of_place(q)) + (0.011 * ear + 0.030 * self.tuft(q)) * self.plan.fur.min(1.);
        let least = if matches!(self.plan.foot, Foot::Paw { .. }) { 0.0034 * self.plan.fur.min(1.) } else { 0. };
        // A ruff stands out from the cheeks, or a head seen from before is a smooth disc before its neck.
        let high = high * (1. + self.plan.ruff(self.head.of_place(q))) * self.open(q);
        Hair { way: self.way(q, n), long: self.long(p), thick: high.max(least) * self.size }
    }

    /// Which way a hair goes from a place in heights whose skin faces `n`.
    pub fn way(&self, q: V3, n: V3) -> V3 {
        let own = self.lie(q, n).0;
        // And hangs, more than what lies on the skull does.
        let ruff = self.plan.ruff(self.head.of_place(q));
        let own = if ruff > 0. { let w = add(own, mul(self.head.up, -0.55 * ruff)); unit(sub(w, mul(n, dot(w, n)))) } else { own };
        let ear = if matches!(self.plan.foot, Foot::Paw { .. }) { self.head.in_ear(q) } else { 0. };
        let (rim, over) = self.rim(q);
        let own = if rim > 0. { unit(add(mul(own, 1. - rim), mul(over, rim))) } else { own };
        if ear <= 0. { return own }
        let ([along, across, _], side) = (self.head.ear_axes(), if q[0] < 0. { -1. } else { 1. });
        let d = sub([q[0].abs(), q[1], q[2]], self.head.ear_root());
        // From either edge toward the middle and up.
        let to = sub(along, mul(across, 0.7 * (dot(d, across) / 0.03).clamp(-1., 1.)));
        let ear = ear * (1. - rim);
        unit(add(mul(own, 1. - ear), mul([to[0] * side, to[1], to[2]], ear)))
    }

    /// On the edge of a furred ear hair grows out over it, or it would be cut out of tin: how much, and which way.
    fn rim(&self, q: V3) -> (f32, V3) {
        if !matches!(self.plan.foot, Foot::Paw { .. }) || self.plan.skull.fang < 0.01 { return (0., [0.; 3]) }
        let (rim, over) = self.head.ear_rim(q);
        (rim * self.plan.fur.min(1.), over)
    }

    /// How much of the long hair that fills an ear grows at a place in heights.
    pub fn tuft(&self, q: V3) -> f32 {
        if !matches!(self.plan.foot, Foot::Paw { .. }) || self.plan.skull.fang < 0.01 { 0. } else { self.head.ear_tuft(q) }
    }

    fn thick(&self, q: V3) -> f32 { self.plan.coat_at(q, self.head.of_place(q)) }

    /// How long it is there, in metres. Hair lies: it is longer than its coat is thick, the more the shorter it is.
    pub fn long(&self, p: V3) -> f32 {
        let q = mul(p, 1. / self.size);
        // Short on a paw, or it is a mitten; and an ear has its own, that fills it.
        let paw = self.plan.foot.toes().map_or(1., |[_, toe, _]| 0.60 + 0.40 * ease((q[2] - 1.8 * toe) / (3. * toe)));
        let ear = if matches!(self.plan.foot, Foot::Paw { .. }) { 0.022 * self.head.in_ear(q) * self.plan.fur.min(1.) } else { 0. };
        let long = ((self.thick(q) * 1.9 + 0.012 * self.plan.fur.min(1.) + ear) * paw).max(0.004);
        // In the hollow of an ear it is no longer than what is baked: strips there would be holes with hair round them. What fills it
        // stands along its edges and reaches over.
        let hollow = ease((self.head.in_ear(q) - 0.03) / 0.15);
        (long + (long.min(0.028) - long) * hollow).max(0.036 * self.rim(q).0).max(0.080 * self.tuft(q) * self.plan.fur.min(1.)) * self.open(q) * self.size
    }

    /// How near the bare edge of an eye or a nose hair is cropped, or it would hang over what it grows round: 1 away from them.
    pub fn open(&self, q: V3) -> f32 {
        if self.plan.skull.ear_size[0] <= 0. { return 1. }
        let (e, ball) = (self.head.at_eye(q), self.head.ball());
        let eye = if e[2] < 0. || len(e) > 3.6 * ball { 1. } else { 0.32 + 0.68 * ease(-self.head.in_eye(q) / (1.5 * ball)) };
        let t = self.head.of_place(q);
        let nose = if t[1] < 0.6 { 1. } else { 0.42 + 0.58 * ease((self.off_nose(t) - 1.) / 1.6) };
        // The upper lip's hair is short to its edge, or the mouth is grown over.
        let lips = if t[1] < self.head.corner() - 0.02 || t[1] > 1.05 || t[0].abs() > 0.3 { 1. } else {
            let off = t[2] - self.head.lips_at(t[1].clamp(self.head.corner(), 1.));
            0.34 + 0.66 * ease((off.abs() - 0.006) / if off > 0. { 0.055 } else { 0.035 })
        };
        eye.min(nose).min(lips)
    }

    /// How far off the nose's middle a place in the head's own shares is: 1 at the edge of its leather.
    fn off_nose(&self, t: V3) -> f32 {
        let [nt, nu, nw, nh] = self.head.of.nose;
        ((t[0] / (nw * 1.18)).powi(2) + ((t[2] - nu) / (nh * 1.22)).powi(2) + ((t[1] - nt - 0.012) / 0.062).powi(2)).sqrt()
    }

    /// How much closer hair stands than on a flank, by how short it is and how near it is looked at: 1 on the body, more on a face,
    /// most round what is bare there.
    pub fn close(&self, q: V3) -> f32 {
        if self.plan.skull.ear_size[0] <= 0. { return 1. }
        let t = self.head.of_place(q);
        if t[0].abs() > 0.6 || t[2].abs() > 1. { return 1. }
        let ear = (self.head.in_ear(q) * 0.6).max(self.head.ear_rim(q).0);
        1. + (2.6 * ease((t[1] - 0.12) / 0.25)).max(1.8 * ear) + 2.4 * (1. - self.open(q)) / 0.6
    }

    /// Between two toes of a paw: 1 in the furrow there, at a place in heights.
    pub fn between(&self, q: V3) -> f32 {
        let Foot::Paw { wide, toe, .. } = self.plan.foot else { return 0. };
        if q[2] > 3.4 * toe { return 0. }
        let (f, h) = (&self.plan.fore, &self.plan.hind);
        [(f[4], f[5], 1.), (h[3], h[4], 0.94)].iter().map(|(k, t, w)| {
            let (k, t) = (place(k[0], k[1], k[2]), place(t[0], t[1], t[2]));
            let on = (k[1] - q[1]) / (k[1] - t[1]).max(1e-4);
            let x = (q[0].abs() - k[0] - (t[0] - k[0]) * on.clamp(0., 1.)) / (wide * w * super::body::apart(on, self.plan.skull.ear_size[0] > 0.));
            ease(1. - (x - x.round().clamp(-1., 1.)).abs() / 0.20) * ease((on - if self.plan.skull.ear_size[0] > 0. { 0.68 } else { 0.28 }) / 0.25) * ease((1.35 - on) / 0.2)
        }).fold(0f32, f32::max)
    }

    /// The leather of the nose and the edges of the lips at a place in heights: 1 where they are bare.
    pub fn leather(&self, q: V3) -> [f32; 2] {
        let head = &self.head;
        let t = head.of_place(q);
        if t[1] < 0.2 || t[0].abs() > 0.8 || t[2].abs() > 1. { return [0.; 2] }
        let nosed = self.plan.skull.ear_size[0] > 0. && !matches!(self.plan.foot, Foot::Hoof { .. });
        let [nt, nu, ..] = head.of.nose;
        let e = self.off_nose(t);
        // Down from the nose to the lip runs its cleft.
        let cleft = if t[1] > nt - 0.03 && t[2] < nu && t[2] > head.lips_at(t[1]) { ease((0.012 - t[0].abs()) / 0.006) } else { 0. };
        let nose = if nosed { ease((1.06 - e) / 0.10).max(cleft) } else { 0. };
        // The black of the lips: more of it on a dog's lower one than on the upper, and most by the corner.
        let line = head.lips_at(t[1].clamp(head.corner(), 1.));
        let own = if nosed { (if t[2] < line { 0.0065 } else { 0.0025 }) + 0.006 * ease((head.corner() + 0.16 - t[1]) / 0.16) } else { 0.008 };
        // Behind the corner it runs out to a point.
        let own = if nosed { own * ease((t[1] - head.corner() + 0.010) / 0.050) } else { own };
        let lips = if t[1] > head.corner() - 0.022 { ease(1. - ((t[2] - line).abs() - own) / if nosed { 0.007 } else { 0.016 }) * ease((t[1] - head.corner() + 0.022) / 0.022) } else { 0. };
        [nose, lips]
    }

    /// Where no hair grows, 1, on a body as it was made, in metres: nose, lips, the rims of the eyes, the soles.
    pub fn bare(&self, p: V3) -> f32 {
        let q = mul(p, 1. / self.size);
        let (e, ball) = (self.head.at_eye(q), self.head.ball());
        let lid = if e[2] < 0. || len(e) > 3. * ball { 0. } else { ease(1.4 + self.head.in_eye(q) / (ball * if self.head.of.ball < 0.045 { 0.09 } else { 0.16 })) };
        let [nose, lips] = self.leather(q);
        nose.max(lips).max(lid).max(ease((0.009 - q[2]) / 0.006))
    }

    /// The line down the middle of a tail and of the hair that goes on past its end; how many of its places are the tail's.
    fn dock(&self) -> (Vec<V3>, usize) {
        let mut mid: Vec<V3> = self.plan.tail.iter().map(|t| place(t[0], t[1], 0.)).collect();
        let n = mid.len();
        mid.extend(&self.plan.brush);
        (mid, n)
    }

    /// The hair that hangs from a place of the body as it was made, in metres.
    pub fn hangs(&self, p: V3) -> Option<Long> {
        let (q, pl, size) = (mul(p, 1. / self.size), &self.plan, self.size);
        if !pl.brush.is_empty() {
            let (mid, n) = self.dock();
            let (i, t, off) = nearest(&mid[..n], q);
            if len(off) < pl.tail[i][2].max(pl.tail[i + 1][2]) * 1.6 {
                let left = len(sub(mid[i + 1], mid[i])) * (1. - t) + mid[i + 1..].windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
                let much = 0.45 * ease((i as f32 + t) / 0.35 - 0.1);
                let along = unit(sub(mid[i + 1], mid[i]));
                return (much > 0.).then(|| Long { much, long: left * 1.04 * size, first: unit(add(mul(unit(off), 0.55), along)), stiff: 0.05 * size, gap: 0.004 * size, fall: [0., 0.05, -1.], tail: true });
            }
        }
        if pl.mane <= 0. { return None }
        let t = self.head.of_place(q);
        if t[2] > 0. && t[0].abs() < 0.06 && (-0.005..0.09).contains(&t[1]) {
            let much = ease((0.06 - t[0].abs()) / 0.015) * ease((t[1] + 0.005) / 0.01) * ease((0.09 - t[1]) / 0.02);
            return (much > 0.).then(|| Long { much, long: pl.mane * 0.56 * (1. - 5. * t[0].abs()) * size, first: unit(add(mul(self.head.ahead, 0.7), mul(self.head.up, 0.6))), stiff: 0.030 * size, gap: 0.007 * size, fall: unit([t[0] * 1.6, -0.16, -1.]), tail: false });
        }
        // None down the middle of its face.
        if t[1] > 0.05 && t[2] > -0.5 { return None }
        let line = super::tufts::crest(pl, &self.head);
        let at: Vec<V3> = line.iter().map(|x| x.0).collect();
        let (i, t, off) = nearest(&at, q);
        let over = unit(add(mul(line[i].1, 1. - t), mul(line[i + 1].1, t)));
        let x = (i as f32 + t) / (line.len() - 1) as f32;
        if dot(off, over) <= 0.02 || off[0].abs() > 0.014 || (i == 0 && t <= 0.) { return None }
        let much = ease((0.014 - off[0].abs()) / 0.005) * ease((x - 0.02) / 0.06) * ease((1.02 - x) / 0.04);
        // Nearly all of it lies to one side.
        let side = if off[0] < -0.0085 { -1. } else { 1. };
        (much > 0.).then(|| Long { much, long: pl.mane * (0.45 + 0.55 * ease(x * 3.2)) * (0.72 + 0.28 * ease((1. - x) * 6.)) * 1.05 * size, first: unit(add(mul(over, 0.62), [0.75 * side, 0., 0.])), stiff: 0.026 * size, gap: 0.010 * size, fall: unit([0.10 * side, 0.12, -1.]), tail: false })
    }

    /// The way hair that hangs goes on from a place it has come to, in metres.
    pub fn falls(&self, p: V3, own: &Long) -> V3 {
        if !own.tail { return own.fall }
        let q = mul(p, 1. / self.size);
        let (mid, n) = self.dock();
        let (i, t, off) = nearest(&mid, q);
        if i + 2 == mid.len() && t >= 1. { return own.fall }
        // Along the tail and what goes on from it, no further off it than its bush is wide.
        let far = len(off);
        let wide = self.plan.bushy * (1. - 0.72 * ease((i as f32 + t - n as f32 + 1.) / (mid.len() - n).max(1) as f32));
        unit(add(unit(sub(mid[i + 1], mid[i])), mul(off, -(far - wide).clamp(-0.5 * wide, wide) / (far * wide.max(1e-3)).max(1e-6) * 0.6)))
    }

    /// How large a scale is at a place, in metres: large on the back, small on the face and round the joints.
    pub fn scale(&self, p: V3) -> f32 {
        let q = mul([p[0].abs(), p[1], p[2]], 1. / self.size);
        let pl = &self.plan;
        let small = |at: V3, r: f32, k: f32| k + (1. - k) * ease(len(sub(q, at)) / r - 0.35);
        let mut s = 1f32;
        for (j, r) in pl.fore[1..if pl.arms() { 5 } else { 1 }].iter().zip([0.16, 0.13, 0.11, 0.12]).chain(pl.hind.iter().zip([0.10, 0.15, 0.12, 0.12])) { s = s.min(small(place(j[0], j[1], j[2]), r, 0.42)) }
        for t in &pl.tail { if len(sub(q, place(t[0], t[1], 0.))) < t[2] * 1.6 { s = s.min((t[2] / 0.10).clamp(0.25, 1.)) } }
        let h = self.head.of_place(q);
        s = s.min(0.34 + 0.66 * ease((0.05 - h[1]) / 0.55 + 0.2).max(if h[0] > 0.6 || h[2].abs() > 0.8 { 1. } else { 0. }));
        // Broad plates down the middle of the back.
        s *= 1. + 0.8 * ease(1. - q[0] / 0.055);
        s * 0.0175 * self.size
    }
}

/// The place on a line nearest to one: which piece of it, how far along that, and the way from it.
fn nearest(line: &[V3], p: V3) -> (usize, f32, V3) {
    let mut best = (0, 0., [f32::MAX; 3], f32::MAX);
    for (i, w) in line.windows(2).enumerate() {
        let (d, e) = (sub(w[1], w[0]), sub(p, w[0]));
        let t = (dot(e, d) / dot(d, d).max(1e-9)).clamp(0., 1.);
        let o = sub(e, mul(d, t));
        if len(o) < best.3 { best = (i, t, o, len(o)) }
    }
    (best.0, best.1, best.2)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_place_knows_what_part_it_is_of() {
        let h = Hide::new(&BeastRecipe::of("wolf").unwrap()).unwrap();
        let at = |p: V3, n: V3| h.lie(p, n).1;
        let (back, belly) = (at([0.01, 0.1, 0.98], [0., 0., 1.]), at([0.01, 0., 0.60], [0., 0., -1.]));
        assert!(back.over > 0.8 && belly.over < -0.8 && back.down < -0.9, "{back:?} {belly:?}");
        let (wrist, tail) = (at([0.13, -0.27, 0.14], [1., 0., 0.]), at([0.03, 0.66, 0.45], [1., 0., 0.]));
        assert!(wrist.down > 0.9 && wrist.down < 2. && tail.tail > 0.5 && tail.along > back.along, "{wrist:?} {tail:?}");
    }

    #[test]
    fn hair_lies_back_down_and_along() {
        let h = Hide::new(&BeastRecipe::of("wolf").unwrap()).unwrap();
        let back = h.hair([0.01, 0., 0.74], [0., 0., 1.]);
        assert!(back.way[1] > 0.9, "{back:?}");
        let leg = h.hair([0.09, -0.24, 0.28], [1., 0., 0.]);
        assert!(leg.way[2] < -0.9 && leg.long < back.long, "{leg:?}");
        let ruff = h.hair([0.08, -0.36, 0.62], [1., 0., 0.]);
        assert!(ruff.thick > 3. * leg.thick && ruff.way[2] < -0.2, "{ruff:?}");
        // The other side is its mirror.
        let (a, b) = (h.hair([0.09, -0.3, 0.5], [1., 0., 0.]), h.hair([-0.09, -0.3, 0.5], [-1., 0., 0.]));
        assert!((a.way[0] + b.way[0]).abs() < 1e-5 && (a.way[2] - b.way[2]).abs() < 1e-5 && a.long == b.long);
    }
}
