//! What is woven into a rug: a medallion, vines and a border of flowers, drawn as shapes and dyed one by one;
//! a lattice of the high hills; stripes and diamonds of a flat weave; a hide's patches, broken up by its hair.

use super::paint::Looks;
use crate::tex::field::{Field, How, Kind, Pattern};
use crate::tex::mats::{hex, made, Look};
use crate::tex::{Layer, Mat, Paint, Rgb};
use std::f64::consts::{PI, TAU};

type V = [f64; 2];
type Loop = Vec<V>;

fn h(c: &str) -> Rgb { hex(c).expect("a colour of this file") }
fn pat(kind: Kind, size: f64, seed: u32) -> Pattern { Pattern { seed, octaves: 0, ..Pattern::new(kind, size) } }
fn cloud(size: f64, rough: f64, seed: u32) -> Field { Field::Noise(Pattern { rough, warp: 0.3, ..pat(Kind::Fbm, size, seed) }) }
pub(super) fn abs(f: Field) -> Field { f.curve(&[[-9., 9.], [0., 0.], [9., 9.]]) }
fn wave(f: Field, period: f64) -> Field { Field::Wave { of: Box::new(f), period } }

/// A flower seen from above: petals round `c`.
fn flower(c: V, r: f64, petals: f64, deep: f64, turn: f64) -> Loop {
    let n = (petals * 6.) as usize;
    (0..n).map(|i| { let a = TAU * i as f64 / n as f64; let q = r * (1. - deep + deep * (petals * a / 2.).cos().abs().sqrt()); [c[0] + q * (a + turn).cos(), c[1] + q * (a + turn).sin()] }).collect()
}

/// A leaf from `a`, `long` metres in the direction of `way`.
fn leaf(a: V, way: f64, long: f64, wide: f64) -> Loop {
    let (c, s) = (way.cos(), way.sin());
    [[0., 0.], [0.25, 0.7], [0.5, 1.], [0.78, 0.55], [1., 0.], [0.78, -0.45], [0.5, -0.8], [0.25, -0.6]].iter().map(|[u, v]| { let (u, v) = (u * long, v * wide / 2.); [a[0] + u * c - v * s, a[1] + u * s + v * c] }).collect()
}

/// A stem along a way, so wide.
fn stem(way: &[V], wide: f64) -> Loop {
    let n = way.len();
    let side = |i: usize, k: f64| { let (a, b) = (way[i.max(1) - 1], way[(i + 1).min(n - 1)]); let (x, y) = (b[0] - a[0], b[1] - a[1]); let l = x.hypot(y).max(1e-9); [way[i][0] - y / l * wide * k, way[i][1] + x / l * wide * k] };
    (0..n).map(|i| side(i, 0.5)).chain((0..n).rev().map(|i| side(i, -0.5))).collect()
}

/// A medallion with lobes: `[x, y]` its half size.
fn lobed([x, y]: V, lobes: f64, deep: f64) -> Loop {
    let n = (lobes * 8.) as usize;
    (0..n).map(|i| {
        let a = TAU * i as f64 / n as f64;
        // Between an oval and a diamond, with round lobes between points.
        let (c, s) = (a.cos(), a.sin());
        let q = 1. / ((c.abs() + s.abs()) * 0.45 + 0.55);
        let q = q * (1. - deep + deep * (lobes * a / 2.).sin().abs());
        [x * q * c * 1.0, y * q * s]
    }).collect()
}

/// The four of it, mirrored over both middles.
fn four(l: &[Loop]) -> Vec<Loop> {
    [[1., 1.], [-1., 1.], [1., -1.], [-1., -1.]].iter().flat_map(|m| l.iter().map(move |l| l.iter().map(|q| [q[0] * m[0], q[1] * m[1]]).collect())).collect()
}

struct Loom { half: V, z: f64, on: Vec<Layer>, seed: u32, worn: f64 }

impl Loom {
    /// Dyed so where these shapes are.
    fn dye(&mut self, c: Rgb, shapes: Vec<Loop>) {
        let [x, y] = self.half;
        let loops = shapes.into_iter().map(|l| l.into_iter().map(|q| [q[0] / x, q[1] / y]).collect()).collect();
        self.field(c, Field::Stamp { at: [0., 0., self.z], up: [0., 1., 0.], dir: Some([0., 0., -1.]), size: [2. * x, 2. * y], loops, ring: 0., soft: 0.0022, deep: 0.2 });
    }

