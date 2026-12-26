//! A hatchback of five doors and a pickup: one shell drawn over rows of points, its doors, lids, lamps and glass cut
//! out of it along lines drawn as on a plan.

use super::fit::*;
use super::gear::*;
use super::rig::{Rig, M};
use super::shell::*;

/// What a body is drawn from. `y` runs from the nose (less than 0) to the tail.
pub struct Plan {
    /// Its widest line from the middle of the nose round the left to the middle of the tail.
    pub plan: Vec<Q>,
    /// Sections from the sill up to the glass, (in, up): at the nose, over a front wheel, at a door, over a rear wheel, at the tail.
    pub cut: [Vec<Q>; 5],
    /// Which columns those are at.
    pub at: [usize; 5],
    /// How many columns from the nose the bonnet lies between, and where each of them ends at the foot of the windscreen.
    pub cowl: Vec<P>,
    /// The foot of the glass and the edge of the roof, from the middle of the windscreen round to the middle of the back.
    pub foot: Vec<P>,
    pub roof: Vec<P>,
    /// Where the roof's middle line is, a point a column.
    pub ridge: Vec<P>,
    pub wheels: [Q; 2],
    pub r: f64,
}

pub struct Body { front: Wrap, side: Wrap, pub glass: Wrap, split: f64, arch: f64, wheels: [Q; 2] }

fn blend(at: &[usize; 5], i: usize) -> [f64; 5] {
    let mut w = [0.; 5];
    let k = at.iter().position(|a| i <= *a).unwrap_or(5);
    if k == 0 { w[0] = 1. } else if k == 5 { w[4] = 1. } else { let t = (i - at[k - 1]) as f64 / (at[k] - at[k - 1]).max(1) as f64; let t = t * t * (3. - 2. * t); w[k] = t; w[k - 1] = 1. - t }
    w
}

impl Body {
    pub fn new(p: &Plan) -> Body {
        let n = p.plan.len();
        let out: Vec<Q> = (0..n).map(|i| {
            let (a, b) = (if i == 0 { [-p.plan[1][0], p.plan[1][1]] } else { p.plan[i - 1] }, if i + 1 == n { [-p.plan[n - 2][0], p.plan[n - 2][1]] } else { p.plan[i + 1] });
            let t = [b[0] - a[0], b[1] - a[1]];
            let l = t[0].hypot(t[1]);
            [t[1] / l, -t[0] / l]
        }).collect();
        let m = p.cut[0].len();
        let mut rows: Vec<Vec<P>> = (0..m).map(|j| (0..n).map(|i| {
            let w = blend(&p.at, i);
            let (inn, z) = (0..5).fold((0., 0.), |(a, b), k| (a + w[k] * p.cut[k][j][0], b + w[k] * p.cut[k][j][1]));
            [p.plan[i][0] - out[i][0] * inn, p.plan[i][1] - out[i][1] * inn, z]
        }).collect()).collect();
        // One row more, in under the glass or on over the bonnet.
        let c = p.cowl.len();
        let top = rows[m - 1].clone();
        let bonnet = |i: usize, t: f64| -> P { let (a, b) = (top[i], p.cowl[i]); let q = lerp(a, b, t); [q[0], q[1], q[2] + (1. - t) * t * 4. * 0.035] };
        rows.push((0..n).map(|i| if i < c { bonnet(i, 0.22) } else { let q = top[i]; [q[0] - out[i][0] * 0.05, q[1] - out[i][1] * 0.05, q[2] + 0.004] }).collect());
        let v = (m / 2) as f64;
        let side = Wrap::new(Net::new(rows.clone(), [true, true]), p.at[2] as f64, v);
        let mut lid: Vec<Vec<P>> = rows.iter().map(|r| r[..c].to_vec()).collect();
        for t in [0.48, 0.76, 1.] { lid.push((0..c).map(|i| bonnet(i, t)).collect()) }
        let front = Wrap::new(Net::new(lid, [true, false]), c as f64 - 1., v);
        // The glass stands on the skin's own upper edge, wherever that is.
        let g = p.foot.len();
        let edge: Vec<P> = (0..=(n - 1) * 8).map(|i| side.net.at(i as f64 / 8., (m - 1) as f64)).collect();
        let foot: Vec<P> = p.foot.iter().enumerate().map(|(i, q)| {
            let k = ease(1.2, 2.6, i as f64);
            let near = (0..edge.len() - 1).map(|j| { let (a, b) = (edge[j], edge[j + 1]); let d = sub(b, a); let t = ((dot(sub(*q, a), [d[0], d[1], 0.])) / (d[0] * d[0] + d[1] * d[1]).max(1e-9)).clamp(0., 1.); lerp(a, b, t) }).min_by(|a, b| (a[0] - q[0]).hypot(a[1] - q[1]).total_cmp(&(b[0] - q[0]).hypot(b[1] - q[1]))).expect("an edge");
            let inn = unit([near[0], (near[1] - 0.5) * 0.4, 0.]);
            lerp(*q, add(mad(near, inn, -0.016), [0., 0., -0.004]), k)
        }).collect();
        let bow = |i: usize, t: f64| { let (a, b) = (foot[i], p.roof[i]); let q = lerp(a, b, t); let o = unit([q[0], (q[1] - 0.4) * 0.5, 0.]); mad(q, o, 4. * t * (1. - t) * 0.018) };
        let mut rows: Vec<Vec<P>> = [0., 0.34, 0.70, 0.93].iter().map(|t| (0..g).map(|i| bow(i, *t)).collect()).collect();
        rows.push(p.roof.clone());
        for (t, up) in [(0.10, 0.018), (0.45, 0.036), (1., 0.042)] { rows.push((0..g).map(|i| { let (a, b) = (p.roof[i], p.ridge[i]); let q = lerp(a, b, t); [q[0], q[1], if t == 1. { b[2] } else { q[2].max(a[2] + up * 0.6) }] }).collect()) }
        let glass = Wrap::new(Net::new(rows, [true, true]), g as f64 / 2., 2.);
        Body { split: side.col(c as f64 - 2.), front, side, glass, arch: p.r, wheels: p.wheels }
    }

    /// The painted skin under the glass, unrolled: metres along from the middle of the nose, and up.
    pub fn hull(&self, q: Q) -> P {
        let left = q[0] >= 0.;
        let s = q[0].abs().min(2. * self.side.long() - q[0].abs());
        let over = q[0].abs() > self.side.long();
        let mut p = if s < self.split { self.front.at([s, q[1]]) } else { self.side.at([s, q[1]]) };
        // Its arches stand out round the wheels.
        for w in self.wheels {
            let d = (p[1] - w[0]).hypot(p[2] - w[1]);
            p[0] += p[0].signum() * 0.024 * (1. - ease(0.0, 0.11, d - self.arch)) * ease(0.45, 0.72, p[0].abs()) * ease(-0.25, -0.05, p[2] - w[1] + 0.10);
        }
        if left != over { p } else { [-p[0], p[1], p[2]] }
    }
    /// Where on it one sees (y, z) from the left; (x, z) from in front or behind; (x, y) from above.
    pub fn side(&self, y: f64, z: f64) -> Q { if y < self.side.net.at(self.at_split(), 5.)[1] { self.front.seen([1, 2], [y, z], &|p| p[0] > 0.6) } else { self.side.seen([1, 2], [y, z], &|p| p[0] > 0.5) } }
    fn at_split(&self) -> f64 { 6. }
    pub fn nose(&self, x: f64, z: f64) -> Q { let q = self.front.seen([0, 2], [x.abs(), z], &|p| p[1] < -1.2); [q[0] * x.signum(), q[1]] }
    pub fn tail(&self, x: f64, z: f64) -> Q { let q = self.side.seen([0, 2], [x.abs(), z], &|p| p[1] > 1.2); if x >= 0. { q } else { [2. * self.side.long() - q[0], q[1]] } }
    /// The bonnet from above.
    pub fn lid(&self, q: Q) -> P { let s = self.front.seen([0, 1], [q[0].abs(), q[1]], &|p| p[2] > 0.70); let p = self.front.at(s); [p[0] * if q[0] < 0. { -1. } else { 1. }, p[1], p[2]] }
    pub fn over(&self, x: f64, y: f64) -> Q { self.front.seen([0, 1], [x, y], &|p| p[2] > 0.70) }
    /// The glasshouse, unrolled the same way.
    pub fn house(&self, q: Q) -> P {
        let whole = self.glass.long();
        let over = q[0].abs() > whole;
        let p = self.glass.at([if over { 2. * whole - q[0].abs() } else { q[0].abs() }, q[1]]);
        if (q[0] >= 0.) != over { p } else { [-p[0], p[1], p[2]] }
    }
    pub fn pane(&self, y: f64, z: f64) -> Q { self.glass.seen([1, 2], [y, z], &|p| p[0] > 0.45 && p[2] < 1.6) }
    pub fn screen(&self, x: f64, z: f64) -> Q { let q = self.glass.seen([0, 2], [x.abs(), z], &|p| p[1] < 0.); [q[0] * if x < 0. { -1. } else { 1. }, q[1]] }
    pub fn back(&self, x: f64, z: f64) -> Q { let q = self.glass.seen([0, 2], [x.abs(), z], &|p| p[1] > 0.6); if x >= 0. { q } else { [2. * self.glass.long() - q[0], q[1]] } }
    pub fn top(&self, q: Q) -> P { let s = self.glass.seen([0, 1], [q[0].abs(), q[1]], &|p| p[2] > 1.2); let p = self.glass.at(s); [p[0] * if q[0] < 0. { -1. } else { 1. }, p[1], p[2]] }
}


/// Glass in an opening, with the black seal round it.
pub fn glaze(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, hole: &[Q], seal: f64, step: f64) {
    let l = Lay { step: b.step(step), gap: 0.0004, r: 0.002, deep: 0.006, out: -0.004, ..Lay::default() };
    // The seal is the opening less the opening drawn in: its inner line is found by laying a panel with a wide gap.
    let inner = drawn_in(s, hole, seal);
    b.on(bone, M::Trim).panel(s, hole, std::slice::from_ref(&inner), &l);
    let g = Lay { step: b.step(step * 1.4), gap: 0., r: 0., deep: 0., out: -0.0062, ..Lay::default() };
    b.on(bone, M::Glass).panel(s, &drawn_in(s, hole, seal * 0.6), &[], &g);
}

/// An outline on a surface drawn in by so many metres.
pub fn drawn_in(s: &dyn Fn(Q) -> P, o: &[Q], by: f64) -> Vec<Q> {
    let mut o = o.to_vec();
    if area(&o) < 0. { o.reverse() }
    let n = o.len();
    (0..n).map(|i| {
        let (a, q, c) = (o[(i + n - 1) % n], o[i], o[(i + 1) % n]);
        let e = 1e-3;
        let (u, v) = (mul(sub(s([q[0] + e, q[1]]), s([q[0] - e, q[1]])), 0.5 / e), mul(sub(s([q[0], q[1] + e]), s([q[0], q[1] - e])), 0.5 / e));
        let w = unit(cross(u, v));
        let side = |a: Q, b: Q| unit(cross(sub(s(b), s(a)), w));
        let (x, y) = (side(a, q), side(q, c));
        let m = mul(add(x, y), -by / (1. + dot(x, y)).max(0.35));
        let (aa, ab, bb) = (dot(u, u) + 1e-9, dot(u, v), dot(v, v) + 1e-9);
        let (p, r) = (dot(u, m), dot(v, m));
        let d = aa * bb - ab * ab;
        [q[0] + (p * bb - r * ab) / d, q[1] + (r * aa - p * ab) / d]
    }).collect()
}

/// A lens cut in steps, in a bright ring, about a frame's z.
pub fn lens(b: &mut Rig, bone: &str, f: &Frame, r: f64, m: M) {
    let n = b.sides(24, 4);
    b.on(bone, M::Metal).hoop(f, &[[r * 0.98, -r * 0.55], [r * 1.03, -r * 0.50], [r * 1.16, 0.], [r * 1.13, r * 0.07], [r * 1.05, r * 0.05], [r * 0.99, -r * 0.05]], n);
    b.on(bone, m).turned(f, &[[r, -r * 0.40], [r * 0.99, -r * 0.10], [r * 0.80, -r * 0.02], [r * 0.79, -r * 0.09], [r * 0.58, r * 0.02], [r * 0.57, -r * 0.05], [r * 0.35, r * 0.06], [r * 0.34, r * 0.], [r * 0.14, r * 0.10], [0., r * 0.11]], n);
}

/// A lamp let into the skin behind a clear cover: a dark box with fins, a band of light round it, lenses that stand in it.
pub fn tail_lamp(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, hole: &[Q], deep: f64, band: [f64; 2], eyes: &[(Q, f64, M)]) {
    let l = Lay { step: b.step(0.03), gap: 0., r: 0., deep: 0., ..Lay::default() };
    b.on(bone, M::Metal).panel(s, hole, &[], &Lay { out: -deep, ..l });
    // Its walls, from the box up to the cover.
    let o = walked(hole, l.step);
    let ring = |d: f64| -> Vec<P> { o.iter().map(|q| mad(s(*q), way(s, *q), -d)).collect() };
    let (a, z) = (ring(deep), ring(0.002));
    let (a, z) = if area(&o) > 0. { (z, a) } else { (a, z) };
    b.on(bone, M::Trim).loft(&[a, z], true, [false; 2]);
    let (outer, inner) = (drawn_in(s, hole, band[0]), drawn_in(s, hole, band[1]));
    b.on(bone, M::Red).panel(s, &outer, &[inner], &Lay { step: l.step * 0.7, r: 0.0025, deep: 0.012, out: -deep * 0.42, ..l });
    let (lo, hi) = hole.iter().fold((f64::MAX, f64::MIN), |a, q| (a.0.min(q[1]), a.1.max(q[1])));
    let core = drawn_in(s, hole, band[1] + 0.004);
    for i in 1..8 {
        let v = mix(lo, hi, i as f64 / 8.);
        let at = (0..core.len()).filter_map(|i| { let (a, c) = (core[i], core[(i + 1) % core.len()]); ((a[1] - v) * (c[1] - v) < 0.).then(|| a[0] + (c[0] - a[0]) * (v - a[1]) / (c[1] - a[1])) });
        let (u0, u1) = at.fold((f64::MAX, f64::MIN), |a, u| (a.0.min(u), a.1.max(u)));
        if u1 - u0 < 0.03 { continue }
        let line: Vec<P> = (0..=3).map(|k| { let q = [mix(u0, u1, k as f64 / 3.), v]; mad(s(q), way(s, q), -deep * 0.86) }).collect();
        b.on(bone, M::Metal).swept(&line, &|_| boxed(-0.0012, -0.006, 0.0012, 0.006, 0.0005), [0., 0., 1.], false);
    }
    for (q, r, m) in eyes { let w = way(s, *q); lens(b, bone, &Frame::along(mad(s(*q), w, -deep * 0.52), w, [0., 0., 1.]), *r, *m) }
    b.on(bone, M::Glass).panel(s, hole, &[], &Lay { step: l.step * 1.7, gap: 0.0015, r: 0.002, deep: 0.004, out: 0.0008, ..l });
}

const HATCH_R: f64 = 0.325;

