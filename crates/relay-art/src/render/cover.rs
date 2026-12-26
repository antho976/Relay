//! A cover (`crate::tex::cover`) on a surface: what lies at a place of the world, by how it faces.
//! The same arithmetic is in the Unreal material the importer builds (`unreal_py/art_grown.py`): a
//! change to one is a change to the other.

use super::material::{to_linear, Picture};
use crate::tex::cover as said;
use crate::tex::noise;
use relay_mesh::math::{add, mul, unit, V3};
use std::sync::Arc;

/// A tile with its colour, its way, its roughness and how open it lies in one picture, and that
/// picture smaller and smaller, for what is far off.
#[derive(Debug)]
pub struct Tile {
    /// Side, and of each point: the root of its colour, its way along u and v, roughness, openness.
    levels: Vec<(usize, Vec<[u8; 8]>)>,
}

impl Tile {
    /// It and each half as large, the largest first: its side, and its points.
    #[cfg(feature = "gpu")]
    pub(super) fn levels(&self) -> &[(usize, Vec<[u8; 8]>)] {
        &self.levels
    }

    pub fn new(color: &Picture, normal: Option<&Picture>, orm: Option<&Picture>) -> Tile {
        Tile::with(color, normal, orm, false)
    }

    /// `holes`: how open it lies is how much of it there is, its picture's alpha.
    pub fn with(color: &Picture, normal: Option<&Picture>, orm: Option<&Picture>, holes: bool) -> Tile {
        let (n, h, c) = color.whole();
        debug_assert!(n == h);
        let same = |p: Option<&Picture>| p.filter(|p| p.whole().0 == n && p.whole().1 == n).map(|p| p.whole().2.to_vec());
        let (normal, orm) = (same(normal), same(orm));
        let q = |x: f32| (x.clamp(0., 1.) * 255.).round() as u8;
        let first: Vec<[u8; 8]> = (0..n * n).map(|i| {
            let k = i * 4;
            let root = |j: usize| q(to_linear(c[k + j] as f32 / 255.).sqrt());
            let (u, v) = normal.as_ref().map_or((128, 128), |p| (p[k], p[k + 1]));
            let (o, r) = orm.as_ref().map_or((255, 220), |p| (p[k], p[k + 1]));
            [root(0), root(1), root(2), u, v, r, if holes { c[k + 3] } else { o }, 0]
        }).collect();
        let mut levels = vec![(n, first)];
        while levels[levels.len() - 1].0 > 1 {
            let (n, from) = &levels[levels.len() - 1];
            let half = n.div_ceil(2);
            let next = (0..half * half).map(|i| {
                let (x, y) = (i % half * 2, i / half * 2);
                let of = [(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)].map(|(x, y)| from[(y % n) * n + x % n]);
                std::array::from_fn(|k| {
                    // Light is added up as light.
                    if k < 3 { q((of.iter().map(|p| (p[k] as f32 / 255.).powi(2)).sum::<f32>() / 4.).sqrt()) } else { (of.iter().map(|p| p[k] as u32).sum::<u32>() as f32 / 4.).round() as u8 }
                })
            }).collect();
            levels.push((half, next));
        }
        Tile { levels }
    }

    pub fn bytes(&self) -> usize {
        self.levels.iter().map(|l| l.1.len() * 8).sum()
    }

