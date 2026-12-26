//! Works of small parts that a recipe names in one word and that fit one another as they are made: a lamp's burner with the knob
//! that turns its wick, the guard of bars round its glass, the type bars of a typewriter, a turned column with its blocks.

use super::fit::{self, Way};
use super::loft::{curve, Edge, Skin};
use relay_mesh::math::{add, cross, mul, unit, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

pub const COLUMNS: &[&str] = &["round", "vase", "twist", "fluted"];

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Works {
    /// `r` of its cup, `flame` how high that burns over the wick (0: it is out), `knob` metres from its middle to the knob.
    Burner { r: f64, flame: f64, knob: f64 },
    /// `r` at its widest, `foot` and `top` the radii of its two hoops, `wire` a bar's radius.
    Cage { r: f64, high: f64, bars: u32, rings: u32, foot: f64, top: f64, wire: f64 },
    /// `r` from the middle to the type, `many` bars.
    Typebars { r: f64, many: u32 },
    Column { kind: String, r: f64, high: f64 },
    /// `wide` from bracket to bracket, `broad` across the leather where the hand has it, `high` from the wall to its middle.
    Grip { wide: f64, broad: f64, high: f64 },
}

/// About `up`, from `at`, with a round no eye finds a corner in.
fn lathe(m: &mut Skin, at: V3, up: V3, prof: &[[f32; 2]]) {
    let most = prof.iter().fold(0f32, |a, p| a.max(p[0]));
    m.turned(at, up, if up[0].abs() < 0.9 { [1., 0., 0.] } else { [0., 1., 0.] }, prof, fit::steps(most), 1., Edge::Plain);
}

/// A band with fine teeth round it, from `a` to `b` along `up`: a thumb turns it.
fn knurled(m: &mut Skin, at: V3, up: V3, r: f32, a: f32, b: f32) {
    let x = unit(cross(up, if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
    let y = cross(up, x);
    let teeth = ((TAU * r / 0.0011) as usize).clamp(18, 72);
    let ring = |k: f32, z: f32| -> Vec<V3> { (0..teeth * 4).map(|i| { let (s, c) = (i as f32 / (teeth * 4) as f32 * TAU).sin_cos(); let r = k * (r - [0f32, 0.3, 1., 0.3][i % 4] * (r * 0.055).min(0.0005)); add(at, add(mul(up, z), add(mul(x, c * r), mul(y, s * r)))) }).collect() };
    let e = (b - a) * 0.12;
    m.rings(&[ring(0.93, a), ring(1., a + e), ring(1., b - e), ring(0.93, b)], true, false, Edge::Plain);
}

/// A flat bar with its long side on edge, thickest at neither end.
fn flat_bar(m: &mut Skin, line: &[V3], side: V3, wide: impl Fn(f32) -> f32, thick: f32) { m.band(line, &vec![side; line.len()], wide, thick, true) }

/// A rectangle with round corners, of as many points however small they are.
fn block(w: f32, h: f32, r: f32) -> Vec<[f32; 2]> {
    [(1., 1., 0f32), (-1., 1., 1.), (-1., -1., 2.), (1., -1., 3.)].iter().flat_map(|(x, y, q)| (0..=6).map(move |i| { let (s, c) = ((q + i as f32 / 6.) * PI / 2.).sin_cos(); [x * (w / 2. - r) + c * r, y * (h / 2. - r) + s * r] })).collect()
}

impl Works {
    pub fn mats(&self) -> &'static [&'static str] {
        match self {
            Works::Burner { .. } => &["Brass", "Wick", "Flame"],
            Works::Cage { .. } => &["Brass"],
            Works::Typebars { .. } => &["Steel", "Bright", "Felt"],
            Works::Column { .. } => &["Wood"],
            Works::Grip { .. } => &["Steel", "Leather", "Thread"],
        }
    }

    pub fn has(&self, mat: &str) -> bool { !matches!((self, mat), (Works::Burner { flame, .. }, "Flame") if *flame <= 0.) }

    pub fn parts(&self) -> Vec<Skin> {
        match self {
            Works::Burner { r, flame, knob } => burner(*r as f32, *flame as f32, *knob as f32),
            Works::Cage { r, high, bars, rings, foot, top, wire } => vec![cage(*r as f32, *high as f32, *bars, *rings, *foot as f32, *top as f32, *wire as f32)],
            Works::Typebars { r, many } => typebars(*r as f32, *many as usize),
            Works::Grip { wide, broad, high } => grip(*wide as f32, *broad as f32, *high as f32),
            Works::Column { kind, r, high } => vec![column(kind, *r as f32, *high as f32)],
        }
    }
}

/// It stands on a tank at z = 0: a screwed collar, the cup with its air holes, the dome with the slot, the wick a finger's breadth out of
/// it; the rod that turns the wick comes out to -Y through a gland that fits it, a small knob on its end.
fn burner(r: f32, flame: f32, knob: f32) -> Vec<Skin> {
    let (mut brass, mut wick, mut fire): (Skin, Skin, Skin) = Default::default();
    let up = [0., 0., 1.];
    let p = |l: &[[f32; 2]]| -> Vec<[f32; 2]> { l.iter().map(|q| [q[0] * r, q[1] * r]).collect() };
    // The collar soldered on the tank, its ring of teeth, the neck.
    lathe(&mut brass, [0.; 3], up, &p(&[[0.92, -0.04], [0.92, 0.03], [0.86, 0.07], [0.78, 0.08], [0.78, 0.12]]));
    knurled(&mut brass, [0.; 3], up, r * 0.80, r * 0.10, r * 0.24);
    lathe(&mut brass, [0.; 3], up, &p(&[[0.70, 0.20], [0.70, 0.52], [0.74, 0.56], [0.90, 0.60], [0.985, 0.64], [1.0, 0.67], [0.985, 0.70], [0.93, 0.71], [0.93, 0.86], [0.96, 0.88], [0.96, 0.91], [0.90, 0.93], [0.80, 1.02], [0.64, 1.12], [0.46, 1.19], [0.34, 1.21], [0.30, 1.20]]));
    // Air comes in through a row of holes, each with a drawn lip.
    let n = 20;
    for i in 0..n {
        let (s, c) = (i as f32 / n as f32 * TAU).sin_cos();
        let o = [c, s, 0.];
        lathe(&mut brass, add(mul(o, r * 0.925), [0., 0., r * 0.785]), o, &p(&[[0.045, 0.], [0.045, 0.016], [0.036, 0.020], [0.028, 0.012], [0.020, -0.004], [0., -0.006]]));
    }
    // The flat tube the wick comes up in, and the wick: woven, its corners cut, charred at its end.
    let tube = |w: f32, d: f32, z0: f32, z1: f32| -> Vec<Vec<V3>> { [z0, z1].map(|z| block(w * r, d * r, d * r * 0.42).iter().map(|q| [q[0], q[1], z * r]).collect()).to_vec() };
    let mut l = tube(0.56, 0.17, 1.05, 1.30);
    l.extend(tube(0.51, 0.12, 1.31, 1.31));
    l.extend(tube(0.50, 0.11, 1.24, 1.24));
    brass.rings(&l, true, false, Edge::Plain);
    let high = r * 1.42;
    let mut w = tube(0.47, 0.085, 1.15, 1.36);
    w.push(block(0.44 * r, 0.07 * r, 0.03 * r).iter().map(|q| [q[0], q[1], high - (q[0] / (0.22 * r)).powi(4).min(1.) * r * 0.04]).collect());
    wick.rings(&w, true, false, Edge::Plain);
    wick.cap(&w[2], up, Edge::Plain);
    // The rod, its gland: a boss on the neck, a six-sided nut, a ring.
    let (way, rod) = ([0., -1., 0.], (r * 0.055).max(0.0011));
    let at = [0., 0., r * 0.36];
    lathe(&mut brass, at, way, &[[rod * 3.6, r * 0.55], [rod * 3.6, r * 0.74], [rod * 3.2, r * 0.78], [rod * 2.1, r * 0.80]]);
    let six = |k: f32, y: f32| -> Vec<V3> { (0..6).map(|i| { let (s, c) = (i as f32 / 6. * TAU).sin_cos(); [c * rod * k, -y, at[2] + s * rod * k] }).collect() };
    let nut = [six(3.1, r * 0.78), six(3.1, r * 0.90), six(2.7, r * 0.925)];
    brass.rings(&nut, true, false, Edge::Hard);
    brass.cap(&nut[2], way, Edge::Hard);
    lathe(&mut brass, at, way, &[[rod * 1.7, r * 0.90], [rod * 1.7, r * 0.96], [rod, r * 0.965], [rod, knob]]);
    let k = r * 0.27;
    let t = k * 0.52;
    lathe(&mut brass, at, way, &[[rod * 1.7, knob - t * 0.7], [rod * 1.8, knob], [k * 0.93, knob + t * 0.02]]);
    knurled(&mut brass, at, way, k, knob, knob + t);
    lathe(&mut brass, at, way, &[[k * 0.93, knob + t * 0.99], [k * 0.84, knob + t * 1.02], [k * 0.80, knob + t * 0.94], [k * 0.72, knob + t * 1.02], [k * 0.45, knob + t * 1.20], [k * 0.2, knob + t * 1.27], [0., knob + t * 1.28]]);
    // A flat flame: as broad as the wick at its foot, drawn to a point that no edge shows on.
    if flame > 0. {
        let n = 30;
        let ring = |t: f32| -> Vec<V3> {
            let e = (1. - t).max(0.);
            let broad = r * (0.23 * e.powf(0.75) + 0.10 * (t * PI).sin() * e) + 0.0001;
            let deep = r * (0.05 + 0.17 * (t * PI).sin().max(0.) * e.powf(0.4)) * (1. - t.powi(6)) + 0.0001;
            (0..40).map(|i| { let (s, c) = (i as f32 / 40. * TAU).sin_cos(); [c * broad + (t * 2.6).sin() * t * r * 0.03, s * deep, high - r * 0.05 + t * flame] }).collect()
        };
        let l: Vec<Vec<V3>> = (0..=n).map(|i| ring(i as f32 / n as f32)).collect();
        fire.rings(&l, true, false, Edge::Smooth);
        fire.cap(&l[0], [0., 0., -1.], Edge::Smooth);
        fire.cap(&l[n], up, Edge::Smooth);
    }
    vec![brass, wick, fire]
}

/// Bars from the hoop round the tank (its middle at z = 0) to the hoop under the hood, each beaten flat at both ends and riveted on.
fn cage(r: f32, high: f32, bars: u32, rings: u32, foot: f32, top: f32, wire: f32) -> Skin {
    let mut m = Skin::default();
    let up = [0., 0., 1.];
    let (tall, thin) = (wire * 4.2, wire * 0.55);
    let round = |r: f32| -> Vec<V3> { let n = fit::steps(r); (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [c * r, s * r, 0.] }).collect() };
    for (r, z) in [(foot, 0.), (top, high)] {
        let line: Vec<V3> = round(r).iter().map(|p| [p[0], p[1], z]).collect();
        let (h, e) = (tall / 2., thin * 0.5);
        m.hoop(&line, up, &[[0., -h], [thin - e * 0.5, -h], [thin, -h + e], [thin, h - e], [thin - e * 0.5, h], [0., h]], Edge::Plain);
    }
    // Seen from the side: up from the foot, out round the glass, in to the top.
    let gap = wire * 0.35 + thin;
    let side: Vec<V3> = curve(&[[foot + gap, 0., -tall * 0.35], [foot + gap, 0., tall * 0.35], [foot + gap + (r - foot - gap) * 0.55, 0., high * 0.13 + tall * 0.3], [r, 0., high * 0.36], [r, 0., high * 0.60], [top + gap + (r - top - gap) * 0.55, 0., high * 0.86 - tall * 0.2], [top + gap, 0., high - tall * 0.35], [top + gap, 0., high + tall * 0.35]], 10);
    let n = side.len();
    // How flat it is there: 1 at the feet, none where it stands free.
    let flat = |z: f32| -> f32 { let d = z.min(high - z); (1. - ((d - tall * 0.42) / (tall * 0.75)).clamp(0., 1.)).powi(2) };
    for b in 0..bars {
        let (s, c) = ((b as f32 + 0.5) / bars as f32 * TAU).sin_cos();
        let (out, across) = ([c, s, 0.], [-s, c, 0.]);
        let mut l: Vec<Vec<V3>> = (0..n).map(|i| {
            let (p, a, z) = (side[i], side[i.saturating_sub(1)], side[(i + 1).min(n - 1)]);
            let w = unit([z[0] - a[0], 0., z[2] - a[2]]);
            // Out of the bar in the plane it is bent in.
            let o = add(mul(out, w[2]), [0., 0., -w[0]]);
            let k = flat(p[2]);
            // Its end is round, as a hammer leaves it.
            let end = ((i.min(n - 1 - i)) as f32 / 3.).min(1.);
            let (wide, deep) = (wire * (1. + 1.15 * k) * (0.45 + 0.55 * (1. - (1. - end) * (1. - end)).sqrt()), wire * (1. - 0.62 * k));
            (0..16).map(|j| { let (s, c) = (j as f32 / 16. * TAU).sin_cos(); let q = |x: f32| x.signum() * x.abs().powf(1. - 0.45 * k); add(add(mul(out, p[0]), [0., 0., p[2]]), add(mul(across, q(c) * wide), mul(o, q(s) * deep))) }).collect()
        }).collect();
        // Outward whichever way it is wound.
        l.iter_mut().for_each(|r| r.reverse());
        m.rings(&l, true, false, Edge::Smooth);
        m.cap(&l[0], [0., 0., -1.], Edge::Plain);
        m.cap(&l[n - 1], up, Edge::Plain);
        for z in [0., high] { let r = if z == 0. { foot } else { top } + gap; super::join::rivet(&mut m, add(mul(out, r + wire * 0.36), [0., 0., z]), out, wire * 0.72, false) }
    }
    // Rings round the outside of the bars, each soldered where it goes over one: a bead of solder fills the corner.
    let at = |z: f32| -> f32 { let k = side.partition_point(|p| p[2] <= z).clamp(1, n - 1); let (a, b) = (side[k - 1], side[k]); a[0] + (b[0] - a[0]) * ((z - a[2]) / (b[2] - a[2]).max(1e-6)).clamp(0., 1.) };
    for k in 0..rings {
        let z = high * (k as f32 + 1.) / (rings as f32 + 1.);
        let r = at(z) + wire * 1.7;
        let line: Vec<V3> = round(r).iter().map(|p| [p[0], p[1], z]).collect();
        m.hoop(&line, up, &super::join::wire(wire * 0.85, 16), Edge::Smooth);
        for b in 0..bars {
            let (s, c) = ((b as f32 + 0.5) / bars as f32 * TAU).sin_cos();
            let c0 = [c * (r - wire * 0.85), s * (r - wire * 0.85), z];
            let l: Vec<Vec<V3>> = (0..=8).map(|i| { let a = -PI / 2. + PI * i as f32 / 8.; let (z, w) = (a.sin() * wire * 1.7, a.cos() * wire * 1.75 + wire * 0.05); (0..16).map(|j| { let (y, x) = (j as f32 / 16. * TAU).sin_cos(); add(c0, [c * x * w * 0.62 - s * y * w, s * x * w * 0.62 + c * y * w, z]) }).collect() }).collect();
            m.rings(&l, true, false, Edge::Smooth);
        }
    }
    m
}

/// The basket of a typewriter: a half round casting with a slot for each bar, the bars on edge in those, fanned out to the one who types
/// (-Y), a block with two letters soldered on each one's end, all lying on a felt rest. The middle of the half round is the origin, its
/// bars lie a little under z = 0; a bar thrown up strikes at `r` over it.
fn typebars(r: f32, many: usize) -> Vec<Skin> {
    let (mut steel, mut bright, mut felt): (Skin, Skin, Skin) = Default::default();
    let up = [0., 0., 1.];
    let (a0, a1) = (188f32.to_radians(), 352f32.to_radians());
    let on = |a: f32, k: f32, z: f32| -> V3 { let (s, c) = a.sin_cos(); [c * k * r, s * k * r, z * r] };
    let step = (a1 - a0) / (many - 1) as f32;
    // Half a ring of any outline (out, up), its two ends shut.
    let arc = |m: &mut Skin, from: f32, to: f32, l: &[[f32; 2]], n: usize, edge: Edge| {
        let rings: Vec<Vec<V3>> = (0..=n).map(|i| { let a = from + (to - from) * i as f32 / n as f32; l.iter().map(|p| on(a, p[0], p[1])).collect() }).collect();
        m.rings(&rings, true, false, edge);
        let w = |a: f32, k: f32| -> V3 { let (s, c) = a.sin_cos(); [-s * k, c * k, 0.] };
        m.cap(&rings[0], w(from, -1.), Edge::Plain);
        m.cap(&rings[n], w(to, 1.), Edge::Plain);
    };
    let past = step * 1.6;
    // Seen along the way it goes round, out is to the right: its points run so that they face away from it.
    arc(&mut steel, a0 - past, a1 + past, &[[0.30, -0.24], [0.30, -0.115], [0.47, -0.115], [0.49, -0.135], [0.49, -0.19], [0.60, -0.21], [0.60, -0.24]], 96, Edge::Plain);
    // Between two slots a tooth is left, thinner toward the middle.
    let slot = (step * 0.40).min(0.030);
    for i in 0..=many {
        let a = a0 + (i as f32 - 0.5) * step;
        let h = (step - slot) / 2.;
        arc(&mut steel, a - h, a + h, &[[0.305, -0.13], [0.305, -0.055], [0.32, -0.040], [0.45, -0.040], [0.465, -0.055], [0.465, -0.13]], 2, Edge::Plain);
    }
    // The wire all bars turn on goes round through the teeth; its cover is held by three screws.
    for x in [-0.8f32, 0., 0.8] { let a = 1.5 * PI + x; fit::head(&mut steel, on(a, 0.55, -0.208), up, on(a, 1., 0.), r * 0.030, "slot") }
    arc(&mut felt, a0 - past, a1 + past, &[[0.80, -0.20], [0.80, -0.128], [0.815, -0.118], [0.885, -0.118], [0.90, -0.128], [0.90, -0.20]], 64, Edge::Plain);
    arc(&mut steel, a0 - past, a1 + past, &[[0.78, -0.24], [0.78, -0.165], [0.797, -0.165], [0.797, -0.20], [0.903, -0.20], [0.903, -0.165], [0.92, -0.165], [0.92, -0.24]], 64, Edge::Plain);
    // Two arms hold the rest on the casting.
    for a in [a0 - step, 1.5 * PI, a1 + step] { flat_bar(&mut steel, &[on(a, 0.50, -0.226), on(a, 0.85, -0.226)], up, |_| r * 0.10, r * 0.026) }
    let thick = (step * 0.36 * r * 0.40).clamp(0.0005, 0.0014);
    for i in 0..many {
        let a = a0 + i as f32 * step;
        let (s, c) = a.sin_cos();
        let (out, side) = ([c, s, 0.], [-s, c, 0.]);
        // From its pin in the slot, straight, waisted, up over the rest to the type.
        let line: Vec<V3> = [[0.32, -0.075], [0.40, -0.075], [0.52, -0.082], [0.68, -0.092], [0.84, -0.092], [0.965, -0.082]].map(|p| on(a, p[0], p[1])).to_vec();
        flat_bar(&mut bright, &line, side, |t| r * (0.060 - 0.020 * (t * 1.3).min(1.)), thick);
        // The link that pulls it: hooked in its heel, down out of sight.
        bright.bar(&[on(a, 0.36, -0.085), on(a, 0.345, -0.16), on(a, 0.30, -0.34), on(a, 0.28, -0.50)], |_| thick * 0.42, 8);
        // The block: a saddle over the bar's end, and on its face two letters, one over the other, mirrored as type is.
        let (wide, long) = ((step * r * 0.33).min(0.0021), r * 0.034);
        let at = on(a, 0.985, -0.082);
        let way = Way { at: add(at, mul(up, -r * 0.050)), x: side, y: mul(out, -1.) };
        // Its x and y are chosen so that out of it is up.
        let way = if cross(way.x, way.y)[2] < 0. { Way { x: mul(side, -1.), ..way } } else { way };
        let box_ = fit::slab(wide * 2., long * 2., wide * 0.3);
        fit::plate(&mut bright, &way, &box_, &[], r * 0.105, wide * 0.35, |_| 0.);
        let back = Way { x: mul(way.x, -1.), ..way };
        fit::plate(&mut bright, &back, &box_, &[], r * 0.004, wide * 0.1, |_| 0.);
        const SAID: &[u8] = b"QAZWSXEDCRFVTGBYHNUJMIKOLP1234567890";
        let one = (SAID[i % SAID.len()] as char).to_string();
        for (y, w) in [(0.46f32, one.clone()), (-0.46, one.to_lowercase())] {
            let Ok(l) = crate::model::text::text(&w, f64::from(long * 0.80), "serif", 1., 0.5, 0.11) else { continue };
let mid = |k: usize| { let (a, b) = l.iter().flat_map(|x| &x.0).fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[k]), b.max(p[k]))); (a + b) / 2. };
            let mid = [mid(0), mid(1)];
            let to = |p: &[f64; 2]| [-(p[0] - mid[0]) as f32, (p[1] - mid[1]) as f32 + y * long];
            let face = Way { at: add(way.at, mul(up, r * 0.105 - 0.00002)), ..way };
            for (rim, holes) in &l { fit::plate(&mut bright, &face, &rim.iter().map(to).collect::<Vec<_>>(), &holes.iter().map(|h| h.iter().map(to).collect()).collect::<Vec<_>>(), 0.00035, 0.00005, |_| 0.) }
        }
    }
    vec![steel, bright, felt]
}

