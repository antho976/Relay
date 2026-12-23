//! Where two convex pieces meet: how far apart they are (GJK), how deep one is in the other, and
//! up to four points that hold them off each other.

use super::m::*;
use super::shape::Convex;

/// How two pieces stand to each other: apart by `d` (below zero: into each other), along `n` from
/// the first to the second.
#[derive(Debug, Clone, Copy)]
pub struct Gap {
    pub d: f64,
    pub n: V,
    pub a: V,
    pub b: V,
}

/// What the last look at a pair found, to begin the next with.
#[derive(Debug, Clone, Copy, Default)]
pub struct Hint {
    /// From the first to the second, in the first's own space.
    pub n: V,
    ia: u16,
    ib: u16,
}

#[derive(Clone, Copy)]
struct Corner { w: V, a: V, b: V, i: (usize, usize) }

/// The second seen from the first.
struct Pair<'a> { a: &'a Convex, b: &'a Convex, m: M, x: V }

impl Pair<'_> {
    fn corner(&self, d: V, from: (usize, usize)) -> Corner {
        let i = self.a.far(d, from.0);
        let j = self.b.far(mul(back(&self.m, d), -1.), from.1);
        let (a, b) = (self.a.p[i], add(on(&self.m, self.b.p[j]), self.x));
        Corner { w: sub(a, b), a, b, i: (i, j) }
    }

    /// How deep they are in each other along `n`; below zero, apart.
    fn deep(&self, n: V, from: (usize, usize)) -> (f64, (usize, usize)) {
        let c = self.corner(n, from);
        (dot(c.w, n), c.i)
    }

    /// How far apart; none when they overlap.
    fn apart(&self, way: V, mut from: (usize, usize)) -> Option<(f64, V, V, (usize, usize))> {
        let mut s = [Corner { w: O, a: O, b: O, i: (0, 0) }; 4];
        let mut n = 1;
        s[0] = self.corner(way, from);
        let mut k = [1., 0., 0., 0.];
        let mut v = s[0].w;
        let tiny = (1e-9 * (self.a.reach + self.b.reach)).powi(2);
        let mut last = f64::MAX;
        for _ in 0..48 {
            let vv = dot(v, v);
            // No nearer than before: as near as the digits go.
            if vv <= tiny { return None }
            if vv >= last * (1. - 1e-13) { break }
            last = vv;
            let c = self.corner(mul(v, -1.), from);
            from = c.i;
            if vv - dot(v, c.w) <= 1e-11 * vv || s[..n].iter().any(|o| o.i == c.i) { break }
            s[n] = c;
            n += 1;
            let (keep, w) = nearest(&s[..n])?;
            let mut m = 0;
            for i in 0..n { if keep[i] { s[m] = s[i]; k[m] = w[i]; m += 1 } }
            n = m;
            v = (0..n).fold(O, |v, i| mad(v, s[i].w, k[i]));
        }
        let at = |f: fn(&Corner) -> V| (0..n).fold(O, |p, i| mad(p, f(&s[i]), k[i]));
        Some((len(v), at(|c| c.a), at(|c| c.b), from))
    }
}

/// The point of a line, triangle or tetrahedron nearest nothing: the corners it lies between and
/// their shares. None when the tetrahedron holds it.
fn nearest(s: &[Corner]) -> Option<([bool; 4], [f64; 4])> {
    let mut keep = [false; 4];
    let mut k = [0.; 4];
    match s.len() {
        1 => { keep[0] = true; k[0] = 1. }
        2 => line(s, [0, 1], &mut keep, &mut k),
        3 => triangle(s, [0, 1, 2], &mut keep, &mut k),
        _ => {
            let mut best = f64::MAX;
            let mut out = false;
            for f in [[0, 1, 2, 3], [0, 3, 1, 2], [0, 2, 3, 1], [1, 3, 2, 0]] {
                let [a, b, c, d] = f.map(|i: usize| s[i].w);
                let n = cross(sub(b, a), sub(c, a));
                let (own, other) = (-dot(a, n), dot(sub(d, a), n));
                // Flat ones hold nothing: every side is looked at.
                if own * other > 0. && other.abs() > 1e-13 * len(n) * len(sub(d, a)) { continue }
                out = true;
                let (mut kp, mut kk) = ([false; 4], [0.; 4]);
                triangle(s, [f[0], f[1], f[2]], &mut kp, &mut kk);
                let p = (0..4).fold(O, |p, i| mad(p, s[i].w, kk[i]));
                let d = dot(p, p);
                if d < best { (best, keep, k) = (d, kp, kk) }
            }
            if !out { return None }
        }
    }
    Some((keep, k))
}

