//! The hand as a cage: loops of eight points along each finger, three at every joint so that it bends round, a
//! grid over back and palm between the webs and the wrist, and the thumb out of a hole in its side. Millimetres on
//! a hand whose palm is 85.5 long, in the hand's own frame: on from the wrist, across to the little finger, out of its back.

use super::body::Nail;
use super::cage::{Net, Nets};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::sync::OnceLock;

pub const LEVELS: usize = 2;
/// Loops along a finger past its web, along the thumb, and rows from the knuckles to the wrist.
const F: usize = 13;
const T: usize = 13;
const P: usize = 8;
/// Points in a row round the hand: three for each finger on the back, the little finger's side, three each on the palm, the thumb's side.
const ROUND: usize = 26;
const THUMB: usize = 4 * (F * 8 + 1);
const PALM: usize = THUMB + T * 10 + 1;
/// The rows between which the thumb leaves the hand.
const HOLE: [usize; 2] = [2, 5];

fn finger(i: usize, j: usize, k: usize) -> usize { i * (F * 8 + 1) + j * 8 + k % 8 }
fn end(i: usize) -> usize { i * (F * 8 + 1) + F * 8 }
fn thumb(j: usize, k: usize) -> usize { THUMB + j * 10 + k % 10 }
fn palm(j: usize, c: usize) -> usize { PALM + j * ROUND + c % ROUND }

/// What holds a point: the hand itself, then three bones to a digit, thumb first.
pub type Held = [f32; 16];

pub struct Base {
    pub nets: Nets,
    /// How each point of the finest net is held.
    pub held: Vec<Held>,
    /// How far a point of the finest net is along what it is of: 1 at the open end at the wrist, 0 past it.
    pub rim: Vec<[f32; 1]>,
}

pub struct Like {
    /// Each digit's joints and its end, thumb first.
    pub at: [[V3; 4]; 5],
    /// The way out of the thumb's nail.
    pub nail: V3,
    /// Beside the first finger of the usual hand.
    pub thick: [f32; 5],
    /// How thick palm and wrist are beside the usual, and how much bone and cord show.
    pub slim: f32,
    pub bony: f32,
    pub soft: f32,
}

pub fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// A finger's loops: which of its bones, how far along it, how far out its back, its pad and its sides are, and how much of
/// it the next bone holds at the back, at the sides and at the pad. The first is the web, and lies aslant.
type Loop = (usize, f32, [f32; 3], [f32; 3]);
const FINGER: [Loop; F] = [
    (0, 0.44, [9.4, 12.3, 9.5], [0.; 3]),
    (0, 0.60, [8.6, 12.4, 9.7], [0.; 3]),
    (0, 0.80, [8.4, 11.2, 9.7], [0., 0., 0.04]),
    (0, 0.955, [9.6, 9.4, 10.0], [0.08, 0.20, 0.10]),
    (1, 0.12, [9.4, 9.4, 9.9], [0.55, 0.66, 0.90]),
    (1, 0.30, [7.7, 10.0, 9.4], [0.97, 0.97, 0.96]),
    (1, 0.62, [7.3, 10.0, 9.0], [0.; 3]),
    (1, 0.89, [7.6, 8.5, 8.9], [0.08, 0.20, 0.10]),
    (2, 0.11, [7.6, 8.3, 8.8], [0.55, 0.64, 0.90]),
    (2, 0.30, [6.0, 9.2, 8.5], [0.97, 0.97, 0.96]),
    (2, 0.54, [5.3, 9.6, 8.3], [1.; 3]),
    (2, 0.78, [4.8, 8.4, 7.4], [1.; 3]),
    (2, 0.93, [2.9, 5.6, 4.8], [1.; 3]),
];
const THUMBS: [Loop; T] = [
    (0, 0.36, [12.4, 16.0, 14.0], [0.; 3]),
    (0, 0.60, [12.0, 15.6, 14.0], [0.; 3]),
    (0, 0.78, [11.6, 14.4, 13.4], [0., 0., 0.03]),
    (0, 0.93, [11.6, 12.4, 12.8], [0.08, 0.20, 0.30]),
    (1, 0.09, [11.0, 11.6, 12.5], [0.55, 0.60, 0.64]),
    (1, 0.30, [9.8, 11.6, 11.4], [0.97, 0.97, 0.96]),
    (1, 0.62, [9.2, 11.0, 10.9], [0., 0., 0.03]),
    (1, 0.93, [9.9, 9.4, 11.8], [0.06, 0.20, 0.32]),
    (2, 0.09, [9.2, 9.4, 11.7], [0.55, 0.60, 0.66]),
    (2, 0.28, [7.8, 11.0, 11.4], [0.97, 0.97, 0.96]),
    (2, 0.54, [6.6, 11.4, 11.0], [1.; 3]),
    (2, 0.78, [5.8, 10.2, 9.4], [1.; 3]),
    (2, 0.94, [3.6, 6.8, 6.2], [1.; 3]),
];

