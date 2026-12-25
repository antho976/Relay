//! What is mounted on a body: a medallion on a breastplate, a gem on a hood, a buckle. Its place is
//! a bone, how far along it and how many degrees round it (`spine_04:.5@0`); it goes on the
//! outermost of what is worn there, flat on it or bent to it.

use super::math::Trs;
use super::Figure;
use crate::recipe::{BoneRecipe, Span, Spot};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::Mesh;

/// Farther apart than this, on the way out, is another thing: an arm before the chest.
const WORN: f32 = 0.08;
/// And a skirt that stands off it is met up to so far.
const LOOSE: f32 = 0.35;
/// So many places a side is the ground under it looked at.
const GRID: usize = 25;

/// Whether a place says how far round its bone it is: then it is on the surface.
pub fn is(s: &Spot) -> bool {
    matches!(s, Spot::On(s) if s.contains('@'))
}

/// A figure's bones as a recipe writes them, for places read off them.
pub fn bones(f: &Figure, g: &[Trs]) -> Vec<BoneRecipe> {
    f.joints.iter().zip(g).map(|(j, g)| BoneRecipe { name: j.name.clone(), parent: j.parent.map(|p| f.joints[p].name.clone()), at: Spot::At(g.t.map(f64::from)), rot: [0.; 3], socket: false, span: Span::default() }).collect()
}

/// Where the surface is at a place such as `spine_04:.5@20`, and the way out of it.
pub fn point(bones: &[BoneRecipe], on: &Bvh, s: &str) -> Result<(V3, V3), String> { point_on(bones, on, s, &|_, _| false) }

/// The same, where `far` tells of a face, met at a place, whether it is of what is worn there however far off the body it stands: a skirt.
pub fn point_on(bones: &[BoneRecipe], on: &Bvh, s: &str, far: &dyn Fn(usize, V3) -> bool) -> Result<(V3, V3), String> {
    let look = |s: &str| crate::star_lines::look(bones, s).map(|l| { let l = l.map(|x| x as f32); ([l[0], l[1], l[2]], unit([l[3], l[4], l[5]])) }).map_err(|e| e.to_string());
    let (o, d) = look(s)?;
    if let Some(at) = met(on, o, d, far) { return Ok((at, d)) }
    // Past the end of the bone and of the body with it: round that end, as far on as is asked or, farther than it goes, at its very tip.
    if let Some((share, rest)) = s.split_once(':').and_then(|(_, r)| r.split_once('@')).and_then(|(a, r)| Some((a.trim().parse::<f32>().ok().filter(|a| !(0. ..=1.).contains(a))?, r))) {
        let (from, _) = look(&format!("{}:{}@{rest}", s.split(':').next().unwrap_or(s), if share < 0. { 0 } else { 1 }))?;
        let (past, way) = (len(sub(o, from)), unit(sub(o, from)));
        let near = (1..=18).filter_map(|k| {
            let a = (k as f32 * 5.).to_radians();
            let d = unit(add(mul(d, a.cos()), mul(way, a.sin())));
            met(on, from, d, far).map(|at| ((dot(sub(at, from), way) - past).abs(), at, d))
        }).min_by(|a, b| a.0.total_cmp(&b.0));
        if let Some((_, at, d)) = near { return Ok((at, d)) }
    }
    Err(format!("there is nothing to mount it on at {s:?}: the body has no skin that way"))
}

/// The outermost of what is worn on the way out from a point.
fn met(on: &Bvh, o: V3, d: V3, far: &dyn Fn(usize, V3) -> bool) -> Option<V3> {
    // A ray right along where two triangles meet can slip between them: then one a hair beside it is asked.
    let side = unit(if d[2].abs() < 0.9 { cross(d, [0., 0., 1.]) } else { cross(d, [1., 0., 0.]) });
    [0f32, 3e-4, -7e-4].iter().find_map(|by| {
        let o = add(o, mul(add(side, cross(d, side)), *by));
        let (mut from, mut met) = (0f32, None::<f32>);
        while let Some(h) = on.ray(add(o, mul(d, from)), d, met.map_or(0.6, |t| (LOOSE - (from - t)).max(0.))) {
            let [p, q, r] = on.triangles()[h.tri as usize];
            from += h.t + 1e-5;
            if met.is_some_and(|t| from - t > WORN) && !far(h.tri as usize, add(o, mul(d, from))) { break }
            if dot(cross(sub(q, p), sub(r, p)), d) > 0. { met = Some(from) }
        }
        met
    }).map(|t| add(o, mul(d, t)))
}

