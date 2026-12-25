//! A person's skull and its lower jaw, with every tooth: shapes melted into each other in metres,
//! from the head's bone at the top of the neck, on a head 23.5 cm from chin to crown.

use super::flesh::*;
use crate::rig::grow::{rows, Form};
use crate::rig::human::body::Make;
use crate::rig::human::field::{Node, Path, Piece, Shape, What};
use crate::rig::human::skin::Skin;
use relay_mesh::math::{add, len, mul, sub, unit, V3};

/// Where the lower jaw turns.
pub const HINGE: V3 = [0.050, 0.004, 0.0640];

fn take(m: &mut Make, at: V3, r: V3, rot: [f64; 3], melt: f32) {
    let p = Piece::new(Shape::Lump(Form::Egg { at, r, turn: rows(rot) }), What::Take(melt), m.part);
    if at[0].abs() > 1e-5 { m.pieces.push(p.across()) }
    m.pieces.push(p);
}

fn path(m: &mut Make, line: &[(V3, [f32; 2])], over: V3, melt: f32, both: bool) {
    let nodes: Vec<Node> = line.iter().map(|(at, r)| Node { at: *at, r: [r[0], r[0], r[1], r[1]], square: 2. }).collect();
    m.put(Shape::Path(Box::new(Path::new(&nodes, over, [0.004, 0.004]))), What::Join(melt), both);
}

/// Along the arch the teeth stand in, from the middle to the last molar.
fn arch(t: f32, upper: bool) -> V3 {
    let k = if upper { 1. } else { 0.955 };
    let a = t * 1.38;
    [0.0305 * k * a.sin().max(0.) * (1. + 0.03 * a), -0.0925 + if upper { 0. } else { 0.0028 } + 0.050 * (1. - a.cos()) * 1.12, 0.]
}

