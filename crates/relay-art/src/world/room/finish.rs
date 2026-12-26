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
    // Rings, as a saw lays them open: lines of one height on a long low hill, so that they run on and seldom close.
    let hill = along(0.120, 24., 2, 0.24, 501);
    let ring = Field::Wave { of: Box::new(hill + (along(0.010, 30., 3, 0.6, 502) + Field::Num(-0.5)) * 0.022), period: 0.052 }.curve(&[[0., 0.], [0.45, 0.16], [0.80, 0.62], [0.95, 1.], [1., 0.9]]);
    let fibre = along(0.0042, 42., 4, 0.65, 503);
    let slow = along(0.055, 14., 2, 0.4, 504);
    let f = t.figure;
    let tone = ring.clone() * (0.40 * f) + fibre.clone() * 0.46 + slow * 0.24;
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
    let streak = Field::Noise(Pattern { stretch: [9., 1., 1.], warp: 0.3, rough: 0.6, ..pat(Kind::Fibres, 0.026, 582 + seed) });
    let size = streak * 0.50 + cloud(0.012, 0.6, 583 + seed) * 0.22 + (grain.clone() + Field::Num(-0.5)) * 0.22;
    let off = size + Field::Edge(0.016).step(0.15, 0.95) * (0.23 + 0.10 * a) + Field::Axis(2).step(0.14, 0.02) * 0.06 + cloud(0.36, 0.45, 584 + seed).step(0.58, 0.82) * 0.07 + (Field::Part + Field::Num(-0.5)) * 0.09;
    let cut = 0.672 - 0.045 * a;
    // It goes amber and thin before it goes.
    m.layers.push(Layer { color: one([1.55, 1.36, 1.12]), rough: Some(Field::Num(0.60)), mask: Some(off.clone().step(cut - 0.075, cut - 0.01) * 0.75), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: Some(Paint::Ramp(grain.clone(), vec![[0.050, 0.029, 0.016], [0.095, 0.057, 0.032], [0.140, 0.090, 0.053], [0.180, 0.122, 0.075]])), rough: Some(Field::Num(0.80)), height: Some(grain * 0.0002 + Field::Num(-0.00025)), mask: Some(off.step(cut, cut + 0.035) * 0.92), ..Default::default() });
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

/// A moulded shell with a satin coat, a little below white so that light shows on it: each plate a tone of its own,
/// fine scuffs at its feet and where hands go, dust in its joints; at its edges the coat is through to its primer and
/// the metal under it.
pub(crate) fn satin(c: Rgb, rough: f64, a: f64, seed: u32) -> Mat {
    let rub = Field::Edge(0.0060).step(0.30, 0.95) * 0.50 + cloud(0.022, 0.66, 541 + seed) * 0.40 + cloud(0.35, 0.5, 542 + seed) * 0.34;
    let cut = 0.93 - 0.30 * a;
    let dull = cloud(0.24, 0.62, 543 + seed).step(0.42, 0.80);
    // Lines that shoes, trolleys and rings drew: thin, short, some this way and some that.
    let line = |st: [f64; 3], s: u32| Field::Noise(Pattern { stretch: st, warp: 0.10, rough: 0.55, ..pat(Kind::Fbm, 0.0030, s + seed) }).step(0.735, 0.80);
    let low = Field::Axis(2).step(0.42, 0.04);
    let some = cloud(0.13, 0.55, 551 + seed).step(0.52, 0.74);
    let scuff = (line([16., 9., 1.], 548).max(line([1., 1., 14.], 549) * 0.7) * some * (low.clone() * 0.65 + Field::Num(0.20))) * (0.55 + 0.6 * a);
    let mut layers = vec![
        Layer { color: Some(Paint::Ramp(Field::Part * 0.75 + cloud(0.8, 0.45, 544) * 0.25, vec![by(c, 0.90), by(c, 0.97), by(c, 1.03), by(c, 1.08)])), rough: Some(dull * 0.14 + cloud(0.004, 0.5, 545) * 0.05 + Field::Num(rough - 0.02)), metal: Some(Field::Num(0.)), height: Some(cloud(0.0028, 0.5, 546) * 0.00006), ..Default::default() },
        // Wiped, but never into the corners, and kicked dull near the floor.
        Layer { color: one([0.78, 0.77, 0.75]), rough: Some(Field::Num(0.55)), mask: Some(low * cloud(0.10, 0.66, 550 + seed).step(0.40, 0.80) * (0.42 + 0.5 * a)), multiply: true, ..Default::default() },
        Layer { color: one([0.45, 0.46, 0.48]), rough: Some(Field::Num(0.62)), height: Some(Field::Num(-0.00003)), mask: Some(scuff), multiply: true, ..Default::default() },
        Layer { color: one([0.20, 0.21, 0.22]), rough: Some(Field::Num(0.55)), height: Some(Field::Num(-0.00008)), mask: Some(rub.clone().step(cut - 0.020, cut - 0.012)), ..Default::default() },
        Layer { color: one([0.42, 0.43, 0.44]), rough: Some(Field::Num(0.34)), metal: Some(Field::Num(1.)), height: Some(Field::Num(-0.00014)), mask: Some(rub.step(cut, cut + 0.006)), ..Default::default() },
        Layer { color: one([0.40, 0.41, 0.43]), rough: Some(Field::Num(0.6)), mask: Some(Field::Cavity(0.014).step(0.32, 0.95) * (0.50 + 0.4 * a)), multiply: true, ..Default::default() },
    ];
    if a > 0.3 {
        layers.push(Layer { color: one([0.55, 0.50, 0.42]), rough: Some(Field::Num(0.7)), mask: Some((Field::Axis(2).step(0.5, 0.) * 0.4 + cloud(0.4, 0.6, 547 + seed).step(0.5, 0.85) * 0.5) * (a - 0.3)), multiply: true, ..Default::default() });
    }
    Mat { layers }
}

