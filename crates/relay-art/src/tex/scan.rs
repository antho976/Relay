//! Real ground, bark and rock, scanned: Poly Haven's (CC0), packed small by `assets/ground/make.py`. A picture drawn by
//! arithmetic holds from ten metres; at arm's length one sees that no leaf in it is a leaf. These are, and take their colour from
//! the recipe all the same.

use super::Rgb;
use relay_mesh::math::V3;
use serde::Serialize;
use std::sync::{Arc, Mutex, OnceLock};

static FILE: &[u8] = include_bytes!("../../assets/ground/ground.bin");
/// Made ones that are kept: two grounds' worth, 45 MB each.
const KEPT: usize = 4;

/// What a field reads of a scan.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Is { Height, Rough }

/// How a scan is coloured.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Tint {
    /// What it is to be on the whole; none: as it was found.
    pub to: Option<Rgb>,
    /// Only what grows in it takes that colour, and the rest this one: a turf's blades and its earth.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub earth: Option<Rgb>,
}

/// One as it is packed.
struct Packed { word: &'static str, metres: f32, mean: V3, rough: f32, files: [&'static [u8]; 3] }

/// One size of it: colour in linear light with the roughness, and metres it stands out.
struct Level { side: usize, at: Vec<[f32; 4]>, high: Vec<f32> }

pub struct Scan { pub metres: f32, mean: V3, levels: Vec<Level> }

fn all() -> &'static [Packed] {
    static ALL: OnceLock<Vec<Packed>> = OnceLock::new();
    ALL.get_or_init(|| {
        let mut rest = &FILE[8..];
        let mut take = |n: usize| { let (a, b) = rest.split_at(n); rest = b; a };
        let n = u32::from_le_bytes(take(4).try_into().expect("four"));
        (0..n).map(|_| {
            let w = take(1)[0] as usize;
            let word = std::str::from_utf8(take(w)).expect("a word of our own");
            let k: [f32; 5] = std::array::from_fn(|_| f32::from_le_bytes(take(4).try_into().expect("four")));
            let files = std::array::from_fn(|_| { let n = u32::from_le_bytes(take(4).try_into().expect("four")) as usize; take(n) });
            Packed { word, metres: k[0], mean: [k[1], k[2], k[3]], rough: k[4], files }
        }).collect()
    })
}

/// How many metres of the real thing one of them goes across.
pub fn metres(word: &str) -> Option<f64> { all().iter().find(|p| p.word == word).map(|p| p.metres as f64) }

/// How rough one is on the whole.
pub fn rough(word: &str) -> f64 { all().iter().find(|p| p.word == word).map_or(0.85, |p| p.rough as f64) }