/// The handle a case is carried by: two brackets, each a plate held by four screws and a loop that stands on it, and a body of leather folded
/// round both loops, padded where the hand has it, sewn along its edges and riveted where the fold comes back.
fn grip(wide: f32, broad: f32, high: f32) -> Vec<Skin> {
    let (mut steel, mut hide, mut thread): (Skin, Skin, Skin) = Default::default();
    let (w, b) = (wide / 2., broad / 2.);
    let wall = Way::WALL;
    let out = [0., -1., 0.];
    let (rod, thick) = (broad * 0.085, broad * 0.10);
    let round = rod + thick;
    let stand = round + broad * 0.12;
    let end = b * 0.86;
    for s in [-1f32, 1.] {
        let x = s * w;
        let (pw, ph, t) = (broad * 0.80, broad * 1.62, broad * 0.075);
        let o: Vec<[f32; 2]> = fit::slab(pw, ph, broad * 0.13).iter().map(|p| [p[0] + x, p[1]]).collect();
        fit::plate(&mut steel, &wall, &o, &[], t, t * 0.35, |_| 0.);
        for (i, (sx, sy)) in [(-1f32, -1f32), (1., -1.), (-1., 1.), (1., 1.)].iter().enumerate() {
            let a = 0.5 + i as f32 * 1.9;
            fit::head(&mut steel, wall.put([x + sx * pw * 0.32, sy * ph * 0.415], t), out, [a.cos(), 0., a.sin()], broad * 0.062, "slot");
        }
        // The loop: up from its foot, over, and down, its corners round.
        let (h, c) = (end + rod * 1.8, rod * 2.2);
        let mut l: Vec<V3> = vec![[x, 0., -h]];
        for (q, z) in [(0f32, -1f32), (1., 1.)] { for i in 0..=8 { let a = (q + i as f32 / 8.) * PI / 2.; l.push([x, -(stand - c + a.sin() * c), z * (h - c) - a.cos() * c]) } }
        l.push([x, 0., h]);
        steel.bar(&l, |_| rod, 20);
        for z in [-h, h] { lathe(&mut steel, wall.put([x, z], t * 0.9), out, &[[rod * 1.9, 0.], [rod * 1.85, rod * 0.3], [rod * 1.2, rod * 0.75], [rod * 0.9, rod * 0.8]]) }
        // The fold round it.
        let f = |r: f32, z: f32| [r, z];
        let e = thick * 0.3;
        hide.turned([x, -stand, 0.], [0., 0., 1.], [1., 0., 0.], &[f(rod * 1.04, -end), f(round - e, -end), f(round, -end + e), f(round, end - e), f(round - e, end), f(rod * 1.04, end)], 40, 1., Edge::Plain);
    }
    // The body, from the one fold to the other: flat and narrow there, broad and full in the middle.
    let line = curve(&[[-w, -stand - thick * 0.15, 0.], [-w * 0.86, -stand - (high - stand) * 0.52, 0.], [-w * 0.55, -high * 0.955, 0.], [0., -high, 0.], [w * 0.55, -high * 0.955, 0.], [w * 0.86, -stand - (high - stand) * 0.52, 0.], [w, -stand - thick * 0.15, 0.]], 14);
    let n = line.len();
    let size = |k: f32| { let m = (PI * k).sin().max(0.).powf(0.75); (end + (b - end) * m, round * 0.92 + (broad * 0.27 - round * 0.92) * m) };
    let at = |i: usize| -> (V3, V3) { let d = unit(add(line[(i + 1).min(n - 1)], mul(line[i.saturating_sub(1)], -1.))); (d, unit(cross([0., 0., 1.], d))) };
    let many = 48;
    let rings: Vec<Vec<V3>> = (0..n).map(|i| {
        let (_, up) = at(i);
        let (z, h) = size(i as f32 / (n - 1) as f32);
        // Two layers pressed together at the edge, full between.
        (0..many).map(|j| { let (s, c) = (j as f32 / many as f32 * TAU).sin_cos(); let (sz, sh) = (s.signum() * s.abs().powf(0.55), c.signum() * c.abs().powf(0.80)); add(line[i], add([0., 0., sz * z], mul(up, sh * h))) }).collect()
    }).collect();
    let good = { let (d, _) = at(n / 2); let r = &rings[n / 2]; let m = line[n / 2]; let c = cross(add(r[0], mul(m, -1.)), add(r[many / 4], mul(m, -1.))); (0..3).map(|k| c[k] * d[k]).sum::<f32>() > 0. };
    let rings: Vec<Vec<V3>> = if good { rings } else { rings.into_iter().map(|mut r| { r.reverse(); r }).collect() };
    hide.touched(0.8);
    hide.rings(&rings, true, true, Edge::Smooth);
    hide.touched(0.);
    // A seam along both edges, above and below, each stitch let into the leather; and the rivet that holds the fold.
    let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { let d = add(w[1], mul(w[0], -1.)); *a += (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt(); Some(*a) })).collect();
    let all = far[n - 1];
    let place = |d: f32| -> (V3, V3, V3, f32) { let i = far.partition_point(|f| *f < d).clamp(1, n - 1); let k = (d - far[i - 1]) / (far[i] - far[i - 1]).max(1e-9); let (t, up) = at(i); (add(line[i - 1], mul(add(line[i], mul(line[i - 1], -1.)), k)), t, up, d / all) };
    let pitch = (broad * 0.16).clamp(0.0026, 0.006);
    let count = ((all - round * 5.) / pitch) as usize;
    for i in 0..count {
        let (p, t, up, k) = place(all / 2. + (i as f32 - (count - 1) as f32 / 2.) * pitch);
        let (z, h) = size(k);
        for (sz, su) in [(-1f32, 1f32), (1., 1.), (-1., -1.), (1., -1.)] {
            // Where the skin is 0.8 of the way out.
            let on = add(p, add([0., 0., sz * z * 0.80], mul(up, su * h * (1. - 0.80f32.powf(1. / 0.55).powi(2)).max(0.).sqrt().powf(0.80))));
            let r = pitch * 0.13;
            thread.bar(&[add(on, add(mul(t, -pitch * 0.40), mul(up, -su * r * 0.8))), add(on, add(mul(t, -pitch * 0.18), mul(up, su * r * 0.35))), add(on, add(mul(t, pitch * 0.18), mul(up, su * r * 0.35))), add(on, add(mul(t, pitch * 0.40), mul(up, -su * r * 0.8)))], |_| r, 6);
        }
    }
    for d in [round * 1.9, all - round * 1.9] { let (p, _, up, k) = place(d); let (_, h) = size(k); for s in [-1f32, 1.] { fit::head(&mut steel, add(p, mul(up, s * h * 0.96)), mul(up, s), [0., 0., 1.], broad * 0.085, "dome") } }
    vec![steel, hide, thread]
}

