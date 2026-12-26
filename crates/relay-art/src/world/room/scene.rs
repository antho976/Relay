//! What a room needs beside its furniture: what is seen outside a window, casks on a cradle, a board to chalk on, and
//! the pictures painted on them.

use super::super::kit::Cut;
use super::paint::{cloud, h, one, pat, Looks};
use super::shop::{at, turned, Shop};
use super::Piece;
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::{Layer, Mat, Paint, Rgb};
use relay_mesh::math::D3;

/// A sheet that stands outside a window; it shines by itself, as far things in daylight do.
pub fn view(s: &mut Shop, p: &Piece) {
    let [w, _, h] = p.size;
    let line = |z: f64| -> Vec<D3> { (0..=8).map(|i| { let u = 2. * i as f64 / 8. - 1.; [u * w / 2., -0.10 * w * u * u, z] }).collect() };
    s.sheet_of("View", &[line(0.), line(h * 0.5), line(h)]);
}

/// One cask on a cradle, or three in a heap; each lies with its tap to the front.
pub fn casks(s: &mut Shop, p: &Piece) {
    let n = if p.n == 1 { 1 } else { 3 };
    let [w, d, _] = p.size;
    let r = if n == 1 { w / 2. - 0.02 } else { (w - 0.03) / 4. };
    let long = d - 0.10;
    let foot = r * 0.26;
    let mut lie = |x: f64, z: f64, roll: f64, k: u32| {
        s.on(turned([x, long / 2. + 0.04, z], [90., 0., 0.]), |s| {
            s.on(turned([0.; 3], [0., 0., roll]), |s| super::small::things(s, &Piece { seed: p.seed + u64::from(k), size: [2. * r, 2. * r, long], ..crate::star_room::plain("things", "barrel", &p.style) }));
        });
        // Its tap: a tube out of the head, a key on it, a mouth that looks down.
        let y = -long / 2. + 0.04 + 0.030;
        let low = z - r * 0.46;
        s.on(turned([x, y, low], [90., 0., 0.]), |s| s.turned("Brass", &[[0.017, 0.], [0.017, 0.012], [0.010, 0.016], [0.010, 0.066], [0.013, 0.070], [0.013, 0.078], [0., 0.080]], 18));
        s.bar("Brass", &[[x, y - 0.060, low], [x, y - 0.062, low - 0.020], [x, y - 0.063, low - 0.040]], 0.0085, 14);
        s.on(at([x, y - 0.046, low]), |s| s.turned("Brass", &[[0.007, 0.], [0.007, 0.024], [0.004, 0.028], [0.004, 0.036]], 14));
        s.limb("Brass", &[[x - 0.024, y - 0.046, low + 0.040], [x, y - 0.046, low + 0.037], [x + 0.024, y - 0.046, low + 0.040]], &[[0.010, 0.006], [0.007, 0.006], [0.010, 0.006]], 0.9, [0., 1., 0.]);
    };
    let xs: &[f64] = if n == 1 { &[0.] } else { &[-1., 1.] };
    let gap = r + 0.008;
    for (k, e) in xs.iter().enumerate() { lie(e * gap, foot + r, 10. + 100. * k as f64, k as u32) }
    if n == 3 { lie(0., foot + r + (4. * r * r - gap * gap).sqrt() + 0.002, 200., 7) }
    // Two sleepers hollowed for them.
    let wide = if n == 1 { r * 0.92 } else { gap + r * 0.92 };
    for y in [-long * 0.24, long * 0.24] {
        let y = y + 0.04;
        let mut o: Vec<[f64; 2]> = vec![[-wide, 0.], [wide, 0.]];
        let top = |x: f64| -> f64 { let q = xs.iter().map(|e| (x - e * gap).abs()).fold(9., f64::min).min(r * 0.98); (foot + r - (r * r * 0.985 - q * q).max(0.).sqrt()).clamp(foot * 0.6, foot * 2.4) };
        for i in 0..=36 { let x = wide - 2. * wide * i as f64 / 36.; o.push([x, top(x) - 0.002]) }
        s.on(turned([0., y + 0.035, 0.], [90., 0., 0.]), |s| s.plate("Wood", &o, 0., 0.07, 0.003, 0.));
    }
}