/// The rows of back and palm: how far on from the wrist, how high the back is, how deep the palm, how far to the little
/// finger's side and to the thumb's, how far the first finger's three points are apart, and how much the fingers hold there.
struct Row { on: f32, back: f32, deep: f32, little: f32, thumb: f32, apart: f32, held: f32 }
const ROWS: [Row; P] = [
    Row { on: 87.0, back: 11.6, deep: 13.7, little: 44.0, thumb: -37.6, apart: 7.2, held: 0.50 },
    Row { on: 78.5, back: 11.4, deep: 14.0, little: 44.6, thumb: -37.8, apart: 7.0, held: 0.06 },
    Row { on: 64.0, back: 10.6, deep: 13.4, little: 43.6, thumb: -35.8, apart: 6.4, held: 0. },
    Row { on: 47.0, back: 11.8, deep: 14.4, little: 41.0, thumb: -33.0, apart: 5.7, held: 0. },
    Row { on: 30.0, back: 13.6, deep: 16.6, little: 37.0, thumb: -30.0, apart: 5.0, held: 0. },
    Row { on: 13.0, back: 16.0, deep: 19.6, little: 32.0, thumb: -32.0, apart: 4.4, held: 0. },
    Row { on: 0.0, back: 18.4, deep: 20.4, little: 29.4, thumb: -29.4, apart: 4.1, held: 0. },
    Row { on: -14.0, back: 19.0, deep: 20.2, little: 28.6, thumb: -28.2, apart: 4.1, held: 0. },
];

/// How far in the line round the thumb's ball lies on the palm, by row.
const LINE: [f32; P] = [0., -34., -27.5, -17.0, -12.0, -16.0, -24.5, 0.];

fn faces() -> Vec<Vec<u32>> {
    let mut out: Vec<Vec<u32>> = Vec::new();
    let mut put = |f: [usize; 4]| out.push(f.iter().map(|v| *v as u32).collect());
    for i in 0..4 {
        for j in 0..F - 1 { for k in 0..8 { put([finger(i, j, k), finger(i, j + 1, k), finger(i, j + 1, k + 1), finger(i, j, k + 1)]) } }
        for k in [0, 2, 4, 6] { put([end(i), finger(i, F - 1, k + 1), finger(i, F - 1, k), finger(i, F - 1, k + 7)].map(|v| v)) }
        if i < 3 {
            // The web between two: over its edge from the back to the palm.
            put([finger(i, 0, 1), finger(i, 0, 2), finger(i + 1, 0, 6), finger(i + 1, 0, 7)]);
            put([finger(i, 0, 2), finger(i, 0, 3), finger(i + 1, 0, 5), finger(i + 1, 0, 6)]);
        }
    }
    // The first row round the hand is the fingers' own webs.
    let row = |j: usize, c: usize| -> usize {
        if j > 0 { return palm(j - 1, c) }
        match c % ROUND {
            c @ 0..12 => finger(c / 3, 0, (c % 3 + 7) % 8),
            12 => finger(3, 0, 2),
            25 => finger(0, 0, 6),
            c => finger(3 - (c - 13) / 3, 0, 3 + (c - 13) % 3),
        }
    };
    for j in 0..P {
        for c in 0..ROUND {
            if c >= 24 && (HOLE[0] + 1..=HOLE[1]).contains(&j) { continue }
            put([row(j, c), row(j, c + 1), row(j + 1, c + 1), row(j + 1, c)]);
        }
    }
    let hole = hole();
    for k in 0..10 {
        put([hole[k], hole[(k + 1) % 10], thumb(0, k + 1), thumb(0, k)]);
        for j in 0..T - 1 { put([thumb(j, k), thumb(j, k + 1), thumb(j + 1, k + 1), thumb(j + 1, k)]) }
    }
    for k in [0, 2, 4, 6, 8] { put([PALM - 1, thumb(T - 1, k + 9), thumb(T - 1, k), thumb(T - 1, k + 1)]) }
    out
}