    /// At a place in turns of it, as coarse as `foot` turns.
    #[inline]
    pub(super) fn at(&self, u: f32, v: f32, foot: f32) -> [f32; 7] {
        let level = ((foot * self.levels[0].0 as f32).max(1.).log2() + 0.35) as usize;
        let (n, px) = &self.levels[level.min(self.levels.len() - 1)];
        let axis = |x: f32| {
            let x = (x - x.floor()) * *n as f32 - 0.5;
            let i = x.floor();
            ((i as i64).rem_euclid(*n as i64) as usize, (i as i64 + 1).rem_euclid(*n as i64) as usize, x - i)
        };
        // Its first row is its top.
        let ((x0, x1, fx), (y0, y1, fy)) = (axis(u), axis(1. - v));
        let (a, b, c, d) = (&px[y0 * n + x0], &px[y0 * n + x1], &px[y1 * n + x0], &px[y1 * n + x1]);
        let (wa, wb, wc, wd) = ((1. - fx) * (1. - fy) / 255., fx * (1. - fy) / 255., (1. - fx) * fy / 255., fx * fy / 255.);
        let mut out: [f32; 7] = std::array::from_fn(|k| a[k] as f32 * wa + b[k] as f32 * wb + c[k] as f32 * wc + d[k] as f32 * wd);
        (0..3).for_each(|k| out[k] *= out[k]);
        (out[3], out[4]) = (out[3] * 2. - 1.004, out[4] * 2. - 1.004);
        out
    }
}

/// A cover with its tiles.
#[derive(Debug, Clone)]
pub struct Cover {
    of: Arc<said::Cover>,
    tiles: Vec<Arc<Tile>>,
    /// How open each tile lies on the whole.
    open: Vec<f32>,
    wide: f32,
}

/// What lies at a place.
pub struct Lies {
    pub color: V3,
    pub rough: f32,
    pub ns: V3,
}

#[inline]
fn step(a: f32, b: f32, x: f32) -> f32 {
    let t = ((x - a) / (b - a)).clamp(0., 1.);
    t * t * (3. - 2. * t)
}

fn smooth_at(p: V3, wide: f32, seed: u32, k: u32) -> f32 {
    noise::smooth(mul(p, 1. / wide), seed.wrapping_add(k), [0; 3])
}

/// The rings that drops make on water that stands, one in some squares and nowhere near the middle of each, and the breath of air over it: which way its face leans there.
fn ringed(p: V3, seed: u32) -> V3 {
    const CELL: f32 = 0.31;
    let at = [(p[0] / CELL).floor(), (p[1] / CELL).floor()];
    // A number of each square's own, by the noise that all who draw this have.
    let of = |k: f32, z: f32| noise::smooth([at[0] * 0.731 + k, at[1] * 0.617 - k, z], seed.wrapping_add(73), [0; 3]) * 19.7;
    let part = |x: f32| x - x.floor();
    let turn = of(0., 0.5);
    // Each time another falls there, elsewhere.
    let (age, z) = (part(turn), 0.5 + 0.377 * turn.floor());
    let mid = [(at[0] + 0.22 + 0.56 * part(of(3.1, z))) * CELL, (at[1] + 0.22 + 0.56 * part(of(7.7, z))) * CELL];
    let d = [p[0] - mid[0], p[1] - mid[1]];
    let r = d[0].hypot(d[1]).max(1e-4);
    let off = (r - age * 0.055) / 0.0075;
    let high = if part(of(5.3, z)) < 0.45 { 0.30 * (1. - age) * (-off * off * 0.5).exp() * (off * 2.2).sin() } else { 0. };
    let air = |k: f32| 0.022 * noise::smooth([p[0] / 0.19 + k, p[1] / 0.13, 0.4], seed.wrapping_add(74), [0; 3]);
    [d[0] / r * high + air(0.), d[1] / r * high + air(9.7), 0.]
}

fn mix(a: V3, b: V3, t: f32) -> V3 {
    std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t)
}

fn dryness(age: f32) -> [f32; 2] {
    [step(-0.02, 0.42, age), step(0.05, 0.50, -age)]
}

/// How dry and how lush a cover's turf is at a place, for what is strewn there to be the same.
pub fn dry_at(of: &said::Cover, p: V3) -> [f32; 2] {
    let wide = of.coats[0].metres as f32;
    let wave = |times: f32, k: u32| noise::smooth(mul(p, 1. / (wide * times)), of.seed.wrapping_add(k), [0; 3]);
    dryness(0.45 * wave(47., 4) + 0.40 * wave(17., 3) + 0.28 * wave(4.1, 2) + 0.10 * wave(0.9, 1)).map(|x| x * of.coats[0].dry as f32)
}