pub fn hatch() -> Plan {
    let plan = vec![[0., -2.17], [0.36, -2.155], [0.64, -2.10], [0.815, -1.965], [0.885, -1.74], [0.905, -1.42], [0.895, -1.06], [0.89, -0.65], [0.892, -0.10], [0.897, 0.45], [0.905, 0.95], [0.912, 1.33], [0.895, 1.68], [0.84, 1.93], [0.67, 2.08], [0.36, 2.125], [0., 2.135]];
    let nose = vec![[0.13, 0.19], [0.035, 0.225], [0.005, 0.30], [0., 0.40], [0.012, 0.49], [0.030, 0.565], [0.052, 0.615], [0.085, 0.655], [0.135, 0.690], [0.20, 0.715]];
    let wing = vec![[0.10, 0.19], [0.035, 0.225], [0.02, 0.33], [0.012, 0.44], [0.005, 0.55], [0., 0.64], [0.004, 0.70], [0.022, 0.755], [0.062, 0.800], [0.125, 0.828]];
    let door = vec![[0.10, 0.19], [0.035, 0.225], [0.018, 0.32], [0.058, 0.41], [0.040, 0.56], [0.004, 0.735], [0.0, 0.795], [0.016, 0.840], [0.050, 0.893], [0.086, 0.932]];
    let hip = vec![[0.10, 0.20], [0.035, 0.235], [0.02, 0.33], [0.022, 0.43], [0.010, 0.57], [0., 0.74], [0.002, 0.815], [0.022, 0.870], [0.062, 0.928], [0.110, 0.975]];
    let tail = vec![[0.16, 0.24], [0.045, 0.28], [0.005, 0.38], [0., 0.50], [0.022, 0.585], [0.038, 0.68], [0.036, 0.79], [0.036, 0.90], [0.075, 0.975], [0.150, 1.018]];
    let cowl = vec![[0., -1.10, 0.915], [0.20, -1.095, 0.915], [0.38, -1.07, 0.914], [0.52, -1.03, 0.913], [0.63, -0.985, 0.912], [0.70, -0.935, 0.911], [0.745, -0.88, 0.912], [0.775, -0.80, 0.915], [0.80, -0.4, 0.92]];
    let foot = vec![[0., -1.08, 0.915], [0.36, -1.055, 0.915], [0.63, -0.975, 0.913], [0.765, -0.83, 0.915], [0.806, -0.55, 0.925], [0.812, -0.10, 0.937], [0.812, 0.45, 0.950], [0.806, 0.95, 0.966], [0.785, 1.42, 0.988], [0.725, 1.74, 1.008], [0.56, 1.915, 1.018], [0.30, 1.972, 1.020], [0., 1.985, 1.020]];
    let roof = vec![[0., -0.30, 1.405], [0.28, -0.285, 1.402], [0.475, -0.24, 1.392], [0.562, -0.13, 1.380], [0.588, 0.04, 1.386], [0.598, 0.28, 1.396], [0.597, 0.62, 1.396], [0.588, 0.98, 1.383], [0.565, 1.30, 1.362], [0.522, 1.52, 1.345], [0.41, 1.635, 1.338], [0.22, 1.675, 1.338], [0., 1.685, 1.338]];
    let ridge = [-0.10, -0.08, -0.02, 0.08, 0.20, 0.38, 0.62, 0.90, 1.14, 1.32, 1.44, 1.50, 1.52].iter().map(|y| [0., *y, 1.462 - 0.045 * ((y - 0.45) / 1.0f64).powi(2)]).collect();
    Plan { plan, cut: [nose, wing, door, hip, tail], at: [2, 5, 8, 11, 14], cowl, foot, roof, ridge, wheels: [[-1.33, HATCH_R], [1.31, HATCH_R]], r: HATCH_R * 1.13 }
}

/// Arch of a wheel as drawn from the side, from its front foot over the top to its back foot.
fn arch(y: f64, z: f64, r: f64, low: f64) -> Vec<Q> { let a = ((low - z) / r).clamp(-1., 1.).asin().to_degrees(); arc(y, z, r, 180. - a, a, 20) }

/// Bars across an opening, from side to side: lines of a surface, `inn` metres in.
#[allow(clippy::too_many_arguments)]
pub fn bars(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, x: [f64; 2], y: &[f64], inn: f64, h: f64, m: M) {
    // Broad ones are of few pieces, so that a sparser version still finds them straight.
    let few = h > 0.026;
    let n = if few { b.sides(8, 2) } else { b.sides(14, 2) };
    for y in y {
        let line: Vec<P> = (0..=n).map(|i| { let q = [mix(x[0], x[1], i as f64 / n as f64), *y]; mad(s(q), way(s, q), -inn) }).collect();
        b.on(bone, m).swept(&line, &|_| if few { vec![[-h * 1.3, -h * 0.5], [h * 1.3, -h * 0.5], [h * 1.1, h * 0.35], [0., h * 0.55], [-h * 1.1, h * 0.35]] } else { vec![[-h * 1.3, -h * 0.5], [h * 1.3, -h * 0.5], [h * 1.3, h * 0.1], [h * 0.6, h * 0.5], [-h * 0.6, h * 0.5], [-h * 1.3, h * 0.1]] }, [0., 0., 1.], false);
    }
}

/// A headlamp in an opening of the skin: a dark well, two lenses, a bright line, a clear cover.
fn headlamp(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, hole: &[Q], eyes: &[(Q, f64)], bright: &[Q]) {
    let l = b.lay(0.06);
    b.on(bone, M::Trim).panel(s, hole, &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.062, ..l });
    for (q, r) in eyes {
        let (p, w) = (s(*q), way(s, *q));
        // They look ahead more than the skin does.
        let w = unit(add(mul(w, 0.35), [0., -1., 0.]));
        bowl(b, bone, &Frame::along(mad(p, w, -0.040), w, [1., 0., 0.]), *r, M::Lamp);
    }
    // The day lamp: a row of even blocks in a channel, all within the cover.
    let flat = curve(&bright.iter().map(|q| [q[0], q[1], 0.]).collect::<Vec<_>>(), 12);
    let fine: Vec<P> = flat.iter().map(|q| mad(s([q[0], q[1]]), way(s, [q[0], q[1]]), -0.020)).collect();
    let far: Vec<f64> = fine.windows(2).scan(0., |k, w| { *k += len(sub(w[1], w[0])); Some(*k) }).collect();
    let all = far[far.len() - 1];
    // A place on it: where, and the way out there.
    let on = |t: f64| { let d = t * all; let i = far.iter().position(|w| *w >= d).unwrap_or(far.len() - 1); let a = if i == 0 { 0. } else { far[i - 1] }; let k = ((d - a) / (far[i] - a)).clamp(0., 1.); let q = lerp(flat[i], flat[i + 1], k); (lerp(fine[i], fine[i + 1], k), way(s, [q[0], q[1]])) };
    let run = |a: f64, z: f64, up: f64, n: usize| -> Vec<P> { (0..=n).map(|i| { let (p, w) = on(mix(a, z, i as f64 / n as f64)); mad(p, w, up) }).collect() };
    b.on(bone, M::Trim).swept(&run(0., 1., -0.004, 14), &|_| boxed(-0.0095, -0.004, 0.0095, 0.004, 0.002), [0., 0., 1.], false);
    let k = (all / 0.036).round().max(3.) as usize;
    for i in 0..k { b.on(bone, M::Lamp).swept(&run((i as f64 + 0.06) / k as f64, (i as f64 + 0.94) / k as f64, 0.002, 2), &|_| boxed(-0.0062, -0.004, 0.0062, 0.004, 0.0022), [0., 0., 1.], false) }
    b.on(bone, M::Glass).panel(s, hole, &[], &Lay { gap: 0.002, r: 0.002, deep: 0.004, out: 0.001, ..l });
}

/// A door: its skin, the frame round its glass, the glass, a handle over a hollow at a height between two places.
#[allow(clippy::too_many_arguments)]
fn door(b: &mut Rig, body: &Body, n: &str, skin: &[Q], frame: &[Q], win: &[Q], y: [f64; 2], z: f64, l: &Lay, lf: &Lay) {
    let (hull, house) = (|q: Q| body.hull(q), |q: Q| body.house(q));
    b.on(n, M::Paint).panel(&hull, skin, &[], l);
    b.on(n, M::Trim).panel(&house, frame, std::slice::from_ref(&win.to_vec()), lf);
    glaze(b, n, &house, win, 0.012, 0.16);
    // Inside: a card over the metal, a rest for the arm with a cloth pad over it, the handle, a speaker.
    let within = |y: f64, z: f64, o: f64| { let q = body.side(y, z); mad(hull(q), way(&hull, q), -o) };
    b.on(n, M::Cabin).panel(&hull, skin, &[], &Lay { gap: 0.022, r: 0.004, deep: 0.020, out: 0.056, flip: true, back: false, ..*l });
    let along = |from: f64, to: f64, z: f64, o: f64| -> Vec<P> { (0..=6).map(|i| { let t = i as f64 / 6.; within(mix(y[0] - from, y[0] - to, t), z, o - 0.030 * (2. * t - 1.0f64).abs().powi(6)) }).collect() };
    b.on(n, M::Cabin).swept(&along(0.56, 0.08, z - 0.150, 0.092), &|_| boxed(-0.032, -0.030, 0.032, 0.030, 0.012), [0., 0., 1.], false);
    b.on(n, M::Seat).swept(&along(0.54, 0.10, z - 0.060, 0.064), &|_| boxed(-0.012, -0.036, 0.012, 0.036, 0.010), [0., 0., 1.], false);
    b.on(n, M::Metal).swept(&along(0.44, 0.33, z - 0.012, 0.080), &|_| boxed(-0.005, -0.009, 0.005, 0.009, 0.003), [0., 0., 1.], false);
    let (o, w) = { let q = body.side(y[0] - 0.46, z - 0.36); (within(y[0] - 0.46, z - 0.36, 0.058), mul(way(&hull, q), -1.)) };
    let f = Frame::along(o, w, [0., 1., 0.]);
    b.on(n, M::Trim).turned(&f, &[[0.082, 0.], [0.080, 0.007], [0.072, 0.008], [0.066, 0.003], [0.030, 0.002], [0., 0.004]], 20);
    // Along its edge the rubber it shuts on; hinges and a strap in front, the lock behind.
    let seal: Vec<P> = walked(&drawn_in(&hull, skin, 0.016), 0.06).iter().map(|q| mad(hull(*q), way(&hull, *q), -0.036)).collect();
    b.on(n, M::Rubber).swept(&seal, &|_| disc(0., 0., 0.0075, 6), [0., 0., 1.], true);
    let edge = skin.iter().map(|q| q[0]).fold(f64::MAX, f64::min);
    for dz in [-0.10, -0.36] {
        let q = [edge + 0.022, body.side(y[0] - 0.7, z + dz)[1]];
        let f = Frame::along(mad(hull(q), way(&hull, q), -0.032), way(&hull, q), [0., 1., 0.]);
        b.on(n, M::Steel).block(&f, [-0.012, -0.028, -0.022], [0.045, 0.028, 0.004], 0.004);
        b.on("chassis", M::Steel).rod(f.of([-0.018, -0.032, -0.010]), f.of([-0.018, 0.032, -0.010]), 0.009, 10);
        for d in [-0.015, 0.015] { b.on(n, M::Metal).stud(f.of([0.028, d, -0.022]), mul(f.z, -1.), 0.0075, 6) }
    }
    let q = [edge + 0.05, body.side(y[0] - 0.7, z - 0.23)[1]];
    let f = Frame::along(mad(hull(q), way(&hull, q), -0.050), way(&hull, q), [0., 1., 0.]);
    b.on(n, M::Trim).block(&f, [-0.05, -0.009, -0.004], [0.09, 0.009, 0.003], 0.002);
    let q = body.side(y[1] + 0.045, z - 0.055);
    let f = Frame::along(mad(hull(q), way(&hull, q), -0.034), way(&hull, q), [0., 1., 0.]);
    b.on(n, M::Metal).block(&f, [-0.020, -0.045, -0.020], [0.012, 0.045, 0.006], 0.004);
    b.on(n, M::Trim).block(&f, [0.004, -0.012, -0.024], [0.014, 0.014, 0.0], 0.002);
    let (p, q) = (body.side(y[0] - 0.075, z), body.side(y[1], z + 0.003));
    let at = |t: f64, o: f64| { let q = [mix(p[0], q[0], t), mix(p[1], q[1], t)]; mad(hull(q), way(&hull, q), o) };
    b.on(n, M::Trim).panel(&hull, &boxed(p[0] - 0.012, p[1] - 0.017, q[0] + 0.012, q[1] + 0.013, 0.012), &[], &Lay { gap: 0., r: 0.001, deep: 0.001, out: 0.0012, back: false, ..*l });
    b.on(n, M::Paint).swept(&[at(0., 0.002), at(0.04, 0.022), at(0.14, 0.030), at(0.5, 0.034), at(0.86, 0.030), at(0.96, 0.022), at(1., 0.002)], &|_| boxed(-0.0085, -0.012, 0.0085, 0.012, 0.006), [0., 0., 1.], false);
}

/// What stands round the side glass: over each door it is open down to the skin, so nothing of it stays across one that opens.
fn pillars(b: &mut Rig, s: &dyn Fn(Q) -> P, cage: &[Q], open: [&Vec<Q>; 2], l: &Lay) {
    let (foot, end) = (cage[0][1], cage[1]);
    let mut o = vec![cage[0]];
    for (i, w) in open.into_iter().enumerate() {
        let n = w.len();
        let low = w.iter().map(|q| q[1]).fold(f64::MAX, f64::min);
        let ends = |k: f64| (0..n).filter(|i| w[*i][1] < low + 0.03).min_by(|i, j| (w[*i][0] * k).total_cmp(&(w[*j][0] * k))).expect("a corner");
        let (a, z) = (ends(1.), ends(-1.));
        let walk = |d: usize| -> Vec<Q> { let mut i = a; let mut r = vec![w[a]]; while i != z { i = (i + d) % n; r.push(w[i]) } r };
        let high = |r: &[Q]| r.iter().map(|q| q[1]).fold(f64::MIN, f64::max);
        let (r, t) = (walk(1), walk(n - 1));
        let over = if high(&r) > high(&t) { r } else { t };
        // Between the two windows it stops at the roof: the black post stands there.
        let tall = high(&over) - 0.05;
        if i == 0 { o.push([over[0][0], foot]) }
        let (first, last) = (over.iter().position(|q| q[1] > tall).unwrap_or(0), over.iter().rposition(|q| q[1] > tall).unwrap_or(over.len() - 1));
        o.extend(&over[if i == 0 { 0 } else { first }..if i == 0 { last + 1 } else { over.len() }]);
        if i == 1 { o.push([over[over.len() - 1][0], foot]) }
    }
    o.push(end);
    o.extend(&cage[2..]);
    let o = dedup(o);
    b.on("chassis", M::Paint).panel(s, &o, &[], l);
    b.on("chassis", M::Cabin).panel(s, &o, &[], &Lay { gap: 0.003, r: 0., deep: 0., out: 0.030, flip: true, back: false, ..*l });
    let rim: Vec<Vec<P>> = open.iter().map(|o| walked(o, 0.03).into_iter().map(s).collect()).collect();
    // The post between the doors, from the sill to the roof, behind both.
    let y = rim[1].iter().map(|p| p[1]).fold(f64::MAX, f64::min);
    let top = rim[1].iter().filter(|p| p[1] < y + 0.03).max_by(|a, b| a[2].total_cmp(&b[2])).copied().expect("a corner");
    let foot = rim[1].iter().filter(|p| p[1] < y + 0.03).min_by(|a, b| a[2].total_cmp(&b[2])).copied().expect("a corner");
    let line = curve(&[[foot[0] - 0.045, y, foot[2] - 0.56], [foot[0] - 0.020, y, foot[2] - 0.28], [foot[0] - 0.040, y, foot[2] + 0.02], [(foot[0] + top[0]) / 2. - 0.040, y, (foot[2] + top[2]) / 2.], [top[0] - 0.060, y, top[2] - 0.02]], 4);
    b.on("chassis", M::Cabin).swept(&line, &|t| { let w = mix(0.085, 0.050, t); round(&[(-w, -0.028, 0.012), (w, -0.028, 0.012), (w, 0.022, 0.012), (-w, 0.022, 0.012)], 2) }, [1., 0., 0.], false);
}

/// The rubber that wipes the glass, along the top edge of the skin from one place to another.
fn wiped(b: &mut Rig, body: &Body, n: &str, u: [f64; 2], belt: f64) {
    rubber(b, body, n, &|t| [mix(u[0] + 0.004, u[1] - 0.004, t), belt - 0.001]);
}
fn rubber(b: &mut Rig, body: &Body, n: &str, along: &dyn Fn(f64) -> Q) {
    let m = b.sides(10, 1);
    let line: Vec<P> = (0..=m).map(|i| add(body.hull(along(i as f64 / m as f64)), [0., 0., 0.001])).collect();
    b.on(n, M::Trim).swept(&line, &|_| vec![[-0.001, -0.006], [0.036, -0.004], [0.036, 0.006], [0.010, 0.010], [-0.001, 0.004]], [0., 0., 1.], false);
}

/// A dark hollow over a wheel, to the left.
fn liner(b: &mut Rig, y: f64, z: f64, r: f64, x: [f64; 2]) {
    let s = b.on("chassis", M::Trim);
    let l: Vec<Q> = arc(y, z, r, -12., 192., 18);
    s.loft(&[l.iter().map(|q| [x[0], q[0], q[1]]).collect(), l.iter().map(|q| [x[1], q[0], q[1]]).collect()], false, [false; 2]);
    s.slab(&Frame { o: [x[0] - 0.01, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &l, 0., 0.012, 0.);
}

/// What closes a gap between two sheets from behind.
fn seam(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, l: &[Q]) {
    let l: Vec<P> = l.windows(2).flat_map(|w| [w[0], lerp2(w[0], w[1], 0.5)]).chain(l.last().copied()).map(|q| mad(s(q), way(s, q), -0.0085)).collect();
    let mid = l[l.len() / 2];
    let up = if mid[1] < -1.0 && mid[2] > 0.72 { [0., 0., 1.] } else if mid[1] > 1.9 { [0., 1., 0.] } else { [1., 0., 0.] };
    b.on(bone, M::Trim).swept(&l, &|_| vec![[-0.005, -0.001], [0.005, -0.001], [0.005, 0.001], [-0.005, 0.001]], up, false);
}

/// Where a door's skin, its line drawn from the side, meets a height of the skin.
struct Edge<'a> { body: &'a Body, step: f64 }
impl Edge<'_> {
    fn along(&self, l: &[Q]) -> Vec<Q> { (0..l.len() - 1).flat_map(|i| { let d = (l[i + 1][0] - l[i][0]).hypot(l[i + 1][1] - l[i][1]); let n = (d / self.step).ceil().max(1.) as usize; (0..n + (i + 2 == l.len()) as usize).map(move |k| { let t = k as f64 / n as f64; [mix(l[i][0], l[i + 1][0], t), mix(l[i][1], l[i + 1][1], t)] }) }).map(|q| self.body.side(q[0], q[1])).collect() }
}

