//! No face is the same on both sides. A head is made even, half by half, and then pushed about by
//! a millimetre or two: a brow higher, the nose a little to one side, a mouth that hangs lower at
//! one end, one lid further down. A number says which; a broken nose is bent by the same means.

use super::build::HumanRecipe;
use super::bust::ease;
use super::head::Face;
use crate::tex::noise::{hash, unit as share};
use relay_mesh::math::{add, cross, len, mul, sub, unit, V3};

pub struct Uneven {
    /// The middle of an egg, its half sizes and how far that goes, on the usual head in centimetres, both sides told apart.
    pulls: Vec<[V3; 3]>,
    /// How far down each upper lid hangs, in radians round its ball: the left, the right.
    lids: [f32; 2],
    at: V3,
    cm: f32,
    eye: V3,
    ball: f32,
}

impl Uneven {
    pub fn of(h: &HumanRecipe, f: &Face) -> Option<Uneven> {
        let much = { let x = h.face("uneven"); if x < 0. { 1. + x.max(-1.) } else { 1. + 1.6 * x } } * if super::brute::of(&h.kind).is_some() { 2.2 } else { 1. };
        let bend = h.face("nose_bend");
        if much < 1e-3 && bend.abs() < 1e-3 { return None }
        // Which way, and never nothing at all.
        let die = |k: i32| { let v = share(hash(k, 5, 17, h.own())) * 2. - 1.; much * v.signum() * (0.35 + 0.65 * v.abs()) };
        // The places are the usual head's; this one's may be a little elsewhere.
        let p = |q: V3, to: V3| add(q, mul(sub(sub(to, f.at), mul(q, f.cm)), 1. / f.cm));
        let (nose, mouth, ear, chin) = (p([0., -11.2, -3.9], f.nose), p([0., -9.8, -7.2], f.mouth[1]), p([6.9, 0.8, -1.], f.ear), p([0., -9., -11.], f.chin));
        let corner = p([2.6, -8.9, -7.2], f.mouth[0]);
        let over = |a: V3| [-a[0], a[1], a[2]];
        let brow = [3.3, -9., 2.4];
        let cheek = [4.8, -7., -3.4];
        let (up, tip, hang, jaw) = (die(1), die(2), die(3), die(4));
        let pulls = vec![
            [brow, [3.2, 3.2, 1.9], [0., 0., 0.12 * up]],
            [over(brow), [3.2, 3.2, 1.9], [0., 0., -0.07 * up]],
            // The nose leans, and where it was broken it goes out and comes back.
            [nose, [2.6, 3.4, 3.4], [0.10 * tip - 0.20 * bend, 0., 0.]],
            [[0., -10.4, nose[2] + 2.5], [1.9, 2.8, 2.0], [0.36 * bend, 0.10 * bend.abs(), 0.]],
            [[0., -10.2, nose[2] + 2.0], [1.1, 1.6, 1.1], [0., -0.16 * bend.abs(), 0.]],
            [corner, [2.3, 2.6, 1.7], [0., 0., 0.10 * hang]],
            [over(corner), [2.3, 2.6, 1.7], [0., 0., -0.06 * hang]],
            [mouth, [4.4, 3.6, 2.6], [0.05 * tip, 0., 0.]],
            [[chin[0], chin[1] + 2., chin[2] + 1.], [6.5, 7.0, 4.6], [0.14 * jaw, 0., 0.]],
            [[5.4, -2.4, -7.2], [3., 4., 3.4], [0.11 * die(5), 0., 0.]],
            [[-5.4, -2.4, -7.2], [3., 4., 3.4], [0.11 * die(6), 0., 0.]],
            [cheek, [3., 3.4, 2.8], [0., -0.11 * die(7), 0.05 * die(8)]],
            [over(cheek), [3., 3.4, 2.8], [0., 0.09 * die(7), 0.]],
            [ear, [3.6, 3.8, 5.6], [0.10 * die(9), 0.08 * die(10), 0.13 * die(11)]],
            [over(ear), [3.6, 3.8, 5.6], [0.10 * die(12), 0., -0.05 * die(11)]],
        ];
        let lid = die(13);
        Some(Uneven { pulls, lids: [0.075 * lid.max(0.), 0.075 * (-lid).max(0.)], at: f.at, cm: f.cm, eye: f.eye, ball: f.ball })
    }

