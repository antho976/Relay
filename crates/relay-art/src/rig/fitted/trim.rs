//! What a shoe or a glove is held together and shut with: stitches, laces in their eyelets, straps with
//! buckles, tongues, tabs and cuffs.

use super::{ease, Bits, Of};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// A way walked at even steps.
pub struct Way {
    at: Vec<(V3, V3)>,
    far: Vec<f32>,
}

impl Way {
    pub fn new(at: Vec<(V3, V3)>) -> Way {
        let mut far = vec![0f32];
        at.windows(2).for_each(|w| far.push(far[far.len() - 1] + len(sub(w[1].0, w[0].0))));
        Way { at, far }
    }

    pub fn long(&self) -> f32 {
        self.far[self.far.len() - 1]
    }

    pub fn at(&self, s: f32) -> (V3, V3) {
        if self.at.len() < 2 { return self.at[0] }
        let j = self.far.partition_point(|x| *x < s).clamp(1, self.at.len() - 1);
        let t = ((s - self.far[j - 1]) / (self.far[j] - self.far[j - 1]).max(1e-9)).clamp(0., 1.);
        (lerp(self.at[j - 1].0, self.at[j].0, t), unit(lerp(self.at[j - 1].1, self.at[j].1, t)))
    }
}

/// Thread along a line, a stitch and a gap by turns. Four triangles each: they are millimetres long.
pub fn stitches(o: &mut Bits, way: &[(V3, V3)], long: f32, gap: f32, r: f32, low: f32) {
    let w = Way::new(way.to_vec());
    let many = (w.long() / (long + gap)).floor();
    if many < 1. { return }
    let step = w.long() / many;
    for i in 0..many as usize {
        let s = i as f32 * step + gap / 2.;
        let ((a, n), (b, m)) = (w.at(s), w.at(s + step - gap));
        let up = unit(add(n, m));
        let side = unit(cross(up, sub(b, a)));
        let mid = lerp(a, b, 0.5);
        let c = add(mid, mul(up, r * 1.1));
        let by = mid;
        let p = [sub(a, mul(up, r * 0.3)), sub(b, mul(up, r * 0.3)), add(mid, mul(side, r)), sub(mid, mul(side, r)), c].map(|p| o.point(p, by, low));
        for t in [[p[0], p[3], p[4]], [p[3], p[1], p[4]], [p[1], p[2], p[4]], [p[2], p[0], p[4]]] { o.facing(t, up, Of::Thread) }
    }
}

/// A block between a face of four corners above and one below, open above.
pub fn bank(o: &mut Bits, hi: [V3; 4], lo: [V3; 4], of: Of, by: V3) {
    let mid = mul(hi.iter().chain(&lo).fold([0.; 3], |s, p| add(s, *p)), 1. / 8.);
    let (a, b) = (hi.map(|p| o.point(p, by, 1.)), lo.map(|p| o.point(p, by, 1.)));
    let mut face = |v: [u32; 4]| {
        let c = mul(v.iter().fold([0.; 3], |s, v| add(s, o.at[*v as usize])), 0.25);
        let out = sub(c, mid);
        o.facing([v[0], v[1], v[2]], out, of);
        o.facing([v[0], v[2], v[3]], out, of);
    };
    face(b);
    for i in 0..4 { let j = (i + 1) % 4; face([a[i], a[j], b[j], b[i]]) }
}

/// A cord along some places. `hung`: the place whose weights each part of it has, its own when left out.
pub fn cord(o: &mut Bits, at: &[V3], r: f32, sides: usize, of: Of, hung: Option<V3>) {
    if at.len() < 2 { return }
    let n = at.len();
    let mut up = [0f32, 0., 1.];
    let mut rows: Vec<Vec<u32>> = Vec::new();
    for i in 0..n {
        let d = unit(sub(at[(i + 1).min(n - 1)], at[i.saturating_sub(1)]));
        if dot(up, d).abs() > 0.97 { up = [1., 0., 0.] }
        // Carried along, so that it does not twist.
        up = unit(sub(up, mul(d, dot(up, d))));
        let side = cross(d, up);
        rows.push((0..sides).map(|k| {
            let (s, c) = (k as f32 / sides as f32 * std::f32::consts::TAU).sin_cos();
            o.point(add(at[i], add(mul(up, r * c), mul(side, r * s))), hung.unwrap_or(at[i]), 0.)
        }).collect());
    }
    for w in rows.windows(2) {
        for k in 0..sides {
            let j = (k + 1) % sides;
            o.tri([w[0][k], w[0][j], w[1][j]], of, false);
            o.tri([w[0][k], w[1][j], w[1][k]], of, false);
        }
    }
    for (r, way) in [(&rows[0], sub(at[0], at[1])), (&rows[n - 1], sub(at[n - 1], at[n - 2]))] {
        for k in 1..sides - 1 { o.facing([r[0], r[k], r[k + 1]], way, of) }
    }
}