pub fn hatchback(b: &mut Rig) {
    let p = hatch();
    let body = Body::new(&p);
    let (hull, house) = (|q: Q| body.hull(q), |q: Q| body.house(q));
    let (yf, yr, r) = (p.wheels[0][0], p.wheels[1][0], p.r);
    b.bone("chassis", "root", [0., 0., 0.42], [0., 0., 1.]);
    let c = "chassis";
    let panel = b.lay(0.075);
    let (low, sill, belt) = (0.225, 0.305, body.side.row(9.));
    let whole = body.side.long();
    let e = Edge { body: &body, step: 0.10 };
    let up = |mut l: Vec<Q>| { let q = l[l.len() - 1]; l.push([q[0], belt]); l };
    let back = |l: &[Q]| l.iter().rev().copied().collect::<Vec<Q>>();
    let flip = |l: &[Q]| l.iter().rev().map(|q| [-q[0], q[1]]).collect::<Vec<Q>>();
    let round_back = |l: &[Q]| l.iter().rev().map(|q| [2. * whole - q[0], q[1]]).collect::<Vec<Q>>();
    // ---- the lines the panels share
    let hood = [[0.650, -1.80], [0.700, -1.60], [0.722, -1.35], [0.735, -1.10], [0.722, -0.965]];
    // One sweep from the middle round the corner to the back of it, not straight pieces.
    let sweep: Vec<Q> = { let l: Vec<P> = [[-0.30, -1.990], [0., -2.015], [0.30, -1.990], [0.52, -1.915]].iter().chain(&hood).map(|q| [q[0], q[1], 0.]).collect(); curve(&l, 5)[5..].iter().map(|p| [p[0], p[1]]).collect() };
    let (nose, hood) = (sweep[..15].to_vec(), sweep[15..].to_vec());
    let lid_front: Vec<Q> = nose.iter().chain(&hood[..1]).map(|q| body.over(q[0], q[1])).collect();
    let lid_side: Vec<Q> = hood.iter().map(|q| body.over(q[0], q[1])).collect();
    let fa = arch(yf, HATCH_R, r, low);
    let ra = arch(yr, HATCH_R, r, low);
    let cut = |a: &[Q], from: f64, to: f64| -> Vec<Q> { a.iter().filter(|q| q[0] > from && q[0] < to).map(|q| body.side(q[0], q[1])).collect() };
    // A panel line is one sweep, not straight pieces.
    let fair = |l: &[Q]| -> Vec<Q> { curve(&l.iter().map(|q| [q[0], q[1], 0.]).collect::<Vec<P>>(), 4).iter().map(|p| [p[0], p[1]]).collect() };
    let split_f = [yf - 0.3225, 0.50];
    let behind_lamp = e.along(&fair(&[[-1.790, 0.735], [-1.776, 0.66], [-1.735, 0.565], split_f]));
    let df = [[-0.930, sill], [-0.905, 0.45], [-0.878, 0.70], [-0.866, 0.87]];
    let dm = [[0.105, sill], [0.112, 0.52], [0.108, 0.80], [0.104, 0.90]];
    let dr = [[0.880, sill], [0.888, 0.42], [0.925, 0.56], [0.995, 0.70], [1.035, 0.82], [1.045, 0.925]];
    let (fl, ml, rl) = (up(e.along(&fair(&df))), up(e.along(&fair(&dm))), up(e.along(&fair(&dr))));
    let split_r = [yr + 0.3225, 0.50];
    let gate = [body.tail(0.665, 0.625)[0], body.tail(0.70, 0.80)[0], body.tail(0.665, 0.95)[0]];
    let bump_r: Vec<Q> = [e.along(&fair(&[split_r, [1.76, 0.555], [1.86, 0.590]])), vec![[mix(body.side(1.86, 0.59)[0], gate[0], 0.5), body.side(1.93, 0.60)[1]], [gate[0], body.tail(0.665, 0.612)[1]]]].concat();
    // ---- bonnet, on a bone at its back edge
    b.bone("bonnet", c, [0., -0.92, 0.90], [1., 0., 0.]);
    let mut o: Vec<Q> = nose[1..].iter().chain(&hood).copied().collect();
    let half = o.clone();
    o.extend([[0.50, -1.050], [0.25, -1.100], [0., -1.112], [-0.25, -1.100], [-0.50, -1.050]]);
    o.extend(half.iter().rev().map(|q| [-q[0], q[1]]));
    o.push(nose[0]);
    b.on("bonnet", M::Paint).panel(&|q| body.lid(q), &o, &[], &Lay { deep: 0.022, back: true, ..panel });
    // Its frame underneath: a sheet with openings between its beams, a hinge on each side, the catch.
    let under_ = drawn_in(&|q| body.lid(q), &o, 0.045);
    let hole = |a: Q, z: Q| round(&[(a[0], a[1], 0.04), (z[0], a[1], 0.04), (z[0], z[1], 0.04), (a[0], z[1], 0.04)], 3);
    b.on("bonnet", M::Paint).panel(&|q| body.lid(q), &under_, &[hole([-0.50, -1.80], [-0.05, -1.50]), hole([0.05, -1.80], [0.50, -1.50]), hole([-0.60, -1.42], [-0.05, -1.17]), hole([0.05, -1.42], [0.60, -1.17])], &Lay { gap: 0., r: 0.006, deep: 0.012, out: 0.034, flip: true, back: false, ..panel });
    b.on("bonnet", M::Steel).block(&Frame::at(add(body.lid([0., -2.015 + 0.07]), [0., 0., -0.045])), [-0.035, -0.02, -0.03], [0.035, 0.02, 0.01], 0.006);
    // ---- front bumper
    let lamp = round(&[(body.nose(0.40, 0.585)[0], body.nose(0.40, 0.585)[1], 0.012), (body.nose(0.60, 0.560)[0], body.nose(0.60, 0.560)[1], 0.02), (body.side(-1.835, 0.640)[0], body.side(-1.835, 0.640)[1], 0.02), (body.side(-1.83, 0.690)[0], body.side(-1.83, 0.690)[1], 0.015), (body.nose(0.62, 0.690)[0], body.nose(0.62, 0.680)[1], 0.03), (body.nose(0.40, 0.640)[0], body.nose(0.40, 0.640)[1], 0.012)], 3);
    let row = |z: f64| body.nose(0.2, z)[1];
    let mouth_ = round(&[(-0.52, row(0.262), 0.03), (0.52, row(0.262), 0.03), (0.44, row(0.418), 0.03), (-0.44, row(0.418), 0.03)], 3);
    let slot = round(&[(-0.375, row(0.592), 0.008), (0.375, row(0.592), 0.008), (0.375, row(0.636), 0.008), (-0.375, row(0.636), 0.008)], 2);
    let fog = round(&[(0.66, row(0.285), 0.02), (0.86, row(0.300), 0.02), (0.90, row(0.455), 0.02), (0.72, row(0.420), 0.02)], 3);
    let bottom = body.side.row(0.6);
    let mut o: Vec<Q> = vec![[0., bottom]];
    let foot = body.side(fa[0][0], low + 0.01);
    o.extend([[foot[0] * 0.5, bottom], [foot[0], bottom]]);
    o.extend(cut(&fa, -9., split_f[0]));
    o.extend(back(&behind_lamp));
    o.extend(back(&lid_front));
    let o = dedup([o[1..].to_vec(), flip(&o[1..o.len() - 1])].concat());
    b.on(c, M::Paint).panel(&hull, &o, &[mouth_.clone(), slot.clone(), lamp.clone(), flip(&lamp), fog.clone(), flip(&fog)], &panel);
    let well = Lay { gap: 0., r: 0., deep: 0., out: -0.055, ..panel };
    for h in [&mouth_, &slot] { b.on(c, M::Trim).panel(&hull, h, &[], &well) }
    bars(b, c, &hull, [-0.47, 0.47], &[row(0.300), row(0.340), row(0.380)], 0.020, 0.012, M::Trim);
    bars(b, c, &hull, [-0.37, 0.37], &[row(0.603), row(0.625)], 0.014, 0.0075, M::Metal);
    let bright: Vec<Q> = [(0.425, 0.619), (0.50, 0.638), (0.60, 0.655)].iter().map(|q| body.nose(q.0, q.1)).chain([body.side(-1.90, 0.665), body.side(-1.852, 0.661)]).collect();
    b.pair(|b| {
        headlamp(b, c, &hull, &lamp, &[(body.nose(0.505, 0.598), 0.026), (body.nose(0.60, 0.602), 0.029)], &bright);
        b.on(c, M::Trim).panel(&hull, &fog, &[], &well);
        let q = [0.80, row(0.375)];
        bowl(b, c, &Frame::along(mad(hull(q), way(&hull, q), -0.030), [0.2, -1., 0.], [1., 0., 0.]), 0.034, M::Lamp);
        bars(b, c, &hull, [0.705, 0.865], &[row(0.312)], 0.02, 0.010, M::Trim);
    });
    // A lip of black under it.
    b.on(c, M::Trim).panel(&hull, &boxed(-foot[0] + 0.01, 0.004, foot[0] - 0.01, bottom, 0.004), &[], &panel);
    // ---- wings, doors, quarters, sills
    let mut wing = back(&lid_side);
    wing.extend(&behind_lamp);
    wing.extend(cut(&fa, split_f[0], 9.));
    wing.push(body.side(-0.945, low));
    wing.extend(&fl);
    let wing = dedup(wing);
    let step = body.side.row(0.6);
    let sill_ = dedup([vec![[body.side(-0.945, low)[0], step], [body.side(ra[0][0], low)[0], step]], e.along(&[[ra[0][0] + 0.004, low + 0.03], [ra[0][0] + 0.003, sill]]), back(&e.along(&[[-0.935, sill], [0., sill], [0.90, sill]]))].concat());
    let front_door = dedup([fl.clone(), back(&ml), back(&e.along(&[df[0], [-0.4, sill], dm[0]]))[1..].to_vec()].concat());
    let rear_door = dedup([ml.clone(), back(&rl), back(&e.along(&[dm[0], [0.5, sill], dr[0]]))[1..].to_vec()].concat());
    let quarter = dedup([rl.clone(), vec![[gate[2], belt], [gate[1], body.side.row(6.)], [gate[0], bump_r[bump_r.len() - 1][1]]], back(&bump_r), back(&cut(&ra, -9., split_r[0])), vec![body.side(0.955, sill)]].concat());
    let tl = round(&[(gate[1] - 0.012, body.side.row(5.35), 0.01), (gate[1] - 0.012, body.side.row(7.1), 0.012), (body.side(1.83, 0.905)[0], body.side(1.83, 0.905)[1], 0.03), (body.side(1.80, 0.84)[0], body.side(1.80, 0.84)[1], 0.03)], 3);
    let cap = body.side(1.62, 0.79);
    let doors = Lay { deep: 0.030, back: true, ..panel };
    // Frames round the glass, each a part of its door.
    let g = |y: f64, z: f64| body.pane(y, z);
    let g0 = body.glass.row(0.02);
    let post = |y: f64| [g(y, 0.97)[0], g0];
    // Between the doors it runs straight down, as one sees it from beside.
    let down = |y: f64| -> Vec<Q> { let (a, b) = (g(y, 1.15), g(y, 1.03)); vec![g(y - 0.002, 1.30), g(y, 1.22), a, g(y, 1.09), b, [a[0] + (b[0] - a[0]) * (g0 - a[1]) / (b[1] - a[1]), g0]] };
    let ff: Vec<Q> = dedup([vec![post(-0.735), g(-0.60, 1.035), g(-0.38, 1.185), g(-0.16, 1.312), g(-0.02, 1.352), g(0.106, 1.363)], down(0.112)].concat());
    let bow = |a: Q, m: Q, z: Q| (0..6).map(move |i| { let t = i as f64 / 5.; lerp2(lerp2(a, m, t), lerp2(m, z, t), t) });
    let rf: Vec<Q> = dedup([down(0.112).into_iter().rev().collect(), vec![g(0.106, 1.363), g(0.45, 1.368)], bow([0.76, 1.354], [1.05, 1.328], [1.165, 1.180]).chain(bow([1.165, 1.180], [1.235, 1.075], [1.125, 0.985])).map(|q| g(q[0], q[1])).collect(), vec![post(1.045)]].concat());
    let lay_f = Lay { deep: 0.022, back: true, ..b.lay(0.10) };
    let soft = |o: Vec<Q>, r: f64| round(&o.iter().map(|q| (q[0], q[1], r)).collect::<Vec<_>>(), 5);
    let (wf, wr) = (soft(drawn_in(&house, &ff, 0.027), 0.035), soft(drawn_in(&house, &rf, 0.027), 0.055));
    let cage = dedup([vec![[body.glass.col(2.62), g0], [body.glass.col(9.42), g0]], (0..=10).map(|i| [body.glass.col(mix(9.42, 2.50, i as f64 / 10.)), body.glass.row(4.35)]).collect()].concat());
    b.pair(|b| {
        b.on(c, M::Paint).panel(&hull, &wing, &[], &panel);
        b.on(c, M::Amber).panel(&hull, &boxed_at(&body.side(-0.990, 0.715), 0.045, 0.008), &[], &Lay { gap: 0., out: 0.0045, deep: 0.006, ..panel });
        b.on(c, M::Trim).panel(&hull, &sill_, &[], &panel);
        b.on(c, M::Paint).panel(&hull, &quarter, &[tl.clone(), disc(cap[0], cap[1], 0.075, 40)], &panel);
        b.on(c, M::Paint).panel(&hull, &disc(cap[0], cap[1], 0.075, 40), &[], &Lay { step: 0.03, ..panel });
        // In every gap a dark seal, so that the line is as dark from end to end.
        let under_ = e.along(&[[-0.930, sill], [0., sill], [0.880, sill]]);
        let edge_ = [[gate[0], bump_r[bump_r.len() - 1][1]], [gate[1], body.side.row(6.)], [gate[2], belt]];
        for l in [&fl[..], &ml, &rl, &under_, &behind_lamp, &bump_r, &edge_, &lid_side] { seam(b, c, &hull, l) }
        // Carpet on the boot's side inside it, a net pocket on it.
        b.on(c, M::Cabin).panel(&hull, &quarter, &[], &Lay { gap: 0.004, r: 0., deep: 0., out: 0.040, flip: true, back: false, ..panel });
        // Behind a clear cover a band of light, in it the brake, the turn and the reversing lamp.
        let (lo, hi) = tl.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(a, z), q| ([a[0].min(q[0]), a[1].min(q[1])], [z[0].max(q[0]), z[1].max(q[1])]));
        let eye = |u: f64, v: f64| [mix(lo[0], hi[0], u), mix(lo[1], hi[1], v)];
        tail_lamp(b, c, &hull, &tl, 0.045, [0.010, 0.021], &[(eye(0.70, 0.64), 0.037, M::Red), (eye(0.36, 0.63), 0.024, M::Amber), (eye(0.77, 0.24), 0.021, M::Plate)]);
        // The rubber that the tailgate shuts on.
        let shut: Vec<P> = (0..=10).map(|i| { let q = [body.glass.col(mix(9.44, 9.46, i as f64 / 10.)), mix(g0, body.glass.row(4.3), i as f64 / 10.)]; mad(house(q), way(&house, q), -0.012) }).collect();
        b.on(c, M::Rubber).swept(&shut, &|_| vec![[-0.03, -0.006], [0.03, -0.006], [0.03, 0.006], [-0.03, 0.006]], [1., 0., 0.], false);
        pillars(b, &house, &cage, [&ff, &rf], &b_lay(0.09, panel));
        b.bone("door_front_l", c, [0.86, -0.89, 0.60], [0., 0., 1.]);
        b.bone("door_rear_l", c, [0.86, 0.13, 0.60], [0., 0., 1.]);
        for (n, skin, frame, win, y) in [("door_front_l", &front_door, &ff, &wf, [-0.02, 0.040]), ("door_rear_l", &rear_door, &rf, &wr, [0.84, 0.905])] {
            door(b, &body, n, skin, frame, win, y, 0.810, &doors, &lay_f);
        }
        // Behind the glass a dark vent let into the pillar, its blades set back to front.
        let vent_: [Q; 4] = [[1.292, 0.992], [1.500, 0.992], [1.395, 1.170], [1.272, 1.182]];
        let o = round(&vent_.map(|q| { let q = g(q[0], q[1]); (q[0], q[1], 0.018) }), 4);
        b.on(c, M::Trim).panel(&house, &o, &[], &Lay { gap: 0., r: 0.004, deep: 0.010, out: 0.0035, ..panel });
        for i in 0..5 {
            let t = (i as f64 + 0.8) / 5.6;
            let (p, q) = (lerp2(vent_[0], vent_[3], t), lerp2(vent_[1], vent_[2], t));
            let l: Vec<P> = (0..=6).map(|k| { let q = lerp2(p, q, mix(0.08, 0.92, k as f64 / 6.)); let q = g(q[0], q[1]); mad(house(q), way(&house, q), 0.0035) }).collect();
            b.on(c, M::Trim).swept(&l, &|_| vec![[-0.012, -0.002], [0.010, -0.002], [0.010, 0.009], [0.006, 0.010]], [0., 0., 1.], false);
        }
        // A bar parts the fixed pane behind from the one that goes down.
        let bar: Vec<P> = (0..=6).map(|i| { let q = lerp2(g(0.905, 0.925), g(0.880, 1.335), i as f64 / 6.); mad(house(q), way(&house, q), 0.0015) }).collect();
        b.on("door_rear_l", M::Trim).swept(&bar, &|_| boxed(-0.012, -0.007, 0.012, 0.004, 0.003), [1., 0., 0.], false);
        let top = |l: &[Q]| l[l.len() - 1][0];
        wiped(b, &body, "door_front_l", [top(&fl), top(&ml)], belt);
        wiped(b, &body, "door_rear_l", [top(&ml), top(&rl)], belt);
        wiped(b, &body, c, [top(&rl), gate[2]], belt);
        rubber(b, &body, c, &|t| { let (a, z) = (wing[0], wing[wing.len() - 1]); [mix(a[0], z[0], 0.04 + 0.95 * t), mix(a[1], z[1], 0.04 + 0.95 * t)] });
        mirror(b, "door_front_l", house(g(-0.60, 0.985)), 1.05, M::Paint);
    });
    // ---- roof, windscreen
    let rim: Vec<Q> = (0..=36).map(|i| { let p = house([body.glass.col(i as f64 / 3.), body.glass.row(4.35)]); [p[0], p[1]] }).collect();
    let roof: Vec<Q> = dedup(rim.iter().copied().chain(rim.iter().rev().filter(|q| q[0] > 0.01).map(|q| [-q[0], q[1]])).collect());
    let l = Lay { deep: 0.03, back: true, ..b.lay(0.13) };
    b.on(c, M::Paint).panel(&|q| body.top(q), &roof, &[], &l);
    b.on(c, M::Cabin).panel(&|q| body.top(q), &roof, &[], &Lay { gap: 0.02, r: 0., deep: 0., out: 0.034, flip: true, back: false, ..l });
    let (sa, st) = (body.glass.col(2.60), body.glass.col(2.48));
    let (b0, b1) = (body.glass.row(0.05), body.glass.row(4.33));
    let screen = round(&[(-sa, b0, 0.03), (sa, b0, 0.03), (st, b1, 0.05), (-st, b1, 0.05)], 4);
    glaze(b, c, &house, &screen, 0.030, 0.15);
    super::truck::wipers(b, c, &house, &[(-0.04, 0.34), (0.56, 0.34)], b0 + 0.012, 0.46);
    // ---- tailgate, on a bone at the roof's back edge
    b.bone("tailgate", c, [0., 1.60, 1.36], [1., 0., 0.]);
    let hw = body.glass.long();
    let up_g = round(&[(body.glass.col(9.45), g0, 0.01), (2. * hw - body.glass.col(9.45), g0, 0.01), (2. * hw - body.glass.col(9.45), b1, 0.02), (body.glass.col(9.45), b1, 0.02)], 2);
    let (lo, hi) = (body.glass.col(9.45), 2. * hw - body.glass.col(9.45));
    let win = round(&drawn_in(&house, &[[lo, g0], [hi, g0], [hi, b1], [lo, b1]], 0.055).iter().map(|q| (q[0], q[1], 0.035)).collect::<Vec<_>>(), 4);
    let l = Lay { deep: 0.025, back: true, ..b.lay(0.10) };
    b.on("tailgate", M::Paint).panel(&house, &up_g, std::slice::from_ref(&win), &l);
    glaze(b, "tailgate", &house, &win, 0.014, 0.16);
    let t = [[gate[0], bump_r[bump_r.len() - 1][1]], [gate[1], body.side.row(6.)], [gate[2], belt]];
    let lower = dedup([vec![t[0], [whole, t[0][1]]], round_back(&t)[..].iter().rev().copied().collect::<Vec<_>>(), back(&t)[..].to_vec()].concat());
    let bar = [body.side.row(5.75), body.side.row(6.75)];
    let strip = boxed(gate[1] + 0.012, bar[0], 2. * whole - gate[1] - 0.012, bar[1], 0.01);
    b.on("tailgate", M::Paint).panel(&hull, &lower, std::slice::from_ref(&strip), &doors);
    b.on("tailgate", M::Trim).panel(&hull, &strip, &[], &Lay { gap: 0.001, deep: 0.02, out: -0.004, ..panel });
    let mid = (bar[0] + bar[1]) / 2.;
    b.on("tailgate", M::Red).panel(&hull, &boxed(strip[0][0].min(gate[1] + 0.02), mid - 0.009, 2. * whole - gate[1] - 0.02, mid + 0.009, 0.004), &[], &Lay { gap: 0., r: 0.002, deep: 0.004, out: 0.001, ..panel });
    // Inside it is lined, with a handle to pull it down by and the lock; two gas springs hold it up.
    b.on("tailgate", M::Cabin).panel(&hull, &lower, &[], &Lay { gap: 0.022, r: 0.004, deep: 0.006, out: 0.042, flip: true, back: false, ..panel });
    b.on("tailgate", M::Cabin).panel(&house, &up_g, std::slice::from_ref(&win), &Lay { gap: 0.012, r: 0.003, deep: 0.004, out: 0.028, flip: true, back: false, ..l });
    {
        let q = [whole, body.side.row(5.1)];
        let f = Frame::along(mad(hull(q), way(&hull, q), -0.052), mul(way(&hull, q), -1.), [1., 0., 0.]);
        b.on("tailgate", M::Trim).slab(&f.move_([0.30, 0.04, 0.]), &boxed(-0.070, -0.018, 0.070, 0.018, 0.010), 0., 0.010, 0.004);
        b.on("tailgate", M::Steel).block(&f.move_([0., -0.075, 0.]), [-0.035, -0.025, -0.01], [0.035, 0.025, 0.014], 0.004);
        let q = [body.glass.col(9.45) + 0.030, mix(g0, b1, 0.66)];
        let to = mad(house(q), way(&house, q), -0.062);
        for (s, tag) in [(1., "l"), (-1., "r")] { ram(b, c, "tailgate", tag, [s * (to[0] - 0.020), to[1] + 0.020, to[2] - 0.330], [s * (to[0] - 0.020), to[1], to[2]], 0.0095) }
    }
    // A lip over its glass.
    let n = b.sides(14, 2);
    let sp: Vec<P> = (0..=n).map(|i| { let q = [mix(body.glass.col(9.7), 2. * hw - body.glass.col(9.7), i as f64 / n as f64), body.glass.row(4.30)]; add(house(q), [0., 0.045, 0.006]) }).collect();
    b.on("tailgate", M::Paint).swept(&sp, &|t| { let k = 0.55 + 0.45 * (1. - (2. * t - 1.).powi(8)); vec![[-0.075 * k, -0.004], [0.070 * k, -0.020], [0.085 * k, -0.012], [0.080 * k, 0.001], [-0.02 * k, 0.012], [-0.080 * k, 0.006]] }, [0., 0., 1.], false);
    // ---- back bumper
    let foot = body.side(ra[ra.len() - 1][0], low + 0.01);
    let mut o = [[whole, bottom], [mix(foot[0], whole, 0.5), bottom], [foot[0], bottom]];
    o.reverse();
    let mut h = back(&cut(&ra, split_r[0], 9.));
    h.extend(&bump_r);
    let mut all = back(&h);
    all.push([foot[0], bottom]);
    all.extend(&o[1..]);
    let all = dedup([all.clone(), round_back(&all)[1..].to_vec()].concat());
    let lower_r = round(&[(body.tail(0.62, 0.35)[0], body.side.row(1.2), 0.02), (2. * whole - body.tail(0.62, 0.35)[0], body.side.row(1.2), 0.02), (2. * whole - body.tail(0.52, 0.42)[0], body.side.row(2.35), 0.03), (body.tail(0.52, 0.42)[0], body.side.row(2.35), 0.03)], 3);
    b.on(c, M::Paint).panel(&hull, &all, std::slice::from_ref(&lower_r), &panel);
    b.on(c, M::Trim).panel(&hull, &lower_r, &[], &Lay { gap: 0.001, out: -0.012, deep: 0.01, ..panel });
    b.on(c, M::Trim).panel(&hull, &boxed(foot[0] + 0.01, 0.004, 2. * whole - foot[0] - 0.01, bottom, 0.004), &[], &panel);
    b.pair(|b| {
        let q = [body.tail(0.70, 0.42)[0], body.side.row(2.6)];
        b.on(c, M::Red).panel(&hull, &boxed_at(&q, 0.075, 0.016), &[], &Lay { gap: 0., out: 0.003, deep: 0.006, ..panel });
        mouth(b, c, &Frame::along([0.50, 2.115, 0.315], [0., 1., -0.06], [1., 0., 0.]), 0.036, 0.16);
        // Hollows over the wheels.
        for (y, x) in [(yf, 0.872), (yr, 0.878)] { liner(b, y, HATCH_R, r + 0.012, [0.50, x]) }
    });
    plate(b, "tailgate", body.hull([whole, body.side.row(4.35)]), way(&hull, [whole, body.side.row(4.35)]), 1.);
    plate(b, c, mad(body.hull([0., row(0.485)]), [0., -1., 0.], 0.004), way(&hull, [0., row(0.485)]), 1.);
    // ---- under it, in it, and what it rolls on
    cabin(b, &Room { front: -0.92, wide: 0.70, floor: 0.27, dash: 0.905, seats: vec![(0.36, -0.02, true), (0.36, 0.84, false)], bench: true, back: 1.55, drive: 0.36 });
    boot(b);
    shelf(b, &|x| house([x * body.glass.col(2.60), body.glass.row(0.05)]), -0.92, 0.905);
    under(b, 0.21, &[-2.0, 2.0], 0.62);
    // Trays shut the space under both bumpers.
    b.on(c, M::Trim).slab(&Frame::HERE, &[[-0.82, -1.70], [-0.62, -1.90], [-0.32, -1.975], [0.32, -1.975], [0.62, -1.90], [0.82, -1.70], [0.62, -1.60], [-0.62, -1.60]], 0.214, 0.224, 0.);
    b.on(c, M::Trim).slab(&Frame::HERE, &[[-0.62, 1.62], [0.62, 1.62], [0.72, 1.74], [0.56, 1.92], [-0.56, 1.92], [-0.72, 1.74]], 0.214, 0.224, 0.);
    motor(b, [-1.93, -1.02], [0.34, 0.70], 0.52, [0.600, yf + 0.03, 0.728]);
    let w = Wheel { r: HATCH_R, wide: 0.215, rim: 0.225, tread: Tread::Road, kind: Rim::Alloy, disc: 0.152 };
    axles(b, &w, 0.775, [yf, yr]);
}

