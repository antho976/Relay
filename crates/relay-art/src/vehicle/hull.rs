//! The shape of a boat's hull and what is laid on it: planks, ribs, rails. Its bow looks to -y, its left is +x.

use super::shell::*;

/// A smooth line through places (at, how much), that never goes past what they say.
pub fn through(k: &[Q], t: f64) -> f64 {
    let n = k.len();
    if t <= k[0][0] || n == 1 { return k[0][1] }
    if t >= k[n - 1][0] { return k[n - 1][1] }
    let i = k.windows(2).position(|w| t <= w[1][0]).unwrap_or(n - 2);
    let d = |i: usize| (k[i + 1][1] - k[i][1]) / (k[i + 1][0] - k[i][0]);
    let m = |i: usize| if i == 0 { d(0) } else if i == n - 1 { d(n - 2) } else { let (a, b) = (d(i - 1), d(i)); if a * b <= 0. { 0. } else { 2. * a * b / (a + b) } };
    let h = k[i + 1][0] - k[i][0];
    let x = (t - k[i][0]) / h;
    let (x2, x3) = (x * x, x * x * x);
    (2. * x3 - 3. * x2 + 1.) * k[i][1] + (x3 - 2. * x2 + x) * h * m(i) + (3. * x2 - 2. * x3) * k[i + 1][1] + (x3 - x2) * h * m(i + 1)
}

/// `t` runs from its bow (0) to its stern (1), `v` round it from its keel (0) to its rail (1).
pub struct Hull {
    /// By `t`: half its breadth at the rail, how high its keel and its rail are, how much of a V it is there.
    pub half: Vec<Q>,
    pub keel: Vec<Q>,
    pub rail: Vec<Q>,
    pub vee: Vec<Q>,
    /// By height: where its bow and its stern are.
    pub bow: Vec<Q>,
    pub stern: Vec<Q>,
    /// 2 a round belly, more for a squarer one; how much it leans in above.
    pub full: f64,
    pub lean: f64,
}

impl Hull {
    fn cut(&self, t: f64, v: f64) -> Q {
        let a = v.clamp(0., 1.) * std::f64::consts::FRAC_PI_2;
        let e = 2. / self.full;
        let k = through(&self.vee, t);
        let x = mix(a.sin().powf(e), v, k) * (1. - self.lean * ease(0.55, 1.05, v) * (1. - k));
        let (lo, hi) = (through(&self.keel, t), through(&self.rail, t));
        [through(&self.half, t) * x, mix(lo, hi, mix(1. - a.cos().max(0.).powf(e), v, k)) + (v - 1.).max(0.) * (hi - lo)]
    }
    pub fn at(&self, t: f64, v: f64) -> P {
        let [x, z] = self.cut(t, v);
        [x, mix(through(&self.bow, z), through(&self.stern, z), t), z]
    }
    pub fn out(&self, t: f64, v: f64) -> P {
        let e = 2e-3;
        // Over the rail it goes straight on up.
        let v = v.min(1.);
        let (a, b, c, d) = ((t - e).max(0.), (t + e).min(1.), (v - e).max(0.), (v + e).min(1.));
        let n = cross(sub(self.at(b, v), self.at(a, v)), sub(self.at(t, d), self.at(t, c)));
        if len(n) > 1e-12 { unit(n) } else { [0., 0., -1.] }
    }
    pub fn off(&self, t: f64, v: f64, o: f64) -> P { mad(self.at(t, v), self.out(t, v), o) }
    /// Where along and round it a place (y, z) of its side is.
    pub fn seen(&self, y: f64, z: f64) -> Q {
        let (a, b) = (through(&self.bow, z), through(&self.stern, z));
        let t = ((y - a) / (b - a)).clamp(0., 1.);
        let (mut lo, mut hi) = (0., 1.);
        for _ in 0..40 { let m = (lo + hi) / 2.; if self.cut(t, m)[1] < z { lo = m } else { hi = m } }
        [t, (lo + hi) / 2.]
    }
    /// How far out its side is there.
    pub fn reach(&self, y: f64, z: f64) -> f64 { let q = self.seen(y, z); self.at(q[0], q[1])[0] }

