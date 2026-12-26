//! Pictures of leaves, drawn hair by hair: shoots and boughs of a spruce and tufts of a pine, which are cut out of the
//! strips they lie on, sprigs of a broad tree cut out as those are, the veins of ivy and what is on a fallen leaf, whose edges are the model's own. Each is drawn in the
//! two colours its material says, young needles lighter, old ones and the twig brown, so that a tree near by is one.

use super::noise;
use super::Rgb;
use crate::model::Dice;
use relay_mesh::math::V3;
use serde::Serialize;
use std::f32::consts::TAU;
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Leafage { Spruce, Pine, Broad, Ivy, Fern, Fallen }

/// What a broad tree's leaves are like in outline.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Edge { Whole, Lobed, Long }

/// Pixels a side of a whole picture of needles; of a leaf.
const SIDE: usize = 2048;
const LEAF: usize = 512;

/// One needle: how high it lies, its two ends, its two colours, how much light is on it.
type Hair = (f32, [f32; 2], [f32; 2], [V3; 2], f32);

/// Where a picture lies in the whole, from its left and top: how far over and down, how wide and how high, 0 to 1.
pub type Tile = [f32; 4];

/// Shoots, a leader and what grows from it on both sides, half as high as `SHOOT` says for their length.
pub const SHOOTS: [Tile; 4] = [[0., 0., 0.5, 0.1875], [0.5, 0., 0.5, 0.1875], [0., 0.1875, 0.5, 0.1875], [0.5, 0.1875, 0.5, 0.1875]];
pub const SHOOT: f64 = 0.375;
/// Whole boughs, for a tree that is far.
pub const BOUGHS: [Tile; 2] = [[0., 0.375, 0.5, 0.375], [0.5, 0.375, 0.5, 0.375]];
pub const BOUGH: f64 = 0.75;
/// What stands at a pine twig's end, from its foot at the left: as high as long.
pub const TUFTS: [Tile; 4] = [[0., 0.75, 0.25, 0.25], [0.25, 0.75, 0.25, 0.25], [0.5, 0.75, 0.25, 0.25], [0.75, 0.75, 0.25, 0.25]];

const T: f32 = 1. / 3.;
/// Sprigs, each from its foot at the left and as high as long: three with whole leaves, three with lobed, three with long narrow ones.
pub const SPRIGS: [[Tile; 3]; 3] = [[[0., 0., T, T], [T, 0., T, T], [2. * T, 0., T, T]], [[0., T, T, T], [T, T, T, T], [2. * T, T, T, T]], [[0., 2. * T, T, T], [T, 2. * T, T, T], [2. * T, 2. * T, T, T]]];

/// Where `t` along a picture and `s`, -1 to 1 across it, lies as a UV that counts up.
pub fn on(tile: Tile, t: f64, s: f64) -> [f32; 2] {
    let edge = 1.5 / SIDE as f32;
    let [x, y, w, h] = tile;
    [x + edge + (w - 2. * edge) * t.clamp(0., 1.) as f32, 1. - (y + edge + (h - 2. * edge) * (0.5 + 0.5 * s.clamp(-1., 1.) as f32))]
}

impl Leafage {
    /// Whether its edges are in its picture; else the mesh has them.
    pub fn cut(self) -> bool { !matches!(self, Leafage::Ivy | Leafage::Fern | Leafage::Fallen) }

    /// What a material is called that has to be its own beside another of the same name.
    pub fn word(self) -> &'static str { match self { Leafage::Spruce => "Shoots", Leafage::Pine => "Needles", Leafage::Broad => "Sprigs", Leafage::Ivy => "Ivy", Leafage::Fern => "Fronds", Leafage::Fallen => "Fallen" } }