/// Letters as a hand draws them: strokes in a box 0.6 wide and 1 high.
const LETTERS: [(char, &[&[[f64; 2]]]); 22] = [
    ('A', &[&[[0., 0.], [0.30, 1.], [0.60, 0.]], &[[0.11, 0.36], [0.49, 0.36]]]),
    ('B', &[&[[0., 0.], [0., 1.], [0.36, 0.97], [0.44, 0.78], [0.34, 0.55], [0., 0.52]], &[[0.34, 0.55], [0.53, 0.38], [0.50, 0.12], [0.30, 0.], [0., 0.]]]),
    ('D', &[&[[0., 0.], [0., 1.], [0.30, 0.95], [0.54, 0.68], [0.54, 0.32], [0.30, 0.04], [0., 0.]]]),
    ('E', &[&[[0.50, 1.], [0., 1.], [0., 0.], [0.52, 0.]], &[[0., 0.52], [0.40, 0.53]]]),
    ('H', &[&[[0., 0.], [0., 1.]], &[[0.54, 0.], [0.54, 1.]], &[[0., 0.50], [0.54, 0.52]]]),
    ('I', &[&[[0.12, 0.], [0.12, 1.]]]),
    ('L', &[&[[0., 1.], [0., 0.], [0.46, 0.02]]]),
    ('M', &[&[[0., 0.], [0.04, 1.], [0.32, 0.35], [0.60, 1.], [0.64, 0.]]]),
    ('N', &[&[[0., 0.], [0., 1.], [0.52, 0.], [0.54, 1.]]]),
    ('O', &[&[[0.28, 1.], [0.05, 0.78], [0.02, 0.35], [0.24, 0.], [0.48, 0.14], [0.56, 0.58], [0.42, 0.92], [0.28, 1.]]]),
    ('P', &[&[[0., 0.], [0., 1.], [0.36, 0.97], [0.50, 0.76], [0.38, 0.52], [0., 0.47]]]),
    ('R', &[&[[0., 0.], [0., 1.], [0.36, 0.97], [0.48, 0.77], [0.36, 0.54], [0., 0.50]], &[[0.24, 0.51], [0.54, 0.]]]),
    ('S', &[&[[0.48, 0.88], [0.28, 1.], [0.07, 0.86], [0.10, 0.62], [0.40, 0.42], [0.47, 0.18], [0.25, 0.], [0.02, 0.12]]]),
    ('T', &[&[[0., 1.], [0.58, 1.]], &[[0.29, 1.], [0.28, 0.]]]),
    ('U', &[&[[0., 1.], [0.02, 0.24], [0.24, 0.], [0.48, 0.20], [0.50, 1.]]]),
    ('Y', &[&[[0., 1.], [0.26, 0.50], [0.54, 1.]], &[[0.26, 0.50], [0.20, 0.]]]),
    ('W', &[&[[0., 1.], [0.16, 0.], [0.34, 0.68], [0.52, 0.], [0.68, 1.]]]),
    ('1', &[&[[0.06, 0.80], [0.24, 1.], [0.24, 0.]]]),
    ('2', &[&[[0.04, 0.80], [0.24, 1.], [0.44, 0.80], [0.34, 0.48], [0.02, 0.], [0.50, 0.02]]]),
    ('3', &[&[[0.04, 0.92], [0.28, 1.], [0.44, 0.78], [0.18, 0.54], [0.46, 0.34], [0.34, 0.04], [0.02, 0.06]]]),
    ('4', &[&[[0.36, 0.], [0.36, 1.], [0., 0.34], [0.52, 0.34]]]),
    ('6', &[&[[0.42, 0.94], [0.14, 0.66], [0.03, 0.26], [0.22, 0.], [0.46, 0.18], [0.36, 0.46], [0.06, 0.36]]]),
];

/// The same letters as a machine cuts them: every line straight, every corner taken off alike.
const CUT: [(char, &[&[[f64; 2]]]); 22] = [
    ('A', &[&[[0., 0.], [0., 0.83], [0.17, 1.], [0.39, 1.], [0.56, 0.83], [0.56, 0.]], &[[0., 0.44], [0.56, 0.44]]]),
    ('B', &[&[[0.39, 0.52], [0.56, 0.673], [0.56, 0.847], [0.39, 1.], [0., 1.], [0., 0.], [0.39, 0.], [0.56, 0.17], [0.56, 0.35], [0.39, 0.52], [0., 0.52]]]),
    ('D', &[&[[0., 0.], [0., 1.], [0.39, 1.], [0.56, 0.83], [0.56, 0.17], [0.39, 0.], [0., 0.]]]),
    ('E', &[&[[0.56, 1.], [0., 1.], [0., 0.], [0.56, 0.]], &[[0., 0.52], [0.459, 0.52]]]),
    ('H', &[&[[0., 0.], [0., 1.]], &[[0.56, 0.], [0.56, 1.]], &[[0., 0.5], [0.56, 0.5]]]),
    ('I', &[&[[0.28, 0.], [0.28, 1.]]]),
    ('L', &[&[[0., 1.], [0., 0.], [0.56, 0.]]]),
    ('M', &[&[[0., 0.], [0., 1.], [0.28, 0.5], [0.56, 1.], [0.56, 0.]]]),
    ('N', &[&[[0., 0.], [0., 1.], [0.56, 0.], [0.56, 1.]]]),
    ('O', &[&[[0.28, 1.], [0.17, 1.], [0., 0.83], [0., 0.17], [0.17, 0.], [0.39, 0.], [0.56, 0.17], [0.56, 0.83], [0.39, 1.], [0.28, 1.]]]),
    ('P', &[&[[0., 0.], [0., 1.], [0.39, 1.], [0.56, 0.83], [0.56, 0.65], [0.39, 0.48], [0., 0.48]]]),
    ('R', &[&[[0., 0.], [0., 1.], [0.39, 1.], [0.56, 0.83], [0.56, 0.65], [0.39, 0.48], [0., 0.48]], &[[0.28, 0.48], [0.56, 0.]]]),
    ('S', &[&[[0.56, 0.83], [0.39, 1.], [0.17, 1.], [0., 0.83], [0., 0.69], [0.17, 0.52], [0.39, 0.52], [0.56, 0.35], [0.56, 0.17], [0.39, 0.], [0.17, 0.], [0., 0.17]]]),
    ('T', &[&[[0., 1.], [0.56, 1.]], &[[0.28, 1.], [0.28, 0.]]]),
    ('U', &[&[[0., 1.], [0., 0.17], [0.17, 0.], [0.39, 0.], [0.56, 0.17], [0.56, 1.]]]),
    ('Y', &[&[[0., 1.], [0.28, 0.5], [0.56, 1.]], &[[0.28, 0.5], [0.28, 0.]]]),
    ('W', &[&[[0., 1.], [0., 0.], [0.28, 0.5], [0.56, 0.], [0.56, 1.]]]),
    ('1', &[&[[0.067, 0.83], [0.28, 1.], [0.28, 0.]], &[[0.056, 0.], [0.504, 0.]]]),
    ('2', &[&[[0., 0.83], [0.17, 1.], [0.39, 1.], [0.56, 0.83], [0.56, 0.62], [0., 0.14], [0., 0.], [0.56, 0.]]]),
    ('3', &[&[[0., 1.], [0.39, 1.], [0.56, 0.83], [0.56, 0.69], [0.39, 0.52], [0.56, 0.35], [0.56, 0.17], [0.39, 0.], [0., 0.]], &[[0.168, 0.52], [0.39, 0.52]]]),
    ('4', &[&[[0.426, 0.], [0.426, 1.], [0., 0.32], [0.56, 0.32]]]),
    ('6', &[&[[0.56, 1.], [0.17, 1.], [0., 0.83], [0., 0.17], [0.17, 0.], [0.39, 0.], [0.56, 0.17], [0.56, 0.35], [0.39, 0.52], [0., 0.52]]]),
];