/// The hole's edge, from the web to the first finger over the back to the wrist and home by the palm.
fn hole() -> [usize; 10] {
    let [a, b] = HOLE;
    [palm(a, 25), palm(a, 0), palm(a + 1, 0), palm(a + 2, 0), palm(b, 0), palm(b, 25), palm(b, 24), palm(a + 2, 24), palm(a + 1, 24), palm(a, 24)]
}

fn held() -> Vec<Held> {
    let mut out = vec![[0f32; 16]; PALM + P * ROUND];
    // Back, side or pad, by the way round.
    let of = |k: f32| -> [f32; 3] { let c = k.cos(); [c.max(0.).powi(2), 1. - c * c, (-c).max(0.).powi(2)] };
    let by = |w: [f32; 3], s: [f32; 3]| (0..3).map(|n| w[n] * s[n]).sum::<f32>();
    let mut digit = |v: usize, d: usize, l: &Loop, s: [f32; 3]| {
        let (n, t, _, next) = l;
        let w = by(*next, s);
        // Before a joint the bone is its own; past it the one before lets go.
        let (a, b, w) = if *n > 0 && *t < 0.4 { (n - 1, *n, w) } else if *n < 2 { (*n, n + 1, w) } else { (*n, *n, 0.) };
        out[v][1 + d * 3 + a] += 1. - w;
        out[v][1 + d * 3 + b] += w;
    };
    for i in 0..4 {
        for (j, l) in FINGER.iter().enumerate() { for k in 0..8 { digit(finger(i, j, k), i + 1, l, of(k as f32 * std::f32::consts::FRAC_PI_4)) } }
        digit(end(i), i + 1, &FINGER[F - 1], [1., 0., 0.]);
    }
    for (j, l) in THUMBS.iter().enumerate() { for k in 0..10 { digit(thumb(j, k), 0, l, of((k as f32 - 3.) * std::f32::consts::PI / 5.)) } }
    digit(PALM - 1, 0, &THUMBS[T - 1], [1., 0., 0.]);
    // The web goes with its finger at the back, and stays with the palm under it.
    for i in 0..4 { for k in 0..8 {
        let v = finger(i, 0, k);
        let own = [0.99, 0.93, 0.72, 0.82, 0.88, 0.82, 0.72, 0.93][k];
        out[v] = [0.; 16];
        out[v][0] = 1. - own;
        out[v][1 + (i + 1) * 3] = own;
    } }
    for (j, r) in ROWS.iter().enumerate() { for c in 0..ROUND {
        let v = palm(j, c);
        let (f, front) = match c { 0..12 => (c / 3, false), 12 => (3, false), 25 => (0, false), c => (3 - (c - 13) / 3, true) };
        // A knuckle is the end of the hand's own bone, and stands out when its finger goes down; the skin between two goes with them.
        let own = r.held * if front { 0.10 } else if c == 12 || c == 25 { 0.7 } else if c % 3 == 1 { 0.3 } else { 1. };
        out[v][0] = 1. - own;
        out[v][1 + (f + 1) * 3] = own;
    } }
    // The ball goes with the thumb's first bone, less the nearer it is to the hand's middle.
    for k in 0..10 {
        for (j, own) in [(0, [0.50, 0.52, 0.58, 0.60, 0.52, 0.45, 0.50, 0.62, 0.66, 0.58][k]), (1, [0.88, 0.88, 0.90, 0.92, 0.88, 0.84, 0.86, 0.90, 0.92, 0.90][k])] {
            let v = thumb(j, k);
            out[v] = [0.; 16];
            out[v][0] = 1. - own;
            out[v][1] = own;
        }
        let v = hole()[k];
        let own = [0.22, 0.12, 0.16, 0.20, 0.10, 0.12, 0.22, 0.42, 0.42, 0.26][k];
        out[v].iter_mut().for_each(|w| *w *= 1. - own);
        out[v][1] += own;
    }
    for (j, c, w) in [(2, 23, 0.10), (3, 23, 0.20), (4, 23, 0.20), (3, 22, 0.08), (4, 22, 0.08)] { let v = palm(j, c); out[v][0] -= w; out[v][1] += w }
    out
}

