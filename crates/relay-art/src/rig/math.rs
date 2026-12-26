//! Turns as quaternions (x, y, z, w), and a bone's place as move, turn and size.

use relay_mesh::math::{add, cross, dot, mul, unit, Xf, V3};

pub type Q = [f32; 4];
pub const STILL: Q = [0., 0., 0., 1.];

/// `a` after `b`.
pub fn qmul(a: Q, b: Q) -> Q {
    [
        a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
        a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
        a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
        a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
    ]
}

pub fn inv(q: Q) -> Q {
    [-q[0], -q[1], -q[2], q[3]]
}

pub fn norm(q: Q) -> Q {
    let l = q.iter().map(|x| x * x).sum::<f32>().sqrt();
    if l > 1e-12 { q.map(|x| x / l) } else { STILL }
}

pub fn turn(q: Q, v: V3) -> V3 {
    let u = [q[0], q[1], q[2]];
    let t = mul(cross(u, v), 2.);
    add(add(v, mul(t, q[3])), cross(u, t))
}

/// `v` turned as the first of two directions is to come to lie on the second.
pub fn leant([a, b]: [V3; 2], v: V3) -> V3 {
    let c = dot(a, b);
    if c < -0.9 || dot(a, a) < 0.5 || dot(b, b) < 0.5 { return v }
    let x = cross(a, b);
    add(add(mul(v, c), cross(x, v)), mul(x, dot(x, v) / (1. + c)))
}

pub fn axis(a: V3, radians: f32) -> Q {
    let (s, c) = (radians / 2.).sin_cos();
    let a = unit(a);
    [a[0] * s, a[1] * s, a[2] * s, c]
}

/// Turned round X, then Y, then Z, in degrees: a recipe's `rot`.
pub fn euler(r: [f64; 3]) -> Q {
    let q = |k: usize, a: V3| axis(a, (r[k] as f32).to_radians());
    norm(qmul(q(2, [0., 0., 1.]), qmul(q(1, [0., 1., 0.]), q(0, [1., 0., 0.]))))
}

pub fn slerp(a: Q, b: Q, t: f32) -> Q {
    let d: f32 = a.iter().zip(b).map(|(x, y)| x * y).sum();
    let (d, b) = if d < 0. { (-d, b.map(|x| -x)) } else { (d, b) };
    let (p, q) = if d > 0.9995 {
        (1. - t, t)
    } else {
        let w = d.min(1.).acos();
        (((1. - t) * w).sin() / w.sin(), (t * w).sin() / w.sin())
    };
    norm(std::array::from_fn(|k| a[k] * p + b[k] * q))
}

/// The shortest turn from direction `a` to direction `b`.
pub fn between(a: V3, b: V3) -> Q {
    let (a, b) = (unit(a), unit(b));
    let d = dot(a, b);
    if d < -0.99999 {
        let side = if a[0].abs() < 0.9 { [1., 0., 0.] } else { [0., 1., 0.] };
        return axis(cross(a, side), std::f32::consts::PI);
    }
    let c = cross(a, b);
    norm([c[0], c[1], c[2], 1. + d])
}

/// How far a turn turns, in degrees.
pub fn degrees(q: Q) -> f32 {
    let q = norm(q);
    2. * (q[0].hypot(q[1]).hypot(q[2])).atan2(q[3].abs()).to_degrees()
}

/// Where a bone is from the one it hangs on.
#[derive(Debug, Clone, Copy, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Trs {
    pub t: V3,
    pub r: Q,
    pub s: V3,
}

impl Trs {
    pub const HERE: Trs = Trs { t: [0.; 3], r: STILL, s: [1.; 3] };

    pub fn at(t: V3) -> Trs {
        Trs { t, ..Trs::HERE }
    }

    /// `self`, then `inner` inside it. Sizes multiply along the axes, as the engines do.
    pub fn then(&self, inner: &Trs) -> Trs {
        let m = |a: V3, b: V3| [a[0] * b[0], a[1] * b[1], a[2] * b[2]];
        Trs { t: add(self.t, turn(self.r, m(self.s, inner.t))), r: norm(qmul(self.r, inner.r)), s: m(self.s, inner.s) }
    }