fn lerp2(a: Q, b: Q, t: f64) -> Q { [mix(a[0], b[0], t), mix(a[1], b[1], t)] }

fn b_lay(step: f64, l: Lay) -> Lay { Lay { step: step * l.step / 0.075, ..l } }

/// A number plate with nothing on it, in its frame.
pub fn plate(b: &mut Rig, bone: &str, at: P, out: P, k: f64) {
    let f = Frame::along(at, out, cross([0., 0., 1.], out));
    let f = Frame { x: mul(f.x, k), y: mul(f.y, k), z: mul(f.z, k), ..f };
    b.on(bone, M::Trim).block(&f, [-0.265, -0.062, -0.01], [0.265, 0.062, 0.006], 0.004);
    b.on(bone, M::Plate).block(&f, [-0.255, -0.052, 0.004], [0.255, 0.052, 0.0085], 0.001);
    // Its letters stand up a little, as pressed ones do, between two screws.
    letters(b.on(bone, M::Ink), &Frame { o: f.of([0., 0., 0.0082]), x: unit(f.x), y: unit(f.y), z: unit(f.z) }, "RLY 204", 0.074 * k, 0.0016 * k);
    for x in [-0.232, 0.232] { b.on(bone, M::Steel).turned(&f.move_([x, 0., 0.0082]), &[[0.0062, 0.], [0.0055, 0.0018], [0., 0.0022]], 8) }
}

/// What is inside a cabin.
pub struct Room { pub front: f64, pub wide: f64, pub floor: f64, pub dash: f64, pub seats: Vec<(f64, f64, bool)>, pub bench: bool, pub back: f64, pub drive: f64 }

