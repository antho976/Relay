//! Flesh that hangs: a strip laid along a line on the body and let down from it, round at its tip,
//! thin where it hangs from. It runs into the skin above it and meets the skin under it in a crease.

use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};

/// A place along a roll: where it hangs from and the middle of its tip, each with how thick it is there.
#[derive(Debug, Clone, Copy)]
pub struct Cut {
    pub a: V3,
    pub b: V3,
    pub ra: f32,
    pub rb: f32,
}

#[derive(Debug, Clone)]
pub struct Roll {
    pub cuts: Vec<Cut>,
    /// Round the whole body: its last place goes on into its first.
    pub closed: bool,
    /// How far round it melts into the skin over it, and into that under it.
    pub above: f32,
    pub under: f32,
}

/// Where a place is on a roll.
pub struct On {
    /// Metres from it, less than 0 inside.
    pub far: f32,
    /// 0 at its tip and under it, 1 where it hangs from.
    pub up: f32,
    /// From the tip to where it hangs from.
    pub lift: V3,
    /// How thick its tip is there.
    pub r: f32,
    /// The way out of it.
    pub out: V3,
}

fn segment(p: V3, a: V3, b: V3) -> (V3, f32) {
    let d = sub(b, a);
    let t = (dot(sub(p, a), d) / dot(d, d).max(1e-12)).clamp(0., 1.);
    (sub(p, add(a, mul(d, t))), t)
}

impl Roll {
    pub fn on(&self, p: V3) -> On {
        let n = self.cuts.len();
        let mid = |c: &Cut| lerp(c.a, c.b, 0.6);
        // The nearest of all its lengths: one alone would leave a step where two are as near.
        let mut near = [(f32::MAX, 0f32); 24];
        let mut best = On { far: f32::MAX, up: 0., lift: [0.; 3], r: 0., out: [0.; 3] };
        let mut tried: Vec<(f32, f32)> = Vec::with_capacity(n);
        for i in 0..if self.closed { n } else { n - 1 } {
            let (c, e) = (&self.cuts[i], &self.cuts[(i + 1) % n]);
            let (d, t) = segment(p, mid(c), mid(e));
            let half = 0.6 * len(sub(c.a, c.b)).max(len(sub(e.a, e.b))) + c.ra.max(c.rb).max(e.ra).max(e.rb);
            if len(d) - half > best.far { continue }
            let mix = |x: f32, y: f32| x + (y - x) * t;
            let (a, b, ra, rb) = (lerp(c.a, e.a, t), lerp(c.b, e.b, t), mix(c.ra, e.ra), mix(c.rb, e.rb));
            let (d, k) = segment(p, a, b);
            // Fuller toward its tip than a straight cone: what hangs is a drop.
            let far = len(d) - (ra + (rb - ra) * k * (1.6 - 0.6 * k));
            if let Some(x) = near.get_mut(i) { *x = (far, 1. - k) }
            if far < best.far { best = On { far, up: 1. - k, lift: sub(a, b), r: rb, out: d } }
            tried.push((far, i as f32 + t));
        }
        // It bends at every cut: what is nearest is looked for once more on a line drawn round through them, or each
        // cut would show on the skin as a rib.
        let (first, wide) = (best.far, 0.12 * best.r);
        best.far = f32::MAX;
        let mut look = |u: f32| -> f32 {
            let c = self.round(u);
            let (d, k) = segment(p, c.a, c.b);
            let far = len(d) - (c.ra + (c.rb - c.ra) * k * (1.6 - 0.6 * k));
            if far < best.far { best = On { far, up: 1. - k, lift: sub(c.a, c.b), r: c.rb, out: d } }
            far
        };
        let mut last = f32::MIN;
        for (_, u) in tried.into_iter().filter(|x| x.0 < first + wide) {
            if u - last < 0.3 { continue }
            last = u;
            // Down to the least of it: twice to where a bow through three places has its lowest.
            let mut u = u;
            for h in [0.4f32, 0.12] {
                let (a, b, c) = (look(u - h), look(u), look(u + h));
                let bow = a + c - 2. * b;
                u += if bow > 1e-9 { (0.5 * (a - c) / bow).clamp(-1.2, 1.2) * h } else if a < c { -h } else { h };
            }
            look(u);
        }
        best.out = unit(best.out);
        // How far up it is goes over from one length to the next, for how softly it melts depends on it.
        let wide = 0.35 * best.r + 1e-6;
        let (up, all) = near.iter().filter(|x| x.0 < best.far + wide).fold((0f32, 0f32), |s, x| { let w = (1. - (x.0 - best.far) / wide).powi(2); (s.0 + x.1 * w, s.1 + w) });
        if all > 0. { best.up = up / all }
        best
    }

    /// The cut at a place between them, on a smooth line that keeps near each and never has a corner.
    fn round(&self, u: f32) -> Cut {
        let n = self.cuts.len() as i64;
        let u = if self.closed { u } else { u.clamp(0., (n - 1) as f32) };
        let i = (u + 0.5).floor() as i64;
        let x = u - i as f32;
        let get = |j: i64| -> Cut {
            let at = |j: i64| self.cuts[if self.closed { j.rem_euclid(n) } else { j.clamp(0, n - 1) } as usize];
            if self.closed || (0..n).contains(&j) || n < 2 { return at(j) }
            // Past an end as far on as the last was from it, which keeps the end where it is.
            let (e, i) = if j < 0 { (at(0), at(1)) } else { (at(n - 1), at(n - 2)) };
            let on = |x: V3, y: V3| sub(mul(x, 2.), y);
            Cut { a: on(e.a, i.a), b: on(e.b, i.b), ra: (2. * e.ra - i.ra).max(0.), rb: (2. * e.rb - i.rb).max(0.) }
        };
        let (p, q, r) = (get(i - 1), get(i), get(i + 1));
        let (a, c) = (0.5 * (0.5 - x) * (0.5 - x), 0.5 * (0.5 + x) * (0.5 + x));
        let f = |f: &dyn Fn(&Cut) -> f32| f(&p) * a + f(&q) * (1. - a - c) + f(&r) * c;
        let v = |g: &dyn Fn(&Cut) -> V3| -> V3 { std::array::from_fn(|k| f(&|x| g(x)[k])) };
        Cut { a: v(&|c| c.a), b: v(&|c| c.b), ra: f(&|c| c.ra), rb: f(&|c| c.rb) }
    }

