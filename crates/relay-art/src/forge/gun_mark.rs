//! What is written on a gun: numbers, a safety's two words, a maker's little signs that no maker has. Letters as a
//! graver cuts them, laid on its sides as one flat stamp each.

use super::gun::Gun;
use super::gun_bench::{place, Bench, Q};
use crate::tex::field::Field;

/// One letter: the ways a graver goes, corners on a grid four wide and six high, from the top left.
type Letter = (char, &'static [&'static [[i8; 2]]]);

#[rustfmt::skip]
const LETTERS: &[Letter] = &[
    ('0', &[&[[1, 0], [3, 0], [4, 1], [4, 5], [3, 6], [1, 6], [0, 5], [0, 1], [1, 0]]]), ('1', &[&[[1, 1], [2, 0], [2, 6]], &[[1, 6], [3, 6]]]),
    ('2', &[&[[0, 1], [1, 0], [3, 0], [4, 1], [4, 2], [0, 6], [4, 6]]]), ('3', &[&[[0, 1], [1, 0], [3, 0], [4, 1], [4, 2], [3, 3], [4, 4], [4, 5], [3, 6], [1, 6], [0, 5]], &[[2, 3], [3, 3]]]),
    ('4', &[&[[3, 6], [3, 0], [0, 4], [4, 4]]]), ('5', &[&[[4, 0], [0, 0], [0, 3], [3, 3], [4, 4], [4, 5], [3, 6], [1, 6], [0, 5]]]),
    ('6', &[&[[3, 0], [1, 1], [0, 3], [0, 5], [1, 6], [3, 6], [4, 5], [4, 4], [3, 3], [0, 3]]]), ('7', &[&[[0, 0], [4, 0], [1, 6]]]),
    ('8', &[&[[1, 3], [0, 2], [0, 1], [1, 0], [3, 0], [4, 1], [4, 2], [3, 3], [1, 3], [0, 4], [0, 5], [1, 6], [3, 6], [4, 5], [4, 4], [3, 3]]]),
    ('9', &[&[[4, 3], [1, 3], [0, 2], [0, 1], [1, 0], [3, 0], [4, 1], [4, 3], [3, 5], [1, 6]]]),
    ('A', &[&[[0, 6], [2, 0], [4, 6]], &[[1, 4], [3, 4]]]), ('B', &[&[[0, 0], [0, 6], [3, 6], [4, 5], [4, 4], [3, 3], [0, 3]], &[[3, 3], [4, 2], [4, 1], [3, 0], [0, 0]]]),
    ('C', &[&[[4, 1], [3, 0], [1, 0], [0, 1], [0, 5], [1, 6], [3, 6], [4, 5]]]), ('D', &[&[[0, 0], [0, 6], [2, 6], [4, 4], [4, 2], [2, 0], [0, 0]]]),
    ('E', &[&[[4, 0], [0, 0], [0, 6], [4, 6]], &[[0, 3], [3, 3]]]), ('F', &[&[[4, 0], [0, 0], [0, 6]], &[[0, 3], [3, 3]]]),
    ('G', &[&[[4, 1], [3, 0], [1, 0], [0, 1], [0, 5], [1, 6], [3, 6], [4, 5], [4, 3], [2, 3]]]), ('H', &[&[[0, 0], [0, 6]], &[[4, 0], [4, 6]], &[[0, 3], [4, 3]]]),
    ('I', &[&[[2, 0], [2, 6]]]), ('L', &[&[[0, 0], [0, 6], [4, 6]]]), ('N', &[&[[0, 6], [0, 0], [4, 6], [4, 0]]]),
    ('O', &[&[[1, 0], [3, 0], [4, 1], [4, 5], [3, 6], [1, 6], [0, 5], [0, 1], [1, 0]]]), ('P', &[&[[0, 6], [0, 0], [3, 0], [4, 1], [4, 2], [3, 3], [0, 3]]]),
    ('R', &[&[[0, 6], [0, 0], [3, 0], [4, 1], [4, 2], [3, 3], [0, 3]], &[[2, 3], [4, 6]]]), ('S', &[&[[4, 1], [3, 0], [1, 0], [0, 1], [0, 2], [1, 3], [3, 3], [4, 4], [4, 5], [3, 6], [1, 6], [0, 5]]]),
    ('T', &[&[[0, 0], [4, 0]], &[[2, 0], [2, 6]]]), ('U', &[&[[0, 0], [0, 5], [1, 6], [3, 6], [4, 5], [4, 0]]]), ('V', &[&[[0, 0], [2, 6], [4, 0]]]),
    ('X', &[&[[0, 0], [4, 6]], &[[4, 0], [0, 6]]]), ('Y', &[&[[0, 0], [2, 3], [4, 0]], &[[2, 3], [2, 6]]]),
    ('-', &[&[[1, 3], [3, 3]]]), ('.', &[&[[2, 6], [2, 6]]]), ('>', &[&[[1, 0], [3, 3], [1, 6]]]),
];