/// The ground under a thing laid on a surface: a frame, and how far it rises over that.
#[derive(Clone)]
pub struct Ground {
    /// Right, up and out.
    ways: [V3; 3],
    at: V3,
    half: [f32; 2],
    high: Vec<f32>,
    lift: f32,
}

impl Ground {
    /// Where something hangs down from a place: its x along what it hangs from, its y in, its z straight up.
    pub fn plumb((at, out): (V3, V3), sink: f32) -> Ground {
        let y = unit([-out[0], -out[1], 0.]);
        let y = if len(y) < 0.5 { [0., 1., 0.] } else { y };
        let z = [0., 0., 1.];
        Ground { ways: [cross(y, z), y, z], at: add(at, mul(y, sink)), half: [1.; 2], high: Vec::new(), lift: 0. }
    }

    /// The same, brought up or down to the middle of the belt that is worn there, if one is within a hand's breadth.
    pub fn at_belt(mut self, belt: &[[V3; 3]], sink: f32) -> Ground {
        const NEAR: f32 = 0.10;
        const FROM: f32 = 0.25;
        if belt.is_empty() { return self }
        let out = mul(self.ways[1], -1.);
        let on = Bvh::new(belt.to_vec());
        let hits: Vec<V3> = (-40..=40).filter_map(|k| {
            let o = add(add(self.at, mul(out, FROM)), [0., 0., NEAR * k as f32 / 40.]);
            on.ray(o, mul(out, -1.), FROM + 0.1).map(|h| sub(o, mul(out, h.t)))
        }).collect();
        if let Some(p) = hits.get(hits.len() / 2) { self.at = sub(*p, mul(out, sink)) }
        self
    }

    /// The same, swung out about the line it hangs from until all of `kit`, in its own axes, is clear of what is worn below: it is hung at a
    /// belt, and plates stand out further down; the belt itself goes through its loops. By the ground, the place and the kit alone. An error: the triangle it is not clear of,
    /// and how far it would have to stand off there.
    pub fn clear(mut self, on: &Bvh, kit: &[V3], belt: &[[V3; 3]]) -> Result<Ground, (usize, f32)> {
        /// How near it lies, how far inside of what is there it may have been, how far it may lean, and from how far out one looks.
        const GAP: f32 = 0.002;
        /// What stands up over the belt has a trunk behind it that bends.
        const OVER: f32 = 0.012;
        const MOST: f32 = 0.06;
        const LEAN: f32 = 0.7;
        const FROM: f32 = 0.12;
        let [x, y, z] = self.ways;
        let out = mul(y, -1.);
        // Its loops lie round the belt itself, and what is below them over it. Few of the others are enough: the innermost in each square of 2 mm,
        // for the edge of a lame is no wider.
        let mut low: std::collections::BTreeMap<[i32; 2], V3> = std::collections::BTreeMap::new();
        for p in kit.iter().filter(|p| p[2] < -0.012 || p[2] > 0.03) {
            low.entry([p[0], p[2]].map(|c| (c / 0.002).floor() as i32)).and_modify(|q| if p[1] > q[1] { *q = *p }).or_insert(*p);
        }
        // Which of the ground is that belt: told once for each of its triangles that is met.
        let round = (!belt.is_empty()).then(|| Bvh::new(belt.to_vec()));
        let known = std::cell::RefCell::new(std::collections::HashMap::new());
        let of_belt = |t: u32| round.as_ref().is_some_and(|b| *known.borrow_mut().entry(t).or_insert_with(|| { let [p, q, r] = on.triangles()[t as usize]; b.nearest(mul(add(p, add(q, r)), 1. / 3.), 1e-4).is_some() }));
        let turned = |a: f32| { let (s, c) = a.sin_cos(); [x, sub(mul(y, c), mul(z, s)), add(mul(y, s), mul(z, c))] };
        // The worst place of it at a lean and so far off: how far it is inside of the outermost there, and of what.
        let worst = |a: f32, off: f32| -> (f32, usize) {
            let w = turned(a);
            low.values().filter_map(|p| {
                let q = add(self.at, add(mul(out, off), add(mul(w[0], p[0]), add(mul(w[1], p[1]), mul(w[2], p[2])))));
                let h = on.ray(add(q, mul(out, FROM)), mul(out, -1.), FROM + 0.04).filter(|h| p[2] < -0.016 || !of_belt(h.tri))?;
                // An arm that hangs beside what stands up there is not behind it.
                if p[2] > 0. { return (FROM - h.t < 0.07).then_some((FROM - h.t + OVER, h.tri as usize)) }
                Some((FROM - h.t + GAP, h.tri as usize))
            }).fold((f32::MIN, 0), |m, x| if x.0 > m.0 { x } else { m })
        };
        let (deep, first) = worst(0., 0.);
        if deep <= 0. { return Ok(self) }
        if deep > MOST { return Err((first, deep)) }
        // Close under the belt a lean does nothing: there its loops give a little.
        let step = 0.035f32;
        let mut best: Option<(f32, f32, f32)> = None;
        // Over the folds of a coat its straps hold it that far off: the cloth gives, and they do.
        for off in [0f32, 0.0025, 0.005, 0.0075, 0.010, 0.015, 0.020, 0.025, 0.030, 0.035, 0.042, 0.050] {
            let dear = off * 22.;
            let Some(k) = (0..=(LEAN / step) as usize).take_while(|k| best.is_none_or(|b| *k as f32 * step + dear < b.0)).find(|k| worst(*k as f32 * step, off).0 <= 0.) else { continue };
            let (mut lo, mut hi) = (k.saturating_sub(1) as f32 * step, k as f32 * step);
            for _ in 0..6 { let m = (lo + hi) / 2.; if worst(m, off).0 > 0. { lo = m } else { hi = m } }
            if best.is_none_or(|b| hi + dear < b.0) { best = Some((hi + dear, hi, off)) }
        }
        let Some((_, lean, off)) = best else { return Err((first, deep)) };
        self.ways = turned(lean);
        self.at = add(self.at, mul(out, off));
        Ok(self)
    }

