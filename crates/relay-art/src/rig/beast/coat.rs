//! What a beast is covered with, said of each place on it: which way its hair or its scales lie,
//! how long and how thick they are. Paint, tufts and strands of fur all read it here, so that they
//! lie the same way.

use super::build::{place, BeastRecipe, Plan};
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

pub struct Hide {
    pub plan: Plan,
    pub head: Head,
    /// Metres at the withers.
    pub size: f32,
    lines: Vec<Line>,
}

impl Hide {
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
        for (leg, from, start) in [(&p.fore, 1, withers), (&p.hind, 0, rump - 0.2)] {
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
        let thick = self.plan.coat_at(q, self.head.of_place(q));
        // Hair lies: it is longer than its coat is thick, the more the shorter it is.
        let long = (thick * 1.9 + 0.012 * self.plan.fur.min(1.)).max(0.004);
        Hair { way: self.lie(q, n).0, long: long * self.size, thick: thick * self.size }
    }

    /// How large a scale is at a place, in metres: large on the back, small on the face and round the joints.
    pub fn scale(&self, p: V3) -> f32 {
        let q = mul([p[0].abs(), p[1], p[2]], 1. / self.size);
        let pl = &self.plan;
        let small = |at: V3, r: f32, k: f32| k + (1. - k) * ease(len(sub(q, at)) / r - 0.35);
        let mut s = 1f32;
        for (j, r) in pl.fore[1..5].iter().zip([0.16, 0.13, 0.11, 0.12]).chain(pl.hind.iter().zip([0.10, 0.15, 0.12, 0.12])) { s = s.min(small(place(j[0], j[1], j[2]), r, 0.42)) }
        for t in &pl.tail { if len(sub(q, place(t[0], t[1], 0.))) < t[2] * 1.6 { s = s.min((t[2] / 0.10).clamp(0.25, 1.)) } }
        let h = self.head.of_place(q);
        s = s.min(0.34 + 0.66 * ease((0.05 - h[1]) / 0.55 + 0.2).max(if h[0] > 0.6 || h[2].abs() > 0.8 { 1. } else { 0. }));
        s * 0.030 * self.size
    }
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
