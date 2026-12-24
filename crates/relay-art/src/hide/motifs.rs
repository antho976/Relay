//! Drawings to be had by a word (`f.ink("sun")`): shapes about the origin with up as up, one long
//! side of 1; bands, which go on round a limb and close; and paint for a face, laid by its features.

use crate::model::text::{regions, svg, text, P};
use crate::rig::human::head::Face;
use std::f64::consts::{PI, TAU};

/// Drawings that lie in one place.
pub const FLAT: [&str; 12] = ["sun", "moon", "star", "eye", "skull", "serpent", "blades", "spiral", "wings", "flames", "tree", "cross"];
/// Drawings that go round a limb.
pub const BANDS: [&str; 7] = ["rings", "band", "zigzag", "wave", "thorns", "knot", "runes"];
/// Paint for a face.
pub const FACES: [&str; 7] = ["half", "eyes", "stripes", "tears", "hand", "brow", "bone"];

/// Outlines, those of holes the other way round, and how far one goes on before it comes again.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Art {
    pub loops: Vec<Vec<P>>,
    /// Of a band: how wide one of it is where it is 1 tall.
    pub every: f64,
}

fn at(c: P, r: f64, turn: f64) -> P {
    [c[0] + r * turn.cos(), c[1] + r * turn.sin()]
}

/// A line as wide to each side as `w` says at 0 to 1 along it.
fn stroke(p: &[P], w: impl Fn(f64) -> f64) -> Vec<P> {
    let n = p.len();
    let side = |i: usize, s: f64| {
        let (a, b) = (p[i.saturating_sub(1)], p[(i + 1).min(n - 1)]);
        let l = (b[0] - a[0]).hypot(b[1] - a[1]).max(1e-12);
        let k = w(i as f64 / (n - 1) as f64).max(1e-4) * s;
        [p[i][0] - (b[1] - a[1]) / l * k, p[i][1] + (b[0] - a[0]) / l * k]
    };
    (0..n).map(|i| side(i, -1.)).chain((0..n).rev().map(|i| side(i, 1.))).collect()
}

fn disc(c: P, r: f64) -> Vec<P> {
    (0..48).map(|k| at(c, r, k as f64 / 48. * TAU)).collect()
}

/// The way round that is ink, whichever way it was written.
fn ccw(l: Vec<P>) -> Vec<P> {
    if relay_mesh::tri::signed_area2(&l) < 0. { hole(l) } else { l }
}

fn hole(mut l: Vec<P>) -> Vec<P> {
    l.reverse();
    l
}

/// A curve through what `f` says at 0 to 1.
fn curve(n: usize, f: impl Fn(f64) -> P) -> Vec<P> {
    (0..=n).map(|i| f(i as f64 / n as f64)).collect()
}

/// From a point to another in a bow, `out` of its length to the left of the way.
fn bow(a: P, b: P, out: f64) -> Vec<P> {
    let d = [b[0] - a[0], b[1] - a[1]];
    curve(28, |t| { let k = 4. * t * (1. - t) * out; [a[0] + d[0] * t - d[1] * k, a[1] + d[1] * t + d[0] * k] })
}

/// Thick by its root, to a point.
fn blade(a: P, b: P, out: f64, wide: f64) -> Vec<P> {
    stroke(&bow(a, b, out), |t| wide * (1. - t).powf(0.75) * (0.25 + 3. * t).min(1.))
}

fn mirrored(l: Vec<Vec<P>>) -> Vec<Vec<P>> {
    let other: Vec<Vec<P>> = l.iter().map(|l| l.iter().rev().map(|p| [-p[0], p[1]]).collect()).collect();
    l.into_iter().chain(other).collect()
}