/// Numerals as a hand cut them two hundred years ago: feet on them, curled ends.
#[rustfmt::skip]
const OLD: &[Letter] = &[
    ('1', &[&[[1, 1], [2, 1], [3, 0], [2, 6]], &[[1, 6], [3, 6]]]), ('7', &[&[[1, 1], [1, 0], [2, 0], [4, 0], [3, 2], [2, 4], [2, 6]], &[[1, 0], [1, 1]]]),
    ('3', &[&[[1, 0], [4, 0], [2, 2], [3, 2], [4, 3], [4, 5], [3, 6], [1, 6], [0, 5]], &[[1, 0], [1, 1]]]),
    ('8', &[&[[2, 3], [1, 2], [1, 1], [2, 0], [3, 0], [4, 1], [4, 2], [2, 3], [0, 4], [0, 5], [1, 6], [2, 6], [3, 5], [3, 4], [2, 3]]]),
    ('9', &[&[[4, 2], [3, 3], [2, 3], [1, 2], [1, 1], [2, 0], [3, 0], [4, 1], [4, 2], [3, 4], [2, 5], [0, 6]]]),
];

/// The outlines of a line of letters, -1 to 1 both ways, and how many times as wide as high it is.
fn outlines(text: &str, old: bool) -> (Vec<Vec<[f64; 2]>>, f64) {
    /// Squares to one step of the grid.
    const FINE: usize = 5;
    // Half a line's width; by hand it was thinner, and leant.
    let half: f64 = if old { 0.30 } else { 0.46 };
    let one = 5.7;
    let wide = text.chars().count() as f64 * one - (one - 4.) + 2. * half;
    let high = 6. + 2. * half;
    let mut out = Vec::new();
    for (k, c) in text.chars().enumerate() {
        let Some(l) = OLD.iter().filter(|_| old).chain(LETTERS).find(|l| l.0 == c) else { continue };
        // How far a place is from the nearest line of it.
        let off = |x: f64, y: f64| l.1.iter().flat_map(|w| w.windows(2)).map(|s| {
            let ([ax, ay], [bx, by]) = (s[0].map(f64::from), s[1].map(f64::from));
            let (dx, dy) = (bx - ax, by - ay);
            let t = (((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy).max(1e-9)).clamp(0., 1.);
            (x - ax - t * dx).hypot(y - ay - t * dy)
        }).fold(f64::MAX, f64::min) - half;
        let (nx, ny) = (6 * FINE, 8 * FINE);
        let at = |i: usize, j: usize| [i as f64 / FINE as f64 - 1.003, j as f64 / FINE as f64 - 1.007];
        let v: Vec<f64> = (0..=ny).flat_map(|j| (0..=nx).map(move |i| (i, j))).map(|(i, j)| { let p = at(i, j); off(p[0], p[1]) }).collect();
        let val = |i: usize, j: usize| v[j * (nx + 1) + i];
        // Where its edge crosses the sides of each square, joined end to end; inside on the left.
        type Side = (usize, usize, bool);
        let cross = |(i, j, up): Side| { let (a, b) = (at(i, j), if up { at(i, j + 1) } else { at(i + 1, j) }); let (p, q) = (val(i, j), if up { val(i, j + 1) } else { val(i + 1, j) }); let t = p / (p - q); [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t] };
        let mut runs: Vec<(Side, Side)> = Vec::new();
        for j in 0..ny { for i in 0..nx {
            let c = [val(i, j), val(i + 1, j), val(i + 1, j + 1), val(i, j + 1)].map(|v| v < 0.);
            let s: [Side; 4] = [(i, j, false), (i + 1, j, true), (i, j + 1, false), (i, j, true)];
            // Round the square: out where it leaves the letter, in where it comes back.
            let leaves: Vec<usize> = (0..4).filter(|&e| c[e] && !c[(e + 1) % 4]).collect();
            for e in leaves { let back = (1..4).map(|d| (e + d) % 4).find(|&f| !c[f] && c[(f + 1) % 4]).expect("it comes back"); runs.push((s[e], s[back])) }
        } }
        while let Some((from, mut to)) = runs.pop() {
            let mut l = vec![cross(from)];
            while to != from { l.push(cross(to)); let Some(k) = runs.iter().position(|r| r.0 == to) else { break }; to = runs.swap_remove(k).1 }
            // Without what lies on a straight line anyway.
            let mut kept: Vec<[f64; 2]> = Vec::new();
            for i in 0..l.len() {
                let (a, b, c) = (kept.last().copied().unwrap_or(l[l.len() - 1]), l[i], l[(i + 1) % l.len()]);
                let d = (c[0] - a[0]).hypot(c[1] - a[1]).max(1e-9);
                if ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])).abs() / d > 0.03 || (b[0] - a[0]).hypot(b[1] - a[1]) > 3. { kept.push(b) }
            }
            if kept.len() < 3 { continue }
            out.push(kept.iter().map(|p| [(p[0] + half + k as f64 * one) / wide * 2. - 1., 1. - (p[1] + half) / high * 2.]).collect());
        }
    }
    (out, wide / high)
}