    /// `half`: how far the thing reaches each way from its middle.
    pub fn new(on: &Bvh, (at, out): (V3, V3), half: [f32; 2], bend: bool, sink: f32) -> Ground {
        let frame = |z: V3| {
            let up = if z[2].abs() > 0.96 { [0., -z[2].signum(), 0.] } else { [0., 0., 1.] };
            let x = unit(cross(up, z));
            [x, cross(z, x), z]
        };
        let half = half.map(|h| h.max(0.004));
        let place = |k: usize| [(k % GRID) as f32, (k / GRID) as f32].map(|c| c / (GRID - 1) as f32 * 2. - 1.);
        // Looked at from over it, and turned to what is found, twice.
        let high = |ways: &[V3; 3], at: V3| -> Vec<Option<f32>> {
            let top = half[0].max(half[1]).max(0.03) + 0.02;
            (0..GRID * GRID).map(|k| {
                let [u, v] = place(k);
                let q = add(add(at, mul(ways[0], u * half[0])), add(mul(ways[1], v * half[1]), mul(ways[2], top)));
                on.ray(q, mul(ways[2], -1.), top * 2.2).map(|h| top - h.t)
            }).collect()
        };
        let (mut ways, mut at) = (frame(out), at);
        let mut h = high(&ways, at);
        for _ in 0..3 {
            let some: Vec<([f32; 2], f32)> = h.iter().enumerate().filter_map(|(k, h)| h.map(|h| (place(k), h))).collect();
            let n = some.len() as f32;
            if n < 9. { break }
            let mean = some.iter().map(|s| s.1).sum::<f32>() / n;
            let slope = |a: usize| {
                let m = some.iter().map(|s| s.0[a]).sum::<f32>() / n;
                let (s, w) = some.iter().fold((0., 0.), |(s, w), p| (s + (p.0[a] - m) * p.1, w + (p.0[a] - m).powi(2)));
                s / w.max(1e-6) / half[a]
            };
            let z = unit(sub(ways[2], add(mul(ways[0], slope(0)), mul(ways[1], slope(1)))));
            at = add(at, mul(ways[2], mean));
            ways = frame(z);
            h = high(&ways, at);
        }
        // What is past an edge is as high as what is beside it.
        let known: Vec<(usize, f32)> = h.iter().enumerate().filter_map(|(k, h)| h.map(|h| (k, h))).collect();
        let far = |a: usize, b: usize| ((a % GRID).abs_diff(b % GRID)).pow(2) + ((a / GRID).abs_diff(b / GRID)).pow(2);
        let raw: Vec<f32> = (0..GRID * GRID).map(|k| h[k].unwrap_or_else(|| known.iter().min_by_key(|o| far(o.0, k)).map_or(0., |o| o.1))).collect();
        let round = |k: usize| { let [u, v] = place(k); u * u + v * v < 1.05 };
        if !bend {
            // On what stands out most under it: nothing of it is inside.
            let lift = (0..raw.len()).filter(|k| round(*k)).map(|k| raw[k]).fold(f32::MIN, f32::max);
            return Ground { ways, at, half, high: Vec::new(), lift: lift - sink };
        }
        let mut soft = raw.clone();
        for _ in 0..6 {
            let was = soft.clone();
            for (k, s) in soft.iter_mut().enumerate() {
                let (i, j) = (k % GRID, k / GRID);
                let near = [(i.saturating_sub(1), j), ((i + 1).min(GRID - 1), j), (i, j.saturating_sub(1)), (i, (j + 1).min(GRID - 1))];
                *s = (was[k] * 2. + near.iter().map(|(i, j)| was[j * GRID + i]).sum::<f32>()) / 6.;
            }
        }
        let lift = (0..raw.len()).filter(|k| round(*k)).map(|k| raw[k] - soft[k]).fold(0f32, f32::max);
        Ground { ways, at, half, high: soft, lift: lift - sink }
    }