/// One of them, unpacked: kept, as a tile asks for it a row at a time.
pub fn get(word: &str) -> Option<Arc<Scan>> {
    type Kept = Vec<(&'static str, Arc<OnceLock<Arc<Scan>>>)>;
    static KEEP: Mutex<Kept> = Mutex::new(Vec::new());
    let p = all().iter().find(|p| p.word == word)?;
    let slot = {
        let mut k = KEEP.lock().unwrap_or_else(|e| e.into_inner());
        let had = k.iter().position(|k| k.0 == p.word).map(|i| k.remove(i)).unwrap_or_else(|| (p.word, Arc::default()));
        k.push(had.clone());
        if k.len() > KEPT { k.remove(0); }
        had.1
    };
    // Nothing in here goes to rayon: a worker that waits for one would take up another row, which asks for this again.
    Some(slot.get_or_init(|| Arc::new(made(p))).clone())
}

pub(super) fn read(webp: &[u8]) -> (usize, usize, Vec<u8>) {
    let mut d = image_webp::WebPDecoder::new(std::io::Cursor::new(webp)).expect("a picture of our own");
    let (w, h) = d.dimensions();
    let mut out = vec![0; d.output_buffer_size().expect("its size")];
    d.read_image(&mut out).expect("a whole picture");
    (w as usize, h as usize, out)
}

fn made(p: &Packed) -> Scan {
    let ((side, _, color), (_, _, lean), (small, _, rough)) = std::thread::scope(|s| {
        let k = [1, 2].map(|i| s.spawn(move || read(p.files[i])));
        let c = read(p.files[0]);
        let [a, b] = k.map(|k| k.join().expect("a picture of our own"));
        (c, a, b)
    });
    let n = side * side;
    // As make.py pressed it: how steep, finer near level.
    let steep: Vec<f32> = (0..256).map(|b| { let x = (b as f32 - 127.5) / 127.5; x.signum() * 2.5 * x.abs().powf(1. / 0.7) }).collect();
    let px = p.metres / side as f32;
    // A normal leans down the slope; rows go down, green up.
    let slopes: Vec<[f32; 2]> = (0..n).map(|i| [-steep[lean[i * 3] as usize] * px, steep[lean[(n + i) * 3] as usize] * px]).collect();
    let high = risen(slopes, side);
    let light: Vec<f32> = (0..256).map(|b| crate::render::material::to_linear(b as f32 / 255.)).collect();
    let by = side / small;
    let at = (0..n).map(|i| {
        let c = &color[i * 3..];
        let c = [0, 1, 2].map(|k| light[c[k] as usize]);
        // The scan of mud says one roughness for wet earth and dry: it shines where it is wet, which is where it is dark.
        let wet = if p.word == "mud" { 0.10 * (1. - (bright(c) / bright(p.mean)).min(1.6)) } else { 0. };
        [c[0], c[1], c[2], rough[(i / side / by * small + i % side / by) * 3] as f32 / 255. - wet]
    }).collect();
    let mut levels = vec![Level { side, at, high }];
    while let Some(l) = levels.last().filter(|l| l.side > 1) {
        let h = l.side / 2;
        let four = |i: usize| { let (x, y) = (i % h * 2, i / h * 2); [y * l.side + x, y * l.side + x + 1, (y + 1) * l.side + x, (y + 1) * l.side + x + 1] };
        let at = (0..h * h).map(|i| { let f = four(i); std::array::from_fn(|k| f.iter().map(|j| l.at[*j][k]).sum::<f32>() / 4.) }).collect();
        let high = (0..h * h).map(|i| four(i).iter().map(|j| l.high[*j]).sum::<f32>() / 4.).collect();
        levels.push(Level { side: h, at, high });
    }
    Scan { metres: p.metres, mean: p.mean, levels }
}

/// The height whose slopes, a pixel to the right and one down, are nearest to these everywhere, on a picture that repeats
/// (Frankot and Chellappa): both slopes go through one transform as the two halves of a complex number.
fn risen(mut f: Vec<[f32; 2]>, side: usize) -> Vec<f32> {
    let turn: Vec<[f32; 2]> = (0..side / 2).map(|k| { let a = -std::f32::consts::TAU * k as f32 / side as f32; [a.cos(), a.sin()] }).collect();
    let both = |f: &mut Vec<[f32; 2]>| for _ in 0..2 { rows(f, side, &turn); *f = turned(f, side) };
    both(&mut f);
    let w = |k: usize| std::f32::consts::TAU * (if k > side / 2 { k as f32 - side as f32 } else { k as f32 }) / side as f32;
    let mut h: Vec<[f32; 2]> = vec![[0.; 2]; side * side];
    for y in 0..side {
        for x in 0..side {
            let (i, j) = (y * side + x, (side - y) % side * side + (side - x) % side);
            let (u, v) = (w(x), w(y));
            let d = u * u + v * v;
            if d == 0. { continue }
            let (a, b) = (f[i], [f[j][0], -f[j][1]]);
            // Of the slope to the right, and of the one down.
            let p = [(a[0] + b[0]) / 2., (a[1] + b[1]) / 2.];
            let q = [(a[1] - b[1]) / 2., (b[0] - a[0]) / 2.];
            // A slope read off two neighbours loses the finest: that much is given back.
            let r = d.sqrt().min(2.2);
            let k = (r / r.sin()).min(1.5) / d;
            h[i] = [(p[1] * u + q[1] * v) * k, -(p[0] * u + q[0] * v) * k];
        }
    }
    // Back again, by the same way: the other way round of a transform is that of the number turned over.
    h.iter_mut().for_each(|c| c[1] = -c[1]);
    both(&mut h);
    let all = (side * side) as f32;
    h.into_iter().map(|c| c[0] / all).collect()
}

fn turned(f: &[[f32; 2]], side: usize) -> Vec<[f32; 2]> {
    const B: usize = 32;
    let mut out = vec![[0.; 2]; f.len()];
    for y0 in (0..side).step_by(B) { for x0 in (0..side).step_by(B) { for y in y0..(y0 + B).min(side) { for x in x0..(x0 + B).min(side) { out[x * side + y] = f[y * side + x] } } } }
    out
}

/// Each row's transform, on four threads.
fn rows(f: &mut [[f32; 2]], side: usize, turn: &[[f32; 2]]) {
    let bits = side.trailing_zeros();
    std::thread::scope(|s| for part in f.chunks_mut((side / 4).max(1) * side) {
        s.spawn(move || for r in part.chunks_mut(side) {
            for i in 0..side { let j = i.reverse_bits() >> (usize::BITS - bits); if i < j { r.swap(i, j) } }
            let mut n = 2;
            while n <= side {
                for g in r.chunks_mut(n) {
                    let (a, b) = g.split_at_mut(n / 2);
                    for (k, (a, b)) in a.iter_mut().zip(b).enumerate() {
                        let t = turn[k * (side / n)];
                        let c = [b[0] * t[0] - b[1] * t[1], b[0] * t[1] + b[1] * t[0]];
                        (*a, *b) = ([a[0] + c[0], a[1] + c[1]], [a[0] - c[0], a[1] - c[1]]);
                    }
                }
                n *= 2;
            }
        });
    });
}

impl Level {
    /// The four pixels round a place and their shares: `u` to the right, `v` up, in turns of the picture.
    fn round(&self, u: f32, v: f32) -> [(usize, f32); 4] {
        let n = self.side as f32;
        let (x, y) = ((u - u.floor()) * n - 0.5, (1. - (v - v.floor())) * n - 0.5);
        let (i, j) = (x.floor(), y.floor());
        let (fx, fy) = (x - i, y - j);
        let w = |i: f32| (i as i64).rem_euclid(self.side as i64) as usize;
        let (x0, x1, y0, y1) = (w(i), w(i + 1.), w(j) * self.side, w(j + 1.) * self.side);
        [(y0 + x0, (1. - fx) * (1. - fy)), (y0 + x1, fx * (1. - fy)), (y1 + x0, (1. - fx) * fy), (y1 + x1, fx * fy)]
    }
}

/// How a scan lies on what is painted.
pub struct Laid { scan: Arc<Scan>, level: usize, turn: f32, large: f32, along: bool }

impl Laid {
    /// `scale` times its true size; on a `tile` that repeats, whole turns of it. `px`: metres a pixel.
    pub fn new(word: &str, scale: f64, tile: Option<f32>, px: f32) -> Option<Laid> {
        let scan = get(word)?;
        let own = scan.metres * scale as f32;
        let turn = tile.map_or(own, |m| m / (m / own).round().max(1.));
        let level = ((px / turn * scan.levels[0].side as f32).max(1.).log2() + 0.35) as usize;
        Some(Laid { level: level.min(scan.levels.len() - 1), turn, large: turn / scan.metres, along: tile.is_some() && word.ends_with("bark"), scan })
    }

    /// The sides of it a place is seen from, each with its share: (u, v, share).
    fn sides(&self, p: V3, n: V3) -> [(f32, f32, f32); 3] {
        let w = n.map(|x| (x.abs() - 0.35).max(0.).powi(3));
        let all = (w[0] + w[1] + w[2]).max(1e-9);
        let q = p.map(|x| x / self.turn);
        // A trunk's pictures run along it by their first side, a scan of bark up and down.
        if self.along { return [(0., 0., 0.), (0., 0., 0.), (q[1], q[0], 1.)] }
        [(q[1], q[2], w[0] / all), (q[0] + 0.37, q[2], w[1] / all), (q[0], q[1], w[2] / all)]
    }

    pub fn read(&self, is: Is, p: V3, n: V3) -> f32 {
        let l = &self.scan.levels[self.level];
        self.sides(p, n).into_iter().filter(|s| s.2 > 0.).map(|(u, v, w)| w * l.round(u, v).iter().map(|(i, k)| k * match is { Is::Height => l.high[*i] * self.large, Is::Rough => l.at[*i][3] }).sum::<f32>()).sum()
    }

    pub fn color(&self, t: &Tint, p: V3, n: V3) -> V3 {
        let l = &self.scan.levels[self.level];
        let mut c = [0f32; 3];
        for (u, v, w) in self.sides(p, n) { if w > 0. { for (i, k) in l.round(u, v) { (0..3).for_each(|j| c[j] += l.at[i][j] * k * w) } } }
        t.on(c, self.scan.mean)
    }
}

/// How far it is a blade, and not the earth between: what is `by` so much brighter than the whole.
fn grown(by: f32) -> f32 { ((by - 0.3) * 2.).clamp(0., 1.) }

fn bright(c: V3) -> f32 { 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2] }