/// A ring of metal round a hole, and the dark in it.
pub fn eyelet(o: &mut Bits, at: V3, n: V3, r: f32) {
    let u = unit(cross(n, if n[0].abs() < 0.7 { [1., 0., 0.] } else { [0., 1., 0.] }));
    let v = cross(n, u);
    const S: usize = 9;
    let mut ring = |r: f32, h: f32| -> Vec<u32> { (0..S).map(|k| { let (s, c) = (k as f32 / S as f32 * std::f32::consts::TAU).sin_cos(); o.point(add(at, add(mul(n, h), add(mul(u, r * c), mul(v, r * s)))), at, 0.) }).collect() };
    let rows = [ring(r, -0.1 * r), ring(r * 0.86, 0.26 * r), ring(r * 0.58, 0.24 * r), ring(r * 0.5, -0.05 * r)];
    for w in rows.windows(2) {
        for k in 0..S { let j = (k + 1) % S; o.facing([w[0][k], w[0][j], w[1][j]], n, Of::Metal); o.facing([w[0][k], w[1][j], w[1][k]], n, Of::Metal) }
    }
    for k in 1..S - 1 { o.facing([rows[3][0], rows[3][k], rows[3][k + 1]], n, Of::Sole) }
}

/// A surface a strap lies on, by how far along the strap a place is, 0 to 1, and how far to the side
/// of its middle, metres: the place, and the way out there.
pub type On<'a> = &'a dyn Fn(f32, f32) -> (V3, V3);

/// A strap or a band, let into what is under it, and shut if it is a `ring`.
pub struct Band<'a> {
    pub on: On<'a>,
    pub wide: &'a dyn Fn(f32) -> f32,
    /// How high its outer side stands over the surface, and how thick it is.
    pub high: f32,
    pub thick: f32,
    pub many: usize,
    pub ring: bool,
}

pub fn band(o: &mut Bits, k: f32, b: &Band, of: Of, stitch: bool) {
    let n = if b.ring { b.many } else { b.many + 1 };
    // Across it: its edge, up, over with a slight crown, down.
    const ACROSS: [(f32, f32); 7] = [(-1., 0.), (-1., 0.72), (-0.90, 1.), (0., 1.08), (0.90, 1.), (1., 0.72), (1., 0.)];
    let mut rows: Vec<Vec<u32>> = Vec::with_capacity(n);
    let mut mid: Vec<V3> = Vec::with_capacity(n);
    let mut seams: [Vec<(V3, V3)>; 2] = [Vec::new(), Vec::new()];
    for i in 0..n {
        let u = i as f32 / b.many as f32;
        let (c, m) = (b.on)(u, 0.);
        let half = (b.wide)(u) / 2.;
        mid.push(add(c, mul(m, b.high - b.thick * 0.5)));
        rows.push(ACROSS.iter().map(|(x, h)| {
            // Its edges follow the surface, or a wide one would stand off or cut in.
            let (q, qn) = (b.on)(u, half * x);
            let n = unit(add(mul(m, 0.35), mul(qn, 0.65)));
            o.point(add(q, mul(n, b.high - b.thick * (1. - h))), q, 0.)
        }).collect());
        if stitch {
            for (s, x) in seams.iter_mut().zip([-1f32, 1.]) {
                let (q, qn) = (b.on)(u, x * (half - 0.0022 * k));
                s.push((add(q, mul(qn, b.high + b.thick * 0.03)), qn));
            }
        }
    }
    for i in 0..b.many {
        let (a, c) = (&rows[i], &rows[(i + 1) % n]);
        let m = lerp(mid[i], mid[(i + 1) % n], 0.5);
        for k in 0..ACROSS.len() - 1 {
            let out = sub(lerp(o.at[a[k] as usize], o.at[c[k + 1] as usize], 0.5), m);
            o.facing([a[k], a[k + 1], c[k + 1]], out, of);
            o.facing([a[k], c[k + 1], c[k]], out, of);
        }
    }
    if !b.ring {
        for (r, s) in [(&rows[0], &rows[1]), (&rows[n - 1], &rows[n - 2])] {
            let out = sub(o.at[r[3] as usize], o.at[s[3] as usize]);
            for k in 1..ACROSS.len() - 1 { o.facing([r[0], r[k], r[k + 1]], out, of) }
        }
    }
    for s in &mut seams {
        if s.len() < 2 { continue }
        if b.ring { s.push(s[0]) }
        stitches(o, s, 0.0030 * k, 0.0014 * k, 0.00045 * k, 0.);
    }
}