pub fn cabin(b: &mut Rig, r: &Room) {
    let c = "chassis";
    let w = r.wide;
    // Floor, tunnel, bulkhead.
    let s = b.on(c, M::Cabin);
    s.block(&Frame::HERE, [-w - 0.11, r.front + 0.12, r.floor - 0.03], [w + 0.11, r.back, r.floor], 0.005);
    s.block(&Frame::HERE, [-w - 0.09, r.front - 0.04, r.floor], [w + 0.09, r.front + 0.13, r.dash - 0.08], 0.02);
    s.block(&Frame::HERE, [-0.13, r.front + 0.2, r.floor], [0.13, r.front + 1.45, r.floor + 0.20], 0.03);
    // The dash: one long moulding, its hood over the dials, a screen, vents.
    let y = r.front;
    let o = |k: f64| -> Vec<Q> { round(&[(-0.02, r.dash - 0.05, 0.02), (0.30 + 0.02 * k, r.dash - 0.012 + 0.02 * k, 0.05), (0.42, r.dash - 0.055, 0.03), (0.37, r.dash - 0.19, 0.04), (0.28, r.dash - 0.34, 0.05), (0.02, r.dash - 0.36, 0.02)], 3) };
    let xs = [-w - 0.05, -w * 0.82, -r.drive - 0.21, -r.drive - 0.15, -r.drive + 0.15, -r.drive + 0.21, 0., w * 0.8, w + 0.05];
    let ks = [0., 0., 0., 1.6, 1.6, 0., 0., 0., 0.];
    let rings: Vec<Vec<P>> = xs.iter().zip(ks).map(|(x, k)| o(k).iter().map(|q| [-*x, y + q[0], q[1]]).collect()).collect();
    s.loft(&rings, true, [true; 2]);
    s.block(&Frame::at([0., y + 0.40, r.dash + 0.02]).turn(0, -12.), [-0.135, -0.012, -0.075], [0.135, 0.008, 0.075], 0.008);
    // Towards who drives: their right is -x.
    let to_me = |f: Frame, out: f64| Frame { o: f.of([0., out, 0.]), x: mul(f.x, -1.), y: f.z, z: f.y };
    screen(b, c, &to_me(Frame::at([0., y + 0.40, r.dash + 0.02]).turn(0, -12.), 0.0085), 0.124, 0.066);
    let clocks = to_me(Frame::at([r.drive, y + 0.385, r.dash - 0.012]).turn(0, -30.), 0.);
    b.on(c, M::Trim).block(&clocks, [-0.170, -0.056, -0.01], [0.170, 0.064, 0.010], 0.006);
    for (x, says) in [(-0.105, 0.12), (0.105, 0.)] { dial(b, c, &clocks.move_([x, 0.004, 0.010]), 0.053, says); b.on(c, M::Metal).hoop(&clocks.move_([x, 0.004, 0.010]), &[[0.053, 0.], [0.056, 0.004], [0.054, 0.007], [0.052, 0.003]], 28) }
    screen(b, c, &clocks.move_([0., 0.004, 0.010]), 0.040, 0.046);
    // A hood over them.
    b.on(c, M::Cabin).swept(&(0..=12).map(|i| { let u = i as f64 / 6. - 1.; clocks.of([u * 0.185, 0.074 - 0.030 * u.abs().powi(4), 0.012]) }).collect::<Vec<_>>(), &|_| boxed(-0.028, -0.006, 0.028, 0.006, 0.005), clocks.y, false);
    // What stands in the middle: vents over a row of buttons, knobs, a slot; then down to a console between the seats.
    let mid = to_me(Frame::at([0., y + 0.415, r.dash - 0.185]).turn(0, -14.), 0.);
    b.on(c, M::Trim).slab(&mid, &boxed(-0.128, -0.100, 0.128, 0.105, 0.014), -0.10, 0.004, 0.005);
    for x in [-0.064, 0.064] { vent(b, c, &mid.move_([x, 0.070, 0.005]), 0.054, 0.026) }
    buttons(b, c, &mid.move_([0., 0.018, 0.005]), [7, 1], [0.033, 0.022]);
    for x in [-0.080, 0., 0.080] { knob(b, c, &mid.move_([x, -0.045, 0.004]), 0.023) }
    b.on(c, M::Metal).block(&mid, [-0.115, -0.088, 0.003], [0.115, -0.084, 0.007], 0.001);
    let (cz, cy) = (r.floor + 0.235, [y + 0.36, y + 1.38]);
    b.on(c, M::Cabin).block(&Frame::HERE, [-0.108, cy[0], r.floor], [0.108, cy[1], cz], 0.022);
    b.on(c, M::Trim).slab(&Frame::HERE, &boxed(-0.090, cy[0] + 0.06, 0.090, cy[0] + 0.66, 0.03), cz - 0.01, cz + 0.004, 0.003);
    for d in [0.50, 0.60] { b.on(c, M::Cabin).hoop(&Frame::at([-0.035, y + 0.36 + d, cz + 0.003]), &[[0.043, 0.], [0.043, 0.010], [0.037, 0.012], [0.036, 0.001]], 22) }
    cushion(b.on(c, M::Seat), &Frame::at([0., y + 1.22, cz + 0.035]), [0.19, 0.30, 0.075], 4., 18);
    b.on(c, M::Trim).swept(&curve(&[[0.055, y + 0.98, cz], [0.055, y + 0.90, cz + 0.035], [0.055, y + 0.78, cz + 0.060]], 4), &|t| { let r = mix(0.012, 0.0145, t); disc(0., 0., r, 10) }, [0., 0., 1.], false);
    b.on(c, M::Metal).stud([0.055, y + 0.778, cz + 0.0605], [0., -0.9, 0.3], 0.009, 10);
    // Cloth along the dash with its seam, a glove box, mats, sills, a mirror over the screen, visors.
    let band = to_me(Frame::at([-w * 0.60, y + 0.418, r.dash - 0.105]).turn(0, -6.), 0.);
    b.on(c, M::Seat).slab(&band, &boxed(-w * 0.34, -0.030, w * 0.34, 0.030, 0.010), -0.03, 0.006, 0.004);
    for i in 0..30 { let x = mix(-w * 0.33, w * 0.33, i as f64 / 29.); b.on(c, M::Plate).block(&band.move_([x, 0.021, 0.006]), [-0.004, -0.0007, 0.], [0.004, 0.0007, 0.0008], 0.) }
    let glove = to_me(Frame::at([-w * 0.60, y + 0.385, r.dash - 0.215]).turn(0, -20.), 0.);
    b.on(c, M::Cabin).slab(&glove, &boxed(-w * 0.32, -0.062, w * 0.32, 0.062, 0.018), -0.02, 0.008, 0.006);
    b.on(c, M::Metal).block(&glove, [-0.032, 0.034, 0.007], [0.032, 0.046, 0.012], 0.002);
    let tall = if w > 0.73 { 0.525 } else { 0.405 };
    for x in [-r.drive, r.drive] { visor(b, c, &facing([x, y + 0.80, r.dash + tall], -62.), 0.150, 0.060) }
    b.on(c, M::Trim).block(&facing([0., y + 0.74, r.dash + tall - 0.045], -6.), [-0.110, -0.030, -0.014], [0.110, 0.030, 0.004], 0.010);
    b.on(c, M::Metal).block(&facing([0., y + 0.74, r.dash + tall - 0.045], -6.), [-0.103, -0.024, 0.003], [0.103, 0.024, 0.006], 0.001);
    b.on(c, M::Trim).rod([0., y + 0.73, r.dash + tall - 0.04], [0., y + 0.70, r.dash + tall + 0.02], 0.008, 8);
    for s in [-1., 1.] {
        for (sy, long) in [(y + 0.55, 0.30), (y + 1.42, 0.22)] { b.on(c, M::Rubber).slab(&Frame::at([s * r.drive, sy, r.floor]), &boxed(-0.20, -long, 0.20, long, 0.04), 0., 0.008, 0.003); for i in 0..7 { b.on(c, M::Rubber).block(&Frame::at([s * r.drive, sy + long * (i as f64 / 3.5 - 0.86), r.floor + 0.007]), [-0.17, -0.006, 0.], [0.17, 0.006, 0.004], 0.001) } }
        for (y0, y1) in [(y + 0.30, y + 0.93), (y + 1.14, y + 1.70)] { b.on(c, M::Metal).block(&Frame::HERE, [(s * (w + 0.055)).min(s * (w + 0.115)), y0, r.floor + 0.012], [(s * (w + 0.055)).max(s * (w + 0.115)), y1, r.floor + 0.024], 0.004) }
        belt(b, c, [s * (w - 0.055), y + 0.955, r.dash + 0.24], [s * (w + 0.020), y + 0.94, r.floor + 0.09], [-s, 0., 0.], [s * (r.drive - 0.225), y + 0.98, r.floor + 0.30]);
        if let Some(q) = r.seats.first() { for d in [-0.15, 0.15] { b.on(c, M::Metal).block(&Frame::HERE, [s * q.0 + d - 0.014, q.1 - 0.27, r.floor], [s * q.0 + d + 0.014, q.1 + 0.25, r.floor + 0.022], 0.004) } }
    }
    for x in [-w * 0.90, w * 0.90] {
        let f = Frame::at([x, y + 0.405, r.dash - 0.11]).turn(0, -8.);
        b.on(c, M::Metal).block(&f, [-0.055, 0., -0.032], [0.055, 0.010, 0.032], 0.003);
        for k in 0..3 { b.on(c, M::Cabin).block(&f, [-0.049, 0.004, -0.024 + 0.0165 * k as f64], [0.049, 0.014, -0.012 + 0.0165 * k as f64], 0.002) }
    }
    // The stick, and pedals.
    b.on(c, M::Rubber).turned(&Frame::at([0., y + 0.60, r.floor + 0.236]).turn(0, 10.), &[[0.062, 0.], [0.052, 0.014], [0.054, 0.020], [0.040, 0.032], [0.042, 0.038], [0.026, 0.050], [0.012, 0.064]], 18);
    b.on(c, M::Cabin).turned(&Frame::at([0., y + 0.60, r.floor + 0.235]).turn(0, 10.), &[[0.06, 0.], [0.045, 0.02], [0.012, 0.04], [0.010, 0.10], [0.022, 0.115], [0.026, 0.145], [0.016, 0.168], [0., 0.172]], 12);
    pedals(b, c, &facing([r.drive, y + 0.245, r.floor + 0.12], -32.), &[(-0.12, 0.022, 0.050), (0., 0.036, 0.030), (0.11, 0.030, 0.030)]);
    let f = Frame::along([r.drive, y + 0.53, r.dash - 0.075], [0., 0.90, 0.43], [1., 0., 0.]);
    b.bone("steering", c, f.o, f.z);
    b.on(c, M::Cabin).turned(&f, &[[0.045, -0.24], [0.045, -0.05], [0.036, -0.035]], 12);
    stalks(b, c, &f, 0.182);
    steering(b, "steering", &f, 0.182);
    for (i, (x, sy, bucket)) in r.seats.iter().enumerate() {
        for side in [1., -1.] {
            let z = r.floor + if *bucket { 0.27 } else { 0.25 };
            seat(b, c, &Frame::at([x * side, *sy, z]), if *bucket { 0.62 } else { 0.70 }, *bucket);
            b.point(&format!("seat_{}_{}", i * 2 + 1, if side > 0. { "l" } else { "r" }), c, [x * side, sy + 0.05, z + 0.08], [0.; 3]);
        }
    }
    if r.bench { let y = r.seats.last().map_or(0., |s| s.1); cushion(b.on(c, M::Seat), &Frame::at([0., y + 0.02, r.floor + 0.25]).turn(0, -6.), [0.26, 0.48, 0.14], 5., 16); cushion(b.on(c, M::Seat), &Frame::at([0., y + 0.28, r.floor + 0.58]).turn(0, 14.), [0.24, 0.12, 0.56], 5., 16) }
    for (n, s) in [("hand_l", 1.), ("hand_r", -1.)] { b.point(n, "steering", f.of([s * 0.182, 0., 0.]), [0.; 3]) }
}

/// What one sees under it: a floor with its beams, an engine's sump, a pipe to the back.
pub fn under(b: &mut Rig, z: f64, y: &[f64; 2], w: f64) {
    let s = b.on("chassis", M::Steel);
    s.block(&Frame::HERE, [-w, y[0] + 0.10, z], [w, y[1] - 0.10, z + 0.03], 0.01);
    for x in [-0.42, 0.42] { s.block(&Frame::HERE, [x - 0.035, y[0] + 0.15, z - 0.05], [x + 0.035, y[1] - 0.2, z + 0.02], 0.01) }
    for t in [0.36, 0.52, 0.68] { let y = mix(y[0], y[1], t); s.block(&Frame::HERE, [-w, y - 0.03, z - 0.035], [w, y + 0.03, z + 0.02], 0.01) }
    s.block(&Frame::HERE, [-0.24, y[0] + 0.45, z - 0.045], [0.24, y[0] + 0.90, z + 0.05], 0.04);
    // Shallow beads pressed into the sheet, plugs in its holes, pads for a jack.
    for x in [-0.53, -0.33, 0.33, 0.53] { for (a, e) in [(0.40, 0.49), (0.55, 0.65)] { s.block(&Frame::HERE, [x - 0.018, mix(y[0], y[1], a), z - 0.008], [x + 0.018, mix(y[0], y[1], e), z + 0.01], 0.006) } }
    for x in [-0.55, 0.55] { for t in [0.33, 0.71] { b.on("chassis", M::Rubber).block(&Frame::HERE, [x - 0.05, mix(y[0], y[1], t) - 0.05, z - 0.03], [x + 0.05, mix(y[0], y[1], t) + 0.05, z], 0.008) } }
    for (x, t) in [(-0.2, 0.43), (0.27, 0.46), (-0.27, 0.58), (0.36, 0.60)] { b.on("chassis", M::Rubber).turned(&Frame::along([x, mix(y[0], y[1], t), z - 0.001], [0., 0., -1.], [1., 0., 0.]), &[[0.026, 0.], [0.024, 0.004], [0., 0.005]], 12) }
    // The exhaust: a pipe that jumps the beams, a pot in its middle and one behind, clamps, rubber rings to hang from, a crimped shield over it.
    let pipe = curve(&[[0.12, y[0] + 0.8, z - 0.03], [0.08, -0.4, z - 0.050], [0.10, 0.05, z - 0.052], [0.10, 0.75, z - 0.052], [0.20, y[1] - 1.05, z - 0.045], [0.42, y[1] - 0.62, z - 0.030], [0.50, y[1] - 0.3, z + 0.03]], 5);
    b.on("chassis", M::Metal).tube(&pipe, &|_| 0.027, 12);
    for (at, long, wide) in [([0.10, 0.36, z - 0.060], 0.30, 0.095), ([0.40, y[1] - 0.60, z - 0.045], 0.24, 0.120)] {
        let f = Frame { o: at, x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] };
        b.on("chassis", M::Metal).loft(&[(-1.0, 0.55), (-0.97, 0.92), (-0.90, 1.0), (0.90, 1.0), (0.97, 0.92), (1.0, 0.55)].map(|(t, k)| disc(0., 0., 1., 20).iter().map(|q| f.of([q[0] * wide * k, q[1] * 0.052 * k, t * long])).collect::<Vec<_>>()), true, [true; 2]);
        for t in [-1.05, 1.05] { b.on("chassis", M::Steel).hoop(&f.move_([0., 0.008, t * long]), &[[0.029, -0.012], [0.035, -0.012], [0.035, 0.012], [0.029, 0.012]], 14) }
        for x in [-0.8, 0.8] { b.on("chassis", M::Rubber).block(&f.move_([x * wide, 0.045, 0.]), [-0.014, -0.03, -0.012], [0.014, 0.03, 0.012], 0.006) }
    }
    for i in 0..22 { let v = mix(-0.55, y[1] - 1.15, i as f64 / 21.); b.on("chassis", M::Metal).block(&Frame::HERE, [-0.02, v - 0.016, z - 0.006 - 0.004 * (i % 2) as f64], [0.21, v + 0.030, z + 0.004], 0.002) }
    // A tank before the rear axle under two straps, lines to it along one side in clips.
    b.on("chassis", M::Trim).block(&Frame::HERE, [-0.50, y[1] - 1.42, z - 0.070], [-0.04, y[1] - 0.98, z + 0.01], 0.035);
    for x in [-0.40, -0.14] { b.on("chassis", M::Metal).block(&Frame::HERE, [x - 0.018, y[1] - 1.45, z - 0.075], [x + 0.018, y[1] - 0.95, z - 0.066], 0.002) }
    for (i, r) in [(0, 0.0055), (1, 0.0045), (2, 0.0045)] { let x = -0.475 + 0.022 * i as f64; b.on("chassis", M::Metal).tube(&[[x, y[0] + 0.7, z - 0.008], [x, y[1] - 1.44, z - 0.008]], &|_| r, 6) }
    for i in 0..5 { let v = mix(y[0] + 0.85, y[1] - 1.6, i as f64 / 4.); b.on("chassis", M::Rubber).block(&Frame::HERE, [-0.49, v - 0.012, z - 0.017], [-0.415, v + 0.012, z], 0.003) }
}