fn line(s: &[Corner], [i, j]: [usize; 2], keep: &mut [bool; 4], k: &mut [f64; 4]) {
    let (a, b) = (s[i].w, s[j].w);
    let d = sub(b, a);
    let t = -dot(a, d) / dot(d, d).max(1e-300);
    if t <= 0. { keep[i] = true; k[i] = 1. } else if t >= 1. { keep[j] = true; k[j] = 1. } else { keep[i] = true; keep[j] = true; k[i] = 1. - t; k[j] = t }
}

fn triangle(s: &[Corner], [i, j, l]: [usize; 3], keep: &mut [bool; 4], k: &mut [f64; 4]) {
    let (a, b, c) = (s[i].w, s[j].w, s[l].w);
    let (ab, ac) = (sub(b, a), sub(c, a));
    let (d1, d2) = (-dot(ab, a), -dot(ac, a));
    if d1 <= 0. && d2 <= 0. { keep[i] = true; k[i] = 1.; return }
    let (d3, d4) = (-dot(ab, b), -dot(ac, b));
    if d3 >= 0. && d4 <= d3 { keep[j] = true; k[j] = 1.; return }
    let vc = d1 * d4 - d3 * d2;
    if vc <= 0. && d1 >= 0. && d3 <= 0. { return line(s, [i, j], keep, k) }
    let (d5, d6) = (-dot(ab, c), -dot(ac, c));
    if d6 >= 0. && d5 <= d6 { keep[l] = true; k[l] = 1.; return }
    let vb = d5 * d2 - d1 * d6;
    if vb <= 0. && d2 >= 0. && d6 <= 0. { return line(s, [i, l], keep, k) }
    let va = d3 * d6 - d5 * d4;
    if va <= 0. && d4 - d3 >= 0. && d5 - d6 >= 0. { return line(s, [j, l], keep, k) }
    let t = 1. / (va + vb + vc);
    if !t.is_finite() { return line(s, [i, j], keep, k) }
    (keep[i], keep[j], keep[l]) = (true, true, true);
    (k[j], k[l]) = (vb * t, vc * t);
    k[i] = 1. - k[j] - k[l];
}