/// Skull without its jaw. Gives the skin, the way out at each point, and what each is told.
pub fn cranium(tris: f32) -> (Skin, Vec<V3>, Vec<Told>) {
    let mut m = pieces();
    // The vault: wide behind, narrow at the temples, a brow that slopes back.
    m.egg([0., 0.026, 0.1460], [0.0720, 0.0880, 0.0770], [0.; 3], 0.02, false);
    m.egg([0., -0.022, 0.1500], [0.0600, 0.0590, 0.0640], [0.; 3], 0.05, false);
    m.egg([0., 0.072, 0.1220], [0.0540, 0.0440, 0.0470], [0.; 3], 0.04, false);
    m.egg([0.040, 0.036, 0.1560], [0.0340, 0.0500, 0.0480], [0.; 3], 0.04, true);
    // Its floor, and the face hung before it.
    m.egg([0., 0.018, 0.0800], [0.0500, 0.0620, 0.0220], [0.; 3], 0.03, false);
    m.egg([0., -0.046, 0.0960], [0.0360, 0.0350, 0.0330], [0.; 3], 0.025, false);
    m.egg([0., -0.066, 0.0600], [0.0285, 0.0250, 0.0230], [0.; 3], 0.018, false);
    // Brow: two arches and the boss between them.
    path(&mut m, &[([0.0060, -0.0850, 0.1160], [0.0085, 0.0060]), ([0.0230, -0.0865, 0.1240], [0.0085, 0.0055]), ([0.0405, -0.0770, 0.1235], [0.0075, 0.0050]), ([0.0520, -0.0600, 0.1140], [0.0070, 0.0050]), ([0.0550, -0.0540, 0.1000], [0.0050, 0.0060])], [0., 0., 1.], 0.012, true);
    m.egg([0., -0.0840, 0.1190], [0.0170, 0.0100, 0.0110], [0.; 3], 0.014, false);
    // The cheek, up the outer side of the eye and back to the ear as an arch that stands free.
    path(&mut m, &[([0.0550, -0.0545, 0.1010], [0.0050, 0.0060]), ([0.0530, -0.0590, 0.0870], [0.0070, 0.0070]), ([0.0460, -0.0690, 0.0760], [0.0095, 0.0085]), ([0.0330, -0.0790, 0.0660], [0.0110, 0.0090]), ([0.0240, -0.0800, 0.0520], [0.0090, 0.0090])], [0., -1., 0.], 0.010, true);
    path(&mut m, &[([0.0500, -0.0640, 0.0780], [0.0060, 0.0085]), ([0.0610, -0.0440, 0.0760], [0.0034, 0.0066]), ([0.0665, -0.0220, 0.0770], [0.0028, 0.0052]), ([0.0660, 0.0000, 0.0800], [0.0034, 0.0050]), ([0.0600, 0.0160, 0.0830], [0.0060, 0.0060])], [0., 0., 1.], 0.006, true);
    // Bone round the ear, and behind it.
    m.egg([0.0560, 0.0260, 0.0640], [0.0105, 0.0130, 0.0190], [10., 0., 0.], 0.014, true);
    // Upper jaw: the arch its teeth stand in, a swelling over each root.
    path(&mut m, &(0..=5).map(|i| { let q = arch(i as f32 / 5., true); (add(q, [0., 0.004, 0.0440]), [0.0062, 0.0105]) }).collect::<Vec<_>>(), [0., 0., 1.], 0.010, true);
    // The bridge of the nose, and the spine under it.
    path(&mut m, &[([0., -0.0820, 0.1130], [0.0085, 0.0060]), ([0., -0.0905, 0.1010], [0.0070, 0.0045]), ([0., -0.0975, 0.0885], [0.0062, 0.0036])], [0., -1., 0.2], 0.006, false);
    m.egg([0., -0.0935, 0.0600], [0.0030, 0.0055, 0.0030], [0.; 3], 0.006, false);
    // ---- what is hollow
    m.raise([0.0660, -0.0330, 0.1260], [0.0300, 0.0420, 0.0480], [0.; 3], -0.0100, true);
    m.raise([0.0400, -0.0470, 0.0560], [0.0220, 0.0260, 0.0170], [0.; 3], -0.0070, true);
    // The eyes: squarish, tipped down at their outer side, narrowing as they go in.
    take(&mut m, [0.0320, -0.0800, 0.0985], [0.0185, 0.0200, 0.0165], [0., 14., 0.], 0.006);
    take(&mut m, [0.0265, -0.0790, 0.1015], [0.0135, 0.0200, 0.0135], [0., 0., 0.], 0.005);
    take(&mut m, [0.0270, -0.0600, 0.0985], [0.0130, 0.0230, 0.0120], [0., 0., -18.], 0.006);
    // The nose: a pear, with its wall down the middle.
    take(&mut m, [0.0056, -0.0920, 0.0690], [0.0072, 0.0260, 0.0098], [0., -12., 0.], 0.003);
    take(&mut m, [0., -0.0930, 0.0800], [0.0068, 0.0240, 0.0125], [0.; 3], 0.003);
    path(&mut m, &[([0., -0.0720, 0.0920], [0.0011, 0.006]), ([0., -0.0730, 0.0640], [0.0014, 0.006])], [0., -1., 0.], 0.002, false);
    // The ear's hole, the great hole under it, the hollow roof of the mouth.
    take(&mut m, [0.0650, 0.0115, 0.0730], [0.0120, 0.0038, 0.0042], [0.; 3], 0.002);
    take(&mut m, [0., 0.0300, 0.0580], [0.0150, 0.0180, 0.0160], [0.; 3], 0.005);
    take(&mut m, [0., -0.0560, 0.0340], [0.0195, 0.0300, 0.0140], [0.; 3], 0.006);
    // Roots under the bone, and the lines where its plates meet, sunk a hair.
    press(&mut m, [-0.09, -0.12, 0.02], [0.09, 0.13, 0.24], |q| {
        let x = q[0].abs();
        let root = if q[1] < -0.045 && (0.030..0.056).contains(&q[2]) {
            let a = (x / 0.0305).clamp(0., 1.).asin();
            0.0011 * (a / 1.38 * 7. * std::f32::consts::TAU - std::f32::consts::PI).cos().max(0.) * ease((0.056 - q[2]) / 0.012) * ease((q[2] - 0.030) / 0.006)
        } else { 0. };
        root - 0.0010 * seam(q)
    });
    let eye = |q: V3| len(sub([q[0].abs(), q[1], q[2]], [0.031, -0.084, 0.0985]));
    let size = |q: V3| if q[1] > -0.02 && q[2] > 0.10 { 0.0125 } else { (0.0095f32).min(0.0050 + 0.20 * (eye(q) - 0.026).max(0.)).min(0.0040 + 0.25 * (len(sub(q, [0., -0.092, 0.073])) - 0.016).max(0.)) };
    let (s, up, f) = skin(m, [0., 0., 0.22], 0.00235, tris, &size);
    let _ = f;
    let told = s.at.iter().zip(&up).map(|(q, n)| {
        let a = [q[0].abs(), q[1], q[2]];
        // How deep in an eye, the nose or the mouth it is: there it is dark.
        let deep = [([0.0310, -0.062, 0.0985], 0.028f32), ([0., -0.072, 0.075], 0.0170), ([0.0650, 0.0115, 0.0730], 0.006), ([0., -0.045, 0.040], 0.024), ([0., 0.030, 0.064], 0.017)].iter().map(|(c, r)| ease((r - len(sub(a, *c))) / (0.55 * r))).fold(0f32, f32::max);
        [(q[2] / 0.235).clamp(0., 1.), 0.5, n[2], 0., deep, 1.]
    }).collect();
    (s, up, told)
}