    /// Where a place of the even head goes.
    pub fn on(&self, p: V3) -> V3 {
        let q = mul(sub(p, self.at), 1. / self.cm);
        let mut d = [0.; 3];
        for [at, r, by] in &self.pulls {
            let k: f32 = (0..3).map(|k| ((q[k] - at[k]) / r[k]).powi(2)).sum();
            if k < 1. { d = add(d, mul(*by, (1. - k) * (1. - k))) }
        }
        let left = p[0] >= 0.;
        let eye = [if left { self.eye[0] } else { -self.eye[0] }, self.eye[1], self.eye[2]];
        let e = sub(p, eye);
        let off = len(e) / self.ball;
        // The eyes stay as they are, and what lies on them.
        let d = mul(d, self.cm * ease((off - 1.18) / 0.9));
        let mut to = add(p, d);
        let turn = self.lids[usize::from(!left)] * (1. - ease((off - 1.15) / 0.55)) * ease((e[2] / self.ball + 0.05) / 0.35);
        if turn > 1e-5 {
            // Round the ball, down.
            let (s, c) = turn.sin_cos();
            let o = sub(to, eye);
            to = add(eye, [o[0], o[1] * c - o[2] * s, o[2] * c + o[1] * s]);
        }
        to
    }

    /// And how it faces there.
    pub fn up(&self, p: V3, n: V3) -> V3 {
        if n == [0.; 3] { return n }
        let e = 0.02 * self.cm;
        let to = |k: usize| { let (mut a, mut b) = (p, p); a[k] += e; b[k] -= e; mul(sub(self.on(a), self.on(b)), 0.5 / e) };
        let (x, y, z) = (to(0), to(1), to(2));
        if len(sub(x, [1., 0., 0.])) + len(sub(y, [0., 1., 0.])) + len(sub(z, [0., 0., 1.])) < 1e-4 { return n }
        unit(add(mul(cross(y, z), n[0]), add(mul(cross(z, x), n[1]), mul(cross(x, y), n[2]))))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn faces_are_a_little_uneven() {
        let mut h = HumanRecipe::of("human").unwrap();
        let f = super::super::face(&h).unwrap();
        let most = |h: &HumanRecipe| -> f32 {
            let Some(u) = Uneven::of(h, &f) else { return 0. };
            let mirror = |p: V3| [-p[0], p[1], p[2]];
            [f.mouth[0], f.brow[2], f.ear, f.nose, f.chin].iter().map(|p| len(sub(u.on(*p), mirror(u.on(mirror(*p))))) / f.cm).fold(0., f32::max)
        };
        let usual = most(&h);
        assert!((0.03..0.4).contains(&usual), "{usual} cm");
        // What lies on the ball stays on it.
        let u = Uneven::of(&h, &f).unwrap();
        for a in [-0.4f32, 0., 0.3, 0.6] {
            let p = add(f.eye, mul([0.2, -a.cos(), a.sin()], f.ball / (1.04f32).sqrt()));
            let off = |p: V3| len(sub(p, f.eye));
            assert!((off(u.on(p)) - off(p)).abs() < 1e-3 * f.ball);
        }
        let k = |n: &str| super::super::build::FACE.iter().position(|x| *x == n).unwrap();
        h.face[k("uneven")] = -1.;
        assert_eq!(most(&h), 0.);
        h.face[k("nose_bend")] = 1.;
        let u = Uneven::of(&h, &f).unwrap();
        let bridge = add(f.nose, [0., 0.8 * f.cm, 2.4 * f.cm]);
        assert!(u.on(bridge)[0] - bridge[0] > 0.15 * f.cm);
    }
}