/// A frame with a tongue: `along` the way its strap goes, `out` from the shoe.
pub fn buckle(o: &mut Bits, at: V3, along: V3, out: V3, [wide, long]: [f32; 2], r: f32) {
    let up = unit(cross(out, along));
    let along = unit(cross(up, out));
    // A rounded square, twelve points round, each a square section with its corners off.
    let ring: Vec<(V3, V3)> = (0..16).map(|i| {
        let a = (i as f32 + 0.5) / 16. * std::f32::consts::TAU;
        let (s, c) = a.sin_cos();
        let p = |x: f32| x.signum() * x.abs().powf(0.42);
        (add(mul(along, long / 2. * p(c)), mul(up, wide / 2. * p(s))), unit(add(mul(along, c), mul(up, s))))
    }).collect();
    let sec = [(1f32, 0f32), (0.5, 0.9), (-0.5, 0.9), (-1., 0.), (0., -0.9)];
    let rows: Vec<Vec<u32>> = ring.iter().map(|(p, n)| sec.iter().map(|(a, b)| o.point(add(at, add(*p, add(mul(*n, r * a), mul(out, r * b)))), at, 0.)).collect()).collect();
    for i in 0..16 {
        let (a, b) = (&rows[i], &rows[(i + 1) % 16]);
        let mid = add(at, lerp(ring[i].0, ring[(i + 1) % 16].0, 0.5));
        for k in 0..5 {
            let j = (k + 1) % 5;
            let c = mul(add(add(o.at[a[k] as usize], o.at[a[j] as usize]), add(o.at[b[k] as usize], o.at[b[j] as usize])), 0.25);
            o.facing([a[k], a[j], b[j]], sub(c, mid), Of::Metal);
            o.facing([a[k], b[j], b[k]], sub(c, mid), Of::Metal);
        }
    }
    // Its tongue, from the bar behind over the strap to the bar in front.
    let from = add(at, add(mul(along, -long * 0.45), mul(out, r * 0.6)));
    let to = add(at, add(mul(along, long * 0.52), mul(out, r * 1.5)));
    cord(o, &[from, add(lerp(from, to, 0.5), mul(out, r * 0.7)), to], r * 0.72, 5, Of::Metal, Some(at));
}

/// A thin leaf of leather that stands up out of the shoe or lies on it: `at(u, v)` its outer side, u across, v up.
pub fn leaf(o: &mut Bits, at: &dyn Fn(f32, f32) -> (V3, V3, V3), [m, n]: [usize; 2], thick: f32, of: Of) {
    let mut both: [Vec<u32>; 2] = [Vec::new(), Vec::new()];
    for j in 0..=n {
        for i in 0..=m {
            let (u, v) = (i as f32 / m as f32 * 2. - 1., j as f32 / n as f32);
            let (p, nrm, by) = at(u, v);
            // Thinner at its rim, so that this is round.
            let t = thick * (1. - 0.55 * ease((u.abs() - 0.8) / 0.2).max(ease((v - 0.88) / 0.12)));
            both[0].push(o.point(add(p, mul(nrm, t / 2.)), by, 0.));
            both[1].push(o.point(sub(p, mul(nrm, t / 2.)), by, 0.));
        }
    }
    let id = |i: usize, j: usize| j * (m + 1) + i;
    for j in 0..n {
        for i in 0..m {
            for (s, side) in both.iter().enumerate() {
                let v = [side[id(i, j)], side[id(i + 1, j)], side[id(i + 1, j + 1)], side[id(i, j + 1)]];
                let out = sub(o.at[both[s][id(i, j)] as usize], o.at[both[1 - s][id(i, j)] as usize]);
                o.facing([v[0], v[1], v[2]], out, of);
                o.facing([v[0], v[2], v[3]], out, of);
            }
        }
    }
    let mut rim: Vec<usize> = (0..=m).map(|i| id(i, 0)).collect();
    rim.extend((1..=n).map(|j| id(m, j)));
    rim.extend((0..m).rev().map(|i| id(i, n)));
    rim.extend((1..n).rev().map(|j| id(0, j)));
    let mid = lerp(o.at[both[0][id(m / 2, n / 2)] as usize], o.at[both[1][id(m / 2, n / 2)] as usize], 0.5);
    for i in 0..rim.len() {
        let (a, b) = (rim[i], rim[(i + 1) % rim.len()]);
        let v = [both[0][a], both[0][b], both[1][b], both[1][a]];
        let out = sub(o.at[v[0] as usize], mid);
        o.facing([v[0], v[1], v[2]], out, of);
        o.facing([v[0], v[2], v[3]], out, of);
    }
}