    fn field(&mut self, c: Rgb, f: Field) {
        // Knots of one dye are never quite one colour; an old rug's have gone here and there.
        let k = self.on.len() as u32;
        let paint = Paint::Ramp(cloud(0.006, 0.8, 300 + k), vec![c.map(|v| v * 0.80), c, c.map(|v| (v * 1.16).min(1.))]);
        // Worn along its threads: here and there one has gone, more where feet went, never in a flake.
        let keep = if self.worn > 0.4 {
            let thread = Field::Noise(Pattern { stretch: [1., 14., 1.], rough: 0.7, warp: 0.1, ..pat(Kind::Fbm, 0.0075, 40 + self.seed) });
            (thread + (cloud(0.42, 0.5, 41 + self.seed) + Field::Num(-0.5)) * 0.9).step(0.10, 0.34) * 0.75 + Field::Num(0.25)
        } else { Field::Num(1.) };
        self.on.push(Layer { color: Some(paint), mask: Some(f * keep), ..Default::default() });
    }

    /// A ring from `a` to `b` metres in from the rim.
    fn ring(&mut self, c: Rgb, a: f64, b: f64) {
        let [x, y] = self.half;
        let inn = Field::Op { how: How::Min, of: vec![Field::Num(x) - abs(Field::Axis(0)), Field::Num(y) - abs(Field::Axis(1))] };
        self.field(c, inn.clone().step(a - 0.001, a + 0.001) * inn.step(b + 0.001, b - 0.001));
    }
}