/// How the cores of two pieces stand, in the first's space. None beyond `most`.
fn gap(p: &Pair, hint: &mut Hint, most: f64) -> Option<Gap> {
    let from = (hint.ia as usize, hint.ib as usize);
    let known = dot(hint.n, hint.n) > 0.5;
    let c = sub(add(on(&p.m, p.b.middle), p.x), p.a.middle);
    let way = if known { hint.n } else if dot(c, c) > 1e-20 { unit(c) } else { [0., 0., 1.] };
    if known {
        // Still well apart the way they were.
        let (d, i) = p.deep(way, from);
        if -d > most { (hint.ia, hint.ib) = (i.0 as u16, i.1 as u16); return None }
    }
    if let Some((d, a, b, i)) = p.apart(way, from) {
        (hint.ia, hint.ib) = (i.0 as u16, i.1 as u16);
        let n = unit(sub(b, a));
        hint.n = n;
        return (d <= most).then_some(Gap { d, n, a, b });
    }
    // One in the other: the way out that is shortest, from the last one known, the middles, and
    // the sides of both.
    let mut ways = [(f64::MAX, way, from); 4];
    let mut try_ = |w: V| {
        let (d, i) = p.deep(w, from);
        if d >= ways[3].0 - 1e-12 { return }
        // The best few that look different ways.
        match ways.iter().position(|o| o.0 < f64::MAX && dot(o.1, w) > 0.9) {
            Some(k) if ways[k].0 <= d + 1e-12 => return,
            Some(k) => ways[k] = (d, w, i),
            None => ways[3] = (d, w, i),
        }
        ways.sort_by(|a, b| a.0.total_cmp(&b.0));
    };
    try_(way);
    try_(unit(c));
    for k in 0..3 { for s in [1., -1.] { let mut w = O; w[k] = s; try_(w) } }
    let some = |n: usize| n.div_ceil(48).max(1);
    for s in p.a.sides.iter().step_by(some(p.a.sides.len())) { try_(s.n) }
    for s in p.b.sides.iter().step_by(some(p.b.sides.len())) { try_(mul(on(&p.m, s.n), -1.)) }
    // Moved apart that way, the nearest points show a shorter one, until none is. Deep ones have
    // several such, so the best few are followed.
    let size = p.a.reach.min(p.b.reach);
    let hair = 2e-4 * size.max(1e-4);
    let follow = if ways[0].0 > 0.05 * size { 4 } else { 1 };
    let (mut best, mut n) = ((ways[0].0, ways[0].2), ways[0].1);
    for (d, w, i) in ways.into_iter().take(follow).filter(|w| w.0 < f64::MAX) {
        let (mut own, mut to) = ((d, i), w);
        for _ in 0..12 {
            let q = Pair { a: p.a, b: p.b, m: p.m, x: mad(p.x, to, own.0 + hair) };
            let Some((_, a, b, i)) = q.apart(to, own.1) else { break };
            let w = unit(sub(b, a));
            let d = p.deep(w, i);
            if d.0 >= own.0 - 1e-9 { break }
            (own, to) = (d, w);
        }
        if own.0 < best.0 - 1e-12 { (best, n) = (own, to) }
    }
    hint.n = n;
    (hint.ia, hint.ib) = (best.1.0 as u16, best.1.1 as u16);
    let a = p.a.p[best.1.0];
    Some(Gap { d: -best.0, n, a, b: mad(a, n, -best.0) })
}

/// A place two pieces meet.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Point {
    /// Half way between their surfaces.
    pub at: V,
    /// How far apart they are there; below zero, into each other.
    pub d: f64,
}

#[derive(Debug, Clone, Default)]
pub struct Meeting {
    /// From the first to the second.
    pub n: V,
    pub points: Vec<Point>,
}

/// Where two pieces meet, or will within `most`, in the first's space; the second stands there at
/// `m`, `x`.
pub fn meet(a: &Convex, b: &Convex, m: &M, x: V, hint: &mut Hint, most: f64) -> Option<Meeting> {
    let p = Pair { a, b, m: *m, x };
    let g = gap(&p, hint, most + a.r + b.r)?;
    Some(points(&p, g, most))
}

/// The same for a triangle of the ground, which pushes out on its own side only.
pub fn meet_side(t: &Convex, b: &Convex, m: &M, x: V, most: f64) -> Option<Meeting> {
    let p = Pair { a: t, b, m: *m, x };
    let own = t.sides[0].n;
    let middle = dot(own, sub(add(on(m, b.middle), x), t.p[0]));
    let c = sub(add(on(m, b.middle), x), t.middle);
    let way = if dot(c, c) > 1e-20 { unit(c) } else { own };
    if let Some((d, a, q, _)) = p.apart(way, (0, 0)) {
        let n = unit(sub(q, a));
        return (d <= most + b.r && dot(n, own) > -0.05).then(|| points(&p, Gap { d, n, a, b: q }, most));
    }
    // Through it: back out the way it came, unless most of it is past.
    if middle < 0. { return None }
    let (d, i) = p.deep(own, (0, 0));
    let q = add(on(m, b.p[i.1]), x);
    // Only what is over the triangle itself is let up by it.
    Some(points(&p, Gap { d: -d, n: own, a: mad(q, own, d), b: q }, most))
}