    /// Its colours with where it is not, and which way its surface looks: two PNGs.
    pub fn pictures(self, color: Rgb, other: Rgb) -> Arc<[Vec<u8>; 2]> {
        type Kept = Vec<((Leafage, [u64; 6]), Arc<[Vec<u8>; 2]>)>;
        static KEPT: Mutex<Kept> = Mutex::new(Vec::new());
        let key = (self, std::array::from_fn(|i| if i < 3 { color[i] } else { other[i - 3] }.to_bits()));
        if let Some(k) = KEPT.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|k| k.0 == key) { return k.1.clone() }
        let of = |c: Rgb| c.map(|x| x as f32);
        let made = Arc::new(match self {
            Leafage::Spruce | Leafage::Pine => needles(of(color), of(other), self == Leafage::Pine),
            Leafage::Broad => sprigs(of(color), of(other)),
            Leafage::Ivy => blade(of(color), of(other), true),
            Leafage::Fern => blade(of(color), of(other), false),
            Leafage::Fallen => fell(of(color)),
        });
        let mut kept = KEPT.lock().unwrap_or_else(|e| e.into_inner());
        if kept.len() >= 12 { kept.remove(0); }
        kept.push((key, made.clone()));
        made
    }
}

fn mix(a: V3, b: V3, t: f32) -> V3 { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) }
fn eased(a: f32, b: f32, x: f32) -> f32 { let t = ((x - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) }

/// What is drawn, one thing over another; colours are kept times how much of them is there.
struct Sheet { wide: usize, high: usize, at: Vec<[f32; 4]>, way: Vec<[f32; 2]> }

impl Sheet {
    fn new(wide: usize, high: usize) -> Sheet { Sheet { wide, high, at: vec![[0.; 4]; wide * high], way: vec![[0.; 2]; wide * high] } }

    /// A needle or a twig from `a` to `b`, in pixels, `r` half as wide at each end, light in its middle as something round is.
    fn draw(&mut self, a: [f32; 2], b: [f32; 2], r: [f32; 2], color: [V3; 2], full: f32) {
        let d = [b[0] - a[0], b[1] - a[1]];
        let l = d[0].hypot(d[1]).max(1e-3);
        let (e, s) = ([d[0] / l, d[1] / l], [-d[1] / l, d[0] / l]);
        let far = r[0].max(r[1]) + 1.;
        let span = |k: usize, most: usize| ((a[k].min(b[k]) - far).floor().max(0.) as usize, ((a[k].max(b[k]) + far).ceil().max(0.) as usize).min(most));
        let ((x0, x1), (y0, y1)) = (span(0, self.wide), span(1, self.high));
        for y in y0..y1 {
            for x in x0..x1 {
                let q = [x as f32 + 0.5 - a[0], y as f32 + 0.5 - a[1]];
                let (t, across) = ((q[0] * e[0] + q[1] * e[1]) / l, q[0] * s[0] + q[1] * s[1]);
                let u = t.clamp(0., 1.);
                let half = r[0] + (r[1] - r[0]) * u;
                let past = (t - u) * l;
                let k = (half + 0.5 - across.hypot(past)).clamp(0., 1.) * (half * 2.).min(1.) * full;
                if k <= 0. { continue }
                let i = y * self.wide + x;
                let side = (across / half.max(0.5)).clamp(-1., 1.);
                let c = mix(color[0], color[1], u).map(|c| c * (1.08 - 0.34 * side * side));
                for j in 0..3 { self.at[i][j] = self.at[i][j] * (1. - k) + c[j] * k }
                self.at[i][3] = self.at[i][3] * (1. - k) + k;
                for j in 0..2 { self.way[i][j] = self.way[i][j] * (1. - k) + s[j] * side * 0.85 * k }
            }
        }
    }

    /// Colour and way as PNGs. Where nothing is, the colour of what is there on the whole: else a dark line comes in from the side.
    fn done(&self, holes: bool) -> [Vec<u8>; 2] {
        let sum = self.at.iter().fold([0f64; 4], |s, c| std::array::from_fn(|k| s[k] + c[k] as f64));
        let rest: V3 = std::array::from_fn(|k| (sum[k] / sum[3].max(1e-9)) as f32);
        let byte = |x: f32| (x.clamp(0., 1.) * 255. + 0.5) as u8;
        let color: Vec<u8> = self.at.iter().flat_map(|c| {
            let k = c[3].max(0.);
            let own: V3 = std::array::from_fn(|j| (c[j] + rest[j] * 0.02) / (k + 0.02));
            let [r, g, b] = own.map(|x| byte(crate::render::material::to_srgb(x.clamp(0., 1.))));
            // A needle finer than a pixel is there all the same: so its edge is where half of it is.
            [r, g, b, if holes { byte(k * 1.15) } else { 255 }]
        }).collect();
        let way: Vec<u8> = self.way.iter().flat_map(|w| { let z = (1. - w[0] * w[0] - w[1] * w[1]).max(0.05).sqrt(); [w[0], -w[1], z].map(|x| byte(x * 0.5 + 0.5)) }).collect();
        [png(&color, self.wide, self.high, png::ColorType::Rgba), png(&way, self.wide, self.high, png::ColorType::Rgb)]
    }
}

fn png(data: &[u8], wide: usize, high: usize, color: png::ColorType) -> Vec<u8> {
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, wide as u32, high as u32);
    e.set_color(color);
    e.set_compression(png::Compression::Fast);
    e.write_header().and_then(|mut w| w.write_image_data(data)).expect("a picture in memory");
    out
}