    /// A plank from edge to edge (by `t`), its inner face `i` and its outer face `o` off the hull at (lower, upper) edge.
    #[allow(clippy::too_many_arguments)]
    pub fn plank(&self, outer: &mut Shell, inner: Option<&mut Shell>, low: &dyn Fn(f64) -> f64, high: &dyn Fn(f64) -> f64, t: [f64; 2], n: usize, i: Q, o: Q, cut: f64) {
        let at = |k: usize| mix(t[0], t[1], k as f64 / n as f64);
        // Planks that lie over each other run flush into the stem.
        let flush = |t: f64, q: Q| [mix(q[1], q[0], ease(0.01, 0.13, t)), q[1]];
        let rings: Vec<Vec<P>> = (0..=n).map(|k| {
            let t = at(k);
            let (i, o) = (flush(t, i), flush(t, o));
            let (a, b) = (low(t), high(t));
            let c = cut / len(sub(self.at(t, b), self.at(t, a))).max(1e-6) * (b - a);
            vec![self.off(t, b, i[1]), self.off(t, b, o[1] - cut * 0.6), self.off(t, b - c, o[1]), self.off(t, a + c, o[0]), self.off(t, a, o[0] - cut * 0.6), self.off(t, a, i[0])]
        }).collect();
        outer.loft(&rings, false, [true; 2]);
        if let Some(s) = inner { s.loft(&(0..=n).map(|k| { let t = at(k); let i = flush(t, i); vec![self.off(t, low(t), i[0]), self.off(t, high(t), i[1])] }).collect::<Vec<_>>(), false, [false; 2]) }
    }
    /// A rib inside it, `w` wide and `h` deep.
    #[allow(clippy::too_many_arguments)]
    pub fn rib(&self, s: &mut Shell, t: f64, v: [f64; 2], n: usize, w: f64, h: f64, off: f64) {
        let l: Vec<(P, P)> = (0..=n).map(|k| { let v = mix(v[0], v[1], k as f64 / n as f64); (self.off(t, v, off), mul(self.out(t, v), -1.)) }).collect();
        ribbon(s, &l, &boxed(-w / 2., 0., w / 2., h, h * 0.2), false);
    }
    /// A line along it at a height round it.
    pub fn line(&self, v: f64, t: [f64; 2], n: usize, off: f64) -> Vec<(P, P)> { (0..=n).map(|k| { let t = mix(t[0], t[1], k as f64 / n as f64); (self.off(t, v, off), self.out(t, v)) }).collect() }
}

/// An outline (across, out) along a line whose way out is known at each of its points.
pub fn ribbon(s: &mut Shell, l: &[(P, P)], o: &[Q], round: bool) {
    let n = l.len();
    let mut rings: Vec<Vec<P>> = (0..n).map(|i| {
        let (a, b) = if round { (l[(i + n - 1) % n].0, l[(i + 1) % n].0) } else { (l[i.saturating_sub(1)].0, l[(i + 1).min(n - 1)].0) };
        let w = unit(sub(b, a));
        let y = unit(mad(l[i].1, w, -dot(l[i].1, w)));
        let x = cross(y, w);
        o.iter().map(|q| add(l[i].0, add(mul(x, q[0]), mul(y, q[1])))).collect()
    }).collect();
    if round { rings.push(rings[0].clone()) }
    s.loft(&rings, true, [!round; 2]);
}

/// A rope laid in rings on something flat.
pub fn coil(s: &mut Shell, at: P, r: f64, wire: f64, turns: usize, seed: f64) {
    let n = turns * 22;
    let l: Vec<P> = (0..=n).map(|i| {
        let t = i as f64 / 22.;
        let a = t * std::f64::consts::TAU;
        let layer = (t / 3.).floor();
        let k = r - (t % 3.) * wire * 1.9 + 0.12 * r * (seed + t * 2.3).sin() * 0.5;
        [at[0] + k * a.cos(), at[1] + k * a.sin() * 0.92, at[2] + wire + layer * wire * 1.75 + 0.2 * wire * (a * 3. + seed).sin()]
    }).collect();
    s.tube(&l, &|_| wire, 6);
}