/// A drawing by its word; none for a word that is not one.
pub fn flat(name: &str) -> Option<Art> {
    let mut v: Vec<Vec<P>> = Vec::new();
    match name {
        "sun" => {
            v.push(disc([0.; 2], 0.215));
            v.push(hole(disc([0.; 2], 0.180)));
            // A spiral in its middle.
            v.push(stroke(&curve(90, |t| at([0.; 2], 0.015 + 0.125 * t, t * 2.4 * TAU)), |t| 0.013 * (0.5 + 0.5 * t)));
            for k in 0..16 {
                let a = k as f64 / 16. * TAU + PI / 2.;
                if k % 2 == 0 { v.push(stroke(&[at([0.; 2], 0.245, a), at([0.; 2], 0.37, a), at([0.; 2], 0.5, a)], |t| 0.036 * (1. - t))) }
                else { v.push(stroke(&curve(30, |t| { let p = at([0.; 2], 0.245 + 0.195 * t, a); let s = 0.022 * (t * TAU).sin(); [p[0] - a.sin() * s, p[1] + a.cos() * s] }), |t| 0.022 * (1. - t))) }
            }
        }
        "moon" => {
            // Its horns, its shade in dots, and three stars.
            v.push(disc([0.; 2], 0.48));
            v.push(hole(disc([0.205, 0.05], 0.385)));
            for k in 0..22 { let a = PI * 0.62 + 0.95 * PI * k as f64 / 21.; v.push(hole(disc(at([0.; 2], 0.415, a), 0.004 + 0.007 * (PI * k as f64 / 21.).sin()))) }
            for (c, r) in [([0.20, 0.12], 0.085), ([0.34, -0.08], 0.055), ([0.12, -0.12], 0.040)] {
                for k in 0..4 { let a = k as f64 * PI / 2.; v.push(vec![at(c, r * 0.18, a - PI / 4.), at(c, r, a), at(c, r * 0.18, a + PI / 4.), c]) }
            }
        }
        "star" => {
            // Eight points, each half black.
            for k in 0..8 {
                let (a, r) = (k as f64 / 8. * TAU + PI / 2., if k % 2 == 0 { 0.5 } else { 0.30 });
                v.push(vec![[0., 0.], at([0.; 2], r, a), at([0.; 2], 0.12, a + PI / 8.)]);
                v.push(stroke(&[at([0.; 2], r, a), at([0.; 2], 0.12, a - PI / 8.)], |_| 0.006));
            }
            v.push(disc([0.; 2], 0.405));
            v.push(hole(disc([0.; 2], 0.392)));
        }
        "eye" => {
            let lid = |s: f64| curve(40, move |t| [-0.42 + 0.84 * t, s * 0.21 * (PI * t).sin().powf(0.85)]);
            v.push(stroke(&lid(1.), |t| 0.010 + 0.016 * (PI * t).sin()));
            v.push(stroke(&lid(-1.), |t| 0.007 + 0.008 * (PI * t).sin()));
            v.push(disc([0.; 2], 0.165)); v.push(hole(disc([0.; 2], 0.147)));
            v.push(disc([0.; 2], 0.075)); v.push(hole(disc([0.030, 0.032], 0.021)));
            for k in 0..22 { let a = k as f64 / 22. * TAU; v.push(stroke(&[at([0.; 2], 0.145, a), at([0.; 2], if k % 2 == 0 { 0.092 } else { 0.115 }, a)], |t| 0.006 * (1. - 0.7 * t))) }
            for k in 0..9 { let t = 0.12 + 0.76 * k as f64 / 8.; let p = [-0.42 + 0.84 * t, 0.21 * (PI * t).sin().powf(0.85)]; let a = PI / 2. - (t - 0.5) * 1.5; v.push(blade([p[0], p[1] + 0.02], at(p, 0.13 + 0.05 * (PI * t).sin(), a), if t < 0.5 { -0.08 } else { 0.08 }, 0.013)) }
            // A long tail from its corner and a drop under it.
            v.push(blade([0.40, 0.], [0.50, -0.08], -0.2, 0.014));
            v.push(blade([-0.06, -0.21], [-0.10, -0.40], 0.12, 0.018));
            v.push(stroke(&curve(50, |t| at([0.12 + 0.05, -0.29], 0.075 * (1. - 0.75 * t), PI * 0.6 - t * 1.6 * TAU)), |t| 0.012 * (1. - 0.4 * t)));
        }
        "skull" => {
            let bone = "M0 50 C28 50 38 32 37 12 C36.6 2 33 -5 30 -11 C27 -16 25 -17 24 -22 L22 -33 L21 -43 C15 -49 6 -50 0 -50 C-6 -50 -15 -49 -21 -43 L-22 -33 L-24 -22 C-25 -17 -27 -16 -30 -11 C-33 -5 -36.6 2 -37 12 C-38 32 -28 50 0 50 Z";
            let mut own = svg(bone, None).ok()?;
            let small = |p: &P| [p[0] / 100., -p[1] / 100.];
            let own: Vec<P> = own.remove(0).iter().map(small).collect();
            // Only its outline and its shade, as a needle has it.
            let own = ccw(own);
            v.push(own.clone());
            v.push(hole(own.iter().map(|p| [p[0] * 0.945, (p[1] - 0.01) * 0.955 + 0.01]).collect()));
            for s in [-1., 1.] {
                v.push(ccw(curve(40, |t| { let (y, x) = (t * TAU).sin_cos(); let r = 1. - 0.10 * (2. * t * TAU).cos() + 0.12 * (t * TAU * 3. + 0.8 * s).sin() * 0.4; [s * 0.160 + x * 0.098 * r, 0.035 + y * 0.092 * r - 0.03 * x * s * 0.6] })));
                v.push(ccw(vec![[0.006 * s, -0.10], [0.045 * s, -0.175], [0.020 * s, -0.182], [0.006 * s, -0.150]]));
                // The hollow of the cheek and of the temple.
                v.push(blade([0.325 * s, -0.03], [0.16 * s, -0.215], 0.22 * s, 0.028));
                v.push(blade([0.335 * s, 0.20], [0.27 * s, 0.03], 0.20 * s, 0.022));
                v.push(blade([0.215 * s, -0.24], [0.185 * s, -0.42], 0.10 * s, 0.016));
            }
            // Teeth.
            v.push(stroke(&curve(24, |t| [-0.165 + 0.33 * t, -0.317 - 0.016 * (PI * t).sin()]), |t| 0.004 + 0.005 * (PI * t).sin()));
            for k in 0..9 { let x = -0.148 + 0.037 * k as f64; let far = 1. - (x / 0.2).powi(2); v.push(stroke(&[[x, -0.262 - 0.01 * far], [x * 0.98, -0.325], [x * 0.94, -0.385 - 0.012 * far]], |t| 0.0065 * (0.35 + (PI * t).sin()))) }
            v.push(stroke(&curve(20, |t| [-0.02 + 0.03 * (t * 9.).sin() * 0.5 + 0.05 * t, 0.47 - 0.20 * t]), |t| 0.006 * (1. - t)));
        }
        "serpent" => {
            // Down in three bends, its scales left out of its back.
            let mid = |t: f64| [0.20 * (1. - 0.35 * t) * (t * 3.0 * PI + 0.5).sin(), 0.40 - 0.88 * t];
            let wide = |t: f64| 0.046 * (0.55 + 1.8 * t).min(1.) * (1. - t).powf(0.55) + 0.002;
            let line = curve(160, mid);
            let l = stroke(&line, wide);
            v.push(l.clone());
            let inner = stroke(&line, |t| (wide(t) - 0.010).max(0.0005));
            v.push(hole(inner));
            for k in 4..58 {
                let t = k as f64 / 62.;
                let (p, q) = (mid(t), mid(t + 0.004));
                let l = (q[0] - p[0]).hypot(q[1] - p[1]);
                let d = [(q[0] - p[0]) / l, (q[1] - p[1]) / l];
                let w = wide(t) - 0.004;
                let e = |s: f64, a: f64| [p[0] - d[1] * w * s + d[0] * a, p[1] + d[0] * w * s + d[1] * a];
                v.push(stroke(&[e(-1., 0.), e(-0.4, 0.012), e(0.15, 0.)], |_| 0.0032));
                v.push(stroke(&[e(1., 0.), e(0.6, 0.010), e(0.15, 0.)], |_| 0.0060));
            }
            // Its head, eye and tongue.
            let h = mid(0.);
            let head = |x: f64, y: f64| [h[0] + x, h[1] + y];
            v.push(vec![head(-0.030, -0.03), head(0.042, -0.02), head(0.080, 0.02), head(0.050, 0.080), head(0.004, 0.115), head(-0.030, 0.085), head(-0.052, 0.03)]);
            for x in [-0.018, 0.036] { v.push(hole(disc(head(x, 0.045), 0.0085))) }
            v.push(stroke(&bow(head(0.004, 0.11), head(-0.010, 0.160), 0.1), |_| 0.004));
            v.push(blade(head(-0.010, 0.158), head(-0.050, 0.190), 0.2, 0.005));
            v.push(blade(head(-0.010, 0.158), head(0.020, 0.200), -0.2, 0.005));
        }
        "blades" => {
            // Curved points out of one stem, as Polynesia's cousins have them.
            let mut half = vec![
                blade([0.012, 0.02], [0.115, 0.50], -0.24, 0.045), blade([0.012, 0.0], [0.34, 0.34], -0.30, 0.050), blade([0.06, 0.05], [0.42, 0.10], 0.30, 0.046),
                blade([0.012, -0.02], [0.115, -0.50], 0.24, 0.045), blade([0.012, 0.0], [0.30, -0.33], 0.30, 0.046), blade([0.05, -0.05], [0.36, -0.10], -0.26, 0.036),
                blade([0.17, 0.24], [0.21, 0.44], 0.16, 0.020), blade([0.16, -0.22], [0.20, -0.42], -0.16, 0.018),
            ];
            half.push(blade([0., 0.16], [0., 0.40], 0., 0.018));
            v = mirrored(half);
            v.push(vec![[0., -0.13], [0.05, 0.], [0., 0.13], [-0.05, 0.]]);
        }
        "spiral" => {
            for k in 0..3 {
                let a = k as f64 / 3. * TAU + PI / 2.;
                let c = at([0.; 2], 0.294, a);
                v.push(stroke(&curve(110, |t| at(c, 0.022 + 0.240 * t, a + PI - 2.15 * TAU * (1. - t))), |t| 0.015 + 0.016 * t));
                v.push(blade(at([0.; 2], 0.025, a + 0.6), at([0.; 2], 0.375, a + 1.05), -0.25, 0.027));
            }
        }
        "wings" => {
            let mut half = Vec::new();
            // Three rows of feathers off one arm.
            let arm = |t: f64| [0.030 + 0.40 * t, 0.10 + 0.21 * (t * 2.1).sin() * (1. - 0.25 * t)];
            half.push(stroke(&curve(40, arm), |t| 0.020 * (1. - 0.65 * t)));
            for (row, (n, long, wide)) in [(13, 0.40, 0.0170), (12, 0.235, 0.0135), (11, 0.115, 0.0105)].into_iter().enumerate() {
                for k in 0..n {
                    let t = (k as f64 + 0.35 * row as f64) / (n - 1) as f64;
                    if t > 1. { continue }
                    let p = arm(t);
                    let a = -PI / 2. + 0.06 + 1.20 * t.powf(1.25);
                    let l = long * (0.50 + 0.62 * (t * 2.4).sin().max(0.));
                    let e = at(p, l, a);
                    let line = bow(p, e, 0.07);
                    half.push(stroke(&line, |x| wide * (x * 9.).min(1.) * (1. - x.powi(4)).sqrt()));
                    // Its quill.
                    half.push(hole(stroke(&line, |x| if (0.24..0.86).contains(&x) { 0.0023 } else { 0.0001 })));
                }
            }
            v = mirrored(half);
        }
        "flames" => {
            // Tongues of three heights off one foot.
            for (k, (h, b)) in [(0.42, 0.16), (0.70, -0.14), (0.55, 0.18), (1.0, -0.13), (0.62, 0.16), (0.80, -0.15), (0.46, 0.17)].into_iter().enumerate() {
                let x = -0.36 + 0.12 * k as f64;
                let line = curve(40, |t| [x + b * 0.55 * (t * PI * 1.5).sin() * (0.3 + 0.7 * t), -0.5 + h * t]);
                let w = |t: f64| 0.070 * (1. - t).powf(0.8) * (0.8 + 0.5 * (t * PI).sin());
                v.push(stroke(&line, w));
                v.push(hole(stroke(&line[..30], |t| (w(t * 0.75) - 0.017).max(0.0002) * (1. - t).sqrt())));
            }
        }
        "tree" => {
            // Limbs above, roots below, one in the other's likeness, in a ring.
            fn limb(v: &mut Vec<Vec<P>>, a: P, way: f64, l: f64, w: f64, deep: u32, lean: f64) {
                let b = at(a, l, way);
                v.push(stroke(&bow(a, b, lean), |t| w * (1. - 0.38 * t)));
                if deep == 0 { v.push(disc(b, w * 1.9)); return }
                for (k, s) in [(0.44, 0.76), (-0.40, 0.80)] { limb(v, b, way + k, l * s, w * 0.62, deep - 1, if k > 0. { 0.08 } else { -0.08 }) }
            }
            let mut up = Vec::new();
            limb(&mut up, [0., -0.10], PI / 2., 0.17, 0.026, 5, 0.);
            v.extend(up);
            let mut down = Vec::new();
            limb(&mut down, [0., 0.], -PI / 2., 0.15, 0.022, 4, 0.);
            v.extend(down);
            v.push(disc([0.; 2], 0.5)); v.push(hole(disc([0.; 2], 0.482)));
        }
        "cross" => {
            for k in 0..4 {
                let long = if k == 3 { 0.5 } else { 0.32 };
                let turn = |p: P| { let (s, c) = (k as f64 * PI / 2.).sin_cos(); [p[0] * c - p[1] * s, p[0] * s + p[1] * c + 0.12] };
                v.push([[0.02, -0.030], [long * 0.8, -0.055], [long, -0.10], [long * 0.97, 0.], [long, 0.10], [long * 0.8, 0.055], [0.02, 0.030]].map(turn).to_vec());
                v.push(hole(stroke(&[turn([0.09, 0.]), turn([long * 0.86, 0.])], |t| 0.010 * (1. - 0.6 * t))));
            }
            v.push(disc([0., 0.12], 0.205)); v.push(hole(disc([0., 0.12], 0.172)));
            v.push(disc([0., 0.12], 0.062)); v.push(hole(disc([0., 0.12], 0.036))); v.push(disc([0., 0.12], 0.018));
        }
        _ => return None,
    }
    Some(Art { loops: whole(clean(v)), every: 0. })
}

