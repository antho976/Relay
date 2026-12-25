//! What a piece is finished with: planed and oiled timber with the figure of its rings, paint that goes where hands
//! and shoes touch it, and the satin coat of a machine-made shell.

use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::{Layer, Mat, Paint, Rgb};

fn pat(kind: Kind, size: f64, seed: u32) -> Pattern { Pattern { seed, octaves: 0, ..Pattern::new(kind, size) } }
fn cloud(size: f64, rough: f64, seed: u32) -> Field { Field::Noise(Pattern { rough, warp: 0.3, ..pat(Kind::Fbm, size, seed) }) }
fn one(c: Rgb) -> Option<Paint> { Some(Paint::One(c)) }
fn by(c: Rgb, k: f64) -> Rgb { c.map(|v| (v * k).min(1.)) }

/// How a timber is cut and kept.
pub(crate) struct Timber {
    /// How far its rings stand apart in colour, how open its pores are, how rough it is.
    pub figure: f64,
    pub pores: f64,
    pub rough: f64,
    /// Handled edges, grime in its corners, splits along it: 0 to 1 each.
    pub wear: f64,
    pub grime: f64,
    pub splits: f64,
    /// Larger for beams and floors.
    pub wide: f64,
}

/// Boards that each have their own figure, long lines where a ring was cut, pores along them.
pub(crate) fn timber(c: Rgb, t: &Timber, seed: u32) -> Mat {
    let k = t.wide;
    let along = |size: f64, long: f64, octaves: u32, rough: f64, s: u32| Field::Noise(Pattern { stretch: [long, 1., 1.], warp: 0.12, rough, octaves, ..pat(Kind::Fibres, size * k, s + seed) });
    // Rings, as a saw lays them open: lines of one height on a slow hill, close on one side and wide on the other.
    let hill = along(0.095, 12., 2, 0.30, 501);
    let ring = Field::Wave { of: Box::new(hill + (along(0.010, 30., 3, 0.6, 502) + Field::Num(-0.5)) * 0.020), period: 0.036 }.curve(&[[0., 0.], [0.45, 0.16], [0.80, 0.62], [0.95, 1.], [1., 0.9]]);
    let fibre = along(0.0042, 42., 4, 0.65, 503);
    let slow = along(0.055, 14., 2, 0.4, 504);
    let f = t.figure;
    let tone = ring.clone() * (0.52 * f) + fibre.clone() * 0.42 + slow * 0.16;
    let mut layers = vec![
        Layer { color: Some(Paint::Ramp(tone, vec![by(c, 1.36), by(c, 1.10), by(c, 0.84), by(c, 0.56)])), rough: Some(fibre.clone() * 0.14 + ring.clone() * -0.05 + Field::Num(t.rough - 0.05)), metal: Some(Field::Num(0.)), height: Some(ring * -0.00010 + fibre * 0.00014), ..Default::default() },
        // Each board from another tree.
        Layer { color: Some(Paint::Ramp(Field::Part, vec![[0.86, 0.84, 0.82], [1.06, 1.04, 1.01], [0.94, 0.90, 0.86], [1.12, 1.08, 1.03], [0.98, 0.97, 0.96]])), multiply: true, ..Default::default() },
        Layer { color: one([0.46, 0.40, 0.35]), height: Some(Field::Num(-0.00018)), mask: Some(along(0.0018, 24., 3, 0.6, 505).step(0.585, 0.70) * (0.75 * t.pores)), multiply: true, ..Default::default() },
    ];
    if t.splits > 0. {
        layers.push(Layer { color: one([0.30, 0.25, 0.21]), height: Some(Field::Num(-0.0009)), mask: Some(along(0.013, 34., 3, 0.55, 506).step(0.745 - 0.03 * t.splits, 0.775) * (0.85 * t.splits).min(1.)), multiply: true, ..Default::default() });
        // Dents and knocks of years, shallow, each with a dull floor.
        layers.push(Layer { color: one([0.74, 0.70, 0.66]), height: Some(Field::Num(-0.0004)), mask: Some(cloud(0.028, 0.45, 507 + seed).step(0.735, 0.79) * (0.7 * t.splits)), multiply: true, ..Default::default() });
    }
    // Rubbed pale at its edges, dark where the cloth never got.
    layers.push(Layer { color: one([1.50, 1.44, 1.36]), rough: Some(Field::Num((t.rough - 0.12).max(0.2))), mask: Some(Field::Edge(0.006 * k).step(0.30, 0.90) * cloud(0.045, 0.60, 508 + seed).step(0.34, 0.62) * (0.70 * t.wear)), multiply: true, ..Default::default() });
    layers.push(Layer { color: one([0.40, 0.35, 0.31]), rough: Some(Field::Num(0.80)), mask: Some(Field::Cavity(0.022 * k).step(0.30, 0.95) * (0.25 + 0.55 * t.grime)), multiply: true, ..Default::default() });
    layers.push(Layer { color: one([0.70, 0.66, 0.62]), mask: Some(cloud(0.65, 0.5, 509 + seed).step(0.50, 0.80) * (0.45 * t.grime)), multiply: true, ..Default::default() });
    Mat { layers }
}