/// A medallion, vines round it and a border of flowers between two guards.
fn persian(l: &mut Loom, [red, blue, cream, gold, green]: [Rgb; 5]) {
    let [x, y] = l.half;
    let w = x.min(y);
    let (g0, g1, b1, g2) = (w * 0.045, w * 0.085, w * 0.285, w * 0.33);
    // The border: a dark ground between guard stripes strewn with small diamonds.
    l.ring(blue, -0.05, g0);
    l.ring(gold, g0, g1);
    l.ring(blue, g1 + 0.004, b1 - 0.004);
    l.ring(gold, b1, g2);
    l.ring(blue, g2, g2 + 0.007);
    let mid = (g1 + b1) / 2.;
    let deep = (b1 - g1) / 2.;
    // Places along two sides of a quarter, a flower in the corner and an even count between the middles.
    let mut small = vec![];
    let mut heads: Vec<(V, f64)> = vec![];
    let mut vines = vec![];
    let mut leaves = vec![];
    for (long, turned) in [(x, false), (y, true)] {
        let put = |u: f64, v: f64| if turned { [x - v, u] } else { [u, y - v] };
        let end = long - mid;
        let n = (end / (deep * 2.5)).round().max(2.);
        let step = end / n;
        for i in 0..=(n as usize) {
            if i as f64 == n && turned { continue }
            heads.push((put(i as f64 * step, mid), if i % 2 == 0 || i as f64 == n { 0.80 } else { 0.58 }));
        }
        for i in 0..n as usize {
            // The vine swings from flower to flower, a leaf on either side.
            let way: Vec<V> = (0..=10).map(|k| { let t = k as f64 / 10.; put((i as f64 + t) * step, mid + (PI * t).sin() * deep * 0.55 * if i % 2 == 0 { 1. } else { -1. }) }).collect();
            let m = way[5];
            vines.push(stem(&way, 0.0055));
            let dir = if turned { PI / 2. } else { 0. };
            let s = if (i % 2 == 0) != turned { 1. } else { -1. };
            for (a, k) in [(0.9, 1.), (PI - 0.9, 0.9)] { leaves.push(leaf(m, dir + a * s, deep * 0.80 * k, deep * 0.30)) }
        }
        for v in [(g0 + g1) / 2., (b1 + g2) / 2.] {
            let end = long - v;
            let n = (end / 0.026).round();
            for i in 0..=(n as usize) { let c = put(i as f64 * end / n, v); if turned && i as f64 == n { continue } small.push((c, 0.0075)) }
        }
    }
    l.dye(green, four(&vines));
    l.dye(green, four(&leaves));
    let round = |heads: &[(V, f64)], k: f64, petals: f64| heads.iter().map(|(c, r)| flower(*c, r * k, petals, 0.30, 0.39)).collect::<Vec<_>>();
    let sized: Vec<(V, f64)> = heads.iter().map(|(c, r)| (*c, r * deep)).collect();
    // On a middle line both mirrors would draw it, and two are none: drawn once there.
    let whole = |v: Vec<(V, f64)>| -> Vec<(V, f64)> { let mut all = vec![]; for (c, r) in v { for m in [[1., 1.], [-1., 1.], [1., -1.], [-1., -1.]] { if (c[0] < 1e-6 && m[0] < 0.) || (c[1] < 1e-6 && m[1] < 0.) { continue } all.push(([c[0] * m[0], c[1] * m[1]], r)) } } all };
    let sized = whole(sized);
    l.dye(blue, whole(small).into_iter().map(|(c, r)| vec![[c[0] - r, c[1]], [c[0], c[1] - r], [c[0] + r, c[1]], [c[0], c[1] + r]]).collect());
    l.dye(cream, round(&sized, 1.0, 8.));
    l.dye(red, round(&sized, 0.74, 8.));
    l.dye(gold, round(&sized, 0.40, 6.));
    l.dye(blue, round(&sized, 0.16, 5.));

    // The field.
    let (fx, fy) = (x - g2 - 0.007, y - g2 - 0.007);
    // Corners: a quarter of a lobed shape in each, dark, with a line round it.
    let corner = |k: f64| -> Vec<Loop> {
        let (rx, ry) = (fx * 0.46 * k, fy * 0.60 * k);
        let mut v: Loop = vec![[fx, fy]];
        v.extend((0..=40).map(|i| { let a = PI / 2. * i as f64 / 40.; let q = 0.86 + 0.14 * (a * 8.).sin().abs(); [fx - rx * q * a.cos(), fy - ry * q * a.sin()] }));
        four(&[v])
    };
    l.dye(cream, corner(1.0));
    l.dye(blue, corner(0.955));
    // Vines through the red, curling off to flowers.
    let curl = |c: V, r: f64, from: f64, turns: f64| -> Loop { (0..=22).map(|i| { let t = i as f64 / 22.; let a = from + turns * TAU * t; let q = r * (1. - 0.62 * t); [c[0] + q * a.cos(), c[1] + q * a.sin()] }).collect() };
    let mut vines = vec![];
    let mut leaves = vec![];
    let mut blooms: Vec<(V, f64)> = vec![];
    for (c, r, from, turns) in [([fx * 0.36, fy * 0.76], fy * 0.21, -2.4, 0.95), ([fx * 0.80, fy * 0.21], fy * 0.25, 2.2, -0.95), ([fx * 0.60, fy * 0.44], fy * 0.18, 0.6, 0.9), ([fx * 0.10, fy * 0.84], fy * 0.13, 0.4, -0.8)] {
        let way = curl(c, r, from, turns);
        for i in [3usize, 7, 11, 15] {
            let (a, b) = (way[i], way[i + 1]);
            let d = (b[1] - a[1]).atan2(b[0] - a[0]);
            for s in [1., -1.] { leaves.push(leaf([a[0] - d.sin() * 0.004 * s, a[1] + d.cos() * 0.004 * s], d + 0.85 * s, r * 0.42, r * 0.19)) }
        }
        blooms.push((way[22], r * 0.36));
        blooms.push((way[0], r * 0.24));
        vines.push(stem(&way, 0.0085));
    }
    for c in [[0.86, 0.80], [0.70, 0.90], [0.91, 0.58]] { blooms.push(([fx * c[0], fy * c[1]], fy * 0.062)) }
    l.dye(green, four(&vines));
    l.dye(gold, four(&leaves));
    let blooms = whole(blooms);
    l.dye(cream, round(&blooms, 1.0, 7.));
    l.dye(blue, round(&blooms, 0.66, 7.));
    l.dye(gold, round(&blooms, 0.34, 5.));

    // The medallion: shapes in shapes, a pendant at either end.
    let (mx, my) = (fx * 0.50, fy * 0.70);
    let ends = |k: f64| [1., -1.].iter().map(|s| flower([s * (mx * 1.13), 0.], my * 0.17 * k, 4., 0.45, 0.)).collect::<Vec<_>>();
    l.dye(cream, ends(1.));
    l.dye(blue, ends(0.76));
    l.dye(gold, ends(0.34));
    for (k, c, lobes, d) in [(1.0, cream, 16., 0.13), (0.965, blue, 16., 0.13), (0.70, gold, 12., 0.12), (0.675, red, 12., 0.12), (0.36, cream, 8., 0.20), (0.33, blue, 8., 0.20)] { l.dye(c, vec![lobed([mx * k, my * k], lobes, d)]) }
    // Flowers stand round in each of its rings.
    let about = |n: usize, k: f64, r: f64| -> Vec<(V, f64)> { (0..n).map(|i| { let a = TAU * (i as f64 + 0.5) / n as f64; let q = k / ((a.cos().abs() + a.sin().abs()) * 0.45 + 0.55); ([mx * q * a.cos(), my * q * a.sin()], r) }).collect() };
    let outer = about(16, 0.80, my * 0.060);
    let inner = about(8, 0.50, my * 0.070);
    l.dye(cream, round(&outer, 1., 6.));
    l.dye(red, round(&outer, 0.55, 6.));
    l.dye(blue, round(&inner, 1., 6.));
    l.dye(cream, round(&inner, 0.50, 6.));
    l.dye(green, (0..8).flat_map(|i| { let a = TAU * i as f64 / 8.; let q = 0.44 / ((a.cos().abs() + a.sin().abs()) * 0.45 + 0.55); [leaf([mx * q * a.cos(), my * q * a.sin()], (my * a.sin()).atan2(mx * a.cos()), my * 0.13, my * 0.045)] }).collect());
    l.dye(gold, vec![flower([0., 0.], my * 0.19, 8., 0.35, 0.)]);
    l.dye(red, vec![flower([0., 0.], my * 0.11, 8., 0.35, 0.39)]);
    l.dye(cream, vec![flower([0., 0.], my * 0.045, 6., 0.2, 0.)]);
}