/// One after another round a limb, each 1 tall and `every` wide, from 0.
pub fn band(name: &str) -> Option<Art> {
    let mut v: Vec<Vec<P>> = Vec::new();
    let edge = |v: &mut Vec<Vec<P>>, y: f64, w: f64, l: f64| v.push(stroke(&[[-0.1, y], [l * 0.5, y], [l + 0.1, y]], |_| w));
    let every = match name {
        "rings" => { edge(&mut v, 0.32, 0.18, 1.); edge(&mut v, -0.08, 0.055, 1.); edge(&mut v, -0.30, 0.03, 1.); 1. }
        "band" => {
            // Two rows of curved points that pass each other.
            for x in [-1.1, 0., 1.1] {
                v.push(blade([x + 0.05, -0.34], [x + 1.25, 0.36], 0.24, 0.13));
                v.push(blade([x + 1.05, 0.34], [x - 0.15, -0.36], 0.24, 0.13));
                v.push(vec![[x + 0.55, -0.12], [x + 0.62, 0.], [x + 0.55, 0.12], [x + 0.48, 0.]]);
            }
            edge(&mut v, 0.46, 0.035, 1.1); edge(&mut v, -0.46, 0.035, 1.1);
            1.1
        }
        "zigzag" => {
            for x in [-0.5, 0., 0.5] {
                v.push(vec![[x, -0.30], [x + 0.5, -0.30], [x + 0.25, 0.20]]);
                v.push(stroke(&[[x - 0.02, 0.32], [x + 0.249, 0.32]], |_| 0.02));
                v.push(stroke(&[[x, -0.07], [x + 0.25, 0.36], [x + 0.5, -0.07]], |_| 0.028));
            }
            edge(&mut v, 0.45, 0.05, 0.5); edge(&mut v, -0.44, 0.06, 0.5);
            0.5
        }
        "wave" => {
            for x in [-1., 0., 1.] {
                v.push(stroke(&curve(60, |t| at([x + 0.62, 0.04], 0.05 + 0.31 * t, PI * 1.10 - 1.35 * TAU * (1. - t))), |t| 0.02 + 0.06 * t));
                v.push(blade([x + 0.28, 0.02], [x - 0.40, -0.36], 0.22, 0.085));
            }
            edge(&mut v, -0.45, 0.05, 1.);
            1.
        }
        "thorns" => {
            let l = 1.6;
            for x in [-l, 0., l] {
                v.push(stroke(&curve(60, |t| [x + l * t, 0.14 * (t * TAU).sin()]), |_| 0.075));
                for k in 0..4 {
                    let t = 0.125 + 0.25 * k as f64;
                    let (p, s) = ([x + l * t, 0.14 * (t * TAU).sin()], if k % 2 == 0 { 1. } else { -1. });
                    v.push(blade([p[0] - 0.10, p[1]], [p[0] + 0.12, p[1] + 0.40 * s], -0.22 * s, 0.11));
                }
            }
            l
        }
        "knot" => {
            // Two strands over and under each other: the one below is left out beside the one above.
            let l = 1.3;
            let line = |x: f64, s: f64, a: f64, b: f64| curve(30, move |t| { let t = a + (b - a) * t; [x + l * t, s * 0.34 * (t * TAU).cos()] });
            for x in [-l, 0., l] {
                for (s, from) in [(1., 0.), (-1., 0.5)] {
                    // Over at one crossing, under at the next.
                    let (a, b) = (from + 0.25 + 0.092 - 0.5, from + 0.25 - 0.092 + 0.5);
                    let o = line(x, s, a, b);
                    v.push(stroke(&o, |_| 0.135));
                    v.push(hole(stroke(&o, |t| if (0.02..0.98).contains(&t) { 0.070 } else { 0.0001 })));
                }
            }
            edge(&mut v, 0.555, 0.03, l); edge(&mut v, -0.555, 0.03, l);
            l
        }
        _ => return None,
    };
    // What lies past its ends is the next one's.
    let mut a = Art { loops: clean(v), every };
    let high = a.loops.iter().flatten().fold(0f64, |m, p| m.max(p[1].abs())) * 2.;
    a.loops.iter_mut().flatten().for_each(|p| *p = p.map(|x| x / high));
    a.every /= high;
    Some(a)
}