/// Dark varnish on old wood, gone where hands, feet and wet things were: bare grey wood at its edges and in rubbed
/// patches that follow the grain, and pale rings where cups stood.
pub(crate) fn varnished(c: Rgb, t: &Timber, a: f64, seed: u32) -> Mat {
    let mut m = timber(c, t, seed);
    let grain = Field::Noise(Pattern { stretch: [26., 1., 1.], warp: 0.2, rough: 0.65, ..pat(Kind::Fibres, 0.0055, 581) });
    let streak = Field::Noise(Pattern { stretch: [7., 1., 1.], warp: 0.3, rough: 0.6, ..pat(Kind::Fbm, 0.030, 582 + seed) });
    let size = streak * 0.50 + cloud(0.012, 0.6, 583 + seed) * 0.22 + (grain.clone() + Field::Num(-0.5)) * 0.22;
    let off = size + Field::Edge(0.020).step(0.10, 0.92) * (0.17 + 0.10 * a) + Field::Axis(2).step(0.14, 0.02) * 0.06 + cloud(0.36, 0.45, 584 + seed).step(0.58, 0.82) * 0.07 + (Field::Part + Field::Num(-0.5)) * 0.09;
    let cut = 0.612 - 0.045 * a;
    // It goes amber and thin before it goes.
    m.layers.push(Layer { color: one([1.55, 1.36, 1.12]), rough: Some(Field::Num(0.60)), mask: Some(off.clone().step(cut - 0.075, cut - 0.01) * 0.75), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: Some(Paint::Ramp(grain.clone(), vec![[0.060, 0.036, 0.021], [0.130, 0.082, 0.048], [0.200, 0.136, 0.084], [0.26, 0.185, 0.120]])), rough: Some(Field::Num(0.80)), height: Some(grain * 0.0002 + Field::Num(-0.00025)), mask: Some(off.step(cut, cut + 0.035) * 0.92), ..Default::default() });
    m
}

