//! A helmet as an armourer builds one: a skull with a comb, a visor on its pivots with sights and breaths, a
//! bevor, each plate over or under the next with a gap between them. The form is drawn as an outline from the
//! front and from the side and fitted to the head that wears it; each plate is a patch laid over that form.

use super::sheet::{round, slot, steps, At, Head, Sheet};
use crate::rig::harness::Frame;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::Mesh;

pub const KINDS: &[&str] = &["armet", "sallet", "bascinet", "barbute", "great"];

/// How large a head is and where: its middle at the height of its eyes, and how far from there it goes.
#[derive(Debug, Clone, Copy)]
pub struct Skull { pub at: V3, pub up: f32, pub down: f32, pub fore: f32, pub back: f32, pub side: f32 }

impl Skull {
    /// Measured by the points of it, from the crown down to the chin; `neck` is where its bone begins.
    pub fn of(pts: &[V3], neck: V3) -> Result<Skull, String> {
        let top = pts.iter().fold(f32::MIN, |a, p| a.max(p[2]));
        let on: Vec<V3> = pts.iter().copied().filter(|p| p[2] > neck[2] + (top - neck[2]) * 0.25).collect();
        if on.len() < 40 { return Err("a helmet needs a head: skin that hangs on the bone `head`".into()) }
        let y = |f: fn(f32, f32) -> f32, i: f32, l: &dyn Fn(&V3) -> bool| on.iter().filter(|p| l(p)).fold(i, |a, p| f(a, p[1]));
        // The brow, not the nose, is how far forward it is.
        let brow = |p: &V3| p[2] > neck[2] + (top - neck[2]) * 0.66;
        let (fore, back) = (y(f32::min, f32::MAX, &brow), y(f32::max, f32::MIN, &brow));
        let side = on.iter().fold(0f32, |a, p| a.max((p[0] - neck[0]).abs()));
        let mid = (fore + back) / 2.;
        // The chin: the lowest of what is well forward.
        let chin = pts.iter().filter(|p| p[1] < fore + (back - fore) * 0.22 && (p[0] - neck[0]).abs() < side * 0.35).fold(top, |a, p| a.min(p[2]));
        let tall = (top - chin).clamp((back - fore) * 0.8, (back - fore) * 1.6);
        let at = [neck[0], mid, top - tall * 0.5];
        Ok(Skull { at, up: tall * 0.5, down: tall * 0.5, fore: mid - fore, back: back - mid, side })
    }
}

