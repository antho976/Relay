//! Small vector maths on plain arrays, so a mesh needs no maths crate.

pub type V3 = [f32; 3];
pub type D3 = [f64; 3];

#[inline]
pub fn add(a: V3, b: V3) -> V3 {
    [a[0] + b[0], a[1] + b[1], a[2] + b[2]]
}

#[inline]
pub fn sub(a: V3, b: V3) -> V3 {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}

#[inline]
pub fn mul(a: V3, by: f32) -> V3 {
    [a[0] * by, a[1] * by, a[2] * by]
}

#[inline]
pub fn dot(a: V3, b: V3) -> f32 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

#[inline]
pub fn cross(a: V3, b: V3) -> V3 {
    [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}

#[inline]
pub fn len(a: V3) -> f32 {
    dot(a, a).sqrt()
}

/// `f` of each of three. `[_; 3]::map` does the same, and in the loops of a picture was left a call by the compiler.
#[inline(always)]
pub fn each<A: Copy, B>(a: [A; 3], mut f: impl FnMut(A) -> B) -> [B; 3] {
    [f(a[0]), f(a[1]), f(a[2])]
}

/// `a` made one long; a zero vector stays zero.
#[inline]
pub fn unit(a: V3) -> V3 {
    let l = len(a);
    if l > 1e-30 { mul(a, 1. / l) } else { [0.; 3] }
}

#[inline]
pub fn lerp(a: V3, b: V3, t: f32) -> V3 {
    [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t]
}

#[inline]
pub fn wide(a: V3) -> D3 {
    [a[0] as f64, a[1] as f64, a[2] as f64]
}

#[inline]
pub fn dsub(a: D3, b: D3) -> D3 {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}

#[inline]
pub fn dcross(a: D3, b: D3) -> D3 {
    [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}

#[inline]
pub fn ddot(a: D3, b: D3) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

/// A 4x4 affine transform, rows first; the last row is always `0 0 0 1`.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Xf(pub [[f64; 4]; 3]);

impl Default for Xf {
    fn default() -> Xf {
        Xf::IDENTITY
    }
}

impl Xf {
    pub const IDENTITY: Xf = Xf([[1., 0., 0., 0.], [0., 1., 0., 0.], [0., 0., 1., 0.]]);

    pub fn translate(t: [f64; 3]) -> Xf {
        Xf([[1., 0., 0., t[0]], [0., 1., 0., t[1]], [0., 0., 1., t[2]]])
    }

    pub fn scale(s: [f64; 3]) -> Xf {
        Xf([[s[0], 0., 0., 0.], [0., s[1], 0., 0.], [0., 0., s[2], 0.]])
    }

    /// A turn of `degrees` round axis 0 (x), 1 (y) or 2 (z), counter-clockwise looking down it.
    pub fn rotate(axis: usize, degrees: f64) -> Xf {
        let (s, c) = degrees.to_radians().sin_cos();
        let m = match axis {
            0 => [[1., 0., 0.], [0., c, -s], [0., s, c]],
            1 => [[c, 0., s], [0., 1., 0.], [-s, 0., c]],
            _ => [[c, -s, 0.], [s, c, 0.], [0., 0., 1.]],
        };
        Xf([[m[0][0], m[0][1], m[0][2], 0.], [m[1][0], m[1][1], m[1][2], 0.], [m[2][0], m[2][1], m[2][2], 0.]])
    }

    /// kit.py's `xf(at, rot)`: turned round X, then Y, then Z (degrees), then moved to `at`.
    pub fn at_rot(at: [f64; 3], rot: [f64; 3]) -> Xf {
        Xf::translate(at).then_after(&Xf::rotate(2, rot[2])).then_after(&Xf::rotate(1, rot[1])).then_after(&Xf::rotate(0, rot[0]))
    }

    /// `self @ inner`: `inner` is applied first.
    pub fn then_after(&self, inner: &Xf) -> Xf {
        let a = &self.0;
        let b = &inner.0;
        let mut o = [[0.; 4]; 3];
        for (r, row) in o.iter_mut().enumerate() {
            for (c, cell) in row.iter_mut().enumerate() {
                *cell = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + if c == 3 { a[r][3] } else { 0. };
            }
        }
        Xf(o)
    }

    pub fn point(&self, p: V3) -> V3 {
        let m = &self.0;
        let (x, y, z) = (p[0] as f64, p[1] as f64, p[2] as f64);
        std::array::from_fn(|r| (m[r][0] * x + m[r][1] * y + m[r][2] * z + m[r][3]) as f32)
    }

    pub fn determinant(&self) -> f64 {
        let m = &self.0;
        m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0])
    }

    /// The transform for directions such as normals: the inverse transpose of the 3x3 part.
    pub fn normal_matrix(&self) -> [[f64; 3]; 3] {
        let m = &self.0;
        let d = self.determinant();
        let d = if d.abs() < 1e-300 { 1. } else { d };
        let c = |r0: usize, c0: usize, r1: usize, c1: usize| m[r0][c0] * m[r1][c1] - m[r0][c1] * m[r1][c0];
        // cofactor matrix / det = inverse transpose
        [
            [c(1, 1, 2, 2) / d, -c(1, 0, 2, 2) / d, c(1, 0, 2, 1) / d],
            [-c(0, 1, 2, 2) / d, c(0, 0, 2, 2) / d, -c(0, 0, 2, 1) / d],
            [c(0, 1, 1, 2) / d, -c(0, 0, 1, 2) / d, c(0, 0, 1, 1) / d],
        ]
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn xf_turns_like_kit_py() {
        // rot=(90, 0, 0) lays a sheet drawn in XY so that it grows toward -y: (0,1,0) goes to (0,0,1).
        let m = Xf::at_rot([0.; 3], [90., 0., 0.]);
        let p = m.point([0., 1., 0.]);
        assert!((p[2] - 1.).abs() < 1e-6 && p[1].abs() < 1e-6);
        // Z after X: (1,0,0) turned 90 round Z is (0,1,0).
        let m = Xf::at_rot([1., 2., 3.], [0., 0., 90.]);
        let p = m.point([1., 0., 0.]);
        assert!((p[0] - 1.).abs() < 1e-6 && (p[1] - 3.).abs() < 1e-6 && (p[2] - 3.).abs() < 1e-6);
        assert!((m.determinant() - 1.).abs() < 1e-9);
    }
}
