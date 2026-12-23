//! What is under the upper: a welt that stands out round it with its stitches, the outsole, a heel
//! in its layers, and what a tread is cut into. All of it goes by the line where the upper ends.

use super::last::Last;
use super::Design;
use crate::rig::fitted::trim::{bank, stitches};
use crate::rig::fitted::{ease, Bits, Of};
use relay_mesh::math::{add, len, lerp, mul, sub, V3};

/// A closed line on the floor, and the way out at each of its points.
pub struct Outline {
    pub at: Vec<V3>,
    out: Vec<V3>,
}

impl Outline {
    pub fn new(at: Vec<V3>) -> Outline {
        let n = at.len();
        let mut out: Vec<V3> = (0..n).map(|i| {
            let d = sub(at[(i + 1) % n], at[(i + n - 1) % n]);
            // It goes round from the toes by the outer side, clockwise from above: out is to its left.
            relay_mesh::math::unit([-d[1], d[0], 0.])
        }).collect();
        for _ in 0..2 {
            let was = out.clone();
            for i in 0..n { out[i] = relay_mesh::math::unit(add(mul(was[i], 2.), add(was[(i + 1) % n], was[(i + n - 1) % n]))) }
        }
        Outline { at, out }
    }

    /// Its points `by` further out, as high as `z` says of how far along the foot they are.
    pub fn row(&self, by: f32, z: &dyn Fn(f32) -> f32) -> Vec<V3> {
        self.each(|p| (by, z(p[1])))
    }

    /// Each of its points as far out and as high as `f` says of it.
    pub fn each(&self, f: impl Fn(V3) -> (f32, f32)) -> Vec<V3> {
        self.at.iter().zip(&self.out).map(|(p, n)| { let (by, z) = f(*p); let q = add(*p, mul(*n, by)); [q[0], q[1], z] }).collect()
    }
}

/// Rows of as many points, one under the other, seen from outside.
pub fn walls(o: &mut Bits, rows: &[Vec<V3>], of: Of) -> Vec<Vec<u32>> {
    let at: Vec<Vec<u32>> = rows.iter().map(|r| r.iter().map(|p| o.point(*p, *p, 1.)).collect()).collect();
    for w in at.windows(2) {
        let n = w[0].len();
        for i in 0..n {
            let (a, b, c, d) = (w[0][i], w[0][(i + 1) % n], w[1][i], w[1][(i + 1) % n]);
            o.tri([a, b, d], of, false);
            o.tri([a, d, c], of, false);
        }
    }
    at
}

/// Shuts a row of points below, by rungs across it from one side to the other.
pub fn shut(o: &mut Bits, r: &[u32], of: Of) {
    let n = r.len();
    let (mut a, mut b) = (1, n - 1);
    o.tri([r[0], r[a], r[b]], of, false);
    while a + 1 < b {
        o.tri([r[a], r[a + 1], r[b]], of, false);
        a += 1;
        if a + 1 < b || a < b - 1 { o.tri([r[a], r[b - 1], r[b]], of, false); b -= 1 }
    }
}

/// How high the sole's lower side is there, the heel aside.
pub fn under(l: &Last, d: &Design, y: f32) -> f32 {
    let t = l.share(y);
    // On a high heel it goes down as thin as a shank is, and is whole under the ball.
    if d.stand.is_some() { return d.sole - (d.sole - d.lugs) * (1. - 0.45 * ease((0.66 - t) / 0.12)) }
    if !d.block { return d.lugs + d.spring * ((t - 0.74) / 0.26).max(0.).powi(2) }
    // The waist is thinner than what is walked on.
    let waist = ease((0.60 - t) / 0.12) * 0.25;
    (l.seat(y) - (d.sole - d.lugs) * (1. - waist)).max(d.lugs)
}