/// What one sees behind the open tailgate: a carpeted floor in two boards, sides moulded over the wheels, the seat's back in two
/// halves with its latches, a plate where the load goes over the edge.
fn boot(b: &mut Rig) {
    let c = "chassis";
    let z = 0.585;
    // The floor: a board that lifts by a cord, one before it that folds with the seat.
    b.on(c, M::Trim).block(&Frame::HERE, [-0.62, 1.16, z - 0.035], [0.62, 1.99, z - 0.012], 0.003);
    b.on(c, M::Seat).slab(&Frame::HERE, &round(&[(-0.478, 1.345, 0.01), (0.478, 1.345, 0.01), (0.478, 1.70, 0.03), (0.615, 1.80, 0.03), (0.600, 1.975, 0.02), (-0.600, 1.975, 0.02), (-0.615, 1.80, 0.03), (-0.478, 1.70, 0.03)], 3), z - 0.014, z, 0.004);
    b.on(c, M::Seat).slab(&Frame::HERE, &boxed(-0.478, 1.185, 0.478, 1.338, 0.008), z - 0.014, z, 0.004);
    b.on(c, M::Trim).slab(&Frame::HERE, &boxed(-0.055, 1.905, 0.055, 1.940, 0.012), z - 0.002, z + 0.002, 0.001);
    b.on(c, M::Metal).swept(&curve(&[[-0.030, 1.922, z + 0.002], [-0.020, 1.922, z + 0.008], [0.020, 1.922, z + 0.008], [0.030, 1.922, z + 0.002]], 3), &|_| boxed(-0.006, -0.0015, 0.006, 0.0015, 0.001), [0., 0., 1.], false);
    // The plate over the edge, ribbed.
    b.on(c, M::Trim).slab(&Frame::HERE, &round(&[(-0.610, 1.978, 0.01), (0.610, 1.978, 0.01), (0.585, 2.048, 0.02), (0.30, 2.068, 0.05), (-0.30, 2.068, 0.05), (-0.585, 2.048, 0.02)], 3), z - 0.03, z + 0.014, 0.005);
    for i in 0..3 { let y = 1.996 + 0.017 * i as f64; b.on(c, M::Metal).block(&Frame::HERE, [-0.50, y - 0.0035, z + 0.012], [0.50, y + 0.0035, z + 0.0170], 0.0012) }
    b.pair(|b| {
        let (at, out) = ([1.17, 1.30, 1.45, 1.60, 1.70, 1.76, 1.82, 1.90, 1.985], [0.485, 0.485, 0.485, 0.485, 0.492, 0.535, 0.605, 0.622, 0.608]);
        let rings: Vec<Vec<P>> = at.iter().zip(out).map(|(y, x)| {
            let wall = mix(0.800, 0.715, ease(1.65, 1.99, *y));
            let top = 0.742 + 0.012 * ((*y - 1.17) * 3.).sin();
            // Under it is the hollow the wheel turns in: it stops short of that.
            let hollow = 1.31 - *y;
            let over = |r: f64| if hollow.abs() < r { HATCH_R + (r * r - hollow * hollow).sqrt() } else { 0. };
            let low = over(HATCH_R * 1.13 + 0.026).clamp(z - 0.03, top - 0.012);
            vec![[x, *y, z - 0.03], [x, *y, top - 0.045], [x + 0.008, *y, top - 0.020], [x + 0.030, *y, top - 0.004], [wall, *y, top + 0.010], [wall, *y, low], [x + 0.010, *y, low]]
        }).collect();
        b.on(c, M::Cabin).loft(&rings, true, [true; 2]);
        // A lidded box in the side, an eye to tie to, a hook, a lamp.
        let side = Frame { o: [0.485, 1.45, 0.645], x: [0., 1., 0.], y: [0., 0., 1.], z: [-1., 0., 0.] };
        b.on(c, M::Seat).slab(&side, &boxed(-0.17, -0.040, 0.17, 0.040, 0.018), 0., 0.007, 0.004);
        b.on(c, M::Trim).slab(&side.move_([0., 0.024, 0.006]), &boxed(-0.026, -0.008, 0.026, 0.008, 0.004), 0., 0.004, 0.001);
        for y in [1.235, 1.665] {
            let f = Frame::at([0.455, y, z]);
            b.on(c, M::Trim).turned(&f, &[[0.020, 0.], [0.018, 0.004], [0., 0.005]], 14);
            b.on(c, M::Metal).tube(&(0..=10).map(|i| { let a = std::f64::consts::PI * i as f64 / 10.; f.of([0.013 * a.cos(), 0., 0.003 + 0.016 * a.sin()]) }).collect::<Vec<_>>(), &|_| 0.0028, 6);
        }
        b.on(c, M::Lamp).block(&Frame { o: [0.606, 1.86, 0.70], ..side }, [-0.032, -0.010, 0.006], [0.032, 0.010, 0.022], 0.003);
        // The seat's back on this side, its lever, the hook it locks to.
    });
    let back = Frame::at([0., 1.205, z + 0.004]).turn(0, -15.);
    for (x0, x1) in [(-0.105, 0.655), (-0.655, -0.113)] {
        // Broader over the wheels than between them.
        let near = |x: f64, w: f64| if x.abs() > 0.2 { x.signum() * w } else { x };
        let (lo, hi) = (near(x0, 0.475), near(x1, 0.475));
        let f = Frame { o: back.o, x: [-1., 0., 0.], y: back.z, z: mul(back.y, 1.) };
        let o = round(&[(lo, 0., 0.01), (hi, 0., 0.01), (hi, 0.165, 0.02), (x1, 0.190, 0.02), (x1, 0.40, 0.05), (near(x1, 0.60), 0.465, 0.04), (near(x0, 0.60), 0.465, 0.04), (x0, 0.40, 0.05), (x0, 0.190, 0.02), (lo, 0.165, 0.02)], 4);
        b.on(c, M::Trim).plate(&f.move_([0., 0., 0.014]), &o, &[], 0.022, 0.004);
        b.on(c, M::Seat).panel(&|q| f.of([q[0], q[1], 0.021]), &drawn_in(&|q| f.of([q[0], q[1], 0.]), &o, 0.014), &[], &Lay { step: 0.2, gap: 0., r: 0.004, deep: 0.008, ..Lay::default() });
        // Lever and lock at its outer corner, slots for a child's seat low down, a pressed line over it.
        let s = (x0 + x1).signum();
        let l = f.move_([s * 0.575, 0.375, 0.022]);
        b.on(c, M::Trim).slab(&l, &boxed(-0.028, -0.045, 0.028, 0.045, 0.012), 0., 0.006, 0.003);
        b.on(c, M::Red).block(&l, [-0.010, -0.034, 0.005], [0.010, -0.026, 0.008], 0.001);
        b.on(c, M::Metal).block(&l, [-0.014, -0.010, 0.004], [0.014, 0.030, 0.012], 0.004);
        let mid = (lo + hi) / 2.;
        for d in [-0.11, 0.11] { b.on(c, M::Trim).slab(&f.move_([mid + d, 0.245, 0.0205]), &boxed(-0.030, -0.011, 0.030, 0.011, 0.005), 0., 0.0045, 0.001); b.on(c, M::Metal).rod(f.of([mid + d - 0.020, 0.245, 0.0265]), f.of([mid + d + 0.020, 0.245, 0.0265]), 0.0025, 6) }
    }
}

/// The top of the dash, on to the foot of the screen (`foot`, from side to side as -1 to 1).
fn shelf(b: &mut Rig, foot: &dyn Fn(f64) -> P, y: f64, z: f64) {
    let at = |u: f64, v: f64| { let p = foot(1. - 2. * u); lerp([p[0] * 0.99, p[1] - 0.01, p[2] - 0.012], [p[0] * 0.98, y + 0.09, z - 0.046], v) };
    let n = b.sides(16, 6);
    b.on("chassis", M::Cabin).grid(&at, n, 2, true);
}

/// What is under the bonnet: an engine with its belts and pipes, a radiator, a battery, bottles. `y` from the radiator to the wall.
pub fn motor(b: &mut Rig, y: [f64; 2], z: [f64; 2], w: f64, strut: P) {
    let c = "chassis";
    let (m, tall) = ((y[0] + y[1]) / 2. + 0.04, z[1] - z[0]);
    let deep = (y[1] - y[0]) * 0.30;
    let s = b.on(c, M::Trim);
    s.block(&Frame::HERE, [-w * 0.72, y[0], z[0]], [w * 0.72, y[0] + 0.06, z[1] - 0.03], 0.01);
    s.block(&Frame::HERE, [-w, y[1], z[0] - 0.05], [w, y[1] + 0.03, z[1] - 0.02], 0.01);
    for x in [-0.22, 0.22] { s.hoop(&Frame::along([x, y[0] + 0.075, z[0] + tall * 0.48], [0., 1., 0.], [1., 0., 0.]), &[[0.165, 0.], [0.165, 0.03], [0.150, 0.03], [0.150, 0.]], 24); for i in 0..5 { let a = std::f64::consts::TAU * i as f64 / 5.; s.block(&Frame { o: [x, y[0] + 0.09, z[0] + tall * 0.48], x: [a.cos(), 0., a.sin()], y: [-a.sin(), 0., a.cos()], z: [0., -1., 0.] }.turn(0, 24.), [0.02, -0.03, -0.004], [0.15, 0.03, 0.004], 0.002) } }
    let s = b.on(c, M::Steel);
    s.block(&Frame::HERE, [-0.30, m - deep, z[0] - 0.10], [0.24, m + deep, z[0] + tall * 0.62], 0.03);
    s.block(&Frame::HERE, [0.24, m - deep * 0.7, z[0] - 0.12], [0.44, m + deep * 0.8, z[0] + tall * 0.25], 0.04);
    for x in [-0.22, -0.08, 0.06, 0.18] { s.tube(&curve(&[[x, m - deep, z[0] + tall * 0.45], [x, m - deep - 0.09, z[0] + tall * 0.42], [x * 0.5, m - deep - 0.13, z[0] + tall * 0.10]], 4), &|_| 0.022, 8) }
    // Radiator: fins between its tanks, a cap; ribs and bolts on the block, a cover over its head, belts, an alternator, wires.
    for i in 0..30 { let x = mix(-w * 0.68, w * 0.68, i as f64 / 29.); b.on(c, M::Metal).block(&Frame::HERE, [x - 0.0035, y[0] - 0.006, z[0] + 0.03], [x + 0.0035, y[0] + 0.066, z[1] - 0.07], 0.) }
    for (q, h) in [(z[0] + 0.01, 0.025), (z[1] - 0.05, 0.03)] { b.on(c, M::Trim).block(&Frame::HERE, [-w * 0.74, y[0] - 0.014, q - h], [w * 0.74, y[0] + 0.074, q + h], 0.012) }
    b.on(c, M::Steel).turned(&Frame::at([0.24, y[0] + 0.03, z[1] - 0.022]), &[[0.026, 0.], [0.026, 0.010], [0.034, 0.012], [0.034, 0.022], [0.02, 0.026], [0., 0.026]], 12);
    for i in 0..5 { let x = mix(-0.27, 0.21, i as f64 / 4.); b.on(c, M::Steel).block(&Frame::HERE, [x - 0.010, m - deep - 0.012, z[0] - 0.06], [x + 0.010, m + deep + 0.012, z[0] + tall * 0.55], 0.004) }
    b.on(c, M::Trim).slab(&Frame::at([-0.03, m, z[0] + tall * 0.79]), &round(&[(-0.215, -deep * 0.42, 0.03), (0.215, -deep * 0.42, 0.03), (0.215, deep * 0.42, 0.03), (-0.215, deep * 0.42, 0.03)], 3), 0., 0.038, 0.014);
    for i in 0..4 { b.on(c, M::Trim).block(&Frame::at([-0.195 + 0.115 * i as f64, m, z[0] + tall * 0.79 + 0.036]), [-0.040, -deep * 0.30, 0.], [0.040, deep * 0.30, 0.008], 0.004) }
    for (x, dy) in [(-0.22, -0.36), (0.16, -0.36), (-0.22, 0.36), (0.16, 0.36)] { b.on(c, M::Metal).stud([x, m + dy * deep, z[0] + tall * 0.79 + 0.037], [0., 0., 1.], 0.008, 6) }
    b.on(c, M::Metal).turned(&Frame::axle([-0.33, m - deep * 0.6, z[0] + 0.02 + tall * 0.36]), &[[0.030, 0.02], [0.055, 0.03], [0.060, 0.05], [0.060, 0.12], [0.050, 0.14]], 16);
    let run = [[m + 0.075, z[0] + 0.02], [m + deep * 0.55 + 0.05, z[0] + tall * 0.34], [m + deep * 0.55, z[0] + tall * 0.34 + 0.05], [m - deep * 0.6, z[0] + tall * 0.36 + 0.045], [m - deep * 0.6 - 0.045, z[0] + tall * 0.36], [m - 0.075, z[0] + 0.0], [m, z[0] - 0.055]];
    b.on(c, M::Rubber).swept(&run.map(|q| [-0.345, q[0], q[1]]), &|_| boxed(-0.011, -0.003, 0.011, 0.003, 0.001), [1., 0., 0.], true);
    let s = b.on(c, M::Metal);
    s.block(&Frame::HERE, [-0.28, m - deep * 0.55, z[0] + tall * 0.61], [0.22, m + deep * 0.55, z[0] + tall * 0.80], 0.03);
    for i in 0..4 { let x = -0.20 + 0.115 * i as f64; s.stud([x, m, z[0] + tall * 0.80], [0., 0., 1.], 0.020, 10); s.tube(&curve(&[[x, m + deep * 0.5, z[0] + tall * 0.55], [x, m + deep * 0.5 + 0.08, z[0] + tall * 0.66], [x, m + deep + 0.08, z[0] + tall * 0.60]], 4), &|_| 0.024, 8) }
    s.block(&Frame::HERE, [-0.27, m + deep + 0.05, z[0] + tall * 0.50], [0.20, m + deep + 0.13, z[0] + tall * 0.70], 0.025);
    // Belts at its side, hoses, wires, a filter box, a battery.
    let s = b.on(c, M::Rubber);
    for (dy, dz, r) in [(0., 0.02, 0.075), (-deep * 0.6, tall * 0.36, 0.045), (deep * 0.55, tall * 0.34, 0.05)] { s.turned(&Frame::axle([-0.36, m + dy, z[0] + dz]), &[[r, 0.], [r, 0.035], [r * 0.4, 0.036]], 16) }
    s.tube(&curve(&[[-0.24, y[0] + 0.06, z[0] + tall * 0.2], [-0.30, y[0] + 0.18, z[0] + tall * 0.16], [-0.20, m - deep, z[0] + tall * 0.25]], 6), &|_| 0.022, 9);
    for i in 0..4 { let x = -0.20 + 0.115 * i as f64; s.tube(&curve(&[[x, m, z[0] + tall * 0.82], [x + 0.02, m + 0.06, z[0] + tall * 0.88], [0.26, m + 0.05 + 0.02 * i as f64, z[0] + tall * 0.74], [0.34, m + 0.02, z[0] + tall * 0.55]], 4), &|_| 0.006, 5) }
    super::bay::fitted(b, y, z, w, (m, deep), strut);
    b.on(c, M::Amber).turned(&Frame::at([-0.12, m, z[0] + tall * 0.80]), &[[0.028, 0.], [0.028, 0.02], [0.018, 0.026], [0., 0.026]], 12);
}

/// Four wheels with what they hang on: a hub that steers in front, an arm, a spring.
pub fn axles(b: &mut Rig, w: &Wheel, x: f64, y: [f64; 2]) {
    let z = w.r;
    b.pair(|b| for (n, y) in [("front_l", y[0]), ("rear_l", y[1])] {
        let hub = format!("hub_{n}");
        b.bone(&hub, "chassis", [x, y, z], [0., 0., 1.]);
        b.bone(&format!("wheel_{n}"), &hub, [x, y, z], [1., 0., 0.]);
        wheel(b, n, [x, y, z], w, false);
        let arm = format!("arm_{n}");
        let root = [x - 0.44, y, z - 0.07];
        b.bone(&arm, "chassis", root, [0., 1., 0.]);
        let s = b.on(&arm, M::Steel);
        for d in [-0.15, 0.15] { s.swept(&[[root[0], y + d, root[2]], [x - 0.22, y + d * 0.55, z - 0.085], [x - 0.085, y, z - 0.09]], &|t| boxed(-0.022 + 0.004 * t, -0.012, 0.022 - 0.004 * t, 0.012, 0.004), [0., 0., 1.], false); s.rod([root[0], y + d - 0.03, root[2]], [root[0], y + d + 0.03, root[2]], 0.020, 10) }
    });
    // Each arm stands on a damper in its spring.
    for (n, y) in [("front", y[0]), ("rear", y[1])] { for (s, k) in [(1., "l"), (-1., "r")] {
        shock(b, "chassis", &format!("arm_{n}_{k}"), "s", [s * (x - 0.215), y + 0.03, z + 0.36], [s * (x - 0.170), y, z - 0.070], 0.050);
        b.on("chassis", M::Steel).block(&Frame::at([s * (x - 0.225), y + 0.03, z + 0.375]), [-0.075, -0.075, -0.012], [0.075, 0.075, 0.02], 0.010);
    } }
}

fn boxed_at(q: &Q, w: f64, h: f64) -> Vec<Q> { boxed(q[0] - w, q[1] - h, q[0] + w, q[1] + h, h * 0.7) }

/// Neighbours that are one place made one.
pub fn dedup(o: Vec<Q>) -> Vec<Q> {
    let mut out: Vec<Q> = Vec::new();
    for q in o { if out.last().is_none_or(|l| (l[0] - q[0]).hypot(l[1] - q[1]) > 2e-3) { out.push(q) } }
    while out.len() > 3 && { let (a, b) = (out[0], out[out.len() - 1]); (a[0] - b[0]).hypot(a[1] - b[1]) < 2e-3 } { out.pop(); }
    out
}

const TALL_R: f64 = 0.395;

fn hauler() -> Plan {
    let plan = vec![[0., -2.62], [0.44, -2.612], [0.76, -2.575], [0.895, -2.46], [0.938, -2.20], [0.945, -1.70], [0.94, -1.25], [0.94, -0.80], [0.94, -0.10], [0.94, 0.60], [0.94, 1.10], [0.945, 1.50], [0.94, 2.00], [0.938, 2.45], [0.915, 2.66], [0.50, 2.69], [0., 2.692]];
    let nose = vec![[0.09, 0.44], [0.02, 0.48], [0.004, 0.56], [0., 0.66], [0.012, 0.75], [0.018, 0.86], [0.024, 0.97], [0.045, 1.045], [0.095, 1.095], [0.185, 1.12]];
    let wing = vec![[0.09, 0.40], [0.03, 0.44], [0.015, 0.54], [0.012, 0.66], [0.002, 0.80], [0., 0.92], [0.004, 1.00], [0.022, 1.06], [0.062, 1.105], [0.125, 1.128]];
    let door = vec![[0.10, 0.36], [0.03, 0.40], [0.014, 0.49], [0.040, 0.60], [0.026, 0.76], [0.002, 0.925], [0.0, 0.985], [0.014, 1.035], [0.040, 1.08], [0.070, 1.112]];
    let bed = vec![[0.10, 0.42], [0.03, 0.46], [0.014, 0.55], [0.034, 0.65], [0.022, 0.79], [0.002, 0.93], [0.0, 1.00], [0.006, 1.06], [0.016, 1.11], [0.030, 1.145]];
    let tail = vec![[0.10, 0.46], [0.03, 0.50], [0.01, 0.58], [0.010, 0.67], [0.010, 0.79], [0.004, 0.93], [0.004, 1.00], [0.006, 1.06], [0.014, 1.11], [0.028, 1.145]];
    let cowl = vec![[0., -1.185, 1.185], [0.22, -1.18, 1.185], [0.42, -1.155, 1.183], [0.57, -1.11, 1.18], [0.67, -1.06, 1.175], [0.74, -1.00, 1.168], [0.785, -0.94, 1.155], [0.81, -0.86, 1.14], [0.83, -0.45, 1.12]];
    let foot = vec![[0., -1.16, 1.180], [0.38, -1.135, 1.178], [0.66, -1.045, 1.170], [0.79, -0.90, 1.150], [0.845, -0.60, 1.120], [0.852, -0.15, 1.115], [0.852, 0.30, 1.115], [0.850, 0.68, 1.118], [0.840, 0.93, 1.122], [0.80, 1.055, 1.125], [0.60, 1.085, 1.130], [0.30, 1.090, 1.130], [0., 1.090, 1.130]];
    let roof = vec![[0., -0.47, 1.745], [0.30, -0.455, 1.742], [0.52, -0.41, 1.734], [0.615, -0.30, 1.724], [0.648, -0.10, 1.728], [0.655, 0.15, 1.734], [0.655, 0.42, 1.734], [0.648, 0.66, 1.728], [0.628, 0.83, 1.718], [0.575, 0.935, 1.708], [0.44, 0.985, 1.706], [0.22, 1.00, 1.707], [0., 1.00, 1.707]];
    let ridge = [-0.26, -0.24, -0.18, -0.08, 0.04, 0.18, 0.34, 0.50, 0.62, 0.72, 0.78, 0.81, 0.82].iter().map(|y| [0., *y, 1.800 - 0.05 * ((y - 0.25) / 0.6f64).powi(2)]).collect();
    Plan { plan, cut: [nose, wing, door, bed, tail], at: [2, 5, 8, 11, 14], cowl, foot, roof, ridge, wheels: [[-1.70, TALL_R], [1.52, TALL_R]], r: TALL_R * 1.17 }
}