/// Paint brushed over wood long ago: whole on its faces, gone from its edges, its feet and round what is touched, in
/// flakes of every size with the undercoat at their rims.
pub(crate) fn brushed_paint(c: Rgb, a: f64, seed: u32) -> Mat {
    let brush = Field::Noise(Pattern { stretch: [18., 1., 1.], warp: 0.2, rough: 0.6, ..pat(Kind::Fibres, 0.0045, 521) });
    let grain = Field::Noise(Pattern { stretch: [26., 1., 1.], warp: 0.2, rough: 0.65, ..pat(Kind::Fibres, 0.0055, 522) });
    // How near its going the paint is: edges far before faces, more by the floor, and in a few places that were knocked.
    let near = Field::Edge(0.022).step(0.08, 0.92);
    let foot = Field::Axis(2).step(0.16, 0.02);
    let knocked = cloud(0.42, 0.45, 523 + seed).step(0.60, 0.80);
    let size = cloud(0.060, 0.66, 524 + seed) * 0.52 + cloud(0.013, 0.66, 525 + seed) * 0.34 + (grain.clone() + Field::Num(-0.5)) * 0.10;
    let off = size + near.clone() * (0.20 + 0.10 * a) + foot * 0.07 + knocked * 0.085;
    let cut = 0.725 - 0.055 * a;
    let old = 0.4 + 0.6 * a;
    Mat { layers: vec![
        Layer { color: Some(Paint::Ramp(brush.clone() * 0.6 + cloud(0.5, 0.5, 526 + seed) * 0.4, vec![by(c, 0.86), c, by(c, 1.10)])), rough: Some(brush.clone() * 0.12 + cloud(0.16, 0.6, 527) * 0.14 + Field::Num(0.36)), metal: Some(Field::Num(0.)), height: Some(brush * 0.00018), ..Default::default() },
        // Sun and soap have thinned its colour.
        Layer { color: one([1.16, 1.14, 1.06]), mask: Some(cloud(0.30, 0.6, 528 + seed).step(0.45, 0.80) * (0.55 * old)), multiply: true, ..Default::default() },
        // Fine cracks where it is about to go.
        Layer { color: one([0.50, 0.44, 0.36]), height: Some(Field::Num(-0.0001)), mask: Some(Field::Noise(Pattern { stretch: [2.4, 1., 1.], wide: 0.08, ..Pattern::new(Kind::Cracks, 0.012) }).step(0.075, 0.02) * off.clone().step(cut - 0.14, cut - 0.03) * 0.65), multiply: true, ..Default::default() },
        Layer { color: Some(Paint::Ramp(cloud(0.02, 0.7, 529), vec![[0.40, 0.37, 0.28], [0.55, 0.52, 0.41]])), rough: Some(Field::Num(0.62)), height: Some(Field::Num(-0.0002)), mask: Some(off.clone().step(cut - 0.022, cut - 0.016)), ..Default::default() },
        Layer { color: Some(Paint::Ramp(grain.clone(), vec![[0.055, 0.030, 0.016], [0.155, 0.090, 0.048], [0.27, 0.17, 0.092], [0.36, 0.25, 0.145]])), rough: Some(Field::Num(0.80)), height: Some(grain * 0.0003 + Field::Num(-0.0006)), mask: Some(off.step(cut, cut + 0.007)), ..Default::default() },
        Layer { color: one([0.50, 0.43, 0.34]), rough: Some(Field::Num(0.72)), mask: Some((Field::Cavity(0.030).step(0.25, 0.9) * 0.85 + cloud(0.38, 0.6, 530 + seed).step(0.55, 0.88) * 0.22) * old), multiply: true, ..Default::default() },
    ] }
}

