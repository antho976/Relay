//! What is written on a gun: numbers, a safety's two words, a maker's little signs that no maker has. Letters of a punch,
//! five dots by seven, laid on its sides as one flat stamp each.

use super::gun::Gun;
use super::gun_bench::{place, Bench, Q};
use crate::tex::field::Field;

/// Rows from the top, the left dot the highest of five bits.
const LETTERS: &[(char, [u8; 7])] = &[
    ('0', [14, 17, 19, 21, 25, 17, 14]), ('1', [4, 12, 4, 4, 4, 4, 14]), ('2', [14, 17, 1, 6, 8, 16, 31]), ('3', [14, 17, 1, 6, 1, 17, 14]), ('4', [2, 6, 10, 18, 31, 2, 2]),
    ('5', [31, 16, 30, 1, 1, 17, 14]), ('6', [6, 8, 16, 30, 17, 17, 14]), ('7', [31, 1, 2, 4, 8, 8, 8]), ('8', [14, 17, 17, 14, 17, 17, 14]), ('9', [14, 17, 17, 15, 1, 2, 12]),
    ('A', [14, 17, 17, 31, 17, 17, 17]), ('E', [31, 16, 16, 30, 16, 16, 31]), ('F', [31, 16, 16, 30, 16, 16, 16]), ('I', [14, 4, 4, 4, 4, 4, 14]), ('L', [16, 16, 16, 16, 16, 16, 31]),
    ('N', [17, 25, 21, 21, 19, 17, 17]), ('O', [14, 17, 17, 17, 17, 17, 14]), ('P', [30, 17, 17, 30, 16, 16, 16]), ('R', [30, 17, 17, 30, 20, 18, 17]), ('S', [15, 16, 16, 14, 1, 1, 30]),
    ('T', [31, 4, 4, 4, 4, 4, 4]), ('C', [14, 17, 16, 16, 16, 17, 14]), ('-', [0, 0, 0, 14, 0, 0, 0]), ('.', [0, 0, 0, 0, 0, 12, 12]), ('>', [16, 24, 28, 30, 28, 24, 16]),
];

/// The outlines of a line of letters, -1 to 1 both ways, and how many times as wide as high it is.
fn outlines(text: &str) -> (Vec<Vec<[f64; 2]>>, f64) {
    let n = text.chars().count() as i32;
    let wide = n * 6 - 1;
    let on = |x: i32, y: i32| -> bool {
        if !(0..=6).contains(&y) || !(0..wide).contains(&x) || x % 6 == 5 { return false }
        let c = text.chars().nth((x / 6) as usize).unwrap_or(' ');
        LETTERS.iter().find(|l| l.0 == c).is_some_and(|l| l.1[y as usize] >> (4 - x % 6) & 1 == 1)
    };
    // The sides of dots with nothing beyond them, each from corner to corner with the dot on its right.
    let mut sides: Vec<([i32; 2], [i32; 2])> = Vec::new();
    for y in 0..7 { for x in 0..wide {
        if !on(x, y) { continue }
        for (dx, dy, a, b) in [(0, -1, [x, y], [x + 1, y]), (1, 0, [x + 1, y], [x + 1, y + 1]), (0, 1, [x + 1, y + 1], [x, y + 1]), (-1, 0, [x, y + 1], [x, y])] { if !on(x + dx, y + dy) { sides.push((a, b)) } }
    } }
    let mut out = Vec::new();
    while let Some((from, mut at)) = sides.pop() {
        let mut l = vec![from, at];
        while at != from {
            // Where two dots meet at a corner, go on round the one it came by.
            let way = [at[0] - l[l.len() - 2][0], at[1] - l[l.len() - 2][1]];
            let next = |s: &([i32; 2], [i32; 2])| { let w = [s.1[0] - s.0[0], s.1[1] - s.0[1]]; way[0] * w[1] - way[1] * w[0] };
            let Some(k) = (0..sides.len()).filter(|k| sides[*k].0 == at).max_by_key(|k| next(&sides[*k])) else { break };
            at = sides.swap_remove(k).1;
            l.push(at);
        }
        l.pop();
        // Straight runs in one, and corners cut as a tool leaves them.
        let m = l.len();
        let turns: Vec<[f64; 2]> = (0..m).filter(|i| { let (a, b, c) = (l[(i + m - 1) % m], l[*i], l[(i + 1) % m]); (b[0] - a[0]) * (c[1] - b[1]) != (b[1] - a[1]) * (c[0] - b[0]) }).map(|i| l[i].map(f64::from)).collect();
        let m = turns.len();
        let cut = |a: [f64; 2], b: [f64; 2]| { let d = [b[0] - a[0], b[1] - a[1]]; let k = 0.34 / d[0].hypot(d[1]).max(1e-9); [a[0] + d[0] * k, a[1] + d[1] * k] };
        let turned = |p: [f64; 2]| [p[0] / f64::from(wide) * 2. - 1., 1. - p[1] / 7. * 2.];
        out.push((0..m).flat_map(|i| [cut(turns[i], turns[(i + m - 1) % m]), cut(turns[i], turns[(i + 1) % m])].map(turned)).collect());
    }
    (out, f64::from(wide) / 7.)
}