/// A turned column that stands on a square block at z = 0 and carries another at `high`: what is under and over it bears on wood.
fn column(kind: &str, r: f32, high: f32) -> Skin {
    let mut m = Skin::default();
    let (block, tall) = (r * 1.42, (r * 0.62).min(high * 0.09));
    let way = |z: f32| Way { at: [0., 0., z], x: [1., 0., 0.], y: [0., 1., 0.] };
    let sq = fit::slab(block * 2., block * 2., r * 0.06);
    for z in [0., high - tall] {
        fit::plate(&mut m, &way(z), &sq, &[], tall, r * 0.08, |_| 0.);
        let below = Way { at: [0., 0., z], x: [-1., 0., 0.], y: [0., 1., 0.] };
        fit::plate(&mut m, &below, &sq, &[], 0.0001, 0.00004, |_| 0.);
    }
    let up = [0., 0., 1.];
    let (z0, z1) = (tall, high - tall);
    let h = z1 - z0;
    let u = r.min(h * 0.09);
    // A round bead, half a turn of it.
    let bead = |l: &mut Vec<[f32; 2]>, r: f32, z: f32, t: f32| for i in 0..=10 { let a = -PI / 2. + PI * i as f32 / 10.; l.push([r - t + t * a.cos(), z + t + t * a.sin()]) };
    let mut foot: Vec<[f32; 2]> = Vec::new();
    bead(&mut foot, r * 1.34, z0, u * 0.30);
    foot.push([r * 1.10, z0 + u * 0.62]);
    for i in 0..=8 { let a = PI / 2. * i as f32 / 8.; foot.push([r * (1.10 - 0.14 * a.sin()), z0 + u * (0.66 + 0.26 * (1. - a.cos()))]) }
    bead(&mut foot, r * 1.10, z0 + u * 0.98, u * 0.15);
    foot.push([r * 0.92, z0 + u * 1.32]);
    let mut head: Vec<[f32; 2]> = vec![[r * 0.80, z1 - u * 1.75]];
    bead(&mut head, r * 0.98, z1 - u * 1.70, u * 0.13);
    head.push([r * 0.82, z1 - u * 1.36]);
    head.push([r * 0.82, z1 - u * 0.98]);
    head.push([r * 0.90, z1 - u * 0.96]);
    for i in 0..=8 { let a = PI / 2. * i as f32 / 8.; head.push([r * (0.92 + 0.40 * a.sin()), z1 - u * (0.90 - 0.62 * (1. - a.cos()))]) }
    head.push([r * 1.34, z1 - u * 0.24]);
    head.push([r * 1.34, z1]);
    let (a, b) = (foot[foot.len() - 1], head[0]);
    lathe(&mut m, [0.; 3], up, &foot);
    lathe(&mut m, [0.; 3], up, &head);
    // The shaft: swelling as columns do, or a vase, wound or fluted.
    let n = 48;
    let shape = |t: f32| -> f32 {
        let plain = a[0] + (b[0] - a[0]) * t + r * 0.05 * (t * PI).sin();
        match kind {
            "vase" => { let l = [[0f32, 0.92], [0.05, 0.70], [0.12, 0.80], [0.26, 1.12], [0.38, 1.02], [0.55, 0.74], [0.80, 0.62], [0.93, 0.66], [1., 0.80]]; let k = l.partition_point(|p| p[0] <= t).clamp(1, l.len() - 1); let (p, q) = (l[k - 1], l[k]); let x = ((t - p[0]) / (q[0] - p[0])).clamp(0., 1.); r * (p[1] + (q[1] - p[1]) * x * x * (3. - 2. * x)) }
            _ => plain,
        }
    };
    let many = if matches!(kind, "twist" | "fluted") { 128 } else { fit::steps(r) };
    let rings: Vec<Vec<V3>> = (0..=n).map(|j| {
        let t = j as f32 / n as f32;
        let z = a[1] + (b[1] - a[1]) * t;
        // Cut in with a stop at each end.
        let k = (t.min(1. - t) / 0.06).clamp(0., 1.);
        let k = k * k * (3. - 2. * k);
        (0..many).map(|i| {
            let f = i as f32 / many as f32 * TAU;
            let cut = match kind { "twist" => 0.24 * k * (0.5 - 0.5 * (f * 2. - t * h / r * 1.25).cos()).powf(0.7), "fluted" => { let x = (f * 16. / TAU).fract() * 2. - 1.; 0.085 * k * (1. - (x / 0.80).powi(2)).max(0.).sqrt() } _ => 0. };
            let q = shape(t) * (1. - cut);
            [f.cos() * q, f.sin() * q, z]
        }).collect()
    }).collect();
    m.rings(&rings, true, false, if kind == "fluted" { Edge::Plain } else { Edge::Smooth });
    m
}