/// A moulded shell with a satin coat: one even skin, hands seen only in its gloss; at its edges alone the coat is
/// through to its primer and the metal under it.
pub(crate) fn satin(c: Rgb, rough: f64, a: f64, seed: u32) -> Mat {
    let rub = Field::Edge(0.0045).step(0.35, 0.95) * 0.46 + cloud(0.022, 0.66, 541 + seed) * 0.40 + cloud(0.35, 0.5, 542 + seed) * 0.34;
    let cut = 0.99 - 0.34 * a;
    let dull = cloud(0.24, 0.62, 543 + seed).step(0.48, 0.80);
    let mut layers = vec![
        Layer { color: Some(Paint::Ramp(cloud(0.9, 0.45, 544), vec![by(c, 0.97), c, by(c, 1.02)])), rough: Some(dull * 0.10 + cloud(0.004, 0.5, 545) * 0.04 + Field::Num(rough - 0.04)), metal: Some(Field::Num(0.)), height: Some(cloud(0.0028, 0.5, 546) * 0.00005), ..Default::default() },
        Layer { color: one([0.20, 0.21, 0.22]), rough: Some(Field::Num(0.55)), height: Some(Field::Num(-0.00008)), mask: Some(rub.clone().step(cut - 0.018, cut - 0.012)), ..Default::default() },
        Layer { color: one([0.42, 0.43, 0.44]), rough: Some(Field::Num(0.34)), metal: Some(Field::Num(1.)), height: Some(Field::Num(-0.00014)), mask: Some(rub.step(cut, cut + 0.006)), ..Default::default() },
        Layer { color: one([0.52, 0.53, 0.55]), rough: Some(Field::Num(0.6)), mask: Some(Field::Cavity(0.012).step(0.40, 1.) * (0.30 + 0.5 * a)), multiply: true, ..Default::default() },
    ];
    if a > 0.3 {
        layers.push(Layer { color: one([0.55, 0.50, 0.42]), rough: Some(Field::Num(0.7)), mask: Some((Field::Axis(2).step(0.5, 0.) * 0.4 + cloud(0.4, 0.6, 547 + seed).step(0.5, 0.85) * 0.5) * (a - 0.3)), multiply: true, ..Default::default() });
    }
    Mat { layers }
}

/// Glass melted on iron: thick, glossy, run together at its rims; knocked off in shells at edges and corners, black iron
/// under it and rust that has crept out over the white.
pub(crate) fn enamel(c: Rgb, a: f64, seed: u32) -> Mat {
    let size = cloud(0.032, 0.42, 561 + seed) * 0.62 + cloud(0.010, 0.55, 562 + seed) * 0.26;
    let knocked = cloud(0.38, 0.45, 563 + seed).step(0.60, 0.80);
    let off = size + Field::Edge(0.016).step(0.10, 0.95) * (0.20 + 0.10 * a) + knocked * 0.055;
    let cut = 0.705 - 0.060 * a;
    let run = Field::Noise(Pattern { stretch: [1., 1., 9.], rough: 0.6, warp: 0.2, ..pat(Kind::Fbm, 0.05, 564 + seed) });
    Mat { layers: vec![
        Layer { color: Some(Paint::Ramp(cloud(0.30, 0.5, 565 + seed), vec![by(c, 0.93), c, by(c, 1.04)])), rough: Some(cloud(0.12, 0.6, 566) * 0.12 + Field::Num(0.11 + 0.08 * a)), metal: Some(Field::Num(0.)), height: Some(cloud(0.014, 0.4, 567) * 0.00022), ..Default::default() },
        // Fat and smoke in its corners, and a tide of brown under what drips.
        Layer { color: one([0.66, 0.55, 0.38]), rough: Some(Field::Num(0.45)), mask: Some((Field::Cavity(0.03).step(0.25, 0.9) * 0.65).max(run.step(0.60, 0.80) * cloud(0.5, 0.5, 568 + seed).step(0.50, 0.68) * 0.35) * (0.35 + 0.65 * a)), multiply: true, ..Default::default() },
        // Rust stains the glass round each chip before the iron itself is seen.
        Layer { color: one([0.62, 0.36, 0.17]), mask: Some(off.clone().step(cut - 0.045, cut) * 0.55), multiply: true, ..Default::default() },
        Layer { color: one([0.30, 0.31, 0.33]), rough: Some(Field::Num(0.5)), height: Some(Field::Num(-0.0004)), mask: Some(off.clone().step(cut - 0.006, cut)), ..Default::default() },
        Layer { color: Some(Paint::Ramp(cloud(0.008, 0.7, 569), vec![[0.018, 0.017, 0.018], [0.05, 0.035, 0.028], [0.17, 0.072, 0.028]])), rough: Some(Field::Num(0.78)), height: Some(Field::Num(-0.0009)), mask: Some(off.step(cut + 0.008, cut + 0.014)), ..Default::default() },
    ] }
}