pub fn base() -> &'static Base {
    static BASE: OnceLock<Base> = OnceLock::new();
    crate::threads::once(&BASE, || {
        let n = PALM + P * ROUND;
        let nets = Nets::new(Net::new(faces(), vec![false; n]), LEVELS);
        let rim: Vec<[f32; 1]> = (0..n).map(|v| [f32::from(u8::from(v >= palm(P - 1, 0)))]).collect();
        Base { held: nets.smooth(&held()), rim: nets.smooth(&rim), nets }
    })
}

fn off(d: V3, n: V3) -> V3 { unit(sub(d, mul(n, dot(d, n)))) }

/// A place on an oval with a back, a pad and sides, `a` round from its back.
fn oval(a: f32, [back, pad, side]: [f32; 3], sq: f32) -> [f32; 2] {
    let (s, c) = a.sin_cos();
    let f = |x: f32| x.signum() * x.abs().powf(2. / sq);
    [f(s) * side, if c > 0. { f(c) * back } else { f(c) * pad }]
}

/// Where the skin goes through, a place for each of the cage's points.
pub fn hand(h: &Like) -> Vec<V3> {
    let mut out = vec![[0f32; 3]; PALM + P * ROUND];
    let up = [0., 0., 1.];
    // Each bone's own way, its back and its side.
    let frame = |p: &[V3; 4], n: usize, t: f32, back: V3| -> (V3, V3, V3, V3) {
        let way = |n: usize| unit(sub(p[n + 1], p[n]));
        let mut w = way(n);
        // Near a joint a loop stands halfway between its bones.
        if t > 0.85 && n < 2 { w = unit(lerp(w, way(n + 1), 0.5 * ease((t - 0.8) / 0.25))) }
        if t < 0.15 && n > 0 { w = unit(lerp(w, way(n - 1), 0.5 * ease((0.2 - t) / 0.25))) }
        let u = off(back, w);
        (add(p[n], mul(sub(p[n + 1], p[n]), t)), w, cross(u, w), u)
    };
    for i in 0..4 {
        let (p, q) = (&h.at[i + 1], h.thick[i + 1]);
        let l = len(sub(p[1], p[0]));
        for (j, (n, t, r, _)) in FINGER.iter().enumerate() {
            let joint = matches!(j, 3 | 4 | 7 | 8);
            let g = q * if joint { 1. + 0.045 * (h.bony - 0.6) } else { h.soft };
            let (at, w, s, u) = frame(p, *n, *t, up);
            for k in 0..8 {
                let [x, y] = oval(k as f32 * std::f32::consts::FRAC_PI_4, *r, 2.2);
                let mut v = add(at, add(mul(s, x * g), mul(u, y * g)));
                // The web's loop begins further back over the knuckle than under it.
                if j == 0 { v = add(v, mul(w, l * [-0.13, -0.08, 0.02, 0.03, 0.02, 0.03, 0.02, -0.08][k])) }
                out[finger(i, j, k)] = v;
            }
        }
        let (at, w, _, u) = frame(p, 2, 1., up);
        out[end(i)] = add(at, add(mul(w, -0.1), mul(u, -1.4 * q)));
    }
    // ---- back and palm
    for (j, r) in ROWS.iter().enumerate() {
        let s = ((ROWS[1].on - r.on) / (ROWS[1].on - 4.)).clamp(0., 1.);
        let (mid, wide) = ((r.little + r.thumb) / 2., (r.little - r.thumb) / 2.);
        // How high the hand is there, of what it is in its middle.
        let e = 2.6 - 0.45 * s;
        let bow = |y: f32| (1. - (((y - mid) / wide / h.slim).abs().min(1.)).powf(e)).powf(1. / e);
        let line = |i: usize| -> (V3, f32) {
            let p = h.at[i + 1][0];
            let w = [r.on, [-15.6, -5.2, 5.2, 15.6][i], 0.];
            // The knuckles' arc fades toward the wrist.
            ([r.on + (p[0] - 85.) * (1. - s), p[1] + (w[1] - p[1]) * s, p[2] * (1. - s)], [0.98, 1.0, 0.95, 0.86][i])
        };
        for c in 0..ROUND {
            let v = palm(j, c);
            let g = h.slim;
            out[v] = match c {
                12 => { let (l, _) = line(3); [l[0] - 1. + s, mid + (r.little - mid) * g, l[2] - 1.5 + 1.5 * s] }
                25 => { let (l, _) = line(0); [l[0] - 1. + s, mid + (r.thumb - mid) * g, l[2] - 1. + s - [0., 0., 0.5, 0., 0., 5., 2.5, 0.][j]] }
                _ => {
                    let front = c > 12;
                    let i = if front { 3 - (c - 13) / 3 } else { c / 3 };
                    let k = if front { 1. - ((c - 13) % 3) as f32 } else { (c % 3) as f32 - 1. };
                    let (l, t) = line(i);
                    let y = mid + (l[1] + k * r.apart * t - mid) * g;
                    let turn = (if front { 18.5 - c as f32 } else { c as f32 - 5.5 }) / 6.5 * std::f32::consts::FRAC_PI_2;
                    let y = y + (mid + wide * g * turn.sin() - y) * ease(1.25 * s);
                    // On the palm they end at the line round the thumb's ball, which is the thumb's.
                    let y = if front && LINE[j] < 0. {
                        let most = mid + wide * g * 0.93;
                        let a = (c - 13) as f32 / 11.;
                        lerp([y, 0., 0.], [most + (LINE[j] * g - most) * a, 0., 0.], ease(2. * a))[0]
                    } else { y };
                    let z = if front {
                        let hollow = 4.2 * (-((r.on - 48.) / 24.).powi(2) - ((y - 3.) / 13.).powi(2)).exp();
                        // The two mounds, and the pads under the knuckles.
                        let ball = 2.0 * (-((r.on - 34.) / 25.).powi(2) - ((y + 25. + 0.25 * (r.on - 33.)) / 15.).powi(2)).exp();
                        let heel = 5.2 * (-((r.on - 27.) / 28.).powi(2) - ((y - 24.) / 12.).powi(2)).exp();
                        -r.deep * g * bow(y) + hollow - ball - heel
                    } else {
                        let head = [1.0, 1.0, 0.45, 0.2, 0.15, 0.1, 0., 0.][j];
                        let cord = [0.5, 0.7, 1., 0.8, 0.45, 0.2, 0., 0.][j];
                        // Bone and cord stand up along each finger's line, and between two it sinks.
                        let line = if k == 0. { 3.7 * h.bony * head + 0.75 * h.bony * cord } else { -(1.6 * head + 0.2 * h.bony * cord) };
                        r.back * g * bow(y) + line
                    };
                    [l[0] - 1.5 * k.abs() * (1. - s), y, l[2] + z]
                }
            };
        }
    }
    // ---- the thumb, turned a quarter from them
    let p = &h.at[0];
    let q = h.thick[0] / 1.18;
    let hole = hole().map(|v| out[v]);
    for (j, (n, t, r, _)) in THUMBS.iter().enumerate() {
        let (at, _, s, u) = frame(p, *n, *t, h.nail);
        // The third point round lies on the nail's side; the first looks to the fingers.
        let turn = if dot(s, [1., 0., 0.]) > 0. { 1. } else { -1. };
        for k in 0..10 {
            let [x, y] = oval((3. - k as f32) * std::f32::consts::PI / 5., *r, 2.15);
            let v = add(at, add(mul(s, x * q * turn), mul(u, y * q)));
            out[thumb(j, k)] = v;
        }
    }
    // Where it leaves the hand it is half the hand's, and full over the ball.
    for k in 0..10 {
        let v = lerp(out[thumb(1, k)], hole[k], [0.56, 0.52, 0.46, 0.44, 0.42, 0.40, 0.42, 0.46, 0.50, 0.54][k]);
        out[thumb(0, k)] = add(v, mul(up, [0., 0.4, 0.8, 0.6, 0., -0.4, -1.8, -3.4, -3.4, -1.4][k]));
    }
    // Between thumb and first finger the skin is a sheet, that sags between the two.
    for (k, much, sag) in [(0, 1., 2.0), (1, 0.85, 1.2), (2, 0.35, 0.4), (9, 0.75, 0.6)] {
        for j in 0..3 {
            let t = [0.30, 0.56, 0.80][j];
            let v = sub(lerp(hole[k], out[thumb(3, k)], t), [4. * t * (1. - t) * sag, 0., 0.]);
            out[thumb(j, k)] = lerp(out[thumb(j, k)], v, much * [1., 0.95, 0.75][j]);
        }
    }
    let (at, w, _, u) = frame(p, 2, 1., h.nail);
    out[PALM - 1] = add(at, add(mul(w, -0.1), mul(u, -1.6 * q)));
    out
}

