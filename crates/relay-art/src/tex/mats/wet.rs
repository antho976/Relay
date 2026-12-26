//! Water on a stuff that is not water. What soaks it up is darker and deeper in colour and shines a little over all its grain, so that a
//! light on it breaks into points. Water that stands is in the hollows of what faces up; what runs is a thread down a side that ends in
//! a drop. Nothing lies in broad mirrors on a side: water does not stay there.

use super::*;

/// `soaks`: how much of it the stuff takes in ([`super::soaks`]).
pub(super) fn wet(o: &Of, soaks: f64) -> Vec<Layer> {
    let d = o.0.damp.clamp(0., 1.);
    let up = Field::Facing([0., 0., 1.]);
    let low = up_down() + Field::Cavity(0.05) * 0.25 + Field::Sunk { wide: 0.045, by: 1.6e-3 } * 0.12;
    let soaked = (o.cloud(0.4, 0.58, 0.5, 220) + low + (o.cloud(0.012, 0.7, 0., 226) + Field::Num(-0.5)) * 0.12).step(0.84 - 0.80 * d, 1.0 - 0.78 * d);
    // The hollows of the painted ground fill first, on what is flat enough to hold them; the shape's own corners on any side hold a line.
    let flat = up.clone().step(0.62, 0.93);
    let hollow = Field::Sunk { wide: 0.045, by: 1.1e-3 } * 0.55 + Field::Sunk { wide: 0.012, by: 5e-4 } * 0.30 + Field::Cavity(0.05) * 0.5;
    // Half a rain already stands in the hollows; the second half only widens it.
    let stood = d.powf(0.6);
    let pool = ((hollow + (o.cloud(0.06, 0.45, 0.4, 222) + Field::Num(-0.5)) * 0.9).step(0.51 - 0.55 * stood, 0.69 - 0.55 * stood) * flat.clone()).max(Field::Cavity(0.010).step(0.35, 0.75) * 0.8);
    // Threads of it: where a noise that is long down the side crosses its middle, here and there, wandering a little.
    let side = up.step(0.80, 0.45);
    let thread = o.long(0.020, [1., 1., 9.], 0.35, 0.10, 221).curve(&[[0.482, 0.], [0.494, 1.], [0.506, 1.], [0.518, 0.]]) * o.long(0.075, [1., 1., 2.2], 0.5, 0.3, 225).step(0.66 - 0.16 * d, 0.76 - 0.16 * d) * side;
    let drops = Field::Noise(Pattern { share: 0.50 * d, warp: 0.10, ..o.pattern(Kind::Spots, 0.0052, 223) });
    let bead = drops.clone().step(0.02, 0.12) * o.cloud(0.06, 0.55, 0.3, 224).step(0.44, 0.60);
    vec![
        // It stands in the finest hollows as a film: stone that shines on each of its wrinkles is foil.
        o.on("none", Layer { level: 0.005, mask: Some(soaked.clone() * 0.66), ..Default::default() }),
        // Its pores are full: half its roughness is gone and none of its grain.
        Layer { color: one(to([1.; 3], [0.27, 0.262, 0.255], soaks)), rough: Some(o.cloud(0.018, 0.66, 0.3, 227).step(0.34, 0.70) * 0.30 + Field::Num(0.16 + 0.08 * soaks)), mask: Some(soaked * 0.94), multiply: true, ..Default::default() },
        o.on("none", Layer { rough: Some(Field::Num(0.06)), height: Some(Field::Num(2.2e-4)), mask: Some(thread * (0.9 * (d * 1.6).min(1.))), fill: 0.7, ..Default::default() }),
        o.on("none", Layer { rough: Some(Field::Num(0.05)), height: Some(drops.pow(0.5) * 7e-4), mask: Some(bead), fill: 0.6, ..Default::default() }),
        // Last, over what fell in it.
        o.on("none", Layer { rough: Some(Field::Num(0.045)), level: 0.014, mask: Some(pool), ..Default::default() }),
    ]
}