pub fn make(o: &mut Bits, l: &Last, d: &Design, line: Vec<V3>) {
    let k = l.foot.k;
    let e = Outline::new(line);
    let seat = |y: f32| l.seat(y);
    let low = |y: f32| under(l, d, y);
    let e1 = 0.0007 * k;
    let deep = |y: f32, s: f32| move_to(seat(y), low(y), s);
    // ---- the welt: a strip of leather the upper is sewn to, stood out round it
    let cut = if d.welt > 0.0015 * k { 0.36 } else { 0. };
    if cut > 0. {
        walls(o, &[
            e.row(-0.003 * k, &|y| seat(y) + 0.0006 * k), e.row(d.welt - e1, &|y| seat(y) + 0.0006 * k), e.row(d.welt, &|y| seat(y) - 0.0002 * k), e.row(d.welt, &|y| deep(y, cut) + 0.0004 * k), e.row(d.welt - 0.0012 * k, &|y| deep(y, cut)),
        ], Of::Welt);
        if d.stitch {
            let way: Vec<(V3, V3)> = e.row(d.welt * 0.60, &|y| seat(y) + 0.0006 * k).into_iter().map(|p| (p, [0., 0., 1.])).collect();
            let mut way = way;
            way.push(way[0]);
            stitches(o, &way, 0.0046 * k, 0.0022 * k, 0.00065 * k, 1.);
        }
    }
    // ---- the outsole, its edge a little rounded
    let out = if cut > 0. { d.welt - 0.0004 * k } else { d.welt.max(0.0004 * k) };
    let top = if cut > 0. { cut } else { 0. };
    let inn = if cut > 0. { -0.002 * k } else { -0.004 * k };
    let rows = walls(o, &[
        e.row(inn, &|y| deep(y, top)), e.row(out - e1, &|y| deep(y, top)), e.row(out, &|y| deep(y, top) - e1), e.row(out + 0.0002 * k, &|y| deep(y, (1. + top) / 2.)), e.row(out - 0.0002 * k, &|y| low(y) + e1), e.row(out - 1.6 * e1, &low),
    ], Of::Sole);
    shut(o, &rows[rows.len() - 1], Of::Sole);
    if d.block { heel(o, l, d, &e, out) }
    if d.lugs > 0. && d.stand.is_none() { tread(o, l, d, &e, out, &low) }
}

/// A bed under a bare foot: its upper side, a seam round it, and what is walked on.
pub fn bed(o: &mut Bits, l: &Last, d: &Design, line: Vec<V3>) {
    let k = l.foot.k;
    let e = Outline::new(line);
    let e1 = 0.0009 * k;
    let (t, out) = (d.sole, d.welt);
    // On a high heel its lower side is that of any other shoe's sole there.
    let low = |y: f32| if d.stand.is_some() { under(l, d, y) } else { 0. };
    let cut = |y: f32| low(y) + (t - low(y)) * 0.52;
    let at = |z: f32| move |_: f32| z;
    let up = walls(o, &[e.row(out - 2.2 * e1, &at(t)), e.row(out - 0.6 * e1, &at(t - 0.35 * e1)), e.row(out, &at(t - 1.4 * e1)), e.row(out, &|y| cut(y) + e1 * 0.5), e.row(out - e1, &cut)], Of::Upper);
    let mut r = up[0].clone();
    r.reverse();
    r.rotate_right(1);
    shut(o, &r, Of::Upper);
    let low = walls(o, &[e.row(out - e1, &cut), e.row(out + e1 * 0.2, &|y| cut(y) - e1 * 0.6), e.row(out, &|y| low(y) + e1), e.row(out - e1 * 1.4, &low)], Of::Sole);
    shut(o, &low[3], Of::Sole);
    if d.stitch {
        let mut way: Vec<(V3, V3)> = e.row(out - 0.0048 * k, &at(t)).into_iter().map(|p| (p, [0., 0., 1.])).collect();
        way.push(way[0]);
        stitches(o, &way, 0.0046 * k, 0.0022 * k, 0.0006 * k, 1.);
    }
    if d.lugs > 0. && d.stand.is_none() { tread(o, l, d, &e, out, &|y| under(l, d, y)) }
}

fn move_to(a: f32, b: f32, s: f32) -> f32 {
    a + (b - a) * s
}

/// The heel, under the back quarter: layers of leather, and one to walk on.
fn heel(o: &mut Bits, l: &Last, d: &Design, e: &Outline, out: f32) {
    let k = l.foot.k;
    let n = e.at.len();
    let face = l.y0 + (l.y1 - l.y0) * 0.262;
    // The points behind its face, in order, with those where the line crosses it.
    let at = e.row(out - 0.0003 * k, &|_| 0.);
    let first = (0..n).find(|i| at[*i][1] < face).unwrap_or(n / 4).max(1);
    let last = (first..n).rev().find(|i| at[*i][1] < face).unwrap_or(n * 3 / 4);
    let cross = |a: V3, b: V3| lerp(a, b, ((face - a[1]) / (b[1] - a[1])).clamp(0., 1.));
    let mut ring: Vec<V3> = vec![cross(at[first - 1], at[first])];
    ring.extend((first..=last).map(|i| at[i]).filter(|p| p[1] < face - 0.002 * k));
    ring.push(cross(at[(last + 1) % n], at[last]));
    let back = ring.len();
    let (a, b) = (ring[back - 1], ring[0]);
    // Its face is a little hollow.
    for i in 1..6 { let t = i as f32 / 6.; let mut p = lerp(a, b, t); p[1] -= 0.0042 * k * (4. * t * (1. - t)); ring.push(p) }
    let mid = mul(ring.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / ring.len() as f32);
    let up = |y: f32| under(l, d, y) + 0.0006 * k;
    let tall = up(l.y0);
    // Drawn in towards the floor, more behind than at the sides, for a tall one.
    let draw = (0.10 * (tall / (0.03 * k) - 0.35)).clamp(0.01, 0.30) * d.draw;
    let row = |s: f32, by: f32| -> Vec<V3> {
        ring.iter().map(|p| {
            let c = sub(*p, mid);
            let m = 1. - draw * s * s.sqrt() + by / len(c).max(0.01);
            [mid[0] + c[0] * m, mid[1] + c[1] * m + draw * 0.012 * k * s, up(p[1]) * (1. - s)]
        }).collect()
    };
    let lift = (0.0055 * k / tall).min(0.5);
    let many = (((1. - lift) * tall / (0.0058 * k)).round() as usize).clamp(1, 6);
    let mut rows = Vec::new();
    for i in 0..many {
        let (a, b) = ((1. - lift) * i as f32 / many as f32, (1. - lift) * (i + 1) as f32 / many as f32);
        let e = (0.0005 * k / tall).min((b - a) * 0.2);
        rows.extend([row(a, -0.0004 * k), row(a + e, 0.), row(b - e, 0.), row(b, -0.0004 * k)]);
    }
    walls(o, &rows, if d.lugs > 0. { Of::Sole } else { Of::Welt });
    let e = 0.0006 * k / tall;
    let rows = walls(o, &[row(1. - lift, -0.0003 * k), row(1. - lift + e, 0.0004 * k), row(1. - e, 0.0004 * k), row(1., -0.0006 * k)], Of::Sole);
    let r = &rows[3];
    // Shut from side to side: the ring starts at one corner of its face, which its ladder has to start at too.
    let turn = back + 2;
    let r: Vec<u32> = (0..r.len()).map(|i| r[(i + turn) % r.len()]).collect();
    shut(o, &r, Of::Sole);
}