/// What grows, gone over to straw or to deep green.
fn aged(color: V3, much: f32, age: f32) -> V3 {
    if much <= 0. { return color }
    let [dry, lush] = dryness(age).map(|x| x * much);
    let straw = mix(color, [color[1] * 1.42, color[1] * 1.12, color[1] * 0.42], dry);
    mix(straw, [straw[0] * 0.42, straw[1] * 0.66, straw[2] * 0.62], lush * 0.75)
}

/// How much larger the second reading of a tile is: it hides that the first repeats, and is what is seen from far.
const LARGER: f32 = 7.3;
/// And the third, of what a mountain's wall is made of ([`said::Coat::far`]).
const LARGEST: f32 = LARGER * LARGER;
/// The least part of a tile the large reading of what grows tells apart.
const SOFT: f32 = 1. / 64.;

/// How much of the large reading's relief there is where one look covers so many turns of the tile. It is for what is far off, where
/// the small one has gone flat. Near, stones and leaves seven times too large, drawn out and with no colour of their own, made every
/// bank a crumpled cloth.
#[inline]
fn afar(foot: f32) -> f32 { step(1. / 700., 1. / 90., foot) }

/// How light the large reading is there, of its whole: never its colour, or one red leaf reddens the ground for a pace.
#[inline]
fn light(c: [f32; 3], mean: &[f64; 4]) -> f32 {
    ((c[0] + 2. * c[1] + c[2]) / (mean[0] + 2. * mean[1] + mean[2]).max(0.04) as f32).clamp(0.3, 2.2) - 1.
}

impl Cover {
    pub fn new(of: &said::Cover, tiles: Vec<Arc<Tile>>) -> Cover {
        let open = tiles.iter().map(|t| t.levels[t.levels.len() - 1].1[0][6] as f32 / 255.).collect();
        Cover { of: Arc::new(of.clone()), wide: of.coats[0].metres as f32, tiles, open }
    }

    pub fn bytes(&self) -> usize {
        self.tiles.iter().map(|t| t.bytes()).sum()
    }

    /// One tile from the three sides it is laid from: colour, roughness, openness, and what it adds to the way there.
    #[inline]
    fn sides(&self, i: usize, p: V3, w: V3, foot: f32) -> (V3, f32, f32, V3) {
        let k = 1. / self.of.coats[i].metres as f32;
        // A blade of grass seven times as long is a stick: of what grows the large reading has the tufts alone.
        let least = if self.of.coats[i].dry > 0. { SOFT } else { 0. };
        let (mut color, mut rough, mut open, mut lean, mut tone) = ([0f32; 3], 0f32, 0f32, [0f32; 3], [0f32; 3]);
        let wide = afar(foot * k);
        for (side, (a, b)) in [(1, 2), (0, 2), (0, 1)].into_iter().enumerate().filter(|s| w[s.0] > 0.) {
            let mut read = |scale: f32, off: f32, own: f32, by: f32| {
                let t = self.tiles[i].at(p[a] * k * scale + off, p[b] * k * scale + off * 1.7, (foot * k * scale).max(if scale < 1. { least } else { 0. }));
                let g = w[side] * by;
                lean[a] += t[3] * g * own;
                lean[b] += t[4] * g * own;
                t
            };
            let near = read(1., side as f32 * 0.31, 1., 1.);
            let far = read(1. / LARGER, side as f32 * 0.17 + 0.5, 1., 0.8 * wide);
            let mean = &self.of.coats[i].mean;
            // The large one lightens and darkens the small one.
            let by = 1. + (0.18 + 0.37 * wide) * light([far[0], far[1], far[2]], mean);
            for c in 0..3 { color[c] += w[side] * near[c] * by }
            let much = self.of.coats[i].far as f32;
            if much > 0. {
                let whole = read(1. / LARGEST, side as f32 * 0.23 + 0.25, much, 0.9 * wide);
                for c in 0..3 { tone[c] += w[side] * (whole[c] / (mean[c] as f32).max(0.01)).clamp(0.35, 1.8) }
            }
            rough += w[side] * near[5];
            open += w[side] * (near[6] + (far[6] - near[6]) * 0.45 * wide);
        }
        let much = self.of.coats[i].far as f32;
        if much > 0. { color = std::array::from_fn(|c| color[c] * (1. + 0.6 * much * wide * (tone[c] - 1.))) }
        (color, rough, open, lean)
    }