/// How near the line between two plates of the vault a place is, 1 on it.
pub fn seam(q: V3) -> f32 {
    let x = q[0].abs();
    if q[2] < 0.100 { return 0. }
    let wind = |a: f32| 0.0018 * (a * 520.).sin() + 0.0012 * (a * 1130.).sin();
    let on = |d: f32| (-(d / 0.0011).powi(2)).exp();
    // Across the crown, down its middle behind that, and the two that part from there.
    let across = on(q[1] + 0.030 - 0.10 * x + wind(x)) * ease((q[2] - 0.130) / 0.02);
    let middle = if q[1] > -0.030 && q[1] < 0.094 && q[2] > 0.15 { on(x + wind(q[1])) } else { 0. };
    let part = if q[1] > 0.060 { on((q[2] - 0.170) + 0.80 * x + wind(x)) * ease((q[2] - 0.108) / 0.01) } else { 0. };
    let side = if x > 0.052 && q[1].abs() < 0.055 { on(q[2] - 0.122 + 6.5 * (q[1] - 0.012).powi(2) + wind(q[1])) } else { 0. };
    across.max(middle).max(part).max(side)
}

/// The lower jaw.
pub fn jaw(tris: f32) -> (Skin, Vec<V3>, Vec<Told>) {
    let mut m = pieces();
    // Its body round the front, taller there, to the corner under the ear.
    path(&mut m, &[([0., -0.0872, 0.0070], [0.0062, 0.0116]), ([0.0150, -0.0824, 0.0068], [0.0060, 0.0110]), ([0.0260, -0.0670, 0.0078], [0.0062, 0.0106]), ([0.0350, -0.0440, 0.0096], [0.0062, 0.0116]), ([0.0420, -0.0220, 0.0130], [0.0052, 0.0140]), ([0.0460, -0.0080, 0.0220], [0.0046, 0.0120])], [0., 0., 1.], 0.008, true);
    // The branch up to its joint, and the point before that.
    path(&mut m, &[([0.0445, -0.0140, 0.0140], [0.0040, 0.0150]), ([0.0475, -0.0100, 0.0320], [0.0036, 0.0160]), ([0.0490, -0.0060, 0.0480], [0.0034, 0.0135])], [0., 1., 0.], 0.008, true);
    path(&mut m, &[([0.0490, -0.0020, 0.0440], [0.0040, 0.0060]), (HINGE, [0.0070, 0.0046])], [0., 1., 0.], 0.006, true);
    path(&mut m, &[([0.0480, -0.0200, 0.0420], [0.0030, 0.0070]), ([0.0480, -0.0235, 0.0600], [0.0022, 0.0032])], [0., 1., 0.], 0.006, true);
    // The chin.
    m.egg([0., -0.0905, -0.0002], [0.0130, 0.0070, 0.0075], [0.; 3], 0.012, false);
    m.egg([0.0125, -0.0875, -0.0018], [0.0065, 0.0060, 0.0055], [0.; 3], 0.010, true);
    m.egg([0.0440, -0.0100, 0.0090], [0.0050, 0.0120, 0.0100], [0.; 3], 0.012, true);
    press(&mut m, [-0.06, -0.12, -0.02], [0.06, 0.0, 0.03], |q| {
        let a = (q[0].abs() / 0.0295).clamp(0., 1.).asin();
        // Roots, and the small hole a nerve comes out by.
        let root = 0.0010 * (a / 1.38 * 7. * std::f32::consts::TAU - std::f32::consts::PI).cos().max(0.) * ease((q[2] - 0.001) / 0.012) * ease((0.024 - q[2]) / 0.006);
        root - 0.0035 * (-(len(sub([q[0].abs(), q[1], q[2]], [0.0300, -0.0650, 0.0010])) / 0.0022).powi(2)).exp()
    });
    let (s, up, _) = skin(m, [0., -0.09, 0.0], 0.0019, tris, &|q| if q[2] > 0.03 { 0.0062 } else { 0.0070 });
    let told = s.at.iter().zip(&up).map(|(q, n)| [((q[2] + 0.015) / 0.08).clamp(0., 1.), 0.5, n[2], 0., 0., 2.]).collect();
    (s, up, told)
}