/// What holds the two apart along a way known.
fn points(p: &Pair, g: Gap, most: f64) -> Meeting {
    let (a, b, m, x) = (p.a, p.b, &p.m, p.x);
    let skin = a.r + b.r;
    let n = g.n;
    let mut out = Meeting { n, points: Vec::with_capacity(4) };
    let one = Point { at: mul(add(mad(g.a, n, a.r), mad(g.b, n, -b.r)), 0.5), d: g.d - skin };
    let way = mul(back(m, n), -1.);
    // The flat of each that looks at the other.
    let sa = a.side(n).filter(|s| dot(s.n, n) > 0.9);
    let sb = b.side(way).filter(|s| dot(s.n, way) > 0.9);
    let edge = |c: &Convex, w: V| c.p.len() == 2 && dot(unit(sub(c.p[1], c.p[0])), w).abs() < 0.2;
    let to = |q: V| add(on(m, q), x);
    // The one that looks straightest is what the other's corners are measured from.
    let first = match (sa, sb) { (Some(s), Some(t)) => dot(s.n, n) >= dot(t.n, way) - 1e-6, (s, _) => s.is_some() };
    let ring = |s: Option<&super::shape::Side>, c: &Convex, w: V| -> Vec<V> {
        match s { Some(s) => s.ring.iter().map(|i| c.p[*i as usize]).collect(), None if edge(c, w) => c.p.clone(), None => Vec::new() }
    };
    let mut found: Vec<Point> = Vec::new();
    let mut flat = 0.;
    if first && sa.is_some() || sb.is_some() {
        let first = first && sa.is_some();
        let (side, base, other): (V, Vec<V>, Vec<V>) = if first {
            (sa.expect("a side").n, ring(sa, a, n), ring(sb, b, way).into_iter().map(to).collect())
        } else {
            (on(m, sb.expect("a side").n), ring(sb, b, way).into_iter().map(to).collect(), ring(sa, a, n))
        };
        flat = dot(side, if first { n } else { mul(n, -1.) });
        let (ra, rb) = if first { (a.r, b.r) } else { (b.r, a.r) };
        if other.len() >= 2 {
            for q in inside(&other, &base, side) {
                let d = dot(side, sub(q, base[0]));
                if d - ra - rb <= most {
                    found.push(Point { at: mad(q, side, (ra - rb - d) * 0.5), d: d - ra - rb });
                }
            }
            if flat > 0.9999 && !found.is_empty() { out.n = if first { side } else { mul(side, -1.) } }
        }
    } else if edge(a, n) && edge(b, way) {
        // Two capsules side by side.
        let (u, v) = (sub(a.p[1], a.p[0]), sub(to(b.p[1]), to(b.p[0])));
        if len(cross(unit(u), unit(v))) < 0.1 {
            let l = dot(u, u);
            let t = |q: V| dot(sub(q, a.p[0]), u) / l;
            let ends = [to(b.p[0]), to(b.p[1])];
            let (t0, t1) = (t(ends[0]), t(ends[1]));
            for c in [t0.min(t1).max(0.), t0.max(t1).min(1.)] {
                let (pa, pb) = (mad(a.p[0], u, c), lerp(ends[0], ends[1], if (t1 - t0).abs() > 1e-9 { ((c - t0) / (t1 - t0)).clamp(0., 1.) } else { 0.5 }));
                let d = dot(sub(pb, pa), n) - skin;
                if (0. ..=1.).contains(&c) && d <= most { found.push(Point { at: mul(add(mad(pa, n, a.r), mad(pb, n, -b.r)), 0.5), d }) }
            }
        }
    }
    // The nearest points themselves, unless what was found is as near.
    let near = found.iter().map(|p| p.d).fold(f64::MAX, f64::min);
    let size = (a.reach.min(b.reach)) * 0.02 + 1e-5;
    if found.is_empty() || near > one.d + size * 0.1 && (flat < 0.9999 || found.iter().all(|p| len(sub(p.at, one.at)) > size)) {
        if flat < 0.98 && one.d < near - size { found.clear() }
        found.push(one);
    }
    out.points = few(found, out.n);
    out
}