    /// The first tile along the mesh's own UVs; `t` and `b` are the ways they go.
    fn along(&self, [u, v]: [f32; 2], [t, b]: [V3; 2], foot: f32) -> (V3, f32, f32, V3) {
        let k = 1. / self.of.coats[0].metres as f32;
        let near = self.tiles[0].at(u * k, v * k, foot * k);
        let far = self.tiles[0].at(u * k / LARGER + 0.5, v * k / LARGER + 0.3, foot * k / LARGER);
        let mean = &self.of.coats[0].mean;
        let by = 1. + 0.4 * light([far[0], far[1], far[2]], mean);
        let color = std::array::from_fn(|c| near[c] * by);
        (color, near[5], near[6], add(mul(t, near[3]), mul(b, near[4])))
    }

    /// What it is of, its tiles, how open each lies, and how wide the first is.
    #[cfg(feature = "gpu")]
    pub(super) fn parts(&self) -> (&said::Cover, &[Arc<Tile>], &[f32], f32) {
        (&self.of, &self.tiles, &self.open, self.wide)
    }

    pub fn follows(&self) -> bool {
        self.of.along
    }

    /// `p` and `n` in the world, `n` on the side looked at; `marks`: how worn and how dirty the mesh is there, how wet a land is and how much of a path, and the number of its piece; `foot`: how
    /// many metres one look at it covers. `far`: only its colours on the whole, for light that comes by.
    /// `own`: the mesh's UVs there and the ways they go, for one that goes along it.
    pub fn lies(&self, p: V3, n: V3, marks: [f32; 5], foot: f32, far: bool, own: Option<([f32; 2], [V3; 2])>) -> Lies {
        let c = &*self.of;
        let seed = c.seed;
        let wave = |wide: f32, k: u32| noise::smooth(mul(p, 1. / wide), seed.wrapping_add(k), [0; 3]);
        let (a, b, d) = (wave(self.wide * 0.9, 1), wave(self.wide * 4.1, 2), wave(self.wide * 17., 3));
        let mut w: V3 = n.map(|x| { let x = x * x; x * x });
        let sum = w[0] + w[1] + w[2];
        w = w.map(|x| { let x = x / sum; if x < 0.04 { 0. } else { x } });
        let sum = w[0] + w[1] + w[2];
        w = w.map(|x| x / sum);
        let mean = |i: usize| { let m = c.coats[i].mean; ([m[0] as f32, m[1] as f32, m[2] as f32], m[3] as f32, self.open[i], [0f32; 3]) };
        let read = |i: usize| if far { mean(i) } else { self.sides(i, p, w, foot) };
        let (mut color, mut rough, open, mut lean) = match own { Some((uv, ways)) if !far => self.along(uv, ways, foot), _ => read(0) };
        // Less of the sky's light gets down into a cleft than onto a ridge: without it bark in the shade is one flat brown.
        color = mul(color, 0.30 + 0.82 * open);
        // Where it is dry and where it is lush, in patches of ten metres and of a hundred.
        let age = if c.coats.iter().any(|k| k.dry > 0.) { 0.45 * wave(self.wide * 47., 4) + 0.40 * d + 0.28 * b + 0.10 * a } else { 0. };
        color = aged(color, c.coats[0].dry as f32, age);
        // Beds, each its own shade, bent a little.
        if c.bands > 0. {
            let q = p[2] / c.band as f32 + a * 0.10 + b * 0.45;
            let l = noise::smooth([0.37, 0.61, q], seed.wrapping_add(11), [0; 3]) * 1.3 + noise::smooth([0.13, 0.7, q * 3.1], seed.wrapping_add(12), [0; 3]) * 0.8;
            let k = 1. + c.bands as f32 * l.clamp(-1., 1.) * 0.75;
            let warm = c.bands as f32 * noise::smooth([0.9, 0.2, q * 0.6], seed.wrapping_add(13), [0; 3]) * 0.35;
            color = [color[0] * k * (1. + warm), color[1] * k, color[2] * k * (1. - warm)];
        }
        // Each stone of a building is of its own shade.
        let own = if marks[2] + marks[3] > 0. { 0. } else { marks[4] - 0.5 };
        let k = 1. + c.uneven as f32 * (0.18 * a + 0.38 * b + 0.42 * d + 0.9 * own);
        color = mul(color, k.max(0.15));
        // What water left: long marks down what is steep, in some places and not in others.
        if c.streaks > 0. {
            let steep = 1. - step(0.30, 0.70, n[2].abs());
            if steep > 0. {
                let long = |wide: f32, k: u32| noise::smooth([p[0] / wide + a * 0.25, p[1] / wide, p[2] / (wide * 16.)], seed.wrapping_add(k), [0; 3]);
                let s = long(self.wide * 0.55, 21) + 0.6 * long(self.wide * 0.17, 22);
                let some = step(-0.35, 0.35, b * 0.6 + d * 0.7 + 0.1);
                let dark = step(0.05, 0.62, s) * some * steep * c.streaks as f32;
                color = mix(color, std::array::from_fn(|k| color[k] * (c.stain[k] as f32 * 2.6).min(1.)), dark * 0.85);
                rough -= 0.15 * dark;
                let pale = step(0.30, 0.75, long(self.wide * 0.35, 23)) * step(0.0, 0.5, d - b * 0.5) * steep * c.streaks as f32;
                color = mix(color, color.map(|x| (x * 1.5 + 0.05).min(0.8)), pale * 0.45);
            }
        }
        color = mix(color, color.map(|x| (x * 1.55 + 0.02).min(0.85)), marks[0] * c.wear as f32 * 0.7);
        // Dirt is brown, not a shadow.
        color = std::array::from_fn(|k| color[k] * (1. - [0.70, 0.76, 0.83][k] * marks[1] * c.dirt as f32));
        // What lies over it. A little of how it is broken near by counts for how it faces.
        let near = unit(add(n, mul(lean, 0.5)));
        let up = n[2] * 0.6 + near[2] * 0.4;
        for (i, k) in c.coats.iter().enumerate().skip(1) {
            let ragged = k.ragged as f32;
            let mut t = step(k.up[0].min(k.up[1]) as f32, k.up[0].max(k.up[1]) as f32, up + ragged * (0.10 * a + 0.12 * b));
            if k.up[0] > k.up[1] { t = 1. - t }
            t = (t + k.low as f32 * step(0.25, 0.85, marks[1] + 0.2 * a)).min(1.);
            if let Some([lo, hi]) = k.height {
                let z = p[2] + ragged * (hi - lo).abs().clamp(1., 30.) as f32 * 0.4 * (a * 0.5 + b);
                let s = step(lo.min(hi) as f32, lo.max(hi) as f32 + 1e-3, z);
                t *= if lo > hi { 1. - s } else { s };
            }
            if k.share < 1. {
                let q = noise::smooth(mul(p, 1. / k.patch as f32), seed.wrapping_add(31 + i as u32), [0; 3]) + 0.5 * noise::smooth(mul(p, 3.1 / k.patch as f32), seed.wrapping_add(41 + i as u32), [0; 3]);
                // Its edge is as ragged as what grows: clumps by the hand, not one line drawn round it.
                let fine = |by: f32, l: u32| noise::smooth(mul(p, by / k.patch as f32), seed.wrapping_add(l + i as u32), [0; 3]);
                let q = q + 0.42 * fine(9.7, 51) + 0.30 * fine(29., 61);
                let cut = (0.5 - k.share as f32) * 1.3;
                t *= step(cut - 0.30, cut + 0.30, q);
            }
            // No gravel lies on a bank as steep as stones roll down: there the earth it was cut into shows.
            for (k, m) in [(k.bed * step(0.60, 0.80, up + 0.08 * b) as f64, marks[2]), (k.path, marks[3])] {
                if k > 0. && m > 0. { t = t.max(k as f32 * step(0.30, 0.62, m + 0.22 * a + 0.14 * b)) }
            }
            if t <= 0.004 { continue }
            // It fills what lies deep first.
            t = if far { t } else { step(0.30, 0.70, t + (0.5 - ((open - 0.55) / 0.45).clamp(0., 1.)) * 0.55 * (1. - (2. * t - 1.).abs())) };
            if t <= 0.004 { continue }
            let (mut o, r, own, l) = read(i);
            o = aged(o, k.dry as f32, age);
            o = mul(o, (1. + c.uneven as f32 * (0.15 * a + 0.30 * b + 0.25 * d)).max(0.2) * (0.70 + 0.30 * own));
            color = mix(color, o, t);
            rough += (r - rough) * t;
            lean = mix(lean, l, t);
        }
        if let Some(z) = c.wet {
            let k = 1. - step(z as f32, z as f32 + 1.6, p[2] + 0.8 * a);
            color = mul(color, 1. - 0.5 * k);
            rough += (0.28 - rough) * 0.8 * k;
        }
        if marks[2] > 0. {
            let k = step(0.35, 0.95, marks[2] + 0.15 * a);
            color = mul(color, 1. - 0.45 * k);
            rough += (0.30 - rough) * 0.75 * k;
        }
        let mut least = 0.12;
        if let Some(rain) = c.rain.map(|r| r as f32).filter(|r| *r > 0.) {
            // What faces the sky is wet through, and a wall down which it runs nearly so; what is rough drinks and darkens.
            let k = (rain * 1.6).min(1.) * step(-0.55, 0.45, n[2] + 0.25 * a);
            color = mul(color, 1. - 0.52 * k * rough.clamp(0.2, 1.));
            rough += (0.24 - rough) * 0.70 * k;
            // The film on it lies smoother than what it is on, and most where nothing runs off: light then lies in
            // it as one long streak, and not in crumbs.
            let level = step(0.90, 0.985, n[2]);
            lean = mul(lean, 1. - (0.38 + 0.16 * level) * k);
            if level > 0. {
                // It stands in the joints first, then in the hollows, then wide.
                let pool = 0.80 * smooth_at(p, 2.7, seed, 71) + 0.35 * smooth_at(p, 0.75, seed, 72);
                let deep = 0.5 - ((open - 0.55) / 0.45).clamp(0., 1.);
                let water = step(0., 0.055, pool + 0.62 * deep + 0.5 * marks[1] + 1.5 * (rain - 0.93)) * level;
                if water > 0. {
                    color = mul(color, 1. - 0.45 * water);
                    rough += (0.035 - rough) * water;
                    lean = mix(lean, ringed(p, seed), water);
                    least = 0.12 - 0.09 * water;
                }
            }
        }
        let ns = if far { n } else { unit(add(n, lean)) };
        Lies { color: color.map(|x| x.clamp(0.002, 0.92)), rough: rough.clamp(least, 1.), ns }
    }
}