/// What needles are drawn in.
#[derive(Clone, Copy)]
struct Tones { old: V3, young: V3, twig: V3, dry: V3 }

/// A twig through some places, with needles all round it: those under it first and darker, those on top last.
struct Twig<'a> { p: &'a [[f32; 2]], long: f32, wide: f32, step: f32, open: [f32; 2], bark: f32, young: f32, dry: f32 }

fn twig(s: &mut Sheet, of: &Twig, c: &Tones, d: &mut Dice) {
    let runs: Vec<f32> = of.p.windows(2).map(|w| (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])).collect();
    let whole: f32 = runs.iter().sum::<f32>().max(1e-3);
    let on = |t: f32| -> ([f32; 2], [f32; 2]) {
        let mut at = t.clamp(0., 1.) * whole;
        for (i, r) in runs.iter().enumerate() {
            if at <= *r || i + 1 == runs.len() { let (a, b, r) = (of.p[i], of.p[i + 1], r.max(1e-3)); let k = (at / r).min(1.); let e = [(b[0] - a[0]) / r, (b[1] - a[1]) / r]; return ([a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k], e) }
            at -= r;
        }
        (of.p[0], [1., 0.])
    };
    let mut all: Vec<Hair> = Vec::new();
    let n = (whole / of.step).ceil() as usize;
    for i in 0..n {
        let t = (i as f32 + d.next() as f32) / n as f32;
        // Some have fallen where the twig is oldest.
        if (d.next() as f32) < of.dry * (1. - t * 2.2).max(0.) { continue }
        let (at, e) = on(t);
        let round = d.from(0., TAU as f64) as f32;
        let (up, out) = (round.cos(), round.sin());
        // Toward its end they lie closer along it, and shorter.
        let open = (of.open[0] + (of.open[1] - of.open[0]) * d.next() as f32) * (1. - 0.45 * t * t);
        let l = of.long * d.from(0.78, 1.12) as f32 * (1. - 0.32 * eased(0.8, 1., t));
        let (sn, cs) = open.sin_cos();
        let to = [at[0] + l * (e[0] * cs - e[1] * sn * out), at[1] + l * (e[1] * cs + e[0] * sn * out)];
        let new = (eased(0.62, 1., t) * of.young + 0.35 * d.next() as f32).min(1.);
        let tone = mix(c.old, c.young, new).map(|x| x * (0.30 + 0.40 * (up + 1.)) * d.from(0.82, 1.18) as f32);
        let tone = if (d.next() as f32) < of.dry * 0.35 * (1. - t) { c.dry } else { tone };
        all.push((up, at, to, [tone.map(|x| x * 0.72), tone.map(|x| x * 1.10)], d.from(0.85, 1.15) as f32));
    }
    all.sort_by(|a, b| a.0.total_cmp(&b.0));
    let half = all.partition_point(|x| x.0 < 0.15);
    let lay = |s: &mut Sheet, x: &[Hair]| x.iter().for_each(|(_, a, b, c, k)| s.draw(*a, *b, [of.wide * k * 0.5, of.wide * k * 0.24], *c, 1.));
    lay(s, &all[..half]);
    for (i, w) in of.p.windows(2).enumerate() {
        let r = |i: usize| of.bark * (1. - 0.7 * i as f32 / runs.len() as f32);
        s.draw(w[0], w[1], [r(i), r(i + 1)], [c.twig; 2], 1.);
    }
    lay(s, &all[half..]);
}