/// How a mark is made.
#[derive(Clone, Copy, PartialEq)]
pub enum How { /** Struck in: dark at the bottom. */ Struck, /** The same filled with white, or with red. */ White, Red, /** Drilled through: black. */ Hole }

/// Something on the side of a gun: on what material, how, and where it is.
pub struct Marked { pub mat: &'static str, pub how: How, pub on: Field }

/// A line of letters struck into one of its sides: its middle on the bench, and how high they are.
pub fn lettered(mat: &'static str, text: &str, at: Q, high: f64, from: Q) -> Marked {
    let (loops, wide) = outlines(text, false);
    Marked { mat, how: How::Struck, on: Field::Stamp { at: place(at, from), up: [0., 0., 1.], dir: Some([-at[1].signum(), 0., 0.]), size: [high * wide * 0.001, high * 0.001], loops, ring: 0., soft: 0.0002, deep: 0.004 } }
}

/// All that is written on it. `mats`: which of them its big parts are of.
pub fn marks(g: &Gun, b: &Bench, from: Q) -> Vec<Marked> {
    if let Some(m) = &g.mix { return super::gun_mix::written(g, m, b, from) }
    // A number of its own from its seed.
    let n = 10_000 + (g.seed.wrapping_mul(48_271).wrapping_add(20_417)) % 90_000;
    let mut out = Vec::new();
    // Read from the left with the muzzle to the left there, from the right with it to the right.
    let mut put = |mat: &'static str, how: How, text: &str, at: Q, high: f64| {
        let s = at[1].signum();
        let (loops, wide) = outlines(text, matches!(g.kind.as_str(), "flintlock" | "shotgun"));
        let on = Field::Stamp { at: place(at, from), up: [0., 0., 1.], dir: Some([-s, 0., 0.]), size: [high * wide * 0.001, high * 0.001], loops, ring: 0., soft: 0.0002, deep: 0.004 };
        out.push(Marked { mat, how, on });
    };
    let long = b.points.iter().find(|p| p.name == "muzzle").map_or(200., |p| p.at[0]);
    let serial = format!("NO {n}");
    let (lot, last) = (n % 97 + 3, n % 1000);
    let frame = if g.grip == "polymer" { "Polymer" } else { "Steel" };
    let cut = How::Struck;
    match g.kind.as_str() {
        "pistol" => {
            put("Steel", cut, &serial, [70., 12.8, 1.6], 3.8);
            put("Steel", cut, &format!("PATTERN {}-C", lot % 7 + 2), [66., -12.8, -3.2], 3.6);
            for s in [1., -1.] {
                put(frame, How::White, "S", [25., 11.6 * s, -13.2], 2.8);
                put(frame, How::Red, "F", [24., 11.6 * s, -19.4], 2.8);
                put(frame, cut, &format!("{last}"), [118., 11.6 * s, -15.], 2.6);
            }
        }
        "revolver" => {
            put("Steel", cut, &serial, [(long + 60.) / 2., 8.6, 0.6], 3.8);
            put("Steel", cut, "SIXFOLD", [(long + 56.) / 2., -8.6, 0.6], 4.2);
            put("Steel", cut, &format!("{last}"), [-15., -9.2, -31.], 3.);
        }
        "rifle" => {
            put("Steel", cut, &serial, [139., 12.2, -35.6], 4.2);
            put("Steel", cut, "INSPECTED", [139., 12.2, -45.], 2.6);
            put("Steel", cut, &format!("SERIES R{lot}"), [140., -12.2, -36.], 4.);
            put("Steel", cut, &format!("{last}"), [139., -12.2, -47.], 3.4);
            for s in [1., -1.] {
                put("Steel", How::White, "S", [35.6, 12.6 * s, -17.6], 3.);
                put("Steel", How::Red, "F", [35.6, 12.6 * s, -23.4], 3.);
            }
        }
        "smg" => {
            put("Steel", cut, &serial, [66., 16., -0.9], 2.8);
            put("Steel", cut, &format!("UNIT {lot}"), [40., -16., -0.9], 2.8);
            put("Polymer", cut, &format!("SHORT {lot}-{last}"), [95., -14., -21.], 3.4);
            for s in [1., -1.] {
                put("Polymer", How::White, "S", [65., 14. * s, -18.6], 2.8);
                put("Polymer", How::Red, "F", [65., 14. * s, -24.], 2.8);
            }
        }
        "sniper" => {
            put("Polymer", How::White, &format!("{last}"), [158., 23., -20.], 6.);
            put("Polymer", How::White, &format!("{last}"), [158., -23., -20.], 6.);
            put("Barrel", cut, &serial, [120., 17., -0.4], 3.6);
            put("Barrel", cut, &format!("LONG RANGE {}", lot % 5 + 1), [long - 220., -11.4, 1.], 3.6);
        }
        "shotgun" => {
            put("Barrel", cut, &serial, [86., 24.4, 2.], 3.2);
            put("Barrel", cut, "FIELD GRADE", [86., -24.4, 2.], 3.2);
        }
        "flintlock" => {
            put("Steel", cut, &format!("17{:02}", n % 90 + 10), [58., 11.2, 1.], 4.6);
            put("Steel", cut, &format!("17{:02}", n % 90 + 10), [64., -11.2, 1.], 4.6);
        }
        "scifi" => for s in [1., -1.] {
            put("Polymer", cut, &format!("{:02}", n % 90 + 7), [35.5, 20. * s, 14.6], 7.);
            put("Polymer", cut, ">>>", [186., 20. * s, 10.6], 4.4);
            put("Polymer", cut, &format!("CORE {lot}-{last}"), [97., 20. * s, 8.8], 3.);
            put("Polymer", How::Red, "HOT", [237., 20. * s, 5.6], 3.4);
        },
        _ => {}
    }
    // Small holes that tell how full it is.
    if g.kind == "smg" { for s in [1., -1.] { for d in [86., 104., 122., 140.] {
        let at = place([148. + d * d / 3000. + 1., 9.4 * s, -26. - d], from);
        out.push(Marked { mat: "Steel", how: How::Hole, on: Field::Stamp { at, up: [0., 0., 1.], dir: Some([-s, 0., 0.]), size: [0.0042; 2], loops: Vec::new(), ring: 0., soft: 0.0002, deep: 0.004 } });
    } } }
    out
}