impl Tint {
    /// What it is on the whole.
    pub fn plain(&self, of: &str) -> Rgb {
        let own = all().iter().find(|p| p.word == of).map_or([0.2; 3], |p| p.mean.map(f64::from));
        match (self.to, self.earth) { (Some(to), Some(earth)) => std::array::from_fn(|k| to[k] * 0.85 + earth[k] * 0.15), (Some(to), None) => to, _ => own }
    }

    fn on(&self, c: V3, mean: V3) -> V3 {
        let Some(to) = self.to.map(|t| t.map(|x| x as f32)) else { return c };
        if let Some(earth) = self.earth {
            let by = bright(c) / bright(mean);
            // The palest of its blades are last year's.
            let (grown, old) = (grown(by), ((by - 1.25) * 1.2).clamp(0., 0.5));
            let straw = [1.42, 1.12, 0.42].map(|k| k * bright(to));
            return std::array::from_fn(|k| { let e = earth[k] as f32; (e + (to[k] + (straw[k] - to[k]) * old - e) * grown) * by * (c[k] / mean[k].max(1e-3) / by.max(1e-3)).powf(0.6) });
        }
        // A quarter of what it is brighter by goes on all three alike, so that a leaf of another colour stays one.
        let all = bright(to) / bright(mean);
        std::array::from_fn(|k| c[k] * (0.25 * all + 0.75 * (to[k] / mean[k].max(0.01)).min(all * 2.5)))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_height_is_found_from_its_slopes() {
        let n = 64usize;
        let t = std::f32::consts::TAU / n as f32;
        let h = |x: f32, y: f32| (3. * t * x).sin() * 0.7 + (2. * t * y + t * x).cos();
        let f = (0..n * n).map(|i| { let (x, y) = ((i % n) as f32, (i / n) as f32); [(h(x + 0.01, y) - h(x - 0.01, y)) / 0.02, (h(x, y + 0.01) - h(x, y - 0.01)) / 0.02] }).collect();
        for (i, z) in risen(f, n).iter().enumerate() { assert!((z - h((i % n) as f32, (i / n) as f32)).abs() < 0.03, "{i}: {z}") }
    }

    #[test]
    fn every_scan_is_whole_and_takes_a_colour() {
        for p in all() {
            let s = get(p.word).unwrap();
            assert_eq!(s.levels[0].side, 2048, "{}", p.word);
            let last = s.levels.last().unwrap().at[0];
            for k in 0..3 { assert!((last[k] - p.mean[k]).abs() < 0.03, "{}: {last:?} is not {:?}", p.word, p.mean) }
            let (lo, hi) = s.levels[0].high.iter().fold((f32::MAX, f32::MIN), |a, h| (a.0.min(*h), a.1.max(*h)));
            assert!((0.004..0.6).contains(&(hi - lo)), "{} is {} m deep", p.word, hi - lo);
            let to = [0.10, 0.14, 0.05];
            let got = Tint { to: Some(to), earth: None }.on(p.mean, p.mean);
            assert!((0..3).all(|k| (got[k] / to[k] as f32 - 1.).abs() < 0.5), "{}: {got:?}", p.word);
        }
    }
}