    pub fn bounds(&self) -> (V3, V3) {
        let all = || self.cuts.iter().flat_map(|c| [(c.a, c.ra.max(c.rb)), (c.b, c.rb)]);
        (std::array::from_fn(|k| all().map(|(p, r)| p[k] - r).fold(f32::MAX, f32::min)), std::array::from_fn(|k| all().map(|(p, r)| p[k] + r).fold(f32::MIN, f32::max)))
    }

    /// The same on the other side.
    pub fn across(&self) -> Roll {
        let m = |v: V3| [-v[0], v[1], v[2]];
        Roll { cuts: self.cuts.iter().map(|c| Cut { a: m(c.a), b: m(c.b), ..*c }).collect(), ..self.clone() }
    }

    /// How far round it melts at a place `up` it.
    pub fn melt(&self, up: f32) -> f32 {
        self.under + (self.above - self.under) * up * up * (3. - 2. * up)
    }
}

/// Lines drawn smooth, so that what a roll lies on does not show as steps in it: its ends stay.
pub fn smooth(cuts: &mut [Cut], closed: bool, times: usize) {
    let n = cuts.len();
    for _ in 0..times {
        let was = cuts.to_vec();
        for (i, c) in cuts.iter_mut().enumerate() {
            if !closed && (i == 0 || i + 1 == n) { continue }
            let (p, q) = (&was[(i + n - 1) % n], &was[(i + 1) % n]);
            c.a = lerp(c.a, lerp(p.a, q.a, 0.5), 0.5);
            c.b = lerp(c.b, lerp(p.b, q.b, 0.5), 0.5);
            c.rb = 0.5 * c.rb + 0.25 * (p.rb + q.rb);
        }
    }
}

fn hash(i: [i32; 3], seed: u32) -> f32 {
    let mut h = seed ^ 0x9e37_79b9;
    for k in i {
        h = (h ^ k as u32).wrapping_mul(0x85eb_ca6b).rotate_left(13).wrapping_mul(0xc2b2_ae35);
    }
    h ^= h >> 15;
    (h.wrapping_mul(0x27d4_eb2d) >> 8) as f32 / 8_388_608. - 1.
}

/// Soft lumps from -1 to 1, one about each metre.
pub fn lumps(p: V3, seed: u32) -> f32 {
    let i = p.map(|x| x.floor());
    let t: V3 = std::array::from_fn(|k| { let x = p[k] - i[k]; x * x * x * (x * (x * 6. - 15.) + 10.) });
    let at = |x: i32, y: i32, z: i32| hash([i[0] as i32 + x, i[1] as i32 + y, i[2] as i32 + z], seed);
    let mix = |a: f32, b: f32, t: f32| a + (b - a) * t;
    let row = |y, z| mix(at(0, y, z), at(1, y, z), t[0]);
    mix(mix(row(0, 0), row(1, 0), t[1]), mix(row(0, 1), row(1, 1), t[1]), t[2])
}

/// A smooth line through values at even steps from 0 to 1.
pub fn along(v: &[f32], t: f32) -> f32 {
    let n = v.len() - 1;
    let x = t.clamp(0., 1.) * n as f32;
    let i = (x as usize).min(n - 1);
    let t = x - i as f32;
    let g = |k: isize| v[k.clamp(0, n as isize) as usize];
    let i = i as isize;
    let (a, b, c, d) = (g(i - 1), g(i), g(i + 1), g(i + 2));
    0.5 * (2. * b + (c - a) * t + (2. * a - 5. * b + 4. * c - d) * t * t + (3. * b - a - 3. * c + d) * t * t * t)
}

/// The way straight out of the body's middle at so many degrees round it: 0 in front, 90 to its left.
pub fn way(degrees: f32) -> V3 {
    let (s, c) = degrees.to_radians().sin_cos();
    unit([s, -c, 0.])
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_roll_is_a_drop_that_hangs() {
        let cut = |x: f32| Cut { a: [x, 0., 0.], b: [x, -0.05, -0.1], ra: 0.01, rb: 0.04 };
        let r = Roll { cuts: vec![cut(-0.2), cut(0.), cut(0.2)], closed: false, above: 0.05, under: 0.004 };
        let tip = r.on([0.1, -0.05, -0.1]);
        assert!((tip.far + 0.04).abs() < 1e-5 && tip.up == 0. && (r.melt(tip.up) - 0.004).abs() < 1e-6);
        let top = r.on([0.1, 0., 0.02]);
        assert!((top.far - 0.01).abs() < 1e-5 && top.up == 1. && (r.melt(top.up) - 0.05).abs() < 1e-6);
        assert!((r.across().on([-0.1, -0.05, -0.1]).far - tip.far).abs() < 1e-6);
        assert!((along(&[0., 1., 0.], 0.5) - 1.).abs() < 1e-6 && along(&[0., 1., 0.], 1.).abs() < 1e-6);
    }
}