/// Where a strap goes: [`On`], how long that is, and where along it its buckle is.
pub struct Track<'a> {
    pub on: Box<dyn Fn(f32, f32) -> (V3, V3) + 'a>,
    pub long: f32,
    pub ring: bool,
    pub shut: f32,
}

/// A strap, with a buckle on its outer side when it is `buckled`.
pub fn strap(o: &mut Bits, k: f32, t: &Track, wide: f32, high: f32, buckled: bool, stitch: bool) {
    let many = ((t.long / (0.0090 * k)) as usize).clamp(8, 60);
    band(o, k, &Band { on: &t.on, wide: &|_| wide, high, thick: high + 0.0004 * k, many, ring: t.ring }, Of::Trim, stitch);
    if !buckled { return }
    // ---- the buckle, on the outer side a little ahead, and the strap's end through it
    let far = |d: f32| t.shut + d * k / t.long;
    let tail = |u: f32, x: f32| (t.on)(t.shut + (far(-0.052) - t.shut) * u, x);
    let tip = |u: f32| wide * 0.90 * (1. - ease((u - 0.80) / 0.20) * 0.62);
    band(o, k, &Band { on: &tail, wide: &tip, high: high + 0.0024 * k, thick: 0.0024 * k, many: 9, ring: false }, Of::Trim, stitch);
    let (p, n) = (t.on)(t.shut, 0.);
    let along = unit(sub((t.on)(far(-0.004), 0.).0, (t.on)(far(0.004), 0.).0));
    buckle(o, add(p, mul(n, high + 0.0021 * k)), along, n, [wide + 0.0072 * k, 0.0190 * k], 0.0016 * k);
    // A loop of the same leather that keeps the end down.
    let keep = |u: f32, x: f32| (t.on)(far(-0.021 + x / k), (u - 0.5) * (wide + 0.0045 * k));
    band(o, k, &Band { on: &keep, wide: &|_| 0.0062 * k, high: high + 0.0040 * k, thick: 0.0044 * k, many: 5, ring: false }, Of::Trim, false);
    for i in 0..3 {
        let (p, n) = tail(0.52 + 0.15 * i as f32, 0.);
        hole(o, add(p, mul(n, high + 0.0026 * k)), n, 0.0011 * k);
    }
}

/// A hole punched in leather: a small dark round.
fn hole(o: &mut Bits, at: V3, n: V3, r: f32) {
    let u = unit(cross(n, if n[0].abs() < 0.7 { [1., 0., 0.] } else { [0., 1., 0.] }));
    let v = cross(n, u);
    let ring: Vec<u32> = (0..6).map(|i| { let (s, c) = (i as f32 / 6. * std::f32::consts::TAU).sin_cos(); o.point(add(at, add(mul(u, r * c), mul(v, r * s))), at, 0.) }).collect();
    for i in 1..5 { o.facing([ring[0], ring[i], ring[i + 1]], n, Of::Sole) }
}

/// The angle a share of the way along a ring is, by how far along it each angle is.
pub fn turn(e: &[(f32, f32)], u: f32) -> f32 {
    let want = u * e[e.len() - 1].0;
    let j = e.partition_point(|x| x.0 < want).clamp(1, e.len() - 1);
    e[j - 1].1 + (e[j].1 - e[j - 1].1) * (want - e[j - 1].0) / (e[j].0 - e[j - 1].0).max(1e-9)
}
