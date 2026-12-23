//! Points, turns and 3 by 3 matrices in f64: a simulation adds up thousands of small steps.

use relay_mesh::math::Xf;

pub type V = [f64; 3];
/// x, y, z, w.
pub type Q = [f64; 4];
/// Rows.
pub type M = [V; 3];

pub const O: V = [0.; 3];
pub const STILL: Q = [0., 0., 0., 1.];
pub const ONE: M = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];

#[inline(always)]
pub fn add(a: V, b: V) -> V { [a[0] + b[0], a[1] + b[1], a[2] + b[2]] }
#[inline(always)]
pub fn sub(a: V, b: V) -> V { [a[0] - b[0], a[1] - b[1], a[2] - b[2]] }
#[inline(always)]
pub fn mul(a: V, k: f64) -> V { [a[0] * k, a[1] * k, a[2] * k] }
/// `a + b * k`.
#[inline(always)]
pub fn mad(a: V, b: V, k: f64) -> V { [a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k] }
#[inline(always)]
pub fn dot(a: V, b: V) -> f64 { a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
#[inline(always)]
pub fn cross(a: V, b: V) -> V { [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]] }
#[inline(always)]
pub fn len(a: V) -> f64 { dot(a, a).sqrt() }
pub fn unit(a: V) -> V {
    let l = len(a);
    if l > 1e-300 { mul(a, 1. / l) } else { [0., 0., 1.] }
}
/// Any direction square to a unit one.
pub fn aside(n: V) -> V {
    let a = if n[0].abs() < 0.57 { [1., 0., 0.] } else { [0., 1., 0.] };
    unit(sub(a, mul(n, dot(a, n))))
}
pub fn lerp(a: V, b: V, t: f64) -> V { mad(a, sub(b, a), t) }
pub fn wide(p: [f32; 3]) -> V { p.map(f64::from) }
pub fn thin(p: V) -> [f32; 3] { p.map(|x| x as f32) }

/// `m v`.
#[inline(always)]
pub fn on(m: &M, v: V) -> V { [dot(m[0], v), dot(m[1], v), dot(m[2], v)] }
/// `mᵀ v`.
#[inline(always)]
pub fn back(m: &M, v: V) -> V {
    [m[0][0] * v[0] + m[1][0] * v[1] + m[2][0] * v[2], m[0][1] * v[0] + m[1][1] * v[1] + m[2][1] * v[2], m[0][2] * v[0] + m[1][2] * v[1] + m[2][2] * v[2]]
}
pub fn mm(a: &M, b: &M) -> M { std::array::from_fn(|i| back(b, a[i])) }
pub fn flip(m: &M) -> M { std::array::from_fn(|i| std::array::from_fn(|j| m[j][i])) }
pub fn plus(a: &M, b: &M) -> M { std::array::from_fn(|i| add(a[i], b[i])) }
pub fn skew(v: V) -> M { [[0., -v[2], v[1]], [v[2], 0., -v[0]], [-v[1], v[0], 0.]] }
pub fn det(m: &M) -> f64 { dot(m[0], cross(m[1], m[2])) }
pub fn inverse(m: &M) -> M {
    let d = det(m);
    if d.abs() < 1e-300 { return [[0.; 3]; 3] }
    let c = [cross(m[1], m[2]), cross(m[2], m[0]), cross(m[0], m[1])];
    std::array::from_fn(|i| std::array::from_fn(|j| c[j][i] / d))
}
/// `m x = b`.
pub fn solve(m: &M, b: V) -> V {
    let (r0, r1, r2) = (m[0], m[1], m[2]);
    let d = dot(r0, cross(r1, r2));
    if d.abs() < 1e-300 { return O }
    mul(add(add(mul(cross(r1, r2), b[0]), mul(cross(r2, r0), b[1])), mul(cross(r0, r1), b[2])), 1. / d)
}

