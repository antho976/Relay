//! A sign that hangs over a street: a box of sheet metal with a frame round it, and on both its faces a word in glass
//! tubes, drawn stroke by stroke as a bender of glass does it, held off the metal by clips, their ends in black caps.

use super::kit::{Cut, Works};
use super::prop::Prop;
use crate::model::curve::{frames, plus, small, times};
use relay_mesh::math::{D3, V3};
use std::f64::consts::TAU;

/// Which of its parts the tubes are, and how much brighter one is than a painted letter that gives the same light.
pub const TUBES: u8 = 2;
pub const BRIGHT: f64 = 4.;

/// The strokes of a letter, each a line of places 0..4 across and 0..6 up.
fn strokes(c: char) -> &'static str {
    match c {
        'A' => "00 26 40;12 32", 'B' => "00 06 36 45 44 33 03;33 42 41 30 00", 'C' => "45 36 16 05 01 10 30 41", 'D' => "00 06 26 44 42 20 00",
        'E' => "40 00 06 46;03 33", 'F' => "00 06 46;03 33", 'G' => "45 36 16 05 01 10 30 41 43 23", 'H' => "00 06;40 46;03 43", 'I' => "20 26",
        'J' => "01 10 30 41 46", 'K' => "00 06;46 03 40", 'L' => "06 00 40", 'M' => "00 06 23 46 40", 'N' => "00 06 40 46", 'O' | '0' => "20 10 01 05 16 36 45 41 30 20",
        'P' => "00 06 36 45 44 33 03", 'Q' => "20 10 01 05 16 36 45 41 30 20;31 40", 'R' => "00 06 36 45 44 33 03;23 40", 'S' => "41 30 10 01 02 13 33 44 45 36 16 05",
        'T' => "20 26;06 46", 'U' => "06 01 10 30 41 46", 'V' => "06 20 46", 'W' => "06 10 24 30 46", 'X' => "00 46;06 40", 'Y' => "06 23 46;23 20", 'Z' => "06 46 00 40",
        '1' => "15 26 20", '2' => "05 16 36 45 44 00 40", '3' => "05 16 36 45 44 33 42 41 30 10 01", '4' => "30 36 02 42", '5' => "46 06 03 33 42 41 30 10 01",
        '6' => "45 36 16 05 01 10 30 41 42 33 03", '7' => "06 46 10", '8' => "13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33", '9' => "01 10 30 41 45 36 16 05 04 13 43",
        '-' => "13 33", '.' => "20 21", '!' => "26 22;20 21", _ => "",
    }
}

/// Whether every letter of a word is one there are strokes for.
pub fn writes(word: &str) -> bool { word.chars().all(|c| c == ' ' || !strokes(c).is_empty()) && word.chars().any(|c| c != ' ') }

/// A bent line: every corner cut twice, as glass is bent round and not broken.
fn bent(p: &[[f64; 2]]) -> Vec<[f64; 2]> {
    let mut p = p.to_vec();
    for _ in 0..2 {
        let mut q = vec![p[0]];
        for w in p.windows(2) { for t in [0.22, 0.78] { q.push([w[0][0] + (w[1][0] - w[0][0]) * t, w[0][1] + (w[1][1] - w[0][1]) * t]) } }
        q.push(p[p.len() - 1]);
        p = q;
    }
    p
}

fn tube(w: &mut Works, part: usize, p: &[D3], r: f64) {
    let line = frames(p, false, None);
    if line.len() < 2 { return }
    let seg = [10, 6, 4, 3][w.level.min(3) as usize];
    let rings: Vec<Vec<V3>> = line.iter().map(|f| (0..seg).map(|j| { let (s, c) = (TAU * j as f64 / seg as f64).sin_cos(); small(plus(f.at, plus(times(f.x, c * r), times(f.y, s * r)))) }).collect()).collect();
    let us: Vec<f32> = line.iter().map(|f| f.run as f32).collect();
    let vs: Vec<f32> = (0..=seg).map(|j| (TAU * r * j as f64 / seg as f64) as f32).collect();
    let k = &mut w.parts[part];
    k.soft = true;
    k.rings(&rings, &us, &vs, false);
    k.soft = false;
    let flat: Vec<[f64; 2]> = (0..seg).map(|j| { let (s, c) = (TAU * j as f64 / seg as f64).sin_cos(); [c * r, s * r] }).collect();
    k.cap(&rings[0], &flat, false);
    k.cap(&rings[rings.len() - 1], &flat, true);
    w.one(part);
}