/// How a mark is made.
#[derive(Clone, Copy, PartialEq)]
pub enum How { /** Struck in: dark at the bottom. */ Struck, /** The same filled with white, or with red. */ White, Red, /** Drilled through: black. */ Hole }

/// Something on the side of a gun: on what material, how, and where it is.
pub struct Marked { pub mat: &'static str, pub how: How, pub on: Field }

/// All that is written on it. `mats`: which of them its big parts are of.
pub fn marks(g: &Gun, b: &Bench, from: Q) -> Vec<Marked> {
    // A number of its own from its seed.
    let n = 10_000 + (g.seed.wrapping_mul(48_271).wrapping_add(20_417)) % 90_000;
    let mut out = Vec::new();
    // Read from the left with the muzzle to the left there, from the right with it to the right.
    let mut put = |mat: &'static str, how: How, text: &str, at: Q, high: f64| {
        let s = at[1].signum();
        let (loops, wide) = outlines(text);
        let on = Field::Stamp { at: place(at, from), up: [0., 0., 1.], dir: Some([-s, 0., 0.]), size: [high * wide * 0.001, high * 0.001], loops, ring: 0., soft: 0.0002, deep: 0.004 };
        out.push(Marked { mat, how, on });
    };
    let long = b.points.iter().find(|p| p.name == "muzzle").map_or(200., |p| p.at[0]);
    let serial = format!("NO {n}");
    let frame = if g.grip == "polymer" { "Polymer" } else { "Steel" };
    match g.kind.as_str() {
        "pistol" => {
            put("Steel", How::Struck, &serial, [70., 12.8, 2.], 4.2);
            put("Steel", How::Struck, &format!("LOT {}", n % 97 + 3), [70., -12.8, -2.4], 3.2);
            put(frame, How::White, "S", [35., 11.6, -13.4], 2.8);
            put(frame, How::Red, "F", [34., 11.6, -19.2], 2.8);
        }
        "revolver" => {
            put("Steel", How::Struck, &serial, [(long + 60.) / 2., 8.6, 0.6], 3.8);
            put("Steel", How::Struck, &format!("{}", n % 1000), [-15., -9.2, -31.], 3.2);
        }
        "rifle" => {
            put("Steel", How::Struck, &serial, [141., 13.8, -24.], 3.8);
            put("Steel", How::Struck, &format!("LOT {}", n % 97 + 3), [138., 12.7, -34.6], 4.4);
            put("Steel", How::Struck, &format!("LOT {}", n % 97 + 3), [138., -12.7, -34.6], 4.4);
            put("Steel", How::Struck, &format!("{}", n % 1000), [138., -12.7, -52.], 4.4);
            put("Steel", How::White, "S", [68., 12.6, -16.4], 3.2);
            put("Steel", How::Red, "F", [68., 12.6, -26.], 3.2);
        }
        "smg" => {
            put("Steel", How::Struck, &serial, [66., 16., -0.9], 3.0);
            put("Steel", How::Struck, &format!("LOT {}", n % 97 + 3), [66., -16., -0.9], 3.0);
            put("Polymer", How::Struck, &format!("{}", n % 1000), [96., -14., -20.], 4.2);
            put("Polymer", How::White, "S", [73., 14., -18.6], 3.0);
            put("Polymer", How::Red, "F", [73., 14., -24.], 3.0);
        }
        "sniper" => {
            put("Polymer", How::White, &serial, [158., 23., -20.], 5.4);
            put("Polymer", How::White, &serial, [158., -23., -20.], 5.4);
        }
        "shotgun" => put("Barrel", How::Struck, &serial, [92., 24.4, 2.], 4.4),
        "scifi" => for s in [1., -1.] {
            put("Polymer", How::Struck, &format!("{:02}", n % 90 + 7), [35.5, 20. * s, 14.6], 8.);
            put("Polymer", How::Struck, ">>>", [186., 20. * s, 10.6], 5.);
            put("Polymer", How::Struck, &format!("{}-{}", n % 97 + 3, n % 1000), [92., 20. * s, 8.6], 3.6);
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