    /// `self` as seen from `parent`: `parent.then(&x) == self`.
    pub fn from(&self, parent: &Trs) -> Trs {
        let d = |a: V3, b: V3| std::array::from_fn(|k| if b[k].abs() > 1e-9 { a[k] / b[k] } else { a[k] });
        let back = inv(parent.r);
        Trs { t: d(turn(back, relay_mesh::math::sub(self.t, parent.t)), parent.s), r: norm(qmul(back, self.r)), s: d(self.s, parent.s) }
    }

    pub fn point(&self, p: V3) -> V3 {
        add(self.t, turn(self.r, [p[0] * self.s[0], p[1] * self.s[1], p[2] * self.s[2]]))
    }

    pub fn mix(&self, o: &Trs, t: f32) -> Trs {
        Trs { t: relay_mesh::math::lerp(self.t, o.t, t), r: slerp(self.r, o.r, t), s: relay_mesh::math::lerp(self.s, o.s, t) }
    }

    pub fn xf(&self) -> Xf {
        let c: [V3; 3] = std::array::from_fn(|k| turn(self.r, std::array::from_fn(|i| if i == k { self.s[k] } else { 0. })));
        Xf(std::array::from_fn(|r| [c[0][r] as f64, c[1][r] as f64, c[2][r] as f64, self.t[r] as f64]))
    }

    /// A matrix's move, turn and size; shear is lost, and a mirror goes into the size on X.
    pub fn of(m: &Xf) -> Trs {
        let m0 = &m.0;
        let col = |c: usize| [m0[0][c], m0[1][c], m0[2][c]];
        let long = |v: [f64; 3]| (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt();
        let mut s = [long(col(0)), long(col(1)), long(col(2))];
        if m.determinant() < 0. {
            s[0] = -s[0];
        }
        let r: [[f64; 3]; 3] = std::array::from_fn(|i| std::array::from_fn(|j| m0[i][j] / if s[j].abs() > 1e-12 { s[j] } else { 1. }));
        let tr = r[0][0] + r[1][1] + r[2][2];
        let q = if tr > 0. {
            let k = (tr + 1.).sqrt() * 2.;
            [(r[2][1] - r[1][2]) / k, (r[0][2] - r[2][0]) / k, (r[1][0] - r[0][1]) / k, k / 4.]
        } else {
            let i = if r[0][0] > r[1][1] && r[0][0] > r[2][2] { 0 } else if r[1][1] > r[2][2] { 1 } else { 2 };
            let (j, l) = ((i + 1) % 3, (i + 2) % 3);
            let k = (1. + r[i][i] - r[j][j] - r[l][l]).max(1e-12).sqrt() * 2.;
            let mut q = [0.; 4];
            q[i] = k / 4.;
            q[j] = (r[j][i] + r[i][j]) / k;
            q[l] = (r[l][i] + r[i][l]) / k;
            q[3] = (r[l][j] - r[j][l]) / k;
            q
        };
        Trs { t: [m0[0][3] as f32, m0[1][3] as f32, m0[2][3] as f32], r: norm(q.map(|x| x as f32)), s: s.map(|x| x as f32) }
    }
}

/// The transform that undoes `m`.
pub fn invert(m: &Xf) -> Xf {
    let n = m.normal_matrix();
    let t = [m.0[0][3], m.0[1][3], m.0[2][3]];
    Xf(std::array::from_fn(|r| [n[0][r], n[1][r], n[2][r], -(n[0][r] * t[0] + n[1][r] * t[1] + n[2][r] * t[2])]))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn near(a: V3, b: V3) {
        assert!((0..3).all(|k| (a[k] - b[k]).abs() < 1e-4), "{a:?} {b:?}");
    }

    #[test]
    fn turns_agree_with_matrices() {
        let r = [31., -72., 118.];
        let p = [0.3, -1.2, 2.];
        near(turn(euler(r), p), Xf::at_rot([0.; 3], r).point(p));
        let t = Trs { t: [1., 2., 3.], r: euler(r), s: [2.; 3] };
        near(t.xf().point(p), t.point(p));
        near(Trs::of(&t.xf()).point(p), t.point(p));
        near(invert(&t.xf()).point(t.point(p)), p);
        let child = Trs { t: [0.5, 0., 1.], r: euler([10., 0., 5.]), s: [1.; 3] };
        near(t.then(&child).from(&t).point(p), child.point(p));
        near(turn(between([1., 0., 0.], [0., 0., -2.]), [1., 0., 0.]), [0., 0., -1.]);
        assert!((degrees(euler([0., 0., 40.])) - 40.).abs() < 1e-3);
    }
}