/// The teeth of one jaw, fourteen of them, each its own.
pub fn teeth(upper: bool, seed: u32) -> (Skin, Vec<Told>) {
    let (mut s, mut told) = (Skin::default(), Vec::new());
    // Wide, deep and high from the first to the last.
    let set: [[f32; 3]; 7] = if upper { [[4.3, 3.3, 5.6], [3.4, 3.1, 5.0], [3.8, 3.9, 5.8], [3.5, 4.3, 4.4], [3.4, 4.3, 4.1], [4.9, 5.0, 3.9], [4.6, 4.9, 3.6]] } else { [[2.7, 3.0, 5.0], [3.0, 3.1, 5.0], [3.4, 3.8, 5.6], [3.5, 3.9, 4.5], [3.6, 4.1, 4.2], [5.3, 4.9, 3.9], [5.0, 4.8, 3.6]] };
    let whole: f32 = set.iter().map(|t| t[0] * 2.).sum();
    let mut gone = 0.;
    for (i, [w, d, h]) in set.iter().enumerate() {
        let t = (gone + w) / whole;
        gone += w * 2.;
        for side in [1f32, -1.] {
            let c = |k: u32| chance(seed ^ 0x7e, (i as u32) << 4 | k | u32::from(side < 0.) << 3 | u32::from(upper) << 10) - 0.5;
            let at = arch(t, upper);
            let on = arch((t + 0.02).min(1.), upper);
            let along = unit(sub(on, arch((t - 0.02).max(0.), upper)));
            let out = [along[1], -along[0], 0.];
            let out = if out[1] > 0. && i < 3 { mul(out, -1.) } else { out };
            let z = if upper { 0.0335 } else { 0.0232 };
            let up = if upper { -1f32 } else { 1. };
            // Six rows from the root to the biting edge: narrow at the neck, widest below it, a chisel in front, a block behind.
            let k = 0.001;
            let front = i < 2;
            let rows = [(-0.9f32, 0.72f32, 0.80f32), (-0.35, 0.80, 0.92), (0.1, 0.97, 1.0), (0.62, 1.0, if front { 0.66 } else { 0.94 }), (0.93, if i == 2 { 0.55 } else { 0.90 }, if front { 0.30 } else { 0.70 })];
            let first = s.at.len() as u32;
            let n = 8u32;
            for (v, a, b) in rows {
                for j in 0..n {
                    let q = j as f32 / n as f32 * std::f32::consts::TAU;
                    let sq = |x: f32| x.signum() * x.abs().powf(0.72);
                    let (x, y) = (sq(q.cos()) * w * a * k * 0.97, sq(q.sin()) * d * b * k);
                    let p = add(at, add(mul(along, x), add(mul(out, y), [0., 0., z + up * h * k * v + 0.0004 * c(0)])));
                    s.at.push([p[0] * side, p[1] + 0.0004 * c(1), p[2]]);
                    told.push([((v + 0.9) / 1.9).clamp(0., 1.), 0.5, 0., c(2) + 0.5, 0., 3.]);
                }
            }
            let last = rows.len() as u32 - 1;
            let mid = |s: &Skin, r: u32| mul((0..n).fold([0.; 3], |a, j| add(a, s.at[(first + r * n + j) as usize])), 1. / n as f32);
            let (r, e) = (s.at.len() as u32, s.at.len() as u32 + 1);
            let (q0, q1) = (mid(&s, 0), add(mid(&s, last), [0., 0., up * h * k * if i == 2 { 0.22 } else { 0.03 }]));
            s.at.extend([q0, q1]);
            told.extend([[0., 0.5, 0., 0.5, 0., 3.], [1., 0.5, 0., 0.5, 0., 3.]]);
            // Which way round its rows go: by its side, its jaw, and which way `out` is of `along`.
            let turn = side * up * (along[0] * out[1] - along[1] * out[0]);
            let mut face = |a: u32, b: u32, c: u32| s.tris.push(if turn > 0. { [a, b, c] } else { [a, c, b] });
            for q in 0..last { for j in 0..n { let (a, b, c, d) = (first + q * n + j, first + q * n + (j + 1) % n, first + (q + 1) * n + (j + 1) % n, first + (q + 1) * n + j); face(a, b, c); face(a, c, d) } }
            for j in 0..n { face(r, first + (j + 1) % n, first + j); face(e, first + last * n + j, first + last * n + (j + 1) % n) }
        }
    }
    (s, told)
}