/// Lugs: blocks round the edge of what is walked on, whose lower side is as high as `base` says, and bars across its middle.
pub fn tread(o: &mut Bits, l: &Last, d: &Design, e: &Outline, out: f32, base: &dyn Fn(f32) -> f32) {
    let k = l.foot.k;
    let n = e.at.len();
    let edge = e.row(out - 0.0008 * k, &|_| 0.);
    let mut far = vec![0f32];
    for i in 0..n { far.push(far[i] + len(sub(edge[(i + 1) % n], edge[i]))) }
    let at = |s: f32| -> (V3, V3) {
        let s = s.rem_euclid(far[n]);
        let j = far.partition_point(|x| *x <= s).clamp(1, n);
        let t = (s - far[j - 1]) / (far[j] - far[j - 1]).max(1e-9);
        (lerp(edge[j - 1], edge[j % n], t), relay_mesh::math::unit(lerp(e.out[j - 1], e.out[j % n], t)))
    };
    let many = (far[n] / (0.0175 * k)).round();
    let step = far[n] / many;
    // A flat sole has them all along, one with a heel only before its waist.
    let ball = if d.block || d.stand.is_some() { l.y0 + (l.y1 - l.y0) * if d.stand.as_ref().is_some_and(|s| s.platform > 0.) { 0.60 } else if d.stand.is_some() { 0.52 } else { 0.40 } } else { f32::MIN };
    let deep = d.lugs;
    let mut put = |c: [V3; 4], by: f32| {
        // From the sole's lower side down to the floor, narrower there.
        let mid = mul(c.iter().fold([0.; 3], |s, p| add(s, *p)), 0.25);
        let hi = c.map(|p| [p[0], p[1], base(p[1]) + 0.0004 * k]);
        let lo = c.map(|p| { let q = lerp(p, mid, 0.09); [q[0], q[1], base(p[1]) - by] });
        bank(o, hi, lo, Of::Sole, mid);
    };
    for i in 0..many as usize {
        let (a, b) = ((i as f32 + 0.14) * step, (i as f32 + 0.86) * step);
        let ((p, m), (q, u)) = (at(a), at(b));
        if [p, q].iter().any(|p| p[1] < ball) { continue }
        let w = if i % 2 == 0 { 0.021 } else { 0.0145 } * k;
        put([p, q, sub(q, mul(u, w)), sub(p, mul(m, w))], deep);
    }
    // Across the ball, chevrons that meet on its middle.
    let (y0, y1) = (l.y0 + (l.y1 - l.y0) * 0.50, l.y0 + (l.y1 - l.y0) * 0.88);
    let rows = ((y1 - y0) / (0.0155 * k)).floor().max(1.);
    for i in 0..rows as usize {
        let y = y0 + (y1 - y0) * (i as f32 + 0.5) / rows;
        for side in [1f32, -1.] {
            let m = l.middle(y, 0.);
            let w = (l.half(y, side) - 0.0215 * k).max(0.);
            if w < 0.006 * k { continue }
            let (h, up) = (0.0042 * k, 0.006 * k);
            let (a, b) = (m + side * 0.0022 * k, m + side * w);
            let c = [[a, y - h, 0.], [b, y - h + up, 0.], [b, y + h + up, 0.], [a, y + h, 0.]];
            put(c, deep * 0.9);
        }
    }
}