    /// Where a thing's own axes go: out is its z, up its y.
    pub fn xf(&self) -> Xf {
        let [x, y, z] = self.ways.map(|v| v.map(f64::from));
        let at = add(self.at, mul(self.ways[2], self.lift + if self.high.is_empty() { 0. } else { self.over([0., 0.]).0 }));
        Xf([0, 1, 2].map(|r| [x[r], y[r], z[r], at[r] as f64]))
    }

    /// The place on the ground under its middle.
    pub fn seat(&self) -> V3 { add(self.at, mul(self.ways[2], if self.high.is_empty() { 0. } else { self.over([0., 0.]).0 })) }

    /// The way its x goes.
    pub fn along(&self) -> V3 { self.ways[0] }

    /// How high the ground is so far right and up, and how it slopes.
    fn over(&self, p: [f32; 2]) -> (f32, [f32; 2]) {
        let c: [f32; 2] = std::array::from_fn(|k| ((p[k] / self.half[k] + 1.) / 2. * (GRID - 1) as f32).clamp(0., (GRID - 1) as f32 - 1e-3));
        let (i, j) = (c[0] as usize, c[1] as usize);
        let (u, v) = (c[0].fract(), c[1].fract());
        let h = |i: usize, j: usize| self.high[j * GRID + i];
        let (a, b, c, d) = (h(i, j), h(i + 1, j), h(i, j + 1), h(i + 1, j + 1));
        let cell = self.half.map(|h| h * 2. / (GRID - 1) as f32);
        ((a * (1. - u) + b * u) * (1. - v) + (c * (1. - u) + d * u) * v, [((b - a) * (1. - v) + (d - c) * v) / cell[0], ((c - a) * (1. - u) + (d - b) * u) / cell[1]])
    }

    /// A mesh in the thing's own axes put where it goes, bent to the ground if it is to be.
    pub fn lay(&self, m: &mut Mesh) {
        if self.high.is_empty() { return m.transform(&self.xf()) }
        let at = |p: V3| {
            let (h, s) = self.over([p[0], p[1]]);
            let z = unit(sub(self.ways[2], add(mul(self.ways[0], s[0]), mul(self.ways[1], s[1]))));
            add(add(add(self.at, mul(self.ways[0], p[0])), mul(self.ways[1], p[1])), add(mul(self.ways[2], h), mul(z, p[2] + self.lift)))
        };
        std::sync::Arc::make_mut(&mut m.positions).iter_mut().for_each(|p| *p = at(*p));
    }
}

/// How far a thing in its own axes reaches from its middle, metres right and up: of one that is not bent only what it
/// rests on, not the blades that sweep out over that.
pub fn half(m: &Mesh, bend: bool) -> [f32; 2] {
    let low = if bend { f32::MAX } else { m.positions.iter().map(|p| p[2]).fold(f32::MAX, f32::min) + 0.012 };
    m.positions.iter().filter(|p| p[2] <= low).fold([0.; 2], |s: [f32; 2], p| [s[0].max(p[0].abs()), s[1].max(p[1].abs())])
}