/// A line that bends a little on its way, from `from` toward `a` and turning by `turn` on the way.
fn bent(from: [f32; 2], a: f32, turn: f32, long: f32, n: usize) -> Vec<[f32; 2]> {
    let mut p = vec![from];
    for i in 0..n { let a = a + turn * i as f32 / n as f32; let q = p[i]; p.push([q[0] + a.cos() * long / n as f32, q[1] + a.sin() * long / n as f32]) }
    p
}

fn needles(color: V3, other: V3, pine: bool) -> [Vec<u8>; 2] {
    let c = Tones { old: color.map(|x| x * 0.74), young: mix(color, other, 0.62).map(|x| x * 1.02), twig: [0.105, 0.062, 0.036], dry: [0.190, 0.098, 0.040] };
    let mut s = Sheet::new(SIDE, SIDE);
    let px = |t: Tile| -> [f32; 4] { t.map(|x| x * SIDE as f32) };
    s.scanned(&c);
    for (k, t) in TUFTS.iter().enumerate() {
        let ([x, y, w, h], mut d) = (px(*t), Dice::new(k as u64 + 1, 0x5B02));
        let foot = [x + 6., y + h / 2.];
        let p = bent(foot, d.from(-0.08, 0.08) as f32, 0., w * 0.36, 3);
        let few = [1., 0.8, 1., 0.62][k];
        // Long, in bundles, fanned out: what stands from its end goes farthest.
        let long = w * if pine { 0.56 } else { 0.40 };
        twig(&mut s, &Twig { p: &p, long, wide: 3.4, step: w * 0.36 / 170. / few, open: [0.12, 0.98], bark: 5., young: 0.7, dry: 0.10 }, &c, &mut d);
    }
    s.done(true)
}

/// A spruce's shoots and boughs, of scanned twigs (Poly Haven, CC0; `assets/ground/shoots.py`): the first three quarters of the picture.
static TWIGS: &[u8] = include_bytes!("../../assets/ground/shoots.bin");

impl Sheet {
    /// Lays them where nothing is yet, their needles in these tones; the wood keeps its own.
    fn scanned(&mut self, c: &Tones) {
        let four = |at: usize| -> [u8; 4] { TWIGS[at..at + 4].try_into().expect("four") };
        let mean: V3 = std::array::from_fn(|k| f32::from_le_bytes(four(8 + k * 4)));
        let n = u32::from_le_bytes(four(20)) as usize;
        let read = super::scan::read;
        let ((wide, high, color), (_, _, way)) = (read(&TWIGS[24..24 + n]), read(&TWIGS[28 + n..]));
        let bright = |c: V3| 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
        let light: Vec<f32> = (0..256).map(|b| crate::render::material::to_linear(b as f32 / 255.)).collect();
        for i in 0..wide * high {
            let k = color[i * 4 + 3] as f32 / 255.;
            if k <= 0. { continue }
            let own: V3 = std::array::from_fn(|j| light[color[i * 4 + j] as usize]);
            let by = bright(own) / bright(mean);
            let grown = eased(0.98, 1.16, own[1] / own[0].max(1e-4));
            let tone = mix(c.old, c.young, eased(0.7, 2.2, by)).map(|x| x * (by * 1.12).min(2.6));
            let at = mix(own, tone, grown);
            self.at[i] = [at[0] * k, at[1] * k, at[2] * k, k];
            let lean = |j: usize| (way[(j * wide * high + i) * 3] as f32 / 127.5 - 1.) * k;
            self.way[i] = [lean(0), -lean(1)];
        }
    }
}

/// Fallen leaves, scanned (Poly Haven, CC0; `assets/ground/leaves.py`): four that fell this week, four of last year's.
static FELL: &[u8] = include_bytes!("../../assets/ground/leaves.bin");
/// Where the `k`th of them lies, from its stalk at the left.
pub fn fell_at(k: usize) -> Tile { [(k % 4) as f32 * 0.25, (k / 4 % 2) as f32 * 0.5, 0.25, 0.5] }