impl Nail {
    /// How wide it is at `u` of its length, of its widest: round at its root, nearly straight at its edge.
    fn half(u: f32) -> f32 {
        if u < 0. { (1. - (-u).min(1.).powf(2.4)).powf(1. / 2.8) } else { (1. - (0.90 * u.min(1.)).powf(4.5)).powf(1. / 3.2) }
    }

    /// The skin about it: sunk where the plate lies, and up in a fold round its root and sides. `n`: how the skin faces there.
    pub fn press(&self, p: V3, n: V3) -> V3 {
        let d = sub(p, self.at);
        let (u, w) = (dot(d, self.way) / self.long, dot(d, cross(self.up, self.way)) / self.wide);
        let face = ease((dot(n, self.up) - 0.25) / 0.35);
        if face == 0. || u.abs() > 1.6 || w.abs() > 1.7 { return p }
        let q = if u < 0. { (u.abs().powf(2.4) + w.abs().powf(2.8)).powf(1. / 2.6) } else { ((0.92 * u).powf(4.5) + w.abs().powf(3.2)).powf(1. / 3.6) };
        let mm = self.long / 6.;
        let fold = 0.42 * (-((q - 1.28) / 0.17).powi(2)).exp() * ease((0.95 - u) / 0.4);
        add(p, mul(self.up, mm * face * (fold - 0.42 * ease((1.20 - q) / 0.20))))
    }
}