/// A rug by its kind and its style.
pub(crate) fn rug(l: &Looks) -> Mat {
    let [x, y] = l.half;
    let old = l.style == "worn";
    let dyes = match l.style.as_str() {
        "medieval" => ["#57140f", "#131b29", "#a8946a", "#8a5f20", "#3c4a2a"],
        "modern" => ["#b9ae98", "#25221e", "#e2dbcc", "#a39a88", "#7d776b"],
        "worn" => ["#62291f", "#263440", "#9a8c6c", "#7d6129", "#4a5240"],
        _ => ["#2a2f36", "#14181d", "#6d7883", "#b4622c", "#3d6d7a"],
    }.map(h);
    let [red, blue, cream, gold, _] = dyes;
    let ground = l.cloth.unwrap_or(red);
    let mut m = made("cloth", &Look { color: Some(ground), weave: "knit".into(), scale: 1.5, wear: 0.1 + 0.4 * l.age, dirt: if old { 0.6 } else { 0.12 }, age: if old { 0.6 } else { 0.08 }, seed: l.seed, ..Look::default() }).unwrap_or_default();
    let mut on = Loom { half: l.half, z: 0., on: vec![], seed: l.seed, worn: if old { 1. } else { 0. } };
    on.field(ground, Field::Num(1.));
    let ax = abs(Field::Axis(0));
    // By hand no line is quite straight.
    let hand = |by: f64, s: u32| (cloud(0.30, 0.5, s) + Field::Num(-0.5)) * by;
    match (l.kind.as_str(), l.style.as_str()) {
        ("plain", _) => {
            // A flat weave: bands across it, rows of diamonds between, the same from both ends.
            let e = Field::Num(x) - ax.clone();
            let band = |a: f64, b: f64| e.clone().step(a - 0.001, a + 0.001) * e.clone().step(b + 0.001, b - 0.001);
            let step = 0.125 * x;
            for (a, b, c) in [(0.02, 0.05, blue), (0.35, 0.42, cream), (0.50, 1.40, blue), (1.48, 1.55, cream), (1.85, 1.92, gold), (2.6, 2.7, cream), (2.7, 3.6, gold), (3.6, 3.7, cream), (4.5, 4.57, blue), (5.3, 5.4, cream), (5.4, 6.5, blue), (6.5, 6.6, cream), (7.3, 7.37, gold)] { on.field(c, band(a * step, b * step)) }
            // Diamonds: how far along the band's width and how far across, summed.
            let p = 2. * y / (2. * y / (step * 1.15)).round();
            let tri = |per: f64| wave(Field::Axis(1) + Field::Num(per / 4.), per).curve(&[[0., 0.], [0.146, 0.25], [0.5, 0.5], [0.854, 0.75], [1., 1.]]);
            for (a, b, c, d) in [(0.50, 1.40, cream, red), (2.7, 3.6, blue, cream), (5.4, 6.5, gold, red)] {
                let (mid, deep) = ((a + b) / 2. * step, (b - a) / 2. * step);
                let off = abs(e.clone() - Field::Num(mid)) * (1. / deep);
                let f = tri(p) - off;
                on.field(c, band(a * step, b * step) * f.clone().step(0.22, 0.24));
                on.field(d, band(a * step, b * step) * f.step(0.58, 0.60));
            }
        }
        (_, "modern" | "scifi") if l.kind == "round" => {
            // A lattice of thin lines, drawn by hand, on undyed wool.
            // Knotted long: every tuft has a tone of its own, and the lines are a few tufts wide with ragged sides.
            let tufts = |s: u32| Field::Noise(Pattern { warp: 0.5, rough: 0.5, octaves: 2, ..pat(Kind::Fbm, 0.017, s) });
            let p = 0.36;
            for s in [1., -1.] {
                let f = Field::Axis(0) + Field::Axis(1) * s + hand(0.045, 60 + s as i32 as u32 % 7);
                on.field(blue, (wave(f, p) + (tufts(61) + Field::Num(-0.5)) * 0.016).step(0.968, 0.980) * Field::Ball { at: [0., 0., 0.], r: [x, x, 1e3] }.step(0.922, 0.920));
            }
            let r = Field::Ball { at: [0., 0., 0.], r: [x, x, 1e3] };
            let r = r + (tufts(62) + Field::Num(-0.5)) * 0.010;
            on.field(blue, r.clone().step(0.912, 0.918) * r.clone().step(0.940, 0.934));
            on.field(gold, r.step(0.962, 0.964));
        }
        (_, "modern" | "scifi") => {
            // Broad shapes laid over one another, each with a clean rim.
            let ball = |cx: f64, cy: f64, a: f64, b: f64| Field::Ball { at: [cx * x, cy * y, 0.], r: [a * x, b * x, 1e3] }.step(1.002, 0.998);
            on.field(gold, ball(-0.55, 0.45, 0.62, 0.48));
            on.field(cream, ball(0.62, -0.42, 0.50, 0.60));
            on.field(dyes[4], ball(0.12, 0.98, 0.52, 0.42));
            on.field(blue, ball(-0.72, -0.86, 0.34, 0.34));
            for k in 0..5 { let c = 0.20 + 0.075 * f64::from(k); let r = Field::Ball { at: [0.62 * x, -0.42 * y, 0.], r: [c * x, c * 1.2 * x, 1e3] }; on.field(blue, r.clone().step(0.975, 0.98) * r.step(1.003, 0.998)) }
        }
        ("round", _) => {
            // Rings plaited from rags, sewn into a round.
            let r = Field::Ball { at: [0., 0., 0.], r: [1.; 3].map(|v: f64| v) };
            let n = (x / 0.034).round();
            for k in 0..n as i32 { let c = [ground, blue, cream, gold, dyes[4]][[0, 1, 0, 3, 2, 1, 4, 0, 2, 3, 1][k as usize % 11]]; let (a, b) = (f64::from(k) / n * x, f64::from(k + 1) / n * x); on.field(c, r.clone().step(a - 0.0008, a + 0.0008) * r.clone().step(b + 0.0008, b - 0.0008)) }
        }
        _ => persian(&mut on, [ground, blue, cream, gold, dyes[4]]),
    }
    m.layers.append(&mut on.on);
    // Rows of knots, each a ridge with shade between; the pile lies one way here and another there.
    let rows = wave(Field::Axis(1) + hand(0.004, 77), 0.0062);
    let knots = wave(Field::Axis(0) + hand(0.004, 78), 0.0054);
    let pile = Field::Noise(Pattern { stretch: [1., 2.2, 1.], rough: 0.75, warp: 0.4, ..pat(Kind::Fbm, 0.009, 79) });
    m.layers.push(Layer { color: Some(Paint::One([0.60, 0.57, 0.55])), mask: Some((rows.clone().step(0.45, 0.05) * 0.55).max(knots.step(0.30, 0.) * 0.35).max(pile.clone().step(0.48, 0.25) * 0.6)), multiply: true, height: Some(rows * 0.0006 + pile * 0.0016), ..Default::default() });
    if l.kind == "round" && l.style != "worn" {
        let tuft = Field::Noise(Pattern { warp: 0.55, ..Pattern::new(Kind::Cells, 0.0125) });
        m.layers.push(Layer { color: Some(Paint::Ramp(tuft.clone(), vec![[1.12, 1.11, 1.09], [1., 1., 1.], [0.72, 0.69, 0.65], [0.46, 0.42, 0.38]])), height: Some(tuft * -0.0052), multiply: true, ..Default::default() });
    }
    let lies = Field::Noise(Pattern { stretch: [2.5, 1., 1.], rough: 0.45, warp: 0.5, ..pat(Kind::Fbm, 0.55, 80 + l.seed) });
    m.layers.push(Layer { color: Some(Paint::Ramp(lies.clone(), vec![[0.80; 3], [1.; 3], [1.17; 3]])), multiply: true, ..Default::default() });
    // Each lot of wool took the dye a little otherwise.
    m.layers.push(Layer { color: Some(Paint::One([0.82, 0.80, 0.78])), mask: Some(Field::Noise(Pattern { stretch: [30., 1., 1.], rough: 0.6, ..pat(Kind::Fbm, 0.05, 81) }).step(0.5, 0.72) * if l.style == "modern" { 0.15 } else { 0.5 }), multiply: true, ..Default::default() });
    if l.age > 0.4 || old {
        // Trodden down to its warp where feet went, and never beaten clean again.
        m.layers.push(Layer { color: Some(Paint::One(h("#75624a"))), mask: Some((cloud(0.5, 0.62, 90 + l.seed) + (Field::Noise(Pattern { stretch: [5., 1., 1.], rough: 0.8, warp: 0.3, ..pat(Kind::Fbm, 0.006, 91) }) + Field::Num(-0.5)) * 0.60).step(0.58, 0.90) * 0.34), ..Default::default() });
        m.layers.push(Layer { color: Some(Paint::One([0.55, 0.49, 0.41])), mask: Some(cloud(0.35, 0.6, 92 + l.seed).step(0.55, 0.80) * 0.6), multiply: true, ..Default::default() });
    }
    m
}