/// Their picture, `to` its colour on the whole; each keeps its own beside the next.
fn fell(to: V3) -> [Vec<u8>; 2] {
    let n = u32::from_le_bytes(FELL[8..12].try_into().expect("four")) as usize;
    let ((wide, high, color), (_, _, way)) = (super::scan::read(&FELL[12..12 + n]), super::scan::read(&FELL[16 + n..]));
    let of = color.len() / (wide * high);
    let light: Vec<f32> = (0..256).map(|b| crate::render::material::to_linear(b as f32 / 255.)).collect();
    let mut sum = [0f64; 3];
    for p in color.chunks_exact(of) { for k in 0..3 { sum[k] += light[p[k] as usize] as f64 } }
    let by: V3 = std::array::from_fn(|k| to[k] / (sum[k] / (wide * high) as f64).max(1e-4) as f32);
    let out: Vec<u8> = color.chunks_exact(of).flat_map(|p| -> [u8; 4] { let c: V3 = std::array::from_fn(|k| crate::render::material::to_srgb((light[p[k] as usize] * by[k]).min(1.))); [(c[0] * 255. + 0.5) as u8, (c[1] * 255. + 0.5) as u8, (c[2] * 255. + 0.5) as u8, 255] }).collect();
    [png(&out, wide, high, png::ColorType::Rgba), png(&way, wide, high, png::ColorType::Rgb)]
}

/// How far a leaf goes to its side at `t` of its length, as a share of that; `teeth` by which side it is.
fn outline(edge: Edge, t: f32) -> f32 {
    let egg = (t.max(0.) * (1. - t).max(0.).powf(0.86) * 4.).max(0.).powf(0.72);
    match edge {
        Edge::Whole => 0.29 * egg * (1.12 - 0.34 * t),
        // Four lobes a side, the widest past the middle, deep bays between them.
        Edge::Lobed => (0.34 * egg * (0.55 + 0.75 * t)) * (0.58 + 0.42 * (0.5 + 0.5 * (t * TAU * 4.1 - 1.9).cos()).powf(0.7)),
        Edge::Long => 0.078 * egg,
    }
}

impl Sheet {
    /// One leaf from `at` along `a`, `long` pixels: its middle line, the veins that leave it, a side in the light and one away from it.
    #[allow(clippy::too_many_arguments)]
    fn leaf(&mut self, at: [f32; 2], a: f32, long: f32, edge: Edge, tones: [V3; 3], lean: [f32; 2], squint: f32, seed: u32) {
        let (sn, cs) = a.sin_cos();
        let reach = long * 1.02;
        let bend = (noise::unit(noise::hash(seed as i32, 3, 5, 77)) - 0.5) * 0.30;
        let span = |c: f32, d: f32, most: usize| { let (p, q) = (c.min(c + d) - long * 0.42, c.max(c + d) + long * 0.42); (p.floor().max(0.) as usize, (q.ceil().max(0.) as usize).min(most)) };
        let ((x0, x1), (y0, y1)) = (span(at[0], cs * reach, self.wide), span(at[1], sn * reach, self.high));
        for y in y0..y1 {
            for x in x0..x1 {
                let q = [(x as f32 + 0.5 - at[0]) / long, (y as f32 + 0.5 - at[1]) / long];
                let t = q[0] * cs + q[1] * sn;
                if !(0. ..=1.).contains(&t) { continue }
                let s = (q[1] * cs - q[0] * sn - bend * t * (1. - t)) / squint;
                let half = outline(edge, t);
                let k = ((half - s.abs()) * long * squint + 0.5).clamp(0., 1.);
                if k <= 0. { continue }
                let far = s.abs();
                // Veins leave the middle at a slant, one side a little after the other.
                let n = match edge { Edge::Whole => 7.5, Edge::Lobed => 4.1, Edge::Long => 13. };
                let run = (t - far * if edge == Edge::Long { 2.6 } else { 0.95 }) * n + if s > 0. { 0.18 } else { 0. };
                let by = (run - run.round()).abs() / n * long;
                let vein = (1. - eased(0.45, 1.9, by)) * 0.55 * (1. - far / half.max(1e-3)).max(0.).sqrt();
                let mid = 1. - eased(0.6, 2.6, far * long * (0.7 + 0.8 * t));
                let line = vein.max(mid);
                let cloud = noise::smooth([q[0] * 5. + seed as f32, q[1] * 5., 0.3], seed, [0; 3]);
                let edge_ = eased(0.72, 1., far / half.max(1e-3));
                let mut c = mix(tones[0], tones[1], (0.35 + 0.8 * cloud + 0.25 * t).clamp(0., 1.));
                // The blade rises between its veins, and falls away from the middle on both sides.
                let swell = (run * TAU).cos() * 0.10 * (1. - mid);
                c = c.map(|c| c * (1. - swell) * if s > 0. { 1.07 } else { 0.92 } * (1. - 0.18 * edge_));
                c = mix(c, tones[2], line * 0.62);
                let i = y * self.wide + x;
                let across = s.signum() * (0.30 + 0.25 * far / half.max(1e-3)) * (1. - mid) + swell * 0.6;
                let w = [lean[0] - sn * across, lean[1] + cs * across];
                for j in 0..3 { self.at[i][j] = self.at[i][j] * (1. - k) + c[j] * k }
                self.at[i][3] = self.at[i][3] * (1. - k) + k;
                for j in 0..2 { self.way[i][j] = self.way[i][j] * (1. - k) + w[j] * k }
            }
        }
    }
}