/// Chalks a word on a board that stands at `y`: from `x` on, `tall` high, a line as thick as the chalk is blunt.
fn chalk(s: &mut Shop, word: &str, at: [f64; 2], y: f64, tall: f64) { write(s, "Chalk", false, word, at, y, tall) }

/// Letters of light on a tube, each as wide as the next, and a block where the next one goes.
pub(super) fn typed(s: &mut Shop, mat: &'static str, lines: &[&str], [x, z]: [f64; 2], y: f64, tall: f64) {
    for (i, l) in lines.iter().enumerate() { write(s, mat, true, l, [x, z - tall * 1.95 * i as f64], y, tall) }
    let (u, v) = (x + tall * 0.86 * lines.last().map_or(0, |l| l.len()) as f64, z - tall * 1.95 * (lines.len().max(1) - 1) as f64);
    if s.level() < 2 { s.sheet_of(mat, &[vec![[u, y, v], [u + tall * 0.6, y, v]], vec![[u, y, v + tall], [u + tall * 0.6, y, v + tall]]]) }
}

/// Large letters sprayed through a stencil, all of one height.
pub(super) fn stencil(s: &mut Shop, mat: &'static str, word: &str, at: [f64; 2], y: f64, tall: f64) { write(s, mat, true, word, at, y, tall) }

fn write(s: &mut Shop, mat: &'static str, neat: bool, word: &str, [x, z]: [f64; 2], y: f64, tall: f64) {
    if s.level() > 1 { return }
    if neat { return cut(s, mat, word, [x, z], y, tall) }
    let mut x = x;
    for c in word.chars() {
        let Some((_, strokes)) = LETTERS.iter().find(|l| l.0 == c) else { x += tall * 0.42; continue };
        let (slip, tip) = (s.w.d.from(-0.05, 0.05) * tall, s.w.d.from(-0.03, 0.09));
        let mut wide = 0f64;
        for l in strokes.iter() {
            let way: Vec<D3> = l.iter().map(|q| { wide = wide.max(q[0]); [x + (q[0] + q[1] * tip) * tall, 0., z + slip + q[1] * tall] }).collect();
            let round = l.len() > 5;
            let way = if round { crate::model::curve::spline(&way, false, 3) } else { way };
            // A ribbon along it: thinner where the hand sped up.
            let n = way.len();
            let mut side: [Vec<D3>; 2] = [Vec::new(), Vec::new()];
            for i in 0..n {
                let (a, b) = (way[i.max(1) - 1], way[(i + 1).min(n - 1)]);
                let (dx, dz) = (b[0] - a[0], b[2] - a[2]);
                let k = dx.hypot(dz).max(1e-9);
                let t = tall * (0.055 + 0.018 * (i as f64 * 1.7 + x * 90.).sin());
                side[0].push([way[i][0] + dz / k * t, y, way[i][2] - dx / k * t]);
                side[1].push([way[i][0] - dz / k * t, y, way[i][2] + dx / k * t]);
            }
            s.sheet_of(mat, &side);
        }
        x += (wide + 0.24) * tall;
    }
}

/// A word in the letters of `CUT`, each as wide as the next.
fn cut(s: &mut Shop, mat: &'static str, word: &str, [x, z]: [f64; 2], y: f64, tall: f64) {
    let t = if tall > 0.05 { 0.075 } else { 0.062 };
    for (i, c) in word.chars().enumerate() {
        let Some((_, strokes)) = CUT.iter().find(|l| l.0 == c) else { continue };
        for l in strokes.iter() {
            let n = l.len();
            let ring = l[0] == l[n - 1];
            let way = |i: usize| { let (a, b) = (l[i], l[i + 1]); let k = (b[0] - a[0]).hypot(b[1] - a[1]); [(b[0] - a[0]) / k, (b[1] - a[1]) / k] };
            let mut side: [Vec<D3>; 2] = [Vec::new(), Vec::new()];
            for k in 0..n {
                let a = if k > 0 { way(k - 1) } else if ring { way(n - 2) } else { way(0) };
                let b = if k + 1 < n { way(k) } else if ring { way(0) } else { way(n - 2) };
                // The mitre: the line keeps its width round a corner. Its ends run on by half that.
                let m = [-(a[1] + b[1]), a[0] + b[0]];
                let q = t * 2. / (m[0] * m[0] + m[1] * m[1]).max(0.9);
                let e = if ring { 0. } else if k == 0 { -t } else if k + 1 == n { t } else { 0. };
                for (j, w) in [1., -1.].into_iter().enumerate() {
                    let (u, v) = (l[k][0] + a[0] * e + m[0] * q * w, l[k][1] + a[1] * e + m[1] * q * w);
                    side[j].push([x + (0.86 * i as f64 + t + u) * tall, y, z + (t + v * (1. - 2. * t)) * tall]);
                }
            }
            side.reverse();
            s.sheet_of(mat, &side);
        }
    }
}

/// A dark board in a frame on a wall at y = 0, its foot at z = 0, with what there is to drink on it.
pub fn menu(s: &mut Shop, p: &Piece) {
    let [w, _, h] = p.size;
    let (x, f) = (w / 2., 0.048);
    // Slate is split and ground flat, so that nothing written on it goes under.
    s.block("Slate", [-x + f * 0.6, -0.018, f * 0.6], [x - f * 0.6, -0.008, h - f * 0.6], &Cut { bevel: 0.002, rough: 0., bulge: 0., grain: 0, knock: 0. });
    s.framed(if p.style == "medieval" { "Wood" } else { "Trim" }, [-x, 0.], [x, h], -0.030, 0.026, f);
    let y = -0.0186;
    chalk(s, "TODAY", [-w * 0.21, h * 0.815], y, h * 0.075);
    let list = [("ALE", "1"), ("RED WINE", "3"), ("STEW", "2"), ("HAM ON BREAD", "2"), ("BED", "6"), ("STABLE", "1")];
    let k = s.w.d.next() * 6.;
    for i in 0..list.len() {
        let (what, price) = list[(i + k as usize) % list.len()];
        let z = h * (0.70 - 0.105 * i as f64);
        let tall = h * 0.047;
        chalk(s, what, [-w * 0.385, z], y, tall);
        chalk(s, price, [w * 0.33, z], y, tall);
    }
    s.board("Wood", [-x * 0.7, -0.062, 0.006], [x * 0.7, -0.031, 0.020]);
    for (k, u) in [-0.24, 0.05, 0.13].iter().enumerate() { s.bar(["Paper", "Paper", "Clay"][k], &[[u * w, -0.050, 0.0262], [u * w + 0.018, -0.048, 0.0262], [u * w + 0.036, -0.049, 0.0262]], 0.0055, 10) }
}

/// A pair of them, kicked off by the bed: a sole, and a vamp of felt over the toes.
pub fn slippers(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    for (e, a, y) in [(-1., -22., 0.), (1., -9., 0.018)] {
        s.on(turned([e * w * 0.27, y, 0.], [0., 0., a]), |s| {
            // How wide it is from heel to toe.
            let wide = |u: f64| w * 0.19 * (0.80 + 0.20 * (u * 3.6 - 0.9).sin()) * (1. - (2. * u - 1.).abs().powf(5.)).max(0.02).sqrt();
            let at_y = |u: f64| d / 2. - d * u;
            let o: Vec<[f64; 2]> = (0..=16).map(|i| { let u = i as f64 / 16.; [-wide(u), at_y(u)] }).chain((0..=16).rev().map(|i| { let u = i as f64 / 16.; [wide(u), at_y(u)] })).collect();
            let _ = &o;
            // The sole: thick at the heel, thin under the arch, turned up at the toe; and in it a bed of felt with the
            // hollow a foot has pressed.
            let lift = |u: f64| 0.013 * ((u - 0.68) / 0.32).max(0.).powi(2) + 0.002 * (1. - u * 5.).max(0.);
            let slab = |k: f64, z0: f64, z1: f64, hollow: f64| -> Vec<Vec<D3>> { (0..=20).map(|i| {
                let u = 0.5 - 0.5 * (std::f64::consts::PI * f64::from(i) / 20.).cos() * 0.998;
                let (r, e) = (wide(u) * k, 0.35 + 0.65 * (1. - (2. * u - 1.).abs().powf(8.)));
                let heel = 1. + 0.55 * (1. - u * 3.2).clamp(0., 0.5);
                (0..16).map(|j| { let g = std::f64::consts::TAU * f64::from(j) / 16.; let (c, q) = (g.cos(), g.sin()); let c2 = c.signum() * c.abs().powf(0.55); let top = q > 0.; let t = (z1 - z0) * e * if hollow > 0. { 1. } else { heel };
                    [r * c2, at_y(u) * (0.97 + 0.03 * k), z0 + lift(u) * if top { 1. } else { 0.9 } + if top { t * (0.5 + 0.5 * q.abs().powf(0.5)) - hollow * (1. - c2 * c2) * (std::f64::consts::PI * u).sin() } else { t * (0.5 - 0.5 * q.abs().powf(0.5)) }] }).collect()
            }).collect() };
            s.shell("Rubber", &slab(1., 0., 0.012, 0.));
            s.shell("Linen", &slab(0.94, 0.009, 0.019, 0.004));
            // The vamp: from its open edge to the toe, an arch across that comes down.
            let arch = |u: f64, grow: f64| -> Vec<D3> { let r = wide(u) + grow; let t = ((u - 0.44) / 0.56).clamp(0., 1.); let top = (h - 0.014) * (1. - 0.52 * t) * (1. - t.powi(5)).sqrt() + grow; (0..=12).map(|i| { let g = std::f64::consts::PI * i as f64 / 12.; [-r * g.cos(), at_y(u) - 0.010 * g.sin() * (1. - t), 0.009 + lift(u) * 0.8 + top * g.sin().powf(0.75)] }).collect() };
            // Closer together toward the toe, where it turns down.
            let along = |i: usize| { let q = 1. - i as f64 / 12.; 1. - 0.56 * q.powf(1.7) };
            let mut l: Vec<Vec<D3>> = (0..=12).map(|i| arch(along(i), 0.002)).collect();
            for v in &mut l { v.reverse() }
            s.sheet_of("Leather", &l);
            let l: Vec<Vec<D3>> = (0..=12).map(|i| arch(along(i), -0.002)).collect();
            s.sheet_of("Linen", &l);
            s.bar("Linen", &arch(0.44, 0.), 0.0040, 8);
        });
    }
}

/// What lies by a bed: two books, a pair of glasses on them, water in a tumbler.
pub fn bedside(s: &mut Shop, p: &Piece) {
    let [w, _, _] = p.size;
    s.on(turned([-w * 0.20, 0.01, 0.], [0., 0., 8.]), |s| {
        // Lying: what is their thickness upright is their height now.
        s.on(turned([0.105, -0.075, 0.], [0., -90., 0.]), |s| s.book(0.024, 0.150, 0.210));
        s.on(turned([0.004, 0.006, 0.0245], [0., 0., -17.]), |s| s.on(turned([0.095, -0.066, 0.], [0., -90., 0.]), |s| s.book(0.017, 0.132, 0.190)));
    });
    s.on(turned([-w * 0.20, 0.0, 0.0425], [0., 0., 24.]), |s| {
        for e in [-1., 1.] {
            let ring: Vec<D3> = (0..24).map(|i| { let a = std::f64::consts::TAU * i as f64 / 24.; [e * 0.033 + 0.024 * a.cos(), -0.03, 0.021 + 0.0195 * a.sin()] }).collect();
            s.hoop("Dark", &ring, 0.0014, 6);
            s.bar("Dark", &[[e * 0.057, -0.030, 0.028], [e * 0.060, -0.020, 0.029], [e * 0.056, 0.035, 0.026], [e * 0.054, 0.075, 0.004]], 0.0013, 6);
        }
        s.bar("Dark", &[[-0.0095, -0.030, 0.026], [0., -0.031, 0.029], [0.0095, -0.030, 0.026]], 0.0013, 6);
    });
    let x = w * 0.32;
    super::small::pot(s, "Glass", [x, -0.02, 0.], &[[0.028, 0.], [0.031, 0.003], [0.035, 0.105]], 0.0024, 30);
    s.on(at([x, -0.02, 0.]), |s| s.turned("Clear", &[[0.0275, 0.0045], [0.0315, 0.070], [0., 0.0702]], 28));
}

/// A frame whose bars meet on the slant at its corners: its section told as how far in and how far out from the wall.
pub fn mitred(s: &mut Shop, mat: &'static str, [w, h]: [f64; 2], section: &[[f64; 2]]) {
    for side in 0..4 {
        let (a, half, base) = if side % 2 == 0 { (side as f64 * 90., w / 2., h / 2.) } else { (side as f64 * 90., h / 2., w / 2.) };
        s.on(turned([0., 0., h / 2.], [0., a, 0.]), |s| {
            let end = |e: f64| -> Vec<D3> { section.iter().map(|q| [e * (half - q[0]), -q[1], -(base - q[0])]).collect() };
            s.shell(mat, &[end(-1.), end(0.), end(1.)]);
        });
    }
}

/// Outside: a garden by day, a street of brick at evening, hills at night, or the dark between the stars.
pub fn outside(l: &Looks) -> Mat {
    let (x, z) = (Field::Axis(0), Field::Axis(2));
    let mut v = vec![Layer { color: one([0.; 3]), rough: Some(Field::Num(1.)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() }];
    let mut lay = |p: Paint, mask: Field| v.push(Layer { glow: Some(p), mask: Some(mask), ..Default::default() });
    let c = |k: f64, s: &str| -> Rgb { h(s).map(|q| q * k) };
    // What stands up to `at`, its top wandering by `by`, a little out of focus.
    let up = |at: f64, by: f64, size: f64, soft: f64, seed: u32| (Field::Noise(Pattern { stretch: [1., 40., 40.], rough: 0.60, ..pat(Kind::Fbm, size, seed + l.seed) }) * (2. * by) + Field::Num(at - by) - z.clone()).step(-soft, soft);
    let all = Field::Num(1.);
    match l.style.as_str() {
        "modern" => {
            lay(Paint::Ramp(z.clone().step(1., 4.6) + (cloud(1.4, 0.55, 5) + Field::Num(-0.5)) * 0.35, vec![h("#eef3f4"), h("#c9dcea"), h("#9dc0e2"), h("#86afdb")]), all);
            lay(Paint::One(c(0.9, "#a9bcc4")), up(1.75, 0.35, 5., 0.05, 11));
            for (at, by, size, seed, dark, light) in [(2.35, 0.55, 1.5, 21, "#3f5a3a", "#87a069"), (1.25, 0.10, 0.5, 31, "#2c4426", "#5f7e40")] {
                lay(Paint::Ramp(cloud(size * 0.30, 0.72, seed + 1) * 1.6 + Field::Num(-0.3), vec![c(0.5, dark), c(0.85, dark), c(0.95, light)]), up(at, by, size, 0.045, seed));
            }
            lay(Paint::Ramp(cloud(0.5, 0.6, 41), vec![c(0.8, "#6d8a44"), c(0.95, "#a3b765")]), z.clone().step(0.72, 0.62));
        }
        "worn" => {
            lay(Paint::Ramp(z.clone().step(0.8, 4.2) + (cloud(1.8, 0.5, 6) + Field::Num(-0.5)) * 0.3, vec![h("#ffd9a0"), h("#f2b98a"), h("#c7a6a4"), h("#8f9cb8")]), all);
            lay(Paint::One(c(0.7, "#8d7f86")), up(2.6, 0.45, 1.3, 0.03, 13));
            // Houses over the way: brick in the evening sun, windows in rows, one here and there lit.
            let cell = |k: Kind| Field::Noise(Pattern { stretch: [0.56, 40., 1.], shift: 0., seed: 5 + l.seed, ..Pattern::new(k, 1.55) });
            let wall = up(3.15, 0.02, 9., 0.02, 14) * (x.clone() + Field::Num(1.9)).step(-0.02, 0.02);
            lay(Paint::Ramp(cloud(0.25, 0.7, 15), vec![c(0.42, "#8a4a34"), c(0.62, "#b0664a"), c(0.72, "#c98762")]), wall.clone());
            let hole = cell(Kind::Bricks);
            lay(Paint::One(c(0.85, "#e0c7a4")), wall.clone() * hole.clone().step(0.22, 0.235));
            lay(Paint::Ramp(cell(Kind::Brick), vec![c(0.25, "#3b4656"), c(0.35, "#5c6d84"), c(0.30, "#46505e"), c(0.95, "#ffc873")]), wall.clone() * hole.clone().step(0.27, 0.285));
            lay(Paint::One(c(0.7, "#d8c3a2")), wall * hole.step(0.27, 0.285) * Field::Wave { of: Box::new(z.clone() + Field::Num(0.13)), period: 0.62 }.step(0.94, 0.96));
        }
        "scifi" => {
            lay(Paint::One([0.004, 0.006, 0.012]), all.clone());
            lay(Paint::Ramp(cloud(1.6, 0.55, 6), vec![[0.; 3], [0.; 3], [0.010, 0.014, 0.024], [0.026, 0.024, 0.036]]), all);
            // Few, and of three sizes; most of the dark is empty.
            for (size, r, k, share) in [(0.17, 0.060, 0.45, 0.50), (0.46, 0.032, 0.85, 0.52), (1.30, 0.020, 1.6, 0.46)] {
                let far = Field::Noise(Pattern { seed: (size * 100.) as u32, ..Pattern::new(Kind::Cells, size) });
                lay(Paint::Ramp(cloud(size * 1.4, 0.4, 8), vec![[0.45 * k, 0.60 * k, k], [k; 3], [k, 0.86 * k, 0.66 * k]]), far.step(r, r * 0.35) * cloud(size * 1.1, 0.4, 9).step(share, share + 0.16));
            }
            let ball = Field::Ball { at: [1.3, 0., -1.5], r: [4.2, 60., 4.2] };
            lay(Paint::One([0.10, 0.34, 0.62]), ball.clone().curve(&[[0.99, 1.], [1.0, 0.8], [1.03, 0.25], [1.09, 0.]]));
            lay(Paint::Ramp(Field::Noise(Pattern { stretch: [3.2, 1., 1.], warp: 0.9, rough: 0.6, ..pat(Kind::Fbm, 0.9, 9) }).step(0.25, 0.75) * (ball.clone().step(0.55, 1.0) * 0.75 + Field::Num(0.25)), vec![[0.01, 0.02, 0.035], [0.04, 0.12, 0.19], [0.16, 0.30, 0.38], [0.62, 0.70, 0.72]]), ball.step(1.0, 0.996));
        }
        _ => {
            lay(Paint::Ramp(z.clone().step(1.0, 4.4), vec![h("#3b5474"), h("#223a5c"), h("#12203c"), h("#0a1226")]), all);
            for (size, r, k, share) in [(0.30, 0.040, 0.40, 0.52), (0.85, 0.022, 0.95, 0.48)] {
                let far = Field::Noise(Pattern { seed: (size * 100.) as u32, ..Pattern::new(Kind::Cells, size) });
                lay(Paint::One([0.75 * k, 0.85 * k, k]), far.step(r, r * 0.35) * cloud(size * 1.1, 0.4, 9).step(share, share + 0.16) * z.clone().step(1.6, 3.));
            }
            let moon = Field::Ball { at: [-0.9, 0., 2.95], r: [0.20, 60., 0.20] };
            lay(Paint::One([0.30, 0.38, 0.50]), moon.clone().curve(&[[1., 0.5], [2.6, 0.]]));
            lay(Paint::Ramp(cloud(0.10, 0.6, 8), vec![[0.62, 0.66, 0.70], [1., 0.98, 0.90]]), moon.step(1.03, 0.97));
            lay(Paint::One(h("#1c2b40")), up(1.75, 0.45, 4., 0.03, 12));
            lay(Paint::Ramp(cloud(0.3, 0.7, 14), vec![h("#060b12"), h("#111c26")]), up(1.32, 0.35, 1.1, 0.03, 13));
            // A few windows down there.
            lay(Paint::One([1., 0.56, 0.18]), Field::Near { points: vec![[0.35, 0., 1.02], [0.47, 0., 1.02], [-1.6, 0., 0.93], [1.55, 0., 1.08]], r: 0.05 }.step(0.35, 0.6));
        }
    }
    Mat { layers: v }
}

/// Chalk on a dark board: a heading, then rows of words with a price at the end of each.
pub fn chalked(l: &Looks) -> Mat {
    let (x, z) = (Field::Axis(0), Field::Axis(2));
    let dust = cloud(0.16, 0.7, 61 + l.seed);
    let rub = Field::Noise(Pattern { stretch: [4., 1., 1.], rough: 0.7, ..pat(Kind::Fbm, 0.05, 62 + l.seed) });
    // What was written here before, wiped but not gone.
    let ghost = Field::Noise(Pattern { stretch: [0.9, 1., 1.3], rough: 0.35, warp: 0.5, octaves: 2, ..pat(Kind::Fbm, 0.03, 64 + l.seed) }).curve(&[[0.455, 0.], [0.485, 1.], [0.515, 1.], [0.545, 0.]]) * Field::Wave { of: Box::new(z), period: 0.11 }.step(0.45, 0.5) * x.curve(&[[-0.24, 0.], [-0.22, 1.], [0.16, 1.], [0.20, 0.]]);
    Mat { layers: vec![
        Layer { color: Some(Paint::Ramp(dust.clone(), vec![h("#1c1f1e"), h("#262a28"), h("#343937")])), rough: Some(Field::Num(0.85)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
        Layer { color: one(h("#6f7470")), mask: Some(rub.step(0.52, 0.80) * 0.35), ..Default::default() },
        Layer { color: one(h("#d9d6cb")), rough: Some(Field::Num(0.97)), mask: Some(ghost * 0.10), ..Default::default() },
    ] }
}

/// A landscape in oils: evening light over a lake, hills behind it, a cottage and a great dark tree before it.
pub fn landscape(base: Mat, l: &Looks) -> Mat {
    let mut m = base;
    let (x, z) = (Field::Axis(0), Field::Axis(2));
    let seed = l.seed;
    // The brush: short strokes that lie one over the other, thick enough to catch the light.
    let brush = |size: f64, long: f64, s: u32| Field::Noise(Pattern { stretch: [long, 1., 1.], rough: 0.6, warp: 0.55, ..pat(Kind::Fbm, size, s + seed) });
    let fine = brush(0.014, 3.2, 5);
    let hill = |at: f64, by: f64, size: f64, s: u32| (Field::Noise(Pattern { stretch: [1., 40., 40.], octaves: 4, rough: 0.55, ..pat(Kind::Fbm, size, s + seed) }) * (2. * by) + Field::Num(at - by) - z.clone() + (fine.clone() + Field::Num(-0.5)) * 0.02).step(-0.003, 0.003);
    let mut lay = |p: Paint, mask: Field, thick: f64| m.layers.push(Layer { color: Some(p), rough: Some(Field::Num(0.58)), height: Some(fine.clone() * (thick * 0.4)), mask: Some(mask), ..Default::default() });
    let sun = Field::Near { points: vec![[0.10, 0., 0.335]], r: 0.30 };
    lay(Paint::Ramp(z.clone().step(0.30, 0.62) * 0.7 + brush(0.09, 3.5, 7) * 0.6 + Field::Num(-0.15), vec![h("#e8b56a"), h("#c99a72"), h("#8d8a8c"), h("#566a80"), h("#3f526b")]), Field::Num(1.), 5e-4);
    lay(Paint::One(h("#f7dc9c")), (sun.clone() * brush(0.05, 4., 8) * 2.).step(0.35, 0.95) * 0.9, 6e-4);
    lay(Paint::Ramp(fine.clone(), vec![h("#5d6a7a"), h("#7d8390"), h("#a08d86")]), hill(0.36, 0.055, 0.30, 11), 4e-4);
    lay(Paint::Ramp(brush(0.03, 1.5, 12), vec![h("#2f3d33"), h("#4b5a3f"), h("#7a7a48")]), hill(0.300, 0.030, 0.16, 12), 5e-4);
    // Water, level and bright under the light.
    let lake = z.clone().step(0.262, 0.258);
    lay(Paint::Ramp(brush(0.012, 14., 13) * 0.7 + Field::Near { points: vec![[0.10, 0., 0.20]], r: 0.22 } * 0.6 + Field::Num(-0.1), vec![h("#34465a"), h("#5d6e7e"), h("#c89a6a"), h("#f3cf8c")]), lake, 4e-4);
    lay(Paint::Ramp(brush(0.022, 1.2, 14), vec![h("#1d2114"), h("#38401f"), h("#6b6a30"), h("#8f8240")]), hill(0.165, 0.030, 0.22, 15), 9e-4);
    // The cottage: a wall, its roof, a chimney, a lit window.
    // Few strokes and sure ones: its lines waver by a hair and no more.
    let (x, z) = (x.clone() + (brush(0.060, 1., 31) + Field::Num(-0.5)) * 0.004, z.clone() + (brush(0.060, 1., 32) + Field::Num(-0.5)) * 0.004);
    let on = |lo: [f64; 2], hi: [f64; 2]| x.clone().step(lo[0], lo[0] + 0.0015) * x.clone().step(hi[0], hi[0] - 0.0015) * z.clone().step(lo[1], lo[1] + 0.0015) * z.clone().step(hi[1], hi[1] - 0.0015);
    lay(Paint::One(h("#7a5a48")), on([0.250, 0.236], [0.263, 0.268]), 4e-4);
    // Its front in the light, the side of it that looks away in shade.
    lay(Paint::Ramp(fine.clone(), vec![h("#b39f78"), h("#c9b588"), h("#d8c69a")]), on([0.175, 0.158], [0.275, 0.206]), 5e-4);
    lay(Paint::Ramp(fine.clone(), vec![h("#6a5f4e"), h("#7d705a")]), on([0.246, 0.158], [0.275, 0.206]), 5e-4);
    let slope = z.clone() + x.clone().curve(&[[0.160, 0.040], [0.200, 0.], [0.250, 0.], [0.290, 0.040]]);
    lay(Paint::Ramp(fine.clone(), vec![h("#6a3323"), h("#7d4029"), h("#8d4f33")]), on([0.162, 0.204], [0.288, 0.260]) * slope.step(0.2445, 0.243), 6e-4);
    lay(Paint::One(h("#3a2018")), on([0.166, 0.2025], [0.284, 0.2070]), 3e-4);
    // A door, two lit windows, a bar across each.
    lay(Paint::One(h("#4a3222")), on([0.214, 0.158], [0.228, 0.186]), 3e-4);
    lay(Paint::One(h("#ffcf70")), on([0.186, 0.174], [0.203, 0.193]).max(on([0.254, 0.174], [0.267, 0.193])), 3e-4);
    lay(Paint::One(h("#5a3c26")), on([0.1935, 0.174], [0.1955, 0.193]).max(on([0.186, 0.1825], [0.203, 0.1845])), 2e-4);
    // The tree on the left, its crown in clumps with the light behind it.
    let ragged = (brush(0.05, 1., 16) + Field::Num(-0.5)) * 0.75 + (fine.clone() + Field::Num(-0.5)) * 0.35;
    // Its trunk leans and tapers, lit along the side that looks to the lake.
    let lean = x.clone() + z.clone() * 0.10 + Field::Num(0.240) + (brush(0.16, 0.3, 17) + Field::Num(-0.5)) * 0.016;
    let stem = |from: f64, to: f64| (lean.clone() + Field::Num(-(from + to) / 2.)).curve(&[[-9., 9.], [0., 0.], [9., 9.]]) + Field::Num(-(to - from) / 2.) + z.clone().curve(&[[0.106, -0.030], [0.120, -0.014], [0.140, -0.005], [0.180, 0.], [0.46, 0.008]]);
    let tall = z.clone().step(0.104, 0.106) * z.clone().step(0.46, 0.44);
    lay(Paint::Ramp(brush(0.03, 0.3, 19), vec![h("#120f0a"), h("#241c12")]), stem(-0.0135, 0.0135).step(0.0008, -0.0008) * tall.clone(), 6e-4);
    lay(Paint::One(h("#6b5230")), stem(0.0050, 0.0125).step(0.0006, -0.0006) * tall * z.clone().step(0.128, 0.150) * 0.8, 3e-4);
    // Grass before the foot of the tree and of the cottage: upright strokes, no two as tall.
    let blade = |size: f64, s: u32| Field::Noise(Pattern { stretch: [1., 1., 5.], rough: 0.6, warp: 0.2, ..pat(Kind::Fbm, size, s + seed) });
    let grass = |foot: f64, lo: f64, hi: f64, tall: f64, s: u32| (Field::Num(foot) - z.clone() + (blade(0.010, s) + Field::Num(-0.5)) * tall).step(-0.0015, 0.0025) * z.clone().step(foot - 0.050, foot - 0.032) * x.clone().step(lo, lo + 0.03) * x.clone().step(hi, hi - 0.03);
    for (foot, lo, hi, tall, s) in [(0.122, -0.36, -0.14, 0.075, 23), (0.1605, 0.13, 0.32, 0.036, 24)] {
        lay(Paint::Ramp(blade(0.008, s + 4) * 0.8 + brush(0.022, 1.2, 14) * 0.4 + Field::Num(-0.12), vec![h("#1d2114"), h("#38401f"), h("#6b6a30"), h("#8f8240")]), grass(foot, lo, hi, tall, s), 9e-4);
    }
    for (at, r) in [([-0.315, 0.395], [0.070, 0.042]), ([-0.185, 0.410], [0.085, 0.048]), ([-0.260, 0.450], [0.105, 0.060]), ([-0.325, 0.495], [0.065, 0.045]), ([-0.200, 0.510], [0.080, 0.050]), ([-0.255, 0.555], [0.065, 0.045])] {
        // Each clump is dark below and catches the light on its top.
        lay(Paint::Ramp(brush(0.020, 1., 18) * 0.8 + (z.clone() + Field::Num(-at[1])) * 5. + Field::Num(0.06), vec![h("#10140c"), h("#232b14"), h("#3f4a20"), h("#7a7434")]), (Field::Ball { at: [at[0], 0., at[1]], r: [r[0], 9., r[1]] } + ragged.clone()).step(1.02, 0.97), 1.1e-3);
    }
    // Varnish gone yellow, and dirt from the edges in.
    m.layers.push(Layer { color: one([0.84, 0.74, 0.55]), mask: Some(Field::Num(0.6)), multiply: true, ..Default::default() });
    m
}