pub fn pickup(b: &mut Rig) {
    let p = hauler();
    let body = Body::new(&p);
    let (hull, house) = (|q: Q| body.hull(q), |q: Q| body.house(q));
    let (yf, yr, r) = (p.wheels[0][0], p.wheels[1][0], p.r);
    let c = "chassis";
    b.bone(c, "root", [0., 0., 0.60], [0., 0., 1.]);
    let panel = b.lay(0.085);
    let (low, sill, belt) = (0.44, 0.455, body.side.row(9.));
    let whole = body.side.long();
    let e = Edge { body: &body, step: 0.11 };
    let up = |mut l: Vec<Q>| { let q = l[l.len() - 1]; l.push([q[0], belt]); l };
    let back = |l: &[Q]| l.iter().rev().copied().collect::<Vec<Q>>();
    let flip = |l: &[Q]| l.iter().rev().map(|q| [-q[0], q[1]]).collect::<Vec<Q>>();
    let round_back = |l: &[Q]| l.iter().rev().map(|q| [2. * whole - q[0], q[1]]).collect::<Vec<Q>>();
    let row = |z: f64| body.nose(0.3, z)[1];
    let hood = [[0.735, -2.33], [0.765, -2.10], [0.780, -1.80], [0.790, -1.45], [0.795, -1.05]];
    let nose = [[0., -2.462], [0.36, -2.455], [0.62, -2.415]];
    let lid_front: Vec<Q> = nose.iter().chain(&hood[..1]).map(|q| body.over(q[0], q[1])).collect();
    let lid_side: Vec<Q> = hood.iter().map(|q| body.over(q[0], q[1])).collect();
    let (fa, ra) = (arch(yf, TALL_R, r, low), arch(yr, TALL_R, r, low));
    let cut = |a: &[Q], from: f64, to: f64| -> Vec<Q> { a.iter().filter(|q| q[0] > from && q[0] < to).map(|q| body.side(q[0], q[1])).collect() };
    let at_arch = |y: f64, s: f64, z: f64| [y + s * (r * r - (z - TALL_R).powi(2)).sqrt(), z];
    let split_f = at_arch(yf, -1., 0.70);
    let behind_lamp = e.along(&[[-2.315, 1.05], [-2.310, 0.90], [-2.295, 0.72], split_f]);
    // ---- bonnet with a raised middle
    b.bone("bonnet", c, [0., -1.08, 1.16], [1., 0., 0.]);
    let mut o: Vec<Q> = nose[1..].iter().chain(&hood).copied().collect();
    let half = o.clone();
    o.extend([[0.56, -1.135], [0.28, -1.185], [0., -1.195], [-0.28, -1.185], [-0.56, -1.135]]);
    o.extend(half.iter().rev().map(|q| [-q[0], q[1]]));
    o.push(nose[0]);
    let lid = |q: Q| { let p = body.lid(q); [p[0], p[1], p[2] + 0.022 * ease(0.60, 0.50, q[0].abs()) * ease(-2.46, -2.30, q[1])] };
    b.on("bonnet", M::Paint).panel(&lid, &o, &[], &Lay { deep: 0.024, back: true, ..b_lay(0.06, panel) });
    // Its frame underneath: a sheet with openings between its beams, a hinge on each side, the catch.
    let under_ = drawn_in(&|q| lid(q), &o, 0.045);
    let hole = |a: Q, z: Q| round(&[(a[0], a[1], 0.04), (z[0], a[1], 0.04), (z[0], z[1], 0.04), (a[0], z[1], 0.04)], 3);
    b.on("bonnet", M::Paint).panel(&|q| lid(q), &under_, &[hole([-0.60, -2.20], [-0.05, -1.80]), hole([0.05, -2.20], [0.60, -1.80]), hole([-0.66, -1.72], [-0.05, -1.30]), hole([0.05, -1.72], [0.66, -1.30])], &Lay { gap: 0., r: 0.006, deep: 0.012, out: 0.034, flip: true, back: false, ..panel });
    b.on("bonnet", M::Steel).block(&Frame::at(add(lid([0., -2.462 + 0.07]), [0., 0., -0.045])), [-0.035, -0.02, -0.03], [0.035, 0.02, 0.01], 0.006);
    // ---- its face: an upright grille in a bright frame between square lamps, over a steel bumper
    let g0 = row(0.735);
    let grille = round(&[(-0.565, row(0.765), 0.03), (0.565, row(0.765), 0.03), (0.585, row(1.025), 0.03), (-0.585, row(1.025), 0.03)], 3);
    let ln = |x: f64, z: f64| body.nose(x, z);
    let lamp = round(&[(ln(0.635, 0.80)[0], ln(0.635, 0.80)[1], 0.015), (body.side(-2.365, 0.80)[0], body.side(-2.365, 0.80)[1], 0.02), (body.side(-2.365, 1.005)[0], body.side(-2.365, 1.005)[1], 0.02), (ln(0.635, 1.005)[0], ln(0.635, 1.005)[1], 0.015)], 3);
    let mut o = vec![[0., g0]];
    o.push([behind_lamp[behind_lamp.len() - 1][0] - 0.02, g0]);
    o.extend(back(&behind_lamp)[1..].iter().filter(|q| q[1] > g0 + 0.02));
    o.extend(back(&lid_front));
    let o = dedup([o[1..].to_vec(), flip(&o[1..o.len() - 1])].concat());
    b.on(c, M::Paint).panel(&hull, &o, &[grille.clone(), lamp.clone(), flip(&lamp)], &panel);
    let well = Lay { gap: 0., r: 0., deep: 0., out: -0.075, ..panel };
    b.on(c, M::Trim).panel(&hull, &grille, &[], &well);
    let inner = drawn_in(&hull, &grille, 0.040);
    b.on(c, M::Metal).panel(&hull, &grille, std::slice::from_ref(&inner), &Lay { gap: 0.001, out: 0.010, r: 0.006, deep: 0.03, ..panel });
    bars(b, c, &hull, [-0.55, 0.55], &[row(0.835), row(0.895), row(0.955)], 0.012, 0.024, M::Metal);
    for x in [-0.36, -0.12, 0.12, 0.36] { let q = [x, row(0.895)]; b.on(c, M::Trim).block(&Frame::at(mad(hull(q), [0., 1., 0.], 0.045)), [-0.012, -0.02, -0.12], [0.012, 0.02, 0.12], 0.003) }
    let bright: Vec<Q> = vec![ln(0.665, 0.985), ln(0.74, 0.985), body.side(-2.41, 0.985), body.side(-2.385, 0.985), body.side(-2.385, 0.83)];
    b.pair(|b| headlamp(b, c, &hull, &lamp, &[(ln(0.705, 0.895), 0.050), (ln(0.812, 0.895), 0.042)], &bright));
    // Bumper: a pressed beam standing before the skin.
    let bs = |q: Q| { let s = [q[0], row(0.58)]; let p = hull(s); let n = way(&hull, s); let n = unit([n[0], n[1], 0.]); let o = 0.045 + 0.028 * ease(0.46, 0.52, q[1]) * ease(0.735, 0.68, q[1]); let p = mad(p, n, o); [p[0], p[1], q[1]] };
    let be = body.side(-2.16, 0.60)[0];
    let hole = round(&[(-0.36, 0.505, 0.02), (0.36, 0.505, 0.02), (0.40, 0.605, 0.02), (-0.40, 0.605, 0.02)], 3);
    let fog = round(&[(0.60, 0.53, 0.02), (0.78, 0.53, 0.02), (0.78, 0.65, 0.02), (0.60, 0.65, 0.02)], 3);
    b.on(c, M::Metal).panel(&bs, &round(&[(-be, 0.46, 0.03), (be, 0.46, 0.03), (be, 0.735, 0.03), (-be, 0.735, 0.03)], 4), &[hole.clone(), fog.clone(), flip(&fog)], &Lay { r: 0.006, deep: 0.05, gap: 0., ..panel });
    for h in [&hole, &fog, &flip(&fog)] { b.on(c, M::Trim).panel(&bs, h, &[], &Lay { out: -0.045, ..well }) }
    for z in [0.53, 0.555, 0.58] { b.on(c, M::Trim).swept(&(0..=10).map(|i| add(bs([mix(-0.38, 0.38, i as f64 / 10.), z]), [0., 0.022, 0.])).collect::<Vec<_>>(), &|_| boxed(-0.010, -0.005, 0.010, 0.005, 0.002), [0., 0., 1.], false) }
    b.pair(|b| { let p = bs([0.69, 0.59]); bowl(b, c, &Frame::along(add(p, [0., 0.022, 0.]), [0.1, -1., 0.], [1., 0., 0.]), 0.045, M::Lamp); // A bracket through the bumper, a bow of thick bar on its pin.
        let at = [0.47, bs([0.47, 0.50])[1] - 0.004, 0.500];
        b.on(c, M::Steel).block(&Frame::at(at), [-0.055, -0.004, -0.045], [0.055, 0.02, 0.045], 0.006);
        b.on(c, M::Steel).slab(&Frame { o: [at[0], 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &round(&[(at[1] + 0.01, at[2] - 0.034, 0.004), (at[1] + 0.01, at[2] + 0.034, 0.004), (at[1] - 0.045, at[2] + 0.026, 0.024), (at[1] - 0.045, at[2] - 0.026, 0.024)], 4), -0.012, 0.012, 0.003);
        b.on(c, M::Plate).tube(&(0..=16).map(|i| { let a = std::f64::consts::PI * i as f64 / 16.; let (s, q) = a.sin_cos(); [at[0] + q * (0.029 + 0.012 * s), at[1] - 0.028 - 0.030 * s, at[2] - 0.072 * s] }).collect::<Vec<_>>(), &|t| 0.0105 + 0.004 * (1. - (2. * t - 1f64).abs()), 12);
        b.on(c, M::Metal).rod([at[0] - 0.045, at[1] - 0.028, at[2]], [at[0] + 0.045, at[1] - 0.028, at[2]], 0.0095, 12);
        for s in [-1., 1.] { b.on(c, M::Metal).turned(&Frame::along([at[0] + s * 0.041, at[1] - 0.028, at[2]], [s, 0., 0.], [0., 1., 0.]), &[[0.018, 0.], [0.018, 0.010], [0.014, 0.013], [0., 0.013]], 6) }
    });
    let s = b.on(c, M::Trim);
    s.swept(&(0..=12).map(|i| { let q = [mix(-be, be, i as f64 / 12.), 0.445]; add(bs(q), [0., 0.02, 0.]) }).collect::<Vec<_>>(), &|_| vec![[-0.05, 0.02], [-0.04, -0.04], [0.03, -0.055], [0.05, 0.02]], [0., 0., 1.], false);
    plate(b, c, add(bs([0., 0.668]), [0., -0.004, 0.]), [0., -1., 0.], 1.);
    // ---- wings, doors, sills
    let df = [[-1.060, sill], [-1.045, 0.60], [-1.020, 0.85], [-1.005, 1.02]];
    let dm = [[0.095, sill], [0.100, 0.70], [0.100, 1.00], [0.098, 1.08]];
    let dr = [[0.985, sill], [0.985, 0.62], [0.985, 0.90], [0.980, 1.08]];
    let (fl, ml, rl) = (up(e.along(&df)), up(e.along(&dm)), up(e.along(&dr)));
    let mut wing = back(&lid_side);
    wing.extend(&behind_lamp);
    wing.extend(cut(&fa, split_f[0], 9.));
    wing.push(body.side(-1.07, low));
    wing.extend(&fl);
    let wing = dedup(wing);
    let step = body.side.row(0.3);
    let sill_ = dedup([vec![[body.side(-1.07, low)[0], step], [body.side(1.03, low)[0], step]], vec![body.side(1.03, sill)], back(&e.along(&[[-1.065, sill], [0., sill], [1.03, sill]]))].concat());
    let front_door = dedup([fl.clone(), back(&ml), back(&e.along(&[df[0], [-0.4, sill], dm[0]]))[1..].to_vec()].concat());
    let rear_door = dedup([ml.clone(), back(&rl), back(&e.along(&[dm[0], [0.5, sill], dr[0]]))[1..].to_vec()].concat());
    // The cab's last hand's breadth, then the bed's side.
    let corner = [body.side(1.050, sill), body.side(1.050, 0.8), body.side(1.050, 1.05)];
    let post_ = dedup([rl.clone(), vec![[corner[2][0], belt]], back(&corner)].concat());
    let gate = body.tail(0.805, 0.8)[0];
    let bed_front = [body.side(1.105, 0.47), body.side(1.105, 0.8), body.side(1.105, 1.05)];
    let bed = dedup([vec![bed_front[0]], back(&[]), cut(&ra, -9., 9.).iter().rev().copied().collect::<Vec<_>>()].concat());
    let bed: Vec<Q> = { let mut o = vec![[bed_front[0][0], body.side(1.105, 0.47)[1]]]; o.extend(cut(&ra, -9., 9.)); let foot = body.side(2.30, 0.60); o.push(foot); o.push([gate, foot[1]]); o.push([gate, belt]); o.push([bed_front[2][0], belt]); o.extend(back(&bed_front[1..2])); let _ = bed; dedup(o) };
    let tl = round(&[(body.side(2.585, 0.80)[0], body.side(2.585, 0.80)[1], 0.02), (gate - 0.018, body.side(2.585, 0.80)[1], 0.02), (gate - 0.018, body.side(2.585, 1.07)[1], 0.02), (body.side(2.585, 1.07)[0], body.side(2.585, 1.07)[1], 0.02)], 3);
    let cap = body.side(1.52, 0.985);
    let doors = Lay { deep: 0.034, back: true, ..panel };
    let g = |y: f64, z: f64| body.pane(y, z);
    let g1 = body.glass.row(0.02);
    let post = |y: f64| [g(y, 1.15)[0], g1];
    let ff: Vec<Q> = dedup(vec![post(-0.855), g(-0.72, 1.255), g(-0.52, 1.440), g(-0.33, 1.620), g(-0.20, 1.692), g(-0.02, 1.706), g(0.092, 1.708), g(0.098, 1.40), post(0.100)]);
    let rf: Vec<Q> = dedup(vec![post(0.100), g(0.098, 1.40), g(0.092, 1.708), g(0.45, 1.708), g(0.66, 1.700), g(0.735, 1.655), g(0.80, 1.45), post(0.900)]);
    let lay_f = Lay { deep: 0.024, back: true, ..b.lay(0.10) };
    let soft = |o: Vec<Q>, r: f64| round(&o.iter().map(|q| (q[0], q[1], r)).collect::<Vec<_>>(), 5);
    let (wf, wr) = (soft(drawn_in(&house, &ff, 0.030), 0.035), soft(drawn_in(&house, &rf, 0.030), 0.045));
    let col9 = body.glass.col(9.75);
    let cage = dedup([vec![[body.glass.col(2.62), g1], [col9, g1]], (0..=10).map(|i| [mix(col9, body.glass.col(2.50), i as f64 / 10.), body.glass.row(4.35)]).collect()].concat());
    let over = |y: f64, a: f64, z: f64, w: f64| -> Vec<Q> { arc(y, TALL_R, r + w, a, z, 22).into_iter().chain(arc(y, TALL_R, r + 0.001, z, a, 22)).map(|q| body.side(q[0], q[1])).collect() };
    let ang = |z: f64| (180. / std::f64::consts::PI) * ((z - TALL_R) / r).asin();
    b.pair(|b| {
        b.on(c, M::Paint).panel(&hull, &wing, &[], &panel);
        b.on(c, M::Trim).panel(&hull, &boxed_at(&body.side(-1.165, 0.93), 0.05, 0.022), &[], &Lay { gap: 0., out: 0.006, deep: 0.008, ..panel });
        b.on(c, M::Trim).panel(&hull, &sill_, &[], &panel);
        b.on(c, M::Paint).panel(&hull, &post_, &[], &panel);
        b.on(c, M::Paint).panel(&hull, &bed, &[tl.clone(), disc(cap[0], cap[1], 0.080, 20)], &panel);
        b.on(c, M::Trim).panel(&hull, &disc(cap[0], cap[1], 0.080, 20), &[], &panel);
        lampset(b, &hull, &tl);
        for (y, a, z) in [(yf, 180. - ang(0.52), ang(low + 0.01)), (yr, 180. - ang(low + 0.02), ang(0.56))] {
            b.on(c, M::Trim).panel(&hull, &over(y, a, z, 0.062), &[], &Lay { gap: 0., r: 0.006, deep: 0.022, out: 0.016, ..b_lay(0.05, panel) });
            let o = over(y, a, z, 0.034);
            for i in [3usize, 8, 14, 19] { let q = o[i]; b.on(c, M::Steel).stud(mad(hull(q), way(&hull, q), 0.0155), way(&hull, q), 0.0075, 6) }
        }
        pillars(b, &house, &cage, [&ff, &rf], &b_lay(0.09, panel));
        b.bone("door_front_l", c, [0.90, -1.03, 0.80], [0., 0., 1.]);
        b.bone("door_rear_l", c, [0.90, 0.12, 0.80], [0., 0., 1.]);
        for (n, skin, frame, win, y) in [("door_front_l", &front_door, &ff, &wf, [-0.03, 0.030]), ("door_rear_l", &rear_door, &rf, &wr, [0.845, 0.905])] { door(b, &body, n, skin, frame, win, y, 0.985, &doors, &lay_f) }
        let top = |l: &[Q]| l[l.len() - 1][0];
        wiped(b, &body, "door_front_l", [top(&fl), top(&ml)], belt);
        wiped(b, &body, "door_rear_l", [top(&ml), top(&rl)], belt);
        wiped(b, &body, c, [top(&rl), corner[2][0]], belt);
        rubber(b, &body, c, &|t| { let (a, z) = (wing[0], wing[wing.len() - 1]); [mix(a[0], z[0], 0.04 + 0.95 * t), mix(a[1], z[1], 0.04 + 0.95 * t)] });
        mirror(b, "door_front_l", house(g(-0.70, 1.20)), 1.35, M::Trim);
        // A bar to step on.
        b.on(c, M::Steel).tube(&curve(&[[0.80, -1.02, 0.42], [0.965, -0.90, 0.385], [0.975, -0.60, 0.38], [0.975, 0.55, 0.38], [0.965, 0.90, 0.385], [0.80, 1.00, 0.42]], 5), &|_| 0.036, 12);
        for y in [-0.45, 0.42] { b.on(c, M::Rubber).block(&Frame::at([0.975, y, 0.417]), [-0.032, -0.20, -0.004], [0.032, 0.20, 0.004], 0.002) }
        liner(b, yf, TALL_R, r + 0.012, [0.52, 0.905]);
        liner(b, yr, TALL_R, r + 0.012, [0.56, 0.905]);
    });
    // ---- roof, glass
    let rim: Vec<Q> = (0..=36).map(|i| { let p = house([body.glass.col(i as f64 / 3.), body.glass.row(4.35)]); [p[0], p[1]] }).collect();
    let roof: Vec<Q> = dedup(rim.iter().copied().chain(rim.iter().rev().filter(|q| q[0] > 0.01).map(|q| [-q[0], q[1]])).collect());
    // Pressed ribs run along it.
    let top = |q: Q| { let p = body.top(q); let w = |x: f64| ease(0.028, 0.014, (q[0].abs() - x).abs()); [p[0], p[1], p[2] - 0.007 * (w(0.14) + w(0.36)) * ease(-0.20, -0.08, q[1]) * ease(0.78, 0.66, q[1])] };
    let l = Lay { deep: 0.03, back: true, ..b.lay(0.055) };
    b.on(c, M::Paint).panel(&top, &roof, &[], &l);
    let (sa, st, b0, b1) = (body.glass.col(2.60), body.glass.col(2.48), body.glass.row(0.05), body.glass.row(4.33));
    glaze(b, c, &house, &round(&[(-sa, b0, 0.03), (sa, b0, 0.03), (st, b1, 0.05), (-st, b1, 0.05)], 4), 0.030, 0.15);
    super::truck::wipers(b, c, &house, &[(-0.02, 0.36), (0.62, 0.36)], b0 + 0.012, 0.50);
    let hw = body.glass.long();
    let rear = [[col9, g1], [2. * hw - col9, g1], [2. * hw - col9, b1], [col9, b1]];
    let win = round(&[(col9 + 0.05, body.glass.row(0.35), 0.05), (2. * hw - col9 - 0.05, body.glass.row(0.35), 0.05), (2. * hw - col9 - 0.03, body.glass.row(3.7), 0.05), (col9 + 0.03, body.glass.row(3.7), 0.05)], 4);
    let l = Lay { deep: 0.02, ..b.lay(0.12) };
    b.on(c, M::Paint).panel(&house, &rear, std::slice::from_ref(&win), &l);
    glaze(b, c, &house, &win, 0.018, 0.16);
    b.on(c, M::Paint).block(&Frame::HERE, [-0.86, 1.045, 0.50], [0.86, 1.075, 1.125], 0.01);
    b.on(c, M::Red).block(&Frame::at(house([hw, body.glass.row(4.0)])), [-0.13, -0.01, -0.012], [0.13, 0.016, 0.012], 0.005);
    haul_bed(b, &body, [1.115, 2.655], gate);
    // ---- tailgate and the bumper under it
    b.bone("tailgate", c, [0., 2.62, 0.64], [1., 0., 0.]);
    let zt = body.tail(0.4, 0.63)[1];
    let t = [[gate, zt], [gate, belt]];
    let skin = dedup([t.to_vec(), round_back(&t)].concat());
    let skin = vec![skin[0], [2. * whole - gate, zt], [2. * whole - gate, belt], [gate, belt]];
    let pull = [whole, body.tail(0., 1.03)[1]];
    let hand = boxed_at(&pull, 0.13, 0.030);
    let press = |q: Q| { let p = hull(q); let (x, z) = ((q[0] - whole).abs(), p[2]); let k = ease(0.70, 0.67, x) * ease(0.70, 0.73, z) * ease(0.955, 0.925, z); [p[0], p[1] - 0.012 * k, p[2]] };
    b.on("tailgate", M::Paint).panel(&press, &skin, std::slice::from_ref(&hand), &Lay { deep: 0.055, back: true, ..b_lay(0.05, panel) });
    b.on("tailgate", M::Trim).panel(&hull, &hand, &[], &Lay { gap: 0., out: -0.03, deep: 0., r: 0., ..panel });
    b.on("tailgate", M::Trim).block(&Frame::at(add(hull(pull), [0., 0.004, 0.008])), [-0.105, -0.012, -0.012], [0.105, 0.010, 0.018], 0.006);
    // Inside it: ribs pressed into the sheet, a plate over the latch with its screws, a black cap; bolts of the locks at both sides.
    {
        let f = { let q = [whole, (zt + belt) / 2.]; Frame { o: [0., hull(q)[1] - 0.060, 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] } };
        b.on("tailgate", M::Paint).slab(&f, &boxed(-0.745, 0.675, 0.745, 1.075, 0.02), 0., 0.010, 0.004);
        for i in 0..11 { let x = mix(-0.66, 0.66, i as f64 / 10.); if x.abs() < 0.20 { continue } b.on("tailgate", M::Paint).slab(&f, &boxed(x - 0.036, 0.705, x + 0.036, 1.045, 0.018), 0.008, 0.021, 0.006) }
        b.on("tailgate", M::Trim).slab(&f, &boxed(-0.19, 0.76, 0.19, 1.0, 0.02), 0.008, 0.018, 0.004);
        for (x, z) in [(-0.165, 0.785), (0.165, 0.785), (-0.165, 0.975), (0.165, 0.975), (0., 0.785), (0., 0.975)] { b.on("tailgate", M::Steel).stud(f.of([x, z, 0.018]), f.z, 0.0065, 8) }
        b.on("tailgate", M::Trim).block(&f, [-0.752, 1.070, -0.016], [0.752, 1.098, 0.016], 0.008);
        for (s, tag) in [(-1., "r"), (1., "l")] {
            b.on("tailgate", M::Metal).block(&f, [s * 0.752 - 0.012, 1.0, -0.035], [s * 0.752 + 0.012, 1.045, 0.004], 0.003);
            // A strap of wire each side holds it when it is down.
            let y = f.o[1];
            cable(b, c, "tailgate", tag, [s * 0.772, y - 0.165, 1.02], [s * 0.772, y - 0.040, 1.02], 0.0055, 0.72);
            b.on(c, M::Steel).block(&Frame::HERE, [s * 0.788 - 0.008, y - 0.215, 0.985], [s * 0.788 + 0.008, y - 0.115, 1.065], 0.003);
            b.on("tailgate", M::Steel).block(&Frame::HERE, [s * 0.760 - 0.006, y - 0.055, 1.0], [s * 0.760 + 0.006, y + 0.01, 1.04], 0.002);
            for x in [0.45, 0.60] { b.on(c, M::Steel).rod([s * x, 2.62, 0.64], [s * (x + 0.10), 2.62, 0.64], 0.014, 10) }
        }
    }
    let y = hull([whole, body.side.row(3.)])[1];
    b.on(c, M::Metal).slab(&Frame { o: [0.; 3], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &round(&[(y - 0.10, 0.44, 0.02), (y + 0.10, 0.45, 0.03), (y + 0.12, 0.56, 0.02), (y + 0.02, 0.625, 0.01), (y - 0.10, 0.625, 0.01)], 3), -0.86, 0.86, 0.02);
    b.on(c, M::Trim).block(&Frame::at([0., y + 0.055, 0.612]).turn(0, -36.), [-0.42, -0.05, -0.004], [0.42, 0.05, 0.010], 0.004);
    b.on(c, M::Steel).block(&Frame::at([0., y + 0.10, 0.43]), [-0.045, -0.30, -0.045], [0.045, 0.06, 0.03], 0.01);
    b.on(c, M::Metal).turned(&Frame::at([0., y + 0.135, 0.46]), &[[0.022, -0.02], [0.013, 0.], [0.013, 0.02], [0.024, 0.035], [0.024, 0.055], [0.012, 0.068]], 16);
    plate(b, c, [0.36, y + 0.122, 0.515], [0., 1., 0.05], 1.);
    mouth(b, c, &Frame::along([-0.62, y + 0.05, 0.40], [-0.2, 1., -0.1], [1., 0., 0.]), 0.036, 0.20);
    // ---- in it, under it
    cabin(b, &Room { front: -1.03, wide: 0.76, floor: 0.50, dash: 1.115, seats: vec![(0.40, -0.10, true), (0.40, 0.66, false)], bench: true, back: 1.05, drive: 0.40 });
    shelf(b, &|x| house([x * body.glass.col(2.60), body.glass.row(0.05)]), -1.03, 1.115);
    under(b, 0.40, &[-2.4, 2.55], 0.60);
    b.on(c, M::Trim).slab(&Frame::HERE, &[[-0.78, -1.75], [0.78, -1.75], [0.80, -2.36], [0.50, -2.50], [0., -2.53], [-0.50, -2.50], [-0.80, -2.36]], 0.425, 0.437, 0.);
    motor(b, [-2.34, -1.16], [0.56, 1.06], 0.55, [0.625, yf + 0.03, 0.884]);
    let w = Wheel { r: TALL_R, wide: 0.265, rim: 0.222, tread: Tread::Rough, kind: Rim::Steel, disc: 0.160 };
    axles(b, &w, 0.800, [yf, yr]);
    b.on(c, M::Steel).rod([-0.75, yr, TALL_R], [0.75, yr, TALL_R], 0.045, 14);
    b.on(c, M::Steel).turned(&Frame { o: [0.10, yr, TALL_R], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &[[0.05, -0.17], [0.13, -0.13], [0.16, -0.04], [0.16, 0.04], [0.09, 0.13], [0.05, 0.22]], 16);
}

/// A tall lamp at the back, let into an opening: brake, turn and reversing lamp one over the other.
fn lampset(b: &mut Rig, s: &dyn Fn(Q) -> P, o: &[Q]) {
    let (lo, hi) = o.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), q| ([l[0].min(q[0]), l[1].min(q[1])], [h[0].max(q[0]), h[1].max(q[1])]));
    let r = ((hi[0] - lo[0]) * 0.5 - 0.021).min((hi[1] - lo[1]) / 7.4);
    let at = |v: f64| [(lo[0] + hi[0]) / 2., mix(lo[1], hi[1], v)];
    tail_lamp(b, "chassis", s, o, 0.045, [0.006, 0.013], &[(at(0.80), r, M::Red), (at(0.50), r, M::Amber), (at(0.20), r, M::Plate)]);
}

/// The bed: a ribbed floor, inner walls with the wheels' boxes, rails on top with hooks.
fn haul_bed(b: &mut Rig, body: &Body, y: [f64; 2], gate: f64) {
    let c = "chassis";
    let x = 0.800;
    let z = 0.655;
    let n = 13;
    let w = 2. * x / n as f64;
    let mut l: Vec<Q> = vec![];
    for i in 0..n { let a = -x + w * i as f64; l.extend([[a, z], [a + w * 0.045, z + 0.017], [a + w * 0.10, z + 0.020], [a + w * 0.54, z + 0.020], [a + w * 0.595, z + 0.017], [a + w * 0.64, z]]) }
    l.push([x, z]);
    b.on(c, M::Trim).loft(&[y[0] + 0.03, y[1] - 0.05].map(|y| l.iter().rev().map(|q| [q[0], y, q[1]]).collect::<Vec<P>>()), false, [false; 2]);
    b.on(c, M::Trim).block(&Frame::HERE, [-x, y[0], z - 0.02], [x, y[0] + 0.03, 1.12], 0.008);
    b.on(c, M::Steel).block(&Frame::HERE, [-x, y[0] + 0.02, z - 0.05], [x, y[1] - 0.06, z - 0.005], 0.004);
    // A sill of bare metal where the load goes over it, screwed down.
    b.on(c, M::Metal).slab(&Frame { o: [0.; 3], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[y[1] - 0.115, z + 0.021], [y[1] - 0.115, z + 0.017], [y[1] - 0.062, z - 0.03], [y[1] - 0.050, z - 0.03], [y[1] - 0.050, z + 0.022], [y[1] - 0.055, z + 0.026]], -x + 0.03, x - 0.03, 0.);
    for i in 0..9 { b.on(c, M::Steel).stud([mix(-x + 0.10, x - 0.10, i as f64 / 8.), y[1] - 0.085, z + 0.024], [0., 0., 1.], 0.007, 8) }
    b.pair(|b| {
        b.on(c, M::Trim).block(&Frame::HERE, [x - 0.012, y[0] + 0.02, z - 0.02], [x + 0.012, y[1] - 0.045, 1.125], 0.004);
        for i in 0..3 { let zz = 0.78 + 0.11 * i as f64; b.on(c, M::Trim).block(&Frame::HERE, [x - 0.022, y[0] + 0.06, zz], [x - 0.008, y[1] - 0.09, zz + 0.045], 0.007) }
        b.on(c, M::Trim).slab(&Frame { o: [0.58, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &round(&[(1.12, z, 0.), (1.92, z, 0.), (1.84, 0.90, 0.07), (1.20, 0.90, 0.07)], 4), 0., x - 0.58, 0.012);
        // A cap along the top: from the skin's edge in over the wall.
        let s0 = body.side(y[0] + 0.005, 1.08)[0];
        let m = 14;
        let rings: Vec<Vec<P>> = (0..=m).map(|i| { let q = [mix(s0, gate - 0.012, i as f64 / m as f64), body.side.row(9.)]; let p = body.hull(q); vec![[p[0] + 0.004, p[1], p[2] - 0.016], [p[0] + 0.006, p[1], p[2] + 0.004], [p[0] - 0.012, p[1], p[2] + 0.018], [x - 0.012, p[1].min(y[1]), p[2] + 0.018], [x - 0.026, p[1].min(y[1]), p[2] + 0.004], [x - 0.026, p[1].min(y[1]), p[2] - 0.035]] }).collect();
        b.on(c, M::Trim).loft(&rings, true, [true; 2]);
        for t in [y[0] + 0.25, 1.52, y[1] - 0.25] { b.on(c, M::Steel).tube(&curve(&[[x - 0.02, t - 0.05, 0.98], [x - 0.05, t - 0.04, 0.985], [x - 0.05, t + 0.04, 0.985], [x - 0.02, t + 0.05, 0.98]], 3), &|_| 0.0055, 6) }
    });
}