/// The form of a kind: how far it stands off the head, how pointed its crown is, and how it narrows downward,
/// each a share of what it is at the eyes: at the sides, in front and behind, evenly from the eyes to the throat.
struct Form { pad: [f32; 4], crown: f32, lean: f32, wide: &'static [f32], fore: &'static [f32], back: &'static [f32] }

/// One plate of it: where its middle line runs and where its left side does, from its upper edge down, in degrees
/// round from the front and up from level; over the crown goes on past 90.
struct Patch {
    name: &'static str,
    mid: &'static [f32],
    side: &'static [[f32; 2]],
    /// Where the line half way between the two runs, when that is not the shortest way.
    via: &'static [[f32; 2]],
    /// Over the form by so much, metres.
    over: f32,
    comb: f32,
    /// How far its middle comes forward, by how far down it is, and how sharp the ridge there is.
    snout: &'static [f32],
    ridge: f32,
    /// Its ends turned out.
    flare: [f32; 2],
    /// Where its sights are, down it; breaths below them.
    sight: f32,
    breaths: bool,
    pivot: bool,
}

const NONE: Patch = Patch { name: "", mid: &[], side: &[], via: &[], over: 0., comb: 0., snout: &[], ridge: 1., flare: [0.; 2], sight: 0., breaths: false, pivot: false };

fn kind(name: &str) -> Option<(Form, Vec<Patch>)> {
    Some(match name {
        "armet" => (
            Form { pad: [0.017, 0.019, 0.019, 0.014], crown: 2.2, lean: 0.006, wide: &[1., 1., 0.96, 0.88, 0.8, 0.77], fore: &[1., 1.02, 1.02, 0.97, 0.86, 0.8], back: &[1., 0.99, 0.93, 0.82, 0.72, 0.7] },
            vec![
                Patch { name: "", mid: &[26., 90., 150., 198., 227.], side: &[[70., 14.], [84., -6.], [96., -26.], [112., -44.], [124., -50.]], comb: 0.017, flare: [0., 0.007], ..NONE },
                Patch { name: "bevor", mid: &[-14., -34., -51.], side: &[[112., -4.], [114., -28.], [118., -50.]], over: 0.0045, snout: &[0.012, 0.016, 0.006], ridge: 1.3, flare: [0., 0.012], ..NONE },
                Patch { name: "visor", mid: &[34., 13., -8., -26.], side: &[[97., 13.], [100., 8.], [100., 2.], [97., -4.]], over: 0.010, snout: &[0.003, 0.012, 0.056, 0.026], ridge: 1.35, sight: 0.44, breaths: true, pivot: true, ..NONE },
            ],
        ),
        "bascinet" => (
            Form { pad: [0.046, 0.018, 0.020, 0.013], crown: 1.62, lean: 0.022, wide: &[1., 1., 0.97, 0.9, 0.84, 0.82], fore: &[1., 1., 1., 0.95, 0.88, 0.84], back: &[1., 1., 0.96, 0.88, 0.8, 0.78] },
            vec![
                Patch { name: "", mid: &[24., 90., 150., 198., 228.], side: &[[50., 13.], [55., -8.], [58., -30.], [70., -48.], [116., -53.]], comb: 0.005, flare: [0., 0.004], ..NONE },
                Patch { name: "visor", mid: &[33., 8., -14., -34., -50.], side: &[[88., 15.], [90., 7.], [88., -6.], [80., -22.], [66., -42.]], over: 0.0055, snout: &[0.004, 0.022, 0.066, 0.036, 0.008], ridge: 1.25, sight: 0.32, breaths: true, pivot: true, ..NONE },
            ],
        ),
        "sallet" => (
            Form { pad: [0.018, 0.021, 0.020, 0.016], crown: 2.15, lean: 0.004, wide: &[1., 1.02, 1.03, 1.02, 1., 1.], fore: &[1., 1.02, 1.02, 1., 0.98, 0.95], back: &[1., 1.03, 1.12, 1.28, 1.5, 1.7] },
            vec![
                Patch { name: "", mid: &[25., 90., 150., 188., 212.], side: &[[62., 16.], [72., -8.], [92., -22.], [118., -29.], [146., -33.]], comb: 0.011, flare: [0., 0.012], ..NONE },
                Patch { name: "visor", mid: &[36., 9., -13.], side: &[[98., 16.], [102., 4.], [98., -10.]], over: 0.0055, snout: &[0.003, 0.010, 0.014], ridge: 1.3, sight: 0.56, pivot: true, flare: [0., 0.004], ..NONE },
            ],
        ),
        "barbute" => (
            Form { pad: [0.018, 0.017, 0.019, 0.013], crown: 2.1, lean: 0.004, wide: &[1., 1., 0.98, 0.94, 0.92, 0.95], fore: &[1., 1.02, 1.04, 1.02, 0.98, 0.96], back: &[1., 0.99, 0.94, 0.86, 0.82, 0.86] },
            vec![Patch { name: "", mid: &[9., 45., 90., 145., 195., 230.], via: &[[18., 8.], [52., 26.], [84., 20.], [92., -4.], [97., -30.], [104., -54.]], side: &[[34., 5.], [32., -6.], [13., -15.], [10., -29.], [11., -43.], [17., -55.]], comb: 0.009, flare: [0., 0.008], ..NONE }],
        ),
        "great" => (
            Form { pad: [0.024, 0.024, 0.022, 0.017], crown: 5., lean: 0., wide: &[1., 1.02, 1.03, 1.02, 1., 0.99], fore: &[1., 1.03, 1.05, 1.05, 1.03, 1.], back: &[1., 1.01, 1.01, 1., 0.98, 0.96] },
            vec![
                Patch { name: "", mid: &[50., 90., 130.], via: &[[34., 50.], [90., 72.], [146., 50.]], side: &[[68., 50.], [90., 50.], [112., 50.]], over: 0.003, ..NONE },
                Patch { name: "back", mid: &[127., 155., 180., 205., 227.], via: &[[134., 53.], [134., 26.], [134., 0.], [134., -28.], [134., -53.]], side: &[[88., 53.], [88., 26.], [88., 0.], [88., -28.], [88., -53.]], ..NONE },
                Patch { name: "front", mid: &[53., 27., 2., -26., -55.], side: &[[95., 53.], [95., 26.], [95., 0.], [95., -28.], [95., -53.]], over: 0.0035, snout: &[0., 0.004, 0.010, 0.012, 0.006], ridge: 1.1, sight: 0.5, breaths: true, ..NONE },
            ],
        ),
        _ => return None,
    })
}

/// The names of the plates a kind has, in the order they go on: its skull has none.
pub fn plates(k: &str) -> Vec<&'static str> { kind(k).map_or(Vec::new(), |k| k.1.iter().map(|p| p.name).collect()) }

/// Whether a kind's plate turns on pivots.
pub fn turns(k: &str, plate: &str) -> bool { kind(k).is_some_and(|k| k.1.iter().any(|p| p.name == plate && p.pivot)) }

/// The way a place round from the front (to the left) and up from level looks, degrees.
fn way(a: f32, e: f32) -> V3 {
    let ((sa, ca), (se, ce)) = (a.to_radians().sin_cos(), e.to_radians().sin_cos());
    [sa * ce, -ca * ce, se]
}

/// A place along a line of ways, evenly from its first to its last, with no corners.
fn along(l: &[V3], v: f32) -> V3 {
    let x = v.clamp(0., 1.) * (l.len() - 1) as f32;
    let i = (x as usize).min(l.len() - 2);
    let at = |k: i32| l[(i as i32 + k).clamp(0, l.len() as i32 - 1) as usize];
    let (t, a, b, c, d) = (x - i as f32, at(-1), at(0), at(1), at(2));
    unit(std::array::from_fn(|k| b[k] + 0.5 * t * (c[k] - a[k] + t * (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k] + t * (3. * (b[k] - c[k]) + d[k] - a[k])))))
}