/// A beast's hide: patches with rims of hair, darker down the back, thinner and paler at the legs.
pub(crate) fn hide(l: &Looks) -> Mat {
    let [x, y] = l.half;
    let c = l.cloth.unwrap_or_else(|| h("#3a1f10"));
    let mut m = made("hair", &Look { color: Some(c), rough: Some(0.62), seed: l.seed, ..Look::default() }).unwrap_or_default();
    // Its hair lies back along it and out to its sides.
    let hair = |size: f64, long: f64, s: u32| Field::Noise(Pattern { stretch: [long, 1., 1.], rough: 0.7, warp: 0.5, ..pat(Kind::Fbm, size, s) });
    let (fine, tuft) = (hair(0.0046, 9., 11), hair(0.020, 5.5, 12));
    m.layers.push(Layer { color: Some(Paint::Ramp(fine.clone() * 0.6 + tuft.clone() * 0.4, vec![c.map(|v| v * 0.45), c, c.map(|v| (v * 1.55).min(1.))])), rough: Some(tuft.clone() * 0.2 + Field::Num(0.52)), height: Some(fine.clone() * 0.0024 + tuft.clone() * 0.0034), ..Default::default() });
    let patch = Field::Noise(Pattern { octaves: 3, warp: 0.35, rough: 0.35, ..pat(Kind::Smooth, 0.40, 5 + l.seed) }) + (abs(Field::Axis(1)) * (1. / y)) * 0.16 + Field::Num(-0.05);
    let edge = (fine.clone() + Field::Num(-0.5)) * 0.075 + (tuft.clone() + Field::Num(-0.5)) * 0.060;
    let white = patch + edge;
    m.layers.push(Layer { color: Some(Paint::Ramp(fine * 0.6 + tuft * 0.4, vec![h("#756b5e"), h("#bbb2a3"), h("#d8d2c7")])), rough: Some(Field::Num(0.6)), mask: Some(white.step(0.545, 0.605)), ..Default::default() });
    // The back, and where it was cut.
    m.layers.push(Layer { color: Some(Paint::One([0.62, 0.56, 0.50])), mask: Some((abs(Field::Axis(1)) + (cloud(0.2, 0.5, 13) + Field::Num(-0.5)) * 0.06).step(0.09, 0.) * abs(Field::Axis(0)).step(x, x * 0.7) * 0.6), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: Some(Paint::One([0.70, 0.62, 0.52])), mask: Some(cloud(0.4, 0.6, 14 + l.seed).step(0.5, 0.8) * 0.4), multiply: true, ..Default::default() });
    m
}