fn sprigs(color: V3, other: V3) -> [Vec<u8>; 2] {
    let mut s = Sheet::new(SIDE, SIDE);
    let twig: V3 = [0.110, 0.075, 0.040];
    for (row, edge) in [Edge::Whole, Edge::Lobed, Edge::Long].into_iter().enumerate() {
        for (k, t) in SPRIGS[row].iter().enumerate() {
            let [x, y, w, h] = t.map(|x| x * SIDE as f32);
            let mut d = Dice::new((row * 7 + k) as u64 + 1, 0x5B03);
            let mid = y + h / 2.;
            let sway = d.from(-0.16, 0.16) as f32;
            let p = bent([x + 4., mid], sway, -2.2 * sway, w * 0.62, 8);
            for (i, q) in p.windows(2).enumerate() { let r = |i: usize| 3.6 - 2.4 * i as f32 / 8.; s.draw(q[0], q[1], [r(i), r(i + 1)], [twig; 2], 1.) }
            let (n, long) = match edge { Edge::Whole => (11, 0.36), Edge::Lobed => (9, 0.42), Edge::Long => (15, 0.44) };
            // Those behind first, darker; then those that lie over them.
            let mut all: Vec<(f32, usize)> = (0..n).map(|i| (d.next() as f32, i)).collect();
            all.sort_by(|a, b| a.0.total_cmp(&b.0));
            for (o, i) in all {
                let t = 0.10 + 0.90 * i as f32 / (n - 1) as f32;
                let at = { let q = t * 8.; let j = (q as usize).min(7); let f = q - j as f32; [p[j][0] + (p[j + 1][0] - p[j][0]) * f, p[j][1] + (p[j + 1][1] - p[j][1]) * f] };
                let side = if i % 2 == 0 { 1f32 } else { -1. };
                let last = i + 1 == n;
                let a = if last { d.from(-0.15, 0.15) as f32 } else { side * (1.12 - 0.52 * t + d.from(-0.22, 0.22) as f32) };
                let mut l = w * long * (0.72 + 0.34 * (t * 2.2).min(1.)) * d.from(0.84, 1.08) as f32;
                // On a stalk of its own; none over the edge of its picture.
                let (sn, cs) = a.sin_cos();
                let stalk = w * 0.030;
                let from = [at[0] + cs * stalk, at[1] + sn * stalk];
                let room = |c: f32, d: f32, lo: f32, hi: f32| if d > 0. { (hi - c) / d } else if d < 0. { (lo - c) / d } else { f32::MAX };
                let wide = match edge { Edge::Long => 0.09, _ => 0.20 };
                l = l.min(room(from[0], cs + wide * sn.abs(), x, x + w - 6.)).min(room(from[1], sn + wide * cs.abs() * sn.signum(), y + 6., y + h - 6.));
                if l < w * 0.08 { continue }
                let tone = (0.58 + 0.46 * o) * d.from(0.90, 1.10) as f32;
                let young = (eased(0.6, 1., t) * 0.45 + 0.25 * d.next() as f32).min(1.);
                let main = mix(color, other, young).map(|c| c * tone);
                let tones = [main.map(|c| c * 0.86), mix(main, other.map(|c| c * tone), 0.4), mix(main, other, 0.6).map(|c| c * 1.5 * tone + 0.008)];
                s.draw(at, from, [1.7, 1.4], [tones[2]; 2], 1.);
                s.leaf(from, a, l, edge, tones, [d.from(-0.28, 0.28) as f32, d.from(-0.28, 0.28) as f32], d.from(0.66, 1.) as f32, (row * 64 + k * 16 + i) as u32 + 5);
            }
        }
    }
    s.done(true)
}