/// The same for numbers.
fn read(l: &[f32], v: f32) -> f32 {
    if l.len() < 2 { return l.first().copied().unwrap_or(0.) }
    let x = v.clamp(0., 1.) * (l.len() - 1) as f32;
    let i = (x as usize).min(l.len() - 2);
    let at = |k: i32| l[(i as i32 + k).clamp(0, l.len() as i32 - 1) as usize];
    let (t, a, b, c, d) = (x - i as f32, at(-1), at(0), at(1), at(2));
    (b + 0.5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a)))).clamp(b.min(c), b.max(c))
}

fn level(l: &[f32], v: f32) -> f32 { read(l, v) }

fn slerp(a: V3, b: V3, t: f32) -> V3 {
    let w = dot(a, b).clamp(-1., 1.).acos();
    if w < 1e-3 { return unit(lerp(a, b, t)) }
    let s = w.sin();
    unit(add(mul(a, ((1. - t) * w).sin() / s), mul(b, (t * w).sin() / s)))
}

fn ease(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

impl Form {
    /// How far from the middle of the head the form is that way, metres.
    fn far(&self, h: &Skull, d: V3) -> f32 {
        let [top, fore, back, side] = [h.up + self.pad[0], h.fore + self.pad[1], h.back + self.pad[2], h.side + self.pad[3]];
        let inside = |r: f32| -> bool {
            let p = mul(d, r);
            let (w, f, b) = if p[2] >= 0. {
                let k = (1. - (p[2] / top).min(1.).powf(self.crown)).max(0.).powf(1. / self.crown.max(2.));
                (k, k, k)
            } else {
                let v = (-p[2] / (h.down * 1.45)).min(1.);
                (read(self.wide, v), read(self.fore, v), read(self.back, v))
            };
            // Its crown may stand farther back than its middle.
            let y = p[1] - self.lean * (p[2] / top).clamp(0., 1.);
            let q = if y < 0. { y / (fore * f).max(1e-5) } else { y / (back * b).max(1e-5) };
            (p[2] < top) && (p[0] / (side * w).max(1e-5)).powi(2) + q * q < 1.
        };
        let (mut lo, mut hi) = (0.01, 0.6);
        for _ in 0..26 { let m = (lo + hi) / 2.; if inside(m) { lo = m } else { hi = m } }
        lo
    }
}

/// What a helmet is asked for.
pub struct Ask<'a> {
    pub kind: &'a str,
    /// Which of its plates: "" is the skull.
    pub plate: &'a str,
    /// How far its visor stands open, degrees.
    pub open: f32,
    pub thick: f32,
    pub roll: f32,
    pub roped: f32,
    pub border: f32,
    pub step: f32,
    pub rivets: u32,
    pub head: Head,
    pub fine: f32,
    pub mat: u32,
    pub trim: u32,
    /// Whether a game's make of it is wanted too.
    pub few: bool,
}

