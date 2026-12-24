//! A hatchback of five doors and a pickup: one shell drawn over rows of points, its doors, lids, lamps and glass cut
//! out of it along lines drawn as on a plan.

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
        let g = p.foot.len();
        let bow = |i: usize, t: f64| { let (a, b) = (p.foot[i], p.roof[i]); let q = lerp(a, b, t); let o = unit([(b[1] - a[1]).abs().min(1.) * 0. + q[0], (q[1] - 0.4) * 0.5, 0.]); mad(q, o, 4. * t * (1. - t) * 0.018) };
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

/// A line drawn from the side, over the skin.
fn from_side(b: &Body, l: &[Q], step: f64) -> Vec<Q> { walked(l, step).into_iter().map(|q| b.side(q[0], q[1])).collect() }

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
pub fn bars(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, x: [f64; 2], y: &[f64], inn: f64, h: f64, m: M) {
    let n = b.sides(14, 2);
    for y in y {
        let line: Vec<P> = (0..=n).map(|i| { let q = [mix(x[0], x[1], i as f64 / n as f64), *y]; mad(s(q), way(s, q), -inn) }).collect();
        b.on(bone, m).swept(&line, &|_| vec![[-h * 1.3, -h * 0.5], [h * 1.3, -h * 0.5], [h * 1.3, h * 0.1], [h * 0.6, h * 0.5], [-h * 0.6, h * 0.5], [-h * 1.3, h * 0.1]], [0., 0., 1.], false);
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
    let line: Vec<P> = bright.iter().map(|q| mad(s(*q), way(s, *q), -0.022)).collect();
    b.on(bone, M::Lamp).swept(&line, &|_| boxed(-0.006, -0.006, 0.006, 0.006, 0.003), [0., 0., 1.], false);
    b.on(bone, M::Glass).panel(s, hole, &[], &Lay { gap: 0.002, r: 0.002, deep: 0.004, out: 0.001, ..l });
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
    let hood = [[0.650, -1.80], [0.700, -1.60], [0.722, -1.35], [0.735, -1.10], [0.742, -0.90]];
    let nose = [[0., -2.015], [0.30, -1.995], [0.54, -1.92]];
    let lid_front: Vec<Q> = nose.iter().chain(&hood[..1]).map(|q| body.over(q[0], q[1])).collect();
    let lid_side: Vec<Q> = hood.iter().map(|q| body.over(q[0], q[1])).collect();
    let fa = arch(yf, HATCH_R, r, low);
    let ra = arch(yr, HATCH_R, r, low);
    let cut = |a: &[Q], from: f64, to: f64| -> Vec<Q> { a.iter().filter(|q| q[0] > from && q[0] < to).map(|q| body.side(q[0], q[1])).collect() };
    let split_f = [yf - 0.3225, 0.50];
    let behind_lamp = e.along(&[[-1.790, 0.735], [-1.775, 0.66], [-1.745, 0.555], split_f]);
    let df = [[-0.930, sill], [-0.905, 0.45], [-0.878, 0.70], [-0.866, 0.87]];
    let dm = [[0.105, sill], [0.112, 0.52], [0.108, 0.80], [0.104, 0.90]];
    let dr = [[0.880, sill], [0.888, 0.42], [0.925, 0.56], [0.995, 0.70], [1.035, 0.82], [1.045, 0.925]];
    let (fl, ml, rl) = (up(e.along(&df)), up(e.along(&dm)), up(e.along(&dr)));
    let split_r = [yr + 0.3225, 0.50];
    let gate = [body.tail(0.665, 0.625)[0], body.tail(0.70, 0.80)[0], body.tail(0.665, 0.95)[0]];
    let bump_r: Vec<Q> = [e.along(&[split_r, [1.76, 0.555], [1.86, 0.590]]), vec![[mix(body.side(1.86, 0.59)[0], gate[0], 0.5), body.side(1.93, 0.60)[1]], [gate[0], body.tail(0.665, 0.612)[1]]]].concat();
    // ---- bonnet, on a bone at its back edge
    b.bone("bonnet", c, [0., -0.92, 0.90], [1., 0., 0.]);
    let mut o: Vec<Q> = nose[1..].iter().chain(&hood).copied().collect();
    let half = o.clone();
    o.extend([[0.50, -0.985], [0.25, -1.025], [0., -1.035], [-0.25, -1.025], [-0.50, -0.985]]);
    o.extend(half.iter().rev().map(|q| [-q[0], q[1]]));
    o.push(nose[0]);
    b.on("bonnet", M::Paint).panel(&|q| body.lid(q), &o, &[], &Lay { deep: 0.022, back: true, ..panel });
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
    let bright: Vec<Q> = [(0.415, 0.632), (0.50, 0.652), (0.60, 0.668)].iter().map(|q| body.nose(q.0, q.1)).chain([body.side(-1.90, 0.678), body.side(-1.845, 0.672)]).collect();
    b.pair(|b| {
        headlamp(b, c, &hull, &lamp, &[(body.nose(0.505, 0.606), 0.030), (body.nose(0.60, 0.613), 0.033)], &bright);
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
    let ff: Vec<Q> = dedup(vec![post(-0.735), g(-0.60, 1.035), g(-0.38, 1.185), g(-0.16, 1.312), g(-0.02, 1.352), g(0.106, 1.363), g(0.112, 1.15), post(0.112)]);
    let rf: Vec<Q> = dedup(vec![post(0.112), g(0.112, 1.15), g(0.106, 1.363), g(0.45, 1.368), g(0.78, 1.352), g(1.00, 1.300), g(1.17, 1.185), g(1.21, 1.09), post(1.045)]);
    let lay_f = Lay { deep: 0.022, back: true, ..b.lay(0.10) };
    let wf = drawn_in(&house, &ff, 0.034);
    let wr = drawn_in(&house, &rf, 0.034);
    let cage = dedup([vec![[body.glass.col(2.62), g0], [body.glass.col(9.42), g0]], (0..=10).map(|i| [body.glass.col(mix(9.42, 2.50, i as f64 / 10.)), body.glass.row(4.35)]).collect()].concat());
    b.pair(|b| {
        b.on(c, M::Paint).panel(&hull, &wing, &[], &panel);
        b.on(c, M::Amber).panel(&hull, &boxed_at(&body.side(-0.990, 0.715), 0.045, 0.008), &[], &Lay { gap: 0., out: 0.0045, deep: 0.006, ..panel });
        b.on(c, M::Trim).panel(&hull, &sill_, &[], &panel);
        b.on(c, M::Paint).panel(&hull, &quarter, &[tl.clone(), disc(cap[0], cap[1], 0.075, 20)], &panel);
        b.on(c, M::Paint).panel(&hull, &disc(cap[0], cap[1], 0.075, 20), &[], &Lay { step: 0.03 * 1., ..panel });
        b.on(c, M::Red).panel(&hull, &tl, &[], &Lay { gap: 0.001, out: -0.001, deep: 0.03, ..panel });
        b.on(c, M::Paint).panel(&house, &cage, &[ff.clone(), rf.clone()], &b_lay(0.09, panel));
        b.bone("door_front_l", c, [0.86, -0.89, 0.60], [0., 0., 1.]);
        b.bone("door_rear_l", c, [0.86, 0.13, 0.60], [0., 0., 1.]);
        for (n, skin, frame, win, y) in [("door_front_l", &front_door, &ff, &wf, [-0.02, 0.040]), ("door_rear_l", &rear_door, &rf, &wr, [0.84, 0.905])] {
            b.on(n, M::Paint).panel(&hull, skin, &[], &doors);
            b.on(n, M::Trim).panel(&house, frame, std::slice::from_ref(win), &lay_f);
            glaze(b, n, &house, win, 0.012, 0.16);
            // Its handle, over a hollow.
            let (p, q) = (body.side(y[0] - 0.075, 0.808), body.side(y[1], 0.812));
            let at = |t: f64, o: f64| { let q = [mix(p[0], q[0], t), mix(p[1], q[1], t)]; mad(hull(q), way(&hull, q), o) };
            b.on(n, M::Trim).panel(&hull, &boxed(p[0] - 0.012, p[1] - 0.017, q[0] + 0.012, q[1] + 0.013, 0.012), &[], &Lay { gap: 0., r: 0.001, deep: 0.001, out: 0.0012, ..panel });
            b.on(n, M::Paint).swept(&[at(0., 0.002), at(0.04, 0.022), at(0.14, 0.030), at(0.5, 0.034), at(0.86, 0.030), at(0.96, 0.022), at(1., 0.002)], &|_| boxed(-0.0085, -0.012, 0.0085, 0.012, 0.006), [0., 0., 1.], false);
        }
        mirror(b, "door_front_l", house(g(-0.60, 0.985)), 1.05, M::Paint);
    });
    // ---- roof, windscreen
    let rim: Vec<Q> = (0..=36).map(|i| { let p = house([body.glass.col(i as f64 / 3.), body.glass.row(4.35)]); [p[0], p[1]] }).collect();
    let roof: Vec<Q> = dedup(rim.iter().copied().chain(rim.iter().rev().filter(|q| q[0] > 0.01).map(|q| [-q[0], q[1]])).collect());
    let l = Lay { deep: 0.03, back: true, ..b.lay(0.13) };
    b.on(c, M::Paint).panel(&|q| body.top(q), &roof, &[], &l);
    let (sa, st) = (body.glass.col(2.60), body.glass.col(2.48));
    let (b0, b1) = (body.glass.row(0.05), body.glass.row(4.33));
    let screen = round(&[(-sa, b0, 0.03), (sa, b0, 0.03), (st, b1, 0.05), (-st, b1, 0.05)], 4);
    glaze(b, c, &house, &screen, 0.030, 0.15);
    // ---- tailgate, on a bone at the roof's back edge
    b.bone("tailgate", c, [0., 1.60, 1.36], [1., 0., 0.]);
    let hw = body.glass.long();
    let up_g = round(&[(body.glass.col(9.45), g0, 0.01), (2. * hw - body.glass.col(9.45), g0, 0.01), (2. * hw - body.glass.col(9.45), b1, 0.02), (body.glass.col(9.45), b1, 0.02)], 2);
    let win = drawn_in(&house, &up_g, 0.055);
    let l = Lay { deep: 0.025, back: true, ..b.lay(0.10) };
    b.on("tailgate", M::Paint).panel(&house, &up_g, std::slice::from_ref(&win), &l);
    glaze(b, "tailgate", &house, &win, 0.014, 0.16);
    let t = [[gate[0], bump_r[bump_r.len() - 1][1]], [gate[1], body.side.row(6.)], [gate[2], belt]];
    let lower = dedup([vec![t[0], [whole, t[0][1]]], round_back(&t)[..].iter().rev().copied().collect::<Vec<_>>(), back(&t)[..].to_vec()].concat());
    let bar = [body.side.row(5.55), body.side.row(6.9)];
    let strip = boxed(gate[1] + 0.012, bar[0], 2. * whole - gate[1] - 0.012, bar[1], 0.01);
    b.on("tailgate", M::Paint).panel(&hull, &lower, std::slice::from_ref(&strip), &doors);
    b.on("tailgate", M::Red).panel(&hull, &strip, &[], &Lay { gap: 0.001, deep: 0.02, out: -0.001, ..panel });
    // A lip over its glass.
    let n = b.sides(14, 2);
    let sp: Vec<P> = (0..=n).map(|i| { let q = [mix(body.glass.col(9.7), 2. * hw - body.glass.col(9.7), i as f64 / n as f64), body.glass.row(4.30)]; add(house(q), [0., 0.045, 0.006]) }).collect();
    b.on("tailgate", M::Paint).swept(&sp, &|t| { let k = 0.55 + 0.45 * (1. - (2. * t - 1.).powi(8)); vec![[-0.075 * k, -0.004], [0.070 * k, -0.020], [0.085 * k, -0.012], [0.080 * k, 0.001], [-0.02 * k, 0.012], [-0.080 * k, 0.006]] }, [0., 0., 1.], false);
    // ---- back bumper
    let foot = body.side(ra[ra.len() - 1][0], low + 0.01);
    let mut o = vec![[whole, bottom], [mix(foot[0], whole, 0.5), bottom], [foot[0], bottom]];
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
        for (y, a, z) in [(yf, r + 0.012, [0.50, 0.872]), (yr, r + 0.012, [0.50, 0.878])] {
            let s = b.on(c, M::Trim);
            let l: Vec<Q> = arc(y, HATCH_R, a, -12., 192., 18);
            s.loft(&[l.iter().map(|q| [z[0], q[0], q[1]]).collect(), l.iter().map(|q| [z[1], q[0], q[1]]).collect()], false, [false; 2]);
            s.slab(&Frame { o: [z[0] - 0.01, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &l, 0., 0.012, 0.);
        }
    });
    plate(b, "tailgate", body.hull([whole, body.side.row(4.35)]), way(&hull, [whole, body.side.row(4.35)]));
    plate(b, c, mad(body.hull([0., row(0.485)]), [0., -1., 0.], 0.004), way(&hull, [0., row(0.485)]));
    // ---- under it, in it, and what it rolls on
    cabin(b, &Room { front: -0.92, wide: 0.70, floor: 0.27, dash: 0.905, seats: vec![(0.36, -0.02, true), (0.36, 0.84, false)], bench: true, back: 1.55, drive: 0.36 });
    under(b, 0.21, &[-2.0, 2.0], 0.62);
    let w = Wheel { r: HATCH_R, wide: 0.215, rim: 0.225, tread: Tread::Road, kind: Rim::Alloy, disc: 0.152 };
    axles(b, &w, 0.775, [yf, yr]);
}

fn b_lay(step: f64, l: Lay) -> Lay { Lay { step: step * l.step / 0.075, ..l } }

/// A number plate with nothing on it, in its frame.
pub fn plate(b: &mut Rig, bone: &str, at: P, out: P) {
    let f = Frame::along(at, out, [1., 0., 0.]);
    b.on(bone, M::Trim).block(&f, [-0.265, -0.062, -0.01], [0.265, 0.062, 0.006], 0.004);
    b.on(bone, M::Lamp).block(&f, [-0.255, -0.052, 0.004], [0.255, 0.052, 0.0085], 0.001);
}

/// What is inside a cabin.
pub struct Room { pub front: f64, pub wide: f64, pub floor: f64, pub dash: f64, pub seats: Vec<(f64, f64, bool)>, pub bench: bool, pub back: f64, pub drive: f64 }

pub fn cabin(b: &mut Rig, r: &Room) {
    let c = "chassis";
    let w = r.wide;
    // Floor, tunnel, bulkhead.
    let s = b.on(c, M::Cabin);
    s.block(&Frame::HERE, [-w - 0.08, r.front + 0.12, r.floor - 0.03], [w + 0.08, r.back, r.floor], 0.005);
    s.block(&Frame::HERE, [-w - 0.02, r.front - 0.04, r.floor], [w + 0.02, r.front + 0.13, r.dash - 0.08], 0.02);
    s.block(&Frame::HERE, [-0.13, r.front + 0.2, r.floor], [0.13, r.front + 1.45, r.floor + 0.20], 0.03);
    // The dash: one long moulding, its hood over the dials, a screen, vents.
    let y = r.front;
    let o = |k: f64| -> Vec<Q> { round(&[(-0.02, r.dash - 0.05, 0.02), (0.30 + 0.02 * k, r.dash - 0.012 + 0.02 * k, 0.05), (0.42, r.dash - 0.055, 0.03), (0.37, r.dash - 0.19, 0.04), (0.28, r.dash - 0.34, 0.05), (0.02, r.dash - 0.36, 0.02)], 3) };
    let xs = [-w - 0.05, -w * 0.82, -r.drive - 0.21, -r.drive - 0.15, -r.drive + 0.15, -r.drive + 0.21, 0., w * 0.8, w + 0.05];
    let ks = [0., 0., 0., 1.6, 1.6, 0., 0., 0., 0.];
    let rings: Vec<Vec<P>> = xs.iter().zip(ks).map(|(x, k)| o(k).iter().map(|q| [-*x, y + q[0], q[1]]).collect()).collect();
    s.loft(&rings, true, [true; 2]);
    s.block(&Frame::at([0., y + 0.40, r.dash + 0.02]).turn(0, -12.), [-0.135, -0.012, -0.075], [0.135, 0.008, 0.075], 0.008);
    b.on(c, M::Glow).block(&Frame::at([0., y + 0.40, r.dash + 0.02]).turn(0, -12.), [-0.122, 0.004, -0.064], [0.122, 0.0095, 0.064], 0.001);
    b.on(c, M::Glow).block(&Frame::at([r.drive, y + 0.375, r.dash - 0.035]).turn(0, -18.), [-0.12, 0., -0.045], [0.12, 0.014, 0.045], 0.002);
    for x in [-w * 0.86, -0.17, 0.17, w * 0.86] {
        let f = Frame::at([x, y + 0.405, r.dash - 0.11]).turn(0, -8.);
        b.on(c, M::Metal).block(&f, [-0.055, 0., -0.032], [0.055, 0.010, 0.032], 0.003);
        for k in 0..3 { b.on(c, M::Cabin).block(&f, [-0.049, 0.004, -0.024 + 0.0165 * k as f64], [0.049, 0.014, -0.012 + 0.0165 * k as f64], 0.002) }
    }
    // The stick, and pedals.
    b.on(c, M::Cabin).turned(&Frame::at([0., y + 0.78, r.floor + 0.19]).turn(0, 10.), &[[0.06, 0.], [0.045, 0.02], [0.012, 0.04], [0.010, 0.10], [0.022, 0.115], [0.026, 0.145], [0.016, 0.168], [0., 0.172]], 12);
    for x in [-0.11, 0., 0.10] { b.on(c, M::Steel).block(&Frame::at([r.drive + x, y + 0.24, r.floor + 0.12]).turn(0, 35.), [-0.03, -0.006, -0.045], [0.03, 0.006, 0.045], 0.003) }
    let f = Frame::along([r.drive, y + 0.53, r.dash - 0.075], [0., 0.90, 0.43], [1., 0., 0.]);
    b.bone("steering", c, f.o, f.z);
    b.on(c, M::Cabin).turned(&f, &[[0.045, -0.24], [0.045, -0.05], [0.036, -0.035]], 12);
    b.on(c, M::Cabin).rod(f.of([-0.15, 0., -0.06]), f.of([0.15, 0., -0.06]), 0.009, 6);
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
    s.tube(&curve(&[[0.12, y[0] + 0.8, z - 0.03], [0.08, -0.4, z - 0.045], [0.10, 0.6, z - 0.045], [0.30, y[1] - 0.9, z - 0.03], [0.50, y[1] - 0.3, z + 0.03]], 5), &|_| 0.028, 8);
    s.block(&Frame::HERE, [0.02, 0.1, z - 0.085], [0.20, 0.62, z - 0.01], 0.03);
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
        let mut spring = Shell::default();
        strut(b.on("chassis", M::Steel), &mut spring, [x - 0.12, y, z - 0.02], [x - 0.20, y + 0.03, z + 0.36], 0.050, 0.0065, 5.);
        b.on("chassis", M::Second).add(&spring);
    });
}

fn boxed_at(q: &Q, w: f64, h: f64) -> Vec<Q> { boxed(q[0] - w, q[1] - h, q[0] + w, q[1] + h, h * 0.7) }

/// Neighbours that are one place made one.
pub fn dedup(o: Vec<Q>) -> Vec<Q> {
    let mut out: Vec<Q> = Vec::new();
    for q in o { if out.last().is_none_or(|l| (l[0] - q[0]).hypot(l[1] - q[1]) > 2e-3) { out.push(q) } }
    while out.len() > 3 && { let (a, b) = (out[0], out[out.len() - 1]); (a[0] - b[0]).hypot(a[1] - b[1]) < 2e-3 } { out.pop(); }
    out
}