/// How far a place is from a line, and how far along it.
fn off(p: [f32; 2], a: [f32; 2], b: [f32; 2]) -> (f32, f32) {
    let (d, q) = ([b[0] - a[0], b[1] - a[1]], [p[0] - a[0], p[1] - a[1]]);
    let t = ((q[0] * d[0] + q[1] * d[1]) / (d[0] * d[0] + d[1] * d[1])).clamp(0., 1.);
    ((q[0] - d[0] * t).hypot(q[1] - d[1] * t), t)
}

/// A leaf from its stalk at the left to its tip at the right: its veins, the blade raised between them, and what a summer leaves on it.
fn blade(color: V3, other: V3, ivy: bool) -> [Vec<u8>; 2] {
    let n = LEAF;
    // Its veins as lines, each with how thick it is at its two ends.
    let mut veins: Vec<([f32; 2], [f32; 2], f32, f32)> = Vec::new();
    let sprout = |veins: &mut Vec<([f32; 2], [f32; 2], f32, f32)>, a: [f32; 2], b: [f32; 2], many: usize, r: f32, open: f32, long: f32| {
        let (e, l) = ((b[1] - a[1]).atan2(b[0] - a[0]), (b[0] - a[0]).hypot(b[1] - a[1]));
        for i in 0..many {
            let t = 0.10 + 0.80 * i as f32 / many as f32;
            let from = [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
            for s in [1f32, -1.] {
                // Drawn in three pieces, bent toward the tip.
                let mut p = from;
                let reach = l * long * (1.15 - t);
                for j in 0..3 {
                    let a = e + s * (open - 0.20 * j as f32);
                    let q = [p[0] + a.cos() * reach / 3., p[1] + a.sin() * reach / 3.];
                    veins.push((p, q, r * (1. - 0.3 * j as f32), r * (0.72 - 0.3 * j as f32)));
                    p = q;
                }
            }
        }
    };
    if ivy {
        let along = |t: f32| (t + crate::world::leaf::BEHIND as f32) / (1. + crate::world::leaf::BEHIND as f32);
        let foot = [along(0.), 0.5];
        for tip in [[along(0.99), 0.5f32], [along(0.47), 0.99], [along(0.47), 0.01], [along(0.), 0.92], [along(0.), 0.08]] {
            veins.push((foot, tip, 0.0105, 0.0030));
            sprout(&mut veins, foot, tip, 5, 0.0026, 0.78, 0.36);
        }
    } else {
        veins.push(([0., 0.5], [1., 0.5], 0.0125, 0.0030));
        sprout(&mut veins, [0., 0.5], [1., 0.5], 9, 0.0052, 0.98, 0.62);
    }
    let around = |x: f32, y: f32, k: f32, s: u32| noise::smooth([x * k, y * k, 0.37], s, [0; 3]);
    let mut high = vec![0f32; n * n];
    let mut out = Sheet::new(n, n);
    let pale = mix(color, other, 0.7).map(|x| x * if ivy { 2.0 } else { 1.7 } + 0.012);
    for y in 0..n {
        for x in 0..n {
            let p = [(x as f32 + 0.5) / n as f32, (y as f32 + 0.5) / n as f32];
            // The nearest vein, and the nearest but for how thick it is.
            let (mut line, mut near) = (0f32, 1f32);
            for (a, b, r0, r1) in &veins {
                let (d, t) = off(p, *a, *b);
                let r = r0 + (r1 - r0) * t;
                line = line.max((1. - eased(r * 0.55, r * 1.5, d)) * (r / 0.0075).clamp(0.45, 1.));
                near = near.min(d);
            }
            // The finest are a net between the others.
            let net = (1. - (around(p[0], p[1], 34., 7).abs() * 7.).min(1.)).max(1. - (around(p[0], p[1], 52., 8).abs() * 7.).min(1.) * 1.1).max(0.);
            let full = (near / 0.045).min(1.).powf(0.6);
            high[y * n + x] = 0.030 * full - 0.022 * line - 0.004 * net + 0.004 * around(p[0], p[1], 14., 9);
            let cloud = 0.5 + 0.5 * around(p[0], p[1], 3.2, 3);
            let mut c = mix(color, other, (0.10 + 0.42 * cloud * (1. - 0.4 * full)).clamp(0., 1.)).map(|c| c * (0.90 + 0.16 * full + 0.10 * around(p[0], p[1], 22., 4)));
            // A fern's lobes are dark and full where they come out of the rib, and thin and light at their ends.
            if !ivy { c = c.map(|c| c * (0.62 + 0.62 * p[0])) }
            c = mix(c, pale, (line * if ivy { 0.42 } else { 0.40 } + net * 0.10).min(1.));
            // Dry at a place or two of its edge.
            let edge = if ivy { eased(0.80, 1.0, p[0]) } else { eased(0.36, 0.5, (p[1] - 0.5).abs()).max(eased(0.86, 1., p[0])) };
            let dry = eased(0.42, 0.62, around(p[0], p[1], 5.5, 5) * 0.8 + 0.30 * edge) * 0.8;
            c = mix(c, [0.150, 0.080, 0.028], dry);
            let i = y * n + x;
            out.at[i] = [c[0], c[1], c[2], 1.];
        }
    }
    for y in 0..n {
        for x in 0..n {
            let h = |x: usize, y: usize| high[y.min(n - 1) * n + x.min(n - 1)];
            let k = n as f32 * 0.24;
            let s = [(h(x + 1, y) - h(x.saturating_sub(1), y)) * k, (h(x, y + 1) - h(x, y.saturating_sub(1))) * k];
            let l = (1. + s[0] * s[0] + s[1] * s[1]).sqrt();
            out.way[y * n + x] = [-s[0] / l, -s[1] / l];
        }
    }
    out.done(false)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn read(png: &[u8]) -> (usize, Vec<u8>) {
        let mut r = png::Decoder::new(std::io::Cursor::new(png)).read_info().unwrap();
        let mut b = vec![0; r.output_buffer_size().unwrap()];
        let i = r.next_frame(&mut b).unwrap();
        (i.width as usize, b)
    }

    #[test]
    fn a_shoot_is_needles_with_light_between_them_and_a_leaf_is_whole() {
        let (w, p) = read(&Leafage::Spruce.pictures([0.062, 0.112, 0.032], [0.120, 0.158, 0.038])[0]);
        let there = |x: usize, y: usize| p[(y * w + x) * 4 + 3] > 102;
        for t in SHOOTS.iter().chain(&BOUGHS).chain(&TUFTS) {
            let [x, y, wide, high] = t.map(|v| (v * w as f32) as usize);
            let full = (0..wide * high).filter(|i| there(x + i % wide, y + i / wide)).count() as f32 / (wide * high) as f32;
            assert!((0.08..0.80).contains(&full), "{t:?} is {full} full");
            // Its edge is needles and no line: from one row to the next it comes and goes.
            let turns = (0..high).map(|j| (1..wide).filter(|i| there(x + i, y + j) != there(x + i - 1, y + j)).count()).sum::<usize>();
            assert!(turns > high * 8, "{t:?}: {turns} turns in {high} rows");
            // Nothing of it goes over into the next.
            assert!((0..wide).all(|i| !there(x + i, y) && !there(x + i, y + high - 1)), "{t:?} runs over");
        }
        let (w, p) = read(&Leafage::Broad.pictures([0.150, 0.218, 0.028], [0.240, 0.265, 0.038])[0]);
        for t in SPRIGS.iter().flatten() {
            let [x, y, wide, high] = t.map(|v| (v * w as f32) as usize);
            let there = |i: usize, j: usize| p[((y + j) * w + x + i) * 4 + 3] > 102;
            let full = (0..wide * high).filter(|i| there(i % wide, i / wide)).count() as f32 / (wide * high) as f32;
            assert!((0.20..0.75).contains(&full), "{t:?} is {full} full");
            assert!((2..wide - 2).all(|i| !there(i, 1) && !there(i, high - 2)), "{t:?} runs over");
        }
        let (_, leaf) = read(&Leafage::Ivy.pictures([0.150, 0.218, 0.028], [0.240, 0.265, 0.038])[0]);
        assert!(leaf.chunks(4).all(|c| c[3] == 255));
    }
}