pub struct Made { pub mesh: Mesh, pub light: Option<Mesh>, pub outer: Vec<[V3; 3]>, pub rim: Vec<V3>, pub frame: Frame }

/// Makes one plate of a helmet.
pub fn make(a: &Ask, h: &Skull) -> Result<Made, String> {
    let Some((form, all)) = kind(a.kind) else { return Err(format!("no kind of helmet named {:?}: {}", a.kind, KINDS.join(", "))) };
    let Some(p) = all.iter().find(|p| p.name == a.plate) else { return Err(format!("a {} has no {}", a.kind, a.plate)) };
    let k = h.side / 0.078;
    let mid: Vec<V3> = p.mid.iter().map(|x| way(0., *x)).collect();
    let side: Vec<V3> = p.side.iter().map(|x| way(x[0], x[1])).collect();
    let via: Vec<V3> = p.via.iter().map(|x| way(x[0], x[1])).collect();
    let over_top = p.mid.iter().any(|x| *x > 80.);
    // A visor that opens goes up over the brow: as much farther out as it needs to pass.
    let pivot = p.pivot.then(|| { let d = along(&side, 0.5); let q = mul(d, form.far(h, d)); [q[0], q[1], q[2]] });
    let place = |s: f32, v: f32, over: f32| -> V3 {
        // Round it at a level, unless it goes over the crown.
        let d = if !via.is_empty() { along(&[along(&mid, v), along(&via, v), along(&side, v)], s.abs()) } else if over_top { slerp(along(&mid, v), along(&side, v), s.abs()) } else { let (e, [a, z]) = (level(p.mid, v), [0, 1].map(|c| level(&p.side.iter().map(|x| x[c]).collect::<Vec<_>>(), v))); way(a * s.abs(), e + (z - e) * s.abs().powf(1.6)) };
        let d = [d[0] * s.signum(), d[1], d[2]];
        let mut r = form.far(h, d) + over;
        // Forward in the middle, to a ridge.
        let round = (d[0].atan2(-d[1])).abs() / std::f32::consts::FRAC_PI_2;
        r += read(p.snout, v) * k * (1. - round).max(0.).powf(p.ridge);
        if p.comb > 0. {
            let x = (d[0] * r).abs();
            let on = ease((v - 0.07) / 0.28) * ease((1. - v) / 0.3);
            r += p.comb * k * on * (0.62 * (1. - (x / (0.0062 * k)).powi(2)).max(0.).powf(0.8) + 0.38 * (1. - x / (0.024 * k)).max(0.).powi(2));
        }
        mul(d, r)
    };
    let mut lift = 0.;
    if let Some(q) = pivot {
        // Turned all the way up it has to pass over what it lies on.
        let under = all.iter().find(|x| x.name.is_empty());
        for _ in 0..6 {
            let mut least = f32::MAX;
            for i in 0..=8 { for j in 0..=3 {
                let e = place(i as f32 / 8. * 0.8, j as f32 / 12., p.over * k + lift);
                for turn in [12f32, 25., 38., 50.] {
                    let (s, c) = turn.to_radians().sin_cos();
                    let (y, z) = (e[1] - q[1], e[2] - q[2]);
                    // Up and back: the front (-y) goes up.
                    let g = [e[0], q[1] + y * c + z * s, q[2] - y * s + z * c];
                    let comb = under.map_or(0., |u| if g[0].abs() < 0.008 * k { u.comb * k } else { u.comb * k * 0.38 * (1. - g[0].abs() / (0.024 * k)).max(0.).powi(2) });
                    least = least.min(len(g) - form.far(h, unit(g)) - comb * ease((g[2] / len(g) - 0.45) * 4.));
                }
            } }
            if least >= a.thick + 0.0015 || lift > 0.02 * k { break }
            lift += (a.thick + 0.002 - least).clamp(0.001, 0.008);
        }
    }
    let over = p.over * k;
    // Up at the brow and not at the pivots, where it lies on.
    let base = |s: f32, v: f32| place(s, v, over + lift * (1. - ease(v * 1.6)) * (1. - ease(s.abs() * 1.15)));
    let far = |l: Vec<V3>| l.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
    let half = far((0..=24).map(|i| base(i as f32 / 24., 0.4)).collect());
    let tall = far((0..=24).map(|i| base(0.15, i as f32 / 24.)).collect());
    let (band, slope) = (a.border, 0.0016);
    let sight = p.sight;
    let shape = |s: f32, v: f32, plain: bool| -> (V3, f32) {
        // A border keeps its breadth as the plate narrows.
        let q = base(s, v);
        let d = unit(q);
        let mut r = len(q) + a.thick;
        let here = far((0..=4).map(|i| base(s, i as f32 / 4.)).collect());
        let wide = half;
        let edge = (v * here).min((1. - v) * here).min((1. - s.abs()) * wide);
        if band > 0. && !p.pivot && !plain { r -= a.step * (1. - ease((edge - band) / slope)) }
        r += p.flare[0] * k * (1. - v / 0.12).max(0.).powi(2) + p.flare[1] * k * ((v - 0.86) / 0.14).max(0.).powi(2);
        if sight > 0. && a.kind != "great" {
            // What is below the sight stands out over what is above it, with a lip along each.
            let y = (v - sight) * here;
            let on = ease((1. - s.abs()) * 2.4);
            r += on * (0.0045 * k * ease(y / 0.004 + 0.5) + 0.0022 * k * ((-((y - 0.0085) / 0.0032).powi(2)).exp() + (-((y + 0.0085) / 0.0032).powi(2)).exp()));
        }
        (add(h.at, mul(d, r)), v)
    };
    let surface = |s: f32, v: f32| shape(s, v, false);
    let fine = a.fine;
    let mut marks_v: Vec<f32> = Vec::new();
    let mut marks_s: Vec<f32> = Vec::new();
    if band > 0. && !p.pivot { for x in [band, band + slope * 0.5, band + slope] { marks_v.extend([x, tall - x]); marks_s.push(half - x) } }
    if p.comb > 0. { marks_s.extend([0.0012, 0.0028, 0.0045, 0.0062, 0.0085, 0.013, 0.019].map(|x| x * k)) }
    if !p.snout.is_empty() { marks_s.extend([0.003, 0.008].map(|x| x * k)) }
    if sight > 0. && a.kind != "great" { marks_v.extend([-0.014, -0.0105, -0.0085, -0.0065, -0.004, 0.004, 0.0065, 0.0085, 0.0105, 0.014].map(|x| sight * tall + x)) }
    // ---- what it sees and breathes through
    let mut holes: Vec<Vec<At>> = Vec::new();
    if sight > 0. {
        let (a0, a1, high) = (0.012 * k / half, (0.070 * k / half).min(0.72), 0.0044 * k / tall);
        for side in [-1f32, 1.] { holes.push(slot([a0 * side + 0.004 * k / half * side, sight], [a1 * side, sight], high * tall / half, high, 8)) }
    }
    if p.breaths {
        let r = 0.0030 * k;
        let (from, rows, per) = if a.kind == "great" { (0.62, 5, 5) } else { (sight + (1. - sight) * 0.3, 4, 6) };
        for side in [-1f32, 1.] { for j in 0..rows { for i in 0..per - j % 2 {
            let x = (0.016 + 0.0104 * (i as f32 + 0.5 * (j % 2) as f32)) * k / half;
            let y = from + j as f32 * 0.0096 * k / tall;
            if y > 1. - 0.014 * k / tall { continue }
            holes.push(round([x * side, y], r / half, r / tall, 16));
            // Each has cells of its own, and what is between two stays whole.
            marks_s.extend([x * half - r - 0.0014, x * half + r + 0.0014]);
            marks_v.extend([y * tall - r - 0.0014, y * tall + r + 0.0014]);
        } } }
    }
    let v = steps(tall, fine, &marks_v);
    let to = steps(half, fine, &marks_s);
    let s: Vec<f32> = to.iter().rev().map(|x| -x).chain(to.iter().skip(1).copied()).collect();
    let mut rivets = Vec::new();
    if p.pivot { for x in [-1f32, 1.] { rivets.push(([x * (1. - 0.011 * k / half), 0.5], 0.0062 * k, Head::Rose)) } }
    if a.rivets > 0 && !p.pivot {
        let inset = if band > 0. { band * 0.5 } else { a.roll + 0.004 };
        for i in 0..a.rivets {
            let x = if a.rivets > 1 { i as f32 / (a.rivets - 1) as f32 * 2. - 1. } else { 0. };
            rivets.push(([x * (1. - inset * 1.5 / half), 1. - inset / tall], 0.0028 * k, a.head));
        }
    }
    let mut strip = 0.;
    let mut rim = Vec::new();
    // A skull is worked from behind, its right hand at our left: which way is out is by where the head is.
    let inward = {
        let (p, x, y) = (surface(0.3, 0.5).0, surface(0.32, 0.5).0, surface(0.3, 0.52).0);
        dot(cross(sub(y, p), sub(x, p)), sub(p, h.at)) < 0.
    };
    let sheet = Sheet {
        surface: &surface, across: s, down: v, holes, ball: None, two: false, turn: inward, pole: false, ends: [true, true], lap: 0., thick: a.thick, roll: a.roll, inner: a.roll, roped: a.roped, number: 1., mat: a.mat, trim: a.trim, edge: a.trim, rivets, plain: false, shown: !a.few, ways: Vec::new(),
    };
    let mut made = sheet.work(&mut strip, &mut rim)?;
    let bare = |s: f32, v: f32| shape(s, v, true);
    // What is a hair to a plate is a corner to a hole of three millimetres.
    let mut light = if a.few { Some({ let off = super::light::off(half * 2., tall) * if p.breaths { 0.16 } else { 0.7 }; super::light::sheet(&sheet.light(&bare, off).work(&mut 0., &mut Vec::new())?.mesh, off, a.thick, None) }) } else { None };
    let hinge = pivot.map(|q| [add(h.at, [q[0], q[1], q[2]]), add(h.at, [-q[0], q[1], q[2]])]);
    if let Some([a0, _]) = hinge.filter(|_| a.open != 0.) {
        let (s, c) = a.open.to_radians().sin_cos();
        let to = |p: V3| { let (y, z) = (p[1] - a0[1], p[2] - a0[2]); [p[0], a0[1] + y * c + z * s, a0[2] - y * s + z * c] };
        made.mesh.positions = std::sync::Arc::new(made.mesh.positions.iter().map(|p| to(*p)).collect());
        if let Some(l) = &mut light {
            l.positions = std::sync::Arc::new(l.positions.iter().map(|p| to(*p)).collect());
            if let Some(w) = l.v3s("normal").map(|w| w.iter().map(|n| [n[0], n[1] * c + n[2] * s, n[2] * c - n[1] * s]).collect()) { l.set_layer("normal", relay_mesh::Domain::Point, relay_mesh::Data::V3(std::sync::Arc::new(w))) }
        }
        made.outer.iter_mut().for_each(|t| *t = t.map(to));
        rim.iter_mut().for_each(|p| *p = to(*p));
    }
    let ends = hinge.unwrap_or([surface(-1., 0.5).0, surface(1., 0.5).0]);
    let frame = Frame { top: ends, sides: ends, low: surface(0., 1.).0, inner: Vec::new(), rows: Vec::new(), over: Vec::new(), under: Vec::new(), off: 0., skin: Vec::new() };
    Ok(Made { mesh: made.mesh, light, outer: made.outer, rim, frame })
}