/// Letters round a limb, with a space before they come again.
pub fn written(words: &str, font: &str) -> Result<Art, String> {
    let l = text(words, 1., font, 1., 0., 0.10)?;
    let loops: Vec<Vec<P>> = l.into_iter().flat_map(|(o, h)| std::iter::once(o).chain(h)).collect();
    let b = bounds(&loops);
    let (x, y) = (b[0][0], (b[0][1] + b[1][1]) / 2.);
    Ok(Art { every: b[1][0] - x + 0.45, loops: loops.into_iter().map(|l| l.into_iter().map(|p| [p[0] - x + 0.2, p[1] - y]).collect()).collect() })
}

pub fn bounds(loops: &[Vec<P>]) -> [P; 2] {
    loops.iter().flatten().fold([[f64::MAX; 2], [f64::MIN; 2]], |b, p| [[b[0][0].min(p[0]), b[0][1].min(p[1])], [b[1][0].max(p[0]), b[1][1].max(p[1])]])
}

/// About its middle, its longer side 1.
pub fn whole(loops: Vec<Vec<P>>) -> Vec<Vec<P>> {
    let b = bounds(&loops);
    let k = 1. / (b[1][0] - b[0][0]).max(b[1][1] - b[0][1]).max(1e-12);
    let m = [(b[0][0] + b[1][0]) / 2., (b[0][1] + b[1][1]) / 2.];
    loops.into_iter().map(|l| l.into_iter().map(|p| [(p[0] - m[0]) * k, (p[1] - m[1]) * k]).collect()).collect()
}