/// `a` after `b`.
pub fn qmul(a: Q, b: Q) -> Q {
    [
        a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
        a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
        a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
        a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
    ]
}
pub fn qinv(q: Q) -> Q { [-q[0], -q[1], -q[2], q[3]] }
pub fn qnorm(q: Q) -> Q {
    let l = (q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]).sqrt();
    if l > 1e-300 { q.map(|x| x / l) } else { STILL }
}
pub fn mat(q: Q) -> M {
    let [x, y, z, w] = q;
    [
        [1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)],
        [2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)],
        [2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)],
    ]
}
pub fn turn(q: Q, v: V) -> V {
    let u = [q[0], q[1], q[2]];
    let t = mul(cross(u, v), 2.);
    add(mad(v, t, q[3]), cross(u, t))
}
/// The turn a vector stands for: about it, by its length.
pub fn exp(v: V) -> Q {
    let l = len(v);
    if l < 1e-9 { return qnorm([v[0] / 2., v[1] / 2., v[2] / 2., 1.]) }
    let (s, c) = (l / 2.).sin_cos();
    let k = s / l;
    [v[0] * k, v[1] * k, v[2] * k, c]
}
/// The vector that stands for a turn, no longer than half a round.
pub fn log(q: Q) -> V {
    let q = if q[3] < 0. { q.map(|x| -x) } else { q };
    let s = (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]).sqrt();
    let k = if s < 1e-9 { 2. } else { 2. * s.atan2(q[3]) / s };
    [q[0] * k, q[1] * k, q[2] * k]
}
pub fn slerp(a: Q, b: Q, t: f64) -> Q {
    qnorm(qmul(exp(mul(log(qmul(b, qinv(a))), t)), a))
}
/// The turn of a matrix whose columns are square to each other and one long.
pub fn quat(r: &M) -> Q {
    let tr = r[0][0] + r[1][1] + r[2][2];
    if tr > 0. {
        let k = (tr + 1.).sqrt() * 2.;
        return qnorm([(r[2][1] - r[1][2]) / k, (r[0][2] - r[2][0]) / k, (r[1][0] - r[0][1]) / k, k / 4.]);
    }
    let i = if r[0][0] > r[1][1] && r[0][0] > r[2][2] { 0 } else if r[1][1] > r[2][2] { 1 } else { 2 };
    let (j, l) = ((i + 1) % 3, (i + 2) % 3);
    let k = (1. + r[i][i] - r[j][j] - r[l][l]).max(1e-12).sqrt() * 2.;
    let mut q = [0.; 4];
    q[i] = k / 4.;
    q[j] = (r[j][i] + r[i][j]) / k;
    q[l] = (r[l][i] + r[i][l]) / k;
    q[3] = (r[l][j] - r[j][l]) / k;
    qnorm(q)
}
/// The shortest turn from one direction to another.
pub fn between(a: V, b: V) -> Q {
    let (a, b) = (unit(a), unit(b));
    let d = dot(a, b);
    if d < -0.999_999_9 { return exp(mul(aside(a), std::f64::consts::PI)) }
    let c = cross(a, b);
    qnorm([c[0], c[1], c[2], 1. + d])
}
/// A recipe's `rot`: degrees about X, then Y, then Z.
pub fn euler(rot: V) -> Q {
    let q = |k: usize| { let mut v = O; v[k] = rot[k].to_radians(); exp(v) };
    qnorm(qmul(q(2), qmul(q(1), q(0))))
}
/// The `rot` that is a turn.
pub fn degrees(q: Q) -> V {
    let m = mat(q);
    let y = (-m[2][0]).clamp(-1., 1.).asin();
    let (x, z) = if m[2][0].abs() < 0.999_999_9 {
        (m[2][1].atan2(m[2][2]), m[1][0].atan2(m[0][0]))
    } else {
        // Looking straight along: X and Z are one turn, given to Z.
        (0., (-m[0][1]).atan2(m[1][1]))
    };
    [x.to_degrees(), y.to_degrees(), z.to_degrees()]
}

/// Where a thing is and how it is turned.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Pose {
    pub x: V,
    pub q: Q,
}

impl Pose {
    pub const HERE: Pose = Pose { x: O, q: STILL };
    pub fn new(x: V, q: Q) -> Pose { Pose { x, q } }
    pub fn point(&self, p: V) -> V { add(self.x, turn(self.q, p)) }
    /// `self`, then `inner` inside it.
    pub fn then(&self, inner: &Pose) -> Pose { Pose { x: self.point(inner.x), q: qnorm(qmul(self.q, inner.q)) } }
    pub fn undo(&self) -> Pose {
        let q = qinv(self.q);
        Pose { x: turn(q, mul(self.x, -1.)), q }
    }
    pub fn xf(&self) -> Xf {
        let m = mat(self.q);
        Xf(std::array::from_fn(|r| [m[r][0], m[r][1], m[r][2], self.x[r]]))
    }
    pub fn mix(&self, o: &Pose, t: f64) -> Pose { Pose { x: lerp(self.x, o.x, t), q: slerp(self.q, o.q, t) } }
}

/// A small steady source of chance: the same seed, the same numbers.
#[derive(Debug, Clone)]
pub struct Dice(pub u64);

impl Dice {
    pub fn roll(&mut self) -> u64 {
        // SplitMix64.
        self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        z ^ (z >> 31)
    }
    /// 0 to 1.
    pub fn one(&mut self) -> f64 { (self.roll() >> 11) as f64 / (1u64 << 53) as f64 }
    pub fn from(&mut self, a: f64, b: f64) -> f64 { a + (b - a) * self.one() }
    /// Any turn, none likelier than another.
    pub fn turn(&mut self) -> Q {
        let (a, b, c) = (self.one(), self.one() * std::f64::consts::TAU, self.one() * std::f64::consts::TAU);
        let (s, t) = ((1. - a).sqrt(), a.sqrt());
        [s * b.sin(), s * b.cos(), t * c.sin(), t * c.cos()]
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_rot_comes_back_from_its_turn_and_agrees_with_put() {
        let mut d = Dice(4);
        for i in 0..200 {
            let r = if i < 4 { [12., [90., -90., 0., 180.][i], 33.] } else { [d.from(-180., 180.), d.from(-89., 89.), d.from(-180., 180.)] };
            let (q, p) = (euler(r), [0.3, -1.2, 2.]);
            let at = |r: V| { let m = Xf::at_rot([0.; 3], r).0; [0, 1, 2].map(|k| m[k][0] * p[0] + m[k][1] * p[1] + m[k][2] * p[2]) };
            assert!(len(sub(turn(q, p), at(r))) < 1e-9, "{r:?}");
            assert!(len(sub(turn(q, p), at(degrees(q)))) < 1e-6, "{r:?} {:?}", degrees(q));
            assert!(len(sub(turn(exp(log(q)), p), turn(q, p))) < 1e-9);
            assert!(len(sub(on(&mat(quat(&mat(q))), p), turn(q, p))) < 1e-9);
        }
    }
}