/// Polished marble: a warm pale ground with clouds in it, a few long veins that cross the slab, fork and thin out.
pub(crate) fn marble(c: Rgb, seed: u32) -> Mat {
    // A vein is where a slow cloud goes through its middle: one long line that wanders over the slab and thins out.
    let line = |size: f64, s: u32, wide: f64| super::carpet::abs(Field::Noise(Pattern { stretch: [1.7, 0.8, 1.1], warp: 0.45, rough: 0.50, octaves: 5, ..pat(Kind::Fbm, size, s + seed) }) + Field::Num(-0.5)).step(wide, wide * 0.15);
    let come = |size: f64, s: u32| cloud(size, 0.45, s + seed).step(0.30, 0.54);
    Mat { layers: vec![
        Layer { color: Some(Paint::Ramp(cloud(0.55, 0.5, 601 + seed), vec![by(c, 0.84), by(c, 0.96), c, by(c, 1.05)])), rough: Some(cloud(0.10, 0.6, 602) * 0.05 + Field::Num(0.15)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
        // A grey breath on either side of the great veins.
        Layer { color: one([0.80, 0.80, 0.82]), mask: Some(line(0.40, 603, 0.085) * come(0.50, 604) * 0.75), multiply: true, ..Default::default() },
        Layer { color: one([0.42, 0.42, 0.45]), mask: Some(line(0.40, 603, 0.0135) * come(0.50, 604) * 0.90), multiply: true, ..Default::default() },
        Layer { color: one([0.62, 0.60, 0.58]), mask: Some(line(0.21, 605, 0.0090) * come(0.36, 606) * 0.75), multiply: true, ..Default::default() },
        Layer { color: one([0.72, 0.70, 0.66]), rough: Some(Field::Num(0.4)), mask: Some(Field::Cavity(0.02).step(0.4, 1.) * 0.5), multiply: true, ..Default::default() },
    ] }
}

/// Old hide on a seat: one colour, dark in its folds and along its seams, worn smooth and pale where people sit and
/// lean, with fine cracks there.
pub(crate) fn sat_on(mut m: Mat, a: f64, seed: u32) -> Mat {
    let out = Field::Edge(0.050).step(0.05, 0.60) * 0.55 + Field::Facing([0., -0.35, 0.94]).step(0.55, 1.) * 0.35;
    let worn = (out + cloud(0.20, 0.5, 621 + seed) * 0.35).step(0.45, 1.05);
    m.layers.push(Layer { color: one([1.34, 1.20, 1.06]), rough: Some(Field::Num(0.44)), mask: Some(worn.clone() * (0.24 + 0.24 * a)), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([0.42, 0.36, 0.32]), rough: Some(Field::Num(0.62)), mask: Some(Field::Cavity(0.035).step(0.15, 0.85) * 0.75), multiply: true, ..Default::default() });
    m.layers.push(Layer { color: one([0.50, 0.42, 0.35]), height: Some(Field::Num(-0.00015)), mask: Some(Field::Noise(Pattern { warp: 0.4, wide: 0.08, ..Pattern::new(Kind::Cracks, 0.011) }).step(0.055, 0.012) * worn * (0.35 + 0.5 * a)), multiply: true, ..Default::default() });
    m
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

/// The same on a round top `r` wide: it has gone most at the rim, where chairs and boots meet it, in chips of every size
/// that run over the edge; few in the middle, where it is only scratched and ringed.
pub(crate) fn enamel_round(c: Rgb, a: f64, r: f64, seed: u32) -> Mat {
    let far = Field::Ball { at: [0., 0., 0.], r: [r, r, 1e3] };
    let knocked = cloud(0.24, 0.45, 573 + seed).step(0.36, 0.66);
    let rim = far.clone().step(0.86, 1.0) * (Field::Num(0.055) + knocked * 0.17);
    let off = cloud(0.060, 0.55, 571 + seed) * 0.50 + cloud(0.017, 0.62, 572 + seed) * 0.34 + cloud(0.0045, 0.6, 574 + seed) * 0.16 + rim + cloud(0.34, 0.45, 577 + seed).step(0.62, 0.36) * far.clone().step(0.94, 0.80) * -0.075;
    let cut = 0.700 - 0.030 * a;
    let mut m = enamel(c, 0., seed);
    m.layers.truncate(1);
    m.layers.extend([
        Layer { color: one([0.70, 0.60, 0.44]), rough: Some(Field::Num(0.42)), mask: Some((cloud(0.20, 0.62, 575 + seed).step(0.50, 0.80) * 0.45 + far.step(0.80, 1.0) * 0.25) * (0.35 + 0.65 * a)), multiply: true, ..Default::default() },
        // Rust stains the glass round each chip; then the grey ground coat, thin and ragged; then the board, black, brown where wet got in.
        Layer { color: one([0.60, 0.36, 0.18]), mask: Some(off.clone().step(cut - 0.050, cut) * 0.55), multiply: true, ..Default::default() },
        Layer { color: one([0.27, 0.27, 0.28]), rough: Some(Field::Num(0.5)), height: Some(Field::Num(-0.0004)), mask: Some(off.clone().step(cut - 0.004, cut)), ..Default::default() },
        Layer { color: Some(Paint::Ramp(cloud(0.012, 0.7, 576 + seed), vec![[0.020, 0.017, 0.015], [0.045, 0.030, 0.022], [0.13, 0.058, 0.026]])), rough: Some(Field::Num(0.80)), height: Some(Field::Num(-0.0010)), mask: Some(off.step(cut + 0.010, cut + 0.016)), ..Default::default() },
    ]);
    m
}