/// Shapes that lie over each other made one outline.
pub fn clean(loops: Vec<Vec<P>>) -> Vec<Vec<P>> {
    // Holes are cut last, each out of all that is under it.
    regions(loops).into_iter().flat_map(|(o, h)| std::iter::once(o).chain(h)).collect()
}

/// Paint for a face by its features, in the head's centimetres: across from the middle, up from the eyes; it goes round the head as a hand would put it on.
pub fn face(name: &str, f: &Face) -> Option<Vec<Vec<P>>> {
    let (eye, mouth, chin) = (f.cm_of(f.eye), f.cm_of(f.mouth[0]), f.cm_of(f.chin)[2]);
    let (ex, ez, mz, mw) = (eye[0] as f64, eye[2] as f64, mouth[2] as f64, mouth[0] as f64);
    let z = |v: f64| v - ez;
    let (mz, chin) = (z(mz), z(chin as f64));
    let line = |p: &[P], w: f64| stroke(&curve(40, |t| { let x = t * (p.len() - 1) as f64; let i = (x as usize).min(p.len() - 2); let s = x - i as f64; [p[i][0] + (p[i + 1][0] - p[i][0]) * s, p[i][1] + (p[i + 1][1] - p[i][1]) * s] }), move |t| w * (0.75 + 0.5 * (t * PI).sin()));
    let mut v: Vec<Vec<P>> = Vec::new();
    match name {
        // All of its left side, from the hair to under the jaw.
        "half" => {
            let edge = curve(70, |t| { let a = PI / 2. - PI * t; let (s, c) = a.sin_cos(); [13.0 * c.powf(0.72), if s > 0. { 8.4 * s.powf(0.75) } else { (chin - 1.8) * (-s).powf(0.62) }] });
            v.push(ccw(edge.into_iter().chain([[0.12, mz - 1.], [0.0, mz], [0.12, mz + 2.], [-0.10, 1.], [0.1, 4.]]).collect()))
        }
        "eyes" => v.push(vec![[-30., -1.7], [-ex, -2.1], [-1., -1.25], [1., -1.3], [ex, -2.2], [30., -1.8], [30., 1.7], [ex, 2.0], [0., 1.6], [-ex, 2.05], [-30., 1.75]]),
        "stripes" => for s in [-1., 1.] { for k in 0..3 { let y = -2.3 - 1.35 * k as f64; let l = line(&[[s * (1.9 + 0.25 * k as f64), y], [s * 4.5, y - 0.15], [s * (8.2 - 0.5 * k as f64), y + 0.75]], 0.42); v.push(ccw(l)) } },
        "tears" => for s in [-1., 1.] {
            v.push(ccw(curve(40, |t| { let (y, x) = (t * TAU).sin_cos(); [s * ex + 2.05 * x, 0.1 + 1.45 * y] })));
            for (x, l, w) in [(-0.9, 6.5, 0.30), (0.1, 9.5, 0.42), (1.0, 5.0, 0.26)] { v.push(stroke(&curve(30, |t| [s * (ex + x) + 0.10 * (t * 9. + x).sin(), -0.8 - l * t]), |t| w * (1.05 - 0.55 * t))) }
        },
        // Four fingers and a palm across the mouth and cheek.
        "hand" => {
            let c = [3.4, mz - 0.4];
            v.push(curve(40, |t| { let (y, x) = (t * TAU).sin_cos(); [c[0] + 3.0 * x, c[1] + 2.8 * y] }));
            for (k, (a, l)) in [(1.95, 7.6), (1.62, 8.3), (1.30, 7.8), (0.98, 6.6)].into_iter().enumerate() {
                let b = at(c, 2.6, a + 0.08 * (k as f64 - 1.5));
                for (from, to, w) in [(0.05, 0.36, 0.72), (0.42, 0.66, 0.70), (0.72, 1., 0.66)] { v.push(stroke(&curve(16, |t| at(b, (from + (to - from) * t) * l * 0.82, a)), |t| w * (1. - (2. * t - 1.).powi(6)).max(0.05).sqrt())) }
            }
            for (from, to) in [(2.6, 4.6), (5.0, 6.6)] { v.push(stroke(&curve(16, |t| at(c, from + (to - from) * t, 2.9)), |t| 0.74 * (1. - (2. * t - 1.).powi(6)).max(0.05).sqrt())) }
        }
        "brow" => { for k in 0..5 { let x = (k as f64 - 2.) * 1.5; v.push(disc([x, 5.0 - 0.10 * x * x], 0.42 - 0.05 * (k as f64 - 2.).abs())) } v.push(stroke(&[[0., 4.1], [0., 1.], [0., mz + 2.6]], |t| 0.35 * (1. - 0.5 * t))) }
        // The skull under it: sockets, nose, hollow cheeks, teeth over the lips.
        "bone" => {
            for s in [-1., 1.] {
                v.push(ccw(curve(48, |t| { let (y, x) = (t * TAU).sin_cos(); [s * (ex + 0.1) + (2.45 + 0.25 * (t * TAU * 2.).cos()) * x, 0.1 + 2.05 * y + 0.18 * (t * TAU * 3. + s).sin()] })));
                let l = vec![[0.12 * s, mz + 3.9], [1.35 * s, mz + 2.1], [0.75 * s, mz + 1.75], [0.12 * s, mz + 2.4]];
                v.push(ccw(l));
                let l = vec![[(mw + 1.0) * s, mz + 0.9], [4.8 * s, mz + 2.4], [8.2 * s, mz + 4.0], [7.0 * s, mz + 0.6], [5.2 * s, mz - 1.4], [(mw + 1.5) * s, mz - 0.6]];
                v.push(ccw(l));
            }
            v.push(stroke(&curve(30, |t| [(mw + 2.4) * (2. * t - 1.), mz + 0.35 * (2. * t - 1.).powi(2)]), |t| 0.10 + 0.05 * (t * PI).sin()));
            for k in 0..11 { let x = (k as f64 - 5.) * 0.72; let l = 1.25 - 0.06 * (k as f64 - 5.).abs(); v.push(stroke(&[[x, mz + l], [x, mz], [x, mz - l]], |t| 0.085 * (0.5 + (t * PI).sin()))) }
        }
        _ => return None,
    }
    Some(clean(v))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_drawing_is_one_of_ink_and_of_holes_and_a_band_closes() {
        for n in FLAT {
            let a = flat(n).unwrap();
            let b = bounds(&a.loops);
            let long = (b[1][0] - b[0][0]).max(b[1][1] - b[0][1]);
            assert!((long - 1.).abs() < 1e-6, "{n} is {long} long");
            let ink: f64 = a.loops.iter().map(|l| relay_mesh::tri::signed_area2(l)).sum::<f64>() / 2.;
            assert!((0.04..0.6).contains(&ink), "{n} covers {ink}");
        }
        for n in BANDS.iter().filter(|n| **n != "runes") {
            let a = band(n).unwrap();
            // What crosses one end of it crosses the other at the same height.
            let cut = |x: f64| { let mut y: Vec<f64> = a.loops.iter().flat_map(|l| (0..l.len()).filter_map(|i| { let (p, q) = (l[i], l[(i + 1) % l.len()]); ((p[0] < x) != (q[0] < x)).then(|| p[1] + (q[1] - p[1]) * (x - p[0]) / (q[0] - p[0])) }).collect::<Vec<_>>()).collect(); y.sort_by(f64::total_cmp); y };
            let (l, r) = (cut(0.0013), cut(a.every + 0.0013));
            assert!(l.len() == r.len() && l.iter().zip(&r).all(|(a, b)| (a - b).abs() < 0.03), "{n}: {l:?} {r:?}");
        }
        assert!(written("ᚱᚢᚾᛖ", "runes").is_ok() && written("NO GODS", "serif").unwrap().every > 4.);
    }
}