/// Points, how each faces, and triangles.
pub type Plate = (Vec<V3>, Vec<V3>, Vec<[u32; 3]>);

/// A nail's plate, closed: its points, how each faces, and its triangles. It lies along the skin with its root and sides
/// under it, goes straight on where the finger's end falls away, and stands off that with an edge. `deep`: how far under
/// a place, looked at from out of the nail, the skin is.
pub fn plate(b: &Nail, deep: &dyn Fn(V3, V3) -> Option<f32>) -> Option<Plate> {
    const ALONG: [f32; 6] = [-0.97, -0.76, -0.25, 0.35, 0.82, 1.];
    const C: usize = 5;
    let side = cross(b.up, b.way);
    let mm = b.long / 6.;
    let high = 0.8 * b.wide;
    let skin = |u: f32, w: f32| deep(add(b.at, add(mul(b.up, high * 3.), add(mul(b.way, u * b.long), mul(side, w * b.wide)))), mul(b.up, -1.)).map(|d| high * 3. - d);
    // Straight lines along its middle and its sides, by where the skin is under its first two thirds.
    let line = |w: f32| -> Option<[f32; 2]> {
        let at = |u: f32| Some((skin(u, w)? + skin(u, -w)?) / 2.);
        let (a, c) = (at(-0.55)?, at(0.35)?);
        Some([a + (c - a) * 0.55 / 0.9, (c - a) / 0.9])
    };
    let (mid, rim) = (line(0.)?, line(0.90)?);
    // Its outline is the one it is painted with.
    let place = |u: f32, w: f32, low: f32| -> V3 {
        let w = w * Nail::half(u);
        let on = |l: [f32; 2]| l[0] + l[1] * u;
        let top = on(mid) + 0.42 * mm - 0.30 * mm * u * u;
        let out = u - 0.16 * w * w * ease(2. * u);
        let z = top + (on(rim) - (0.05 + 0.75 * ease((u - 0.25) / 0.75)) * mm - top) * w * w - 0.75 * mm * ease((-0.70 - u) / 0.30) - low;
        add(b.at, add(mul(b.up, z), add(mul(b.way, out * b.long), mul(side, w * b.wide))))
    };
    let across = |c: usize| c as f32 / 2. - 1.;
    let r = ALONG.len();
    let mut at: Vec<V3> = (0..r * C).map(|i| place(ALONG[i / C], across(i % C), 0.)).collect();
    let mut tris: Vec<[u32; 3]> = Vec::new();
    let mut quad = |a: usize, b: usize, c: usize, d: usize| tris.extend([[a, b, c], [a, c, d]].map(|t| t.map(|v| v as u32)));
    for i in 0..r - 1 { for c in 0..C - 1 { quad(i * C + c, (i + 1) * C + c, (i + 1) * C + c + 1, i * C + c + 1) } }
    let mut up = super::cage::normals(&at, &tris);
    // Its edge down, and back under it: points of their own, so that light breaks on the edge.
    let front = at.len();
    for low in [0., 0.55 * mm] { at.extend((0..C).map(|c| place(1., across(c), low))) }
    let mut quad = |a: usize, b: usize, c: usize, d: usize| tris.extend([[a, b, c], [a, c, d]].map(|t| t.map(|v| v as u32)));
    for c in 0..C - 1 { quad(front + c, front + C + c, front + C + c + 1, front + c + 1) }
    let under = at.len();
    at.extend((0..r - 1).flat_map(|i| [0, C - 1].map(|c| i * C + c)).map(|v| at[v]).collect::<Vec<_>>());
    let sides = |i: usize| (under + 2 * i, under + 2 * i + 1);
    for i in 0..r - 2 { let ((a, b), (c, d)) = (sides(i), sides(i + 1)); quad(a, b, d, c) }
    let (a, z) = sides(r - 2);
    quad(a, z, front + 2 * C - 1, front + C);
    let mut one = |a: usize, b: usize, c: usize| tris.push([a, b, c].map(|v| v as u32));
    for c in 1..C - 2 { one(front + C, front + C + c + 1, front + C + c) }
    one(front + C, front + 2 * C - 1, front + 2 * C - 2);
    // Its corners, and its root.
    one(a, front + C, front); one(z, front + C - 1, front + 2 * C - 1);
    let (a, z) = sides(0);
    for c in 1..C - 1 { one(a, c, if c + 1 == C - 1 { z } else { c + 1 }) }
    up.resize(at.len(), [0.; 3]);
    let ahead = unit(sub(b.way, mul(b.up, 0.2)));
    (front..under).for_each(|v| up[v] = ahead);
    (under..at.len()).for_each(|v| up[v] = mul(b.up, -1.));
    Some((at, up, tris))
}