/// Its middle is the origin, the word reads to -y and to +y; it hangs by two rods from a bar over it.
pub(super) fn sign(w: &mut Works, s: &Prop) {
    let [x, y, z] = [s.size[0] / 2., s.size[1] / 2., s.size[2] / 2.];
    let flat = |p: D3| p;
    let sheet = Cut { bevel: 0.006, rough: 0.0015, bulge: 0., grain: 0, knock: 0. };
    let bar = Cut { bevel: 0.004, rough: 0.0006, bulge: 0., grain: 0, knock: 0. };
    w.block(0, [-x, -y, -z], [x, y, z], &sheet, &flat);
    // A frame round either face, screwed on.
    let f = (z * 0.10).clamp(0.02, 0.05);
    for s in [-1., 1.] {
        let (a, b) = if s < 0. { (-y - 0.016, -y + 0.004) } else { (y - 0.004, y + 0.016) };
        for (lo, hi) in [([-x - 0.008, a, z - f], [x + 0.008, b, z + 0.008]), ([-x - 0.008, a, -z - 0.008], [x + 0.008, b, -z + f]), ([-x - 0.008, a, -z + f], [-x + f, b, z - f]), ([x - f, a, -z + f], [x + 0.008, b, z - f])] { w.block(1, lo, hi, &bar, &flat) }
        if w.level > 0 { continue }
        let n = (x * 2. / 0.28).round().max(2.) as usize;
        for i in 0..=n { for h in [-z + f / 2., z - f / 2.] {
            let (px, py) = ((x - f / 2.) * (2. * i as f64 / n as f64 - 1.), if s < 0. { a } else { b });
            let map = move |p: D3| [px + p[0], py + s * p[2], h + p[1]];
            w.turned(1, &[[0.0075, -0.001], [0.006, 0.003], [0., 0.0045]], 8, &|_, _| 1., &map);
        } }
    }
    // The word, as large as the board lets it be.
    let letters: Vec<char> = s.kind.chars().collect();
    let high = (z * 2. - 2. * f) * 0.62;
    let wide = (high * 0.56).min((x * 2. - 2. * f) * 0.90 / (letters.len() as f64 * 1.42 - 0.42).max(1.));
    let step = wide * 1.42;
    let r = (high * 0.030).clamp(0.007, 0.016);
    let off = 0.046;
    for s in [-1f64, 1.] {
        for (i, c) in letters.iter().enumerate() {
            let left = (i as f64 - (letters.len() as f64 - 1.) / 2.) * step - wide / 2.;
            for line in strokes(*c).split(';').filter(|l| !l.is_empty()) {
                let p: Vec<[f64; 2]> = line.split(' ').map(|q| { let q = q.as_bytes(); [left + (q[0] - b'0') as f64 / 4. * wide, ((q[1] - b'0') as f64 / 6. - 0.5) * high] }).collect();
                let at = |q: [f64; 2], d: f64| -> D3 { [-s * q[0], s * (y + d), q[1]] };
                let p = bent(&p);
                let (first, last) = (p[0], p[p.len() - 1]);
                // Its two ends go back into the box, through caps.
                let mut run: Vec<D3> = vec![at(first, 0.012)];
                run.extend(p.iter().map(|q| at(*q, off)));
                run.push(at(last, 0.012));
                tube(w, TUBES as usize, &run, r);
                for q in [first, last] { let c = at(q, 0.); tube(w, 1, &[c, plus(c, [0., s * 0.030, 0.])], r * 1.7) }
                if w.level > 0 { continue }
                // A clip about every hand's breadth: a post, and a ring round the glass.
                let long: f64 = p.windows(2).map(|w| (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])).sum();
                let n = (long / 0.16).round() as usize;
                for k in 1..n {
                    let q = p[(k * (p.len() - 1)) / n];
                    let c = at(q, off);
                    w.block(1, [c[0] - 0.0035, c[1].min(s * y), c[2] - 0.0035], [c[0] + 0.0035, c[1].max(s * y), c[2] + 0.0035], &Cut { bevel: 0., ..bar }, &flat);
                    let map = move |p: D3| [c[0] + p[0], c[1] + s * (p[2] - 0.004), c[2] + p[1]];
                    w.turned(1, &[[r * 1.05, 0.], [r * 1.30, 0.], [r * 1.30, 0.008], [r * 1.05, 0.008]], 10, &|_, _| 1., &map);
                }
            }
        }
    }
    // What it hangs by, and the wire that feeds it.
    for q in [-x * 0.72, x * 0.72] {
        tube(w, 1, &[[q, 0., z - 0.01], [q, 0., z + 0.16]], 0.009);
        let map = move |p: D3| [q + p[0], p[1], z + p[2]];
        w.turned(1, &[[0.026, 0.], [0.026, 0.008], [0.012, 0.014], [0.012, 0.03]], 12, &|_, _| 1., &map);
    }
    let bx = Cut { bevel: 0.003, ..bar };
    w.block(1, [-x * 0.95, -0.014, z + 0.15], [x * 0.95, 0.014, z + 0.178], &bx, &flat);
    let wire: Vec<D3> = (0..=12).map(|i| { let t = i as f64 / 12.; [x * (0.72 + 0.20 * t), 0.018 + 0.02 * (t * 3.1).sin(), z + 0.15 - 0.17 * (1. - (2. * t - 1.).powi(2)).sqrt() * 0.55 - 0.15 * (1. - t)] }).collect();
    tube(w, 1, &wire, 0.005);
}