/// The part of a flat shape (or a line) over a flat side.
fn inside(what: &[V], side: &[V], n: V) -> Vec<V> {
    let mut p = what.to_vec();
    let whole = what.len() > 2;
    let mut next = Vec::with_capacity(p.len() + 4);
    for i in 0..side.len() {
        let (a, b) = (side[i], side[(i + 1) % side.len()]);
        let out = cross(sub(b, a), n);
        let l = len(out);
        if l < 1e-12 { continue }
        let off = |q: V| dot(sub(q, a), out) / l;
        next.clear();
        for j in 0..p.len() {
            let (q, r) = (p[j], p[(j + 1) % p.len()]);
            let (dq, dr) = (off(q), off(r));
            if dq <= 1e-9 { next.push(q) }
            if (whole || j + 1 < p.len()) && (dq < -1e-9 && dr > 1e-9 || dq > 1e-9 && dr < -1e-9) { next.push(lerp(q, r, dq / (dq - dr))) }
        }
        std::mem::swap(&mut p, &mut next);
        if p.is_empty() { break }
    }
    p
}

/// At most four, that hold as well as all: the deepest, and those that spread widest.
pub fn few(mut p: Vec<Point>, n: V) -> Vec<Point> {
    if p.len() <= 4 { return p }
    let mut out = Vec::with_capacity(4);
    let mut take = |p: &mut Vec<Point>, by: &dyn Fn(&Point) -> f64| {
        let i = (0..p.len()).max_by(|a, b| by(&p[*a]).total_cmp(&by(&p[*b])).then(b.cmp(a))).unwrap_or(0);
        let q = p.swap_remove(i);
        out.push(q);
        q
    };
    let far = p.iter().map(|q| len(sub(q.at, p[0].at))).fold(1e-9, f64::max);
    let least = p.iter().map(|q| q.d).fold(f64::MAX, f64::min);
    // Of those about as deep, the farthest from the middle.
    let mid = mul(p.iter().fold(O, |s, q| add(s, q.at)), 1. / p.len() as f64);
    let a = take(&mut p, &|q| len(sub(q.at, mid)) - (q.d - least) * 30.);
    let b = take(&mut p, &|q| len(sub(q.at, a.at)) - (q.d - least) * 10.);
    let area = |q: &Point| dot(cross(sub(b.at, a.at), sub(q.at, a.at)), n);
    let c = take(&mut p, &|q| area(q).abs() - (q.d - least) * 3. * far);
    let sign = area(&c).signum();
    take(&mut p, &|q| {
        // Farthest out over any edge of the three.
        let e = |a: V, b: V| -dot(cross(sub(b, a), sub(q.at, a)), n) * sign;
        e(a.at, b.at).max(e(b.at, c.at)).max(e(c.at, a.at)) - (q.d - least) * 3. * far
    });
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn at(a: &Convex, b: &Convex, q: Q, x: V, most: f64) -> Option<Meeting> { meet(a, b, &mat(q), x, &mut Hint::default(), most) }
    fn cube(h: f64) -> Convex { Convex::block([-h; 3], [h; 3]) }

    #[test]
    fn a_box_on_a_box_is_held_at_four_corners() {
        let (a, b) = (cube(0.5), cube(0.5));
        for d in [0.001, -0.01, -0.2] {
            let m = at(&a, &b, STILL, [0.2, 0.1, 1. + d], 0.02).unwrap();
            assert!(len(sub(m.n, [0., 0., 1.])) < 1e-9, "{m:?}");
            assert_eq!(m.points.len(), 4);
            assert!(m.points.iter().all(|p| (p.d - d).abs() < 1e-9), "{m:?}");
            let xs: Vec<f64> = m.points.iter().map(|p| p.at[0]).collect();
            assert!((xs.iter().fold(f64::MAX, |a, b| a.min(*b)) + 0.3).abs() < 1e-6 && (xs.iter().fold(f64::MIN, |a, b| a.max(*b)) - 0.5).abs() < 1e-6);
        }
        assert!(at(&a, &b, STILL, [0., 0., 1.1], 0.02).is_none());
    }

    #[test]
    fn edges_corners_and_round_things_meet_where_they_should() {
        let a = cube(0.5);
        // Turned on its corner over the first's flat side.
        let q = between(unit([1., 1., 1.]), [0., 0., -1.]);
        let m = at(&a, &a, q, [0., 0., 0.5 + 0.75f64.sqrt() + 0.003], 0.02).unwrap();
        assert!((m.points[0].d - 0.003).abs() < 1e-9 && m.points.len() == 1, "{m:?}");
        // Edge over edge.
        let (p, r) = (exp([std::f64::consts::FRAC_PI_4, 0., 0.]), exp([0., std::f64::consts::FRAC_PI_4, 0.]));
        let m = at(&a.moved(&Pose::new(O, p)), &a, r, [0., 0., 2. * 0.5f64.sqrt() - 0.004], 0.02).unwrap();
        assert!((m.points[0].d + 0.004).abs() < 1e-7 && m.points.len() == 1 && m.n[2] > 0.9999, "{m:?}");
        let b = Convex::ball(O, 0.2);
        let m = at(&a, &b, STILL, [0.1, 0., 0.69], 0.02).unwrap();
        assert!((m.points[0].d + 0.01).abs() < 1e-9 && m.n[2] > 0.99999, "{m:?}");
        // Its middle under the surface.
        let m = at(&a, &b, STILL, [0.1, 0., 0.45], 0.02).unwrap();
        assert!((m.points[0].d + 0.25).abs() < 1e-6 && m.n[2] > 0.99999, "{m:?}");
        let c = Convex::capsule([-0.3, 0., 0.], [0.3, 0., 0.], 0.1);
        let m = at(&a, &c, STILL, [0.1, 0., 0.6], 0.02).unwrap();
        assert_eq!(m.points.len(), 2, "{m:?}");
        let m = at(&c, &c, STILL, [0.2, 0., 0.201], 0.02).unwrap();
        assert!(m.points.len() == 2 && m.points.iter().all(|p| (p.d - 0.001).abs() < 1e-9), "{m:?}");
        let m = at(&c, &c, exp([0., 0., 1.]), [0., 0., 0.15], 0.02).unwrap();
        assert!((m.points[0].d + 0.05).abs() < 1e-6, "{m:?}");
    }

    #[test]
    fn how_far_and_how_deep_agree_with_a_plain_search() {
        let mut d = Dice(9);
        for round in 0..300 {
            let hull = |d: &mut Dice| Convex::hull(&(0..5 + round % 40).map(|_| [d.from(-1., 1.), d.from(-0.6, 0.6), d.from(-0.4, 0.4)]).collect::<Vec<_>>()).unwrap();
            let (a, b) = (hull(&mut d), hull(&mut d));
            let (q, x) = (d.turn(), [d.from(-1., 1.), d.from(-1., 1.), d.from(-1., 1.)]);
            let p = Pair { a: &a, b: &b, m: mat(q), x };
            let g = gap(&p, &mut Hint::default(), 10.).unwrap();
            // Along the way found they are exactly so far apart, and along no other farther.
            assert!((p.deep(g.n, (0, 0)).0 + g.d).abs() < 1e-7, "{round}: {g:?} {}", p.deep(g.n, (0, 0)).0);
            let mut best = f64::MAX;
            for _ in 0..4000 { best = best.min(p.deep(turn(d.turn(), [0., 0., 1.]), (0, 0)).0) }
            // Apart it is exact; deep in each other the way out found is the shortest or nearly.
            assert!(if g.d > 0. { -g.d <= best + 1e-6 } else { -g.d <= best * 1.06 + 1e-6 }, "{round}: {} deep, {best} by searching", -g.d);
        }
    }
}
