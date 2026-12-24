//! What grafts are painted with when nobody says: wet flesh that goes dark down a throat, yellowed
//! teeth, horn, an eye. Each is a `tex.like(...)` of its own, so a recipe can ask for it in a colour.

use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::{Layer, Paint, Rgb};

/// The kinds, with the material each is for.
pub const KINDS: [(&str, &str); 5] = [("flesh", "Flesh"), ("fang", "Fang"), ("horn", "Horn"), ("eyeball", "Eyeball"), ("bone", "Bone")];

/// The coats of one. `color`: its main colour.
pub fn coats(kind: &str, color: Option<Rgb>, rough: Option<f64>, dirt: f64, seed: u32) -> Option<Vec<Layer>> {
    let h = |c: &str| crate::tex::mats::hex(c).unwrap_or([0.5; 3]);
    let own = |c: &str| color.unwrap_or_else(|| h(c));
    let one = |c: Rgb| Some(Paint::One(c));
    let n = |kind: Kind, size: f64, s: u32| Field::Noise(Pattern { octaves: 5, seed: seed.wrapping_mul(131).wrapping_add(s), ..Pattern::new(kind, size) });
    let num = Field::Num;
    let by = |c: Rgb, k: f64| c.map(|x| (x * k).min(1.));
    let tint = |c: Rgb, mask: Field| Layer { color: one(c), multiply: true, mask: Some(mask), ..Default::default() };
    let along = || Field::mark("grown");
    Some(match kind {
        "flesh" => {
            let c = own("#7d2320");
            let blotch = (n(Kind::Fbm, 0.055, 1) * 0.65 + n(Kind::Fbm, 0.012, 2) * 0.5).step(0.22, 0.95);
            let veins = n(Kind::Ridge, 0.045, 3).step(0.88, 0.99);
            let bumps = n(Kind::Smooth, 0.0055, 4);
            vec![
                Layer { color: Some(Paint::Ramp(blotch.clone(), vec![[c[0] * 0.20, c[1] * 0.16, c[2] * 0.3], by(c, 0.42), c, [(c[0] * 1.25).min(1.), c[1] * 2.8 + 0.02, c[2] * 2.6 + 0.02], [(c[0] * 1.7).min(1.), c[1] * 8. + 0.06, c[2] * 6.5 + 0.05]])),
                    rough: Some(num(rough.unwrap_or(0.18)) + n(Kind::Fbm, 0.02, 5) * 0.16), metal: Some(num(0.)), height: Some(bumps * 4.5e-4 + blotch * 1.1e-3 + n(Kind::Fbm, 0.0022, 6) * 1.6e-4), ..Default::default() },
                Layer { color: one([0.16, 0.012, 0.028]), height: Some(num(2.5e-4)), mask: Some(veins * 0.55), ..Default::default() },
                // Yellowish slime in the creases, and spit that shines.
                Layer { color: one([0.42, 0.24, 0.09]), rough: Some(num(0.1)), mask: Some(Field::Cavity(0.012) * n(Kind::Fbm, 0.03, 7).step(0.45, 0.7) * 0.45), ..Default::default() },
                Layer { rough: Some(num(0.05)), mask: Some(n(Kind::Fbm, 0.017, 8).step(0.52, 0.62) * along().step(0.6, 0.3) * 0.8), ..Default::default() },
                tint([0.30, 0.10, 0.12], Field::Cavity(0.02) * 0.8),
                // Down into the dark.
                tint([0.34, 0.16, 0.18], along().step(0.10, 0.55)),
                Layer { rough: Some(num(0.9)), ..tint([0.05, 0.03, 0.04], along().step(0.40, 0.90)) },
            ]
        }
        "fang" => {
            let c = own("#d9c08a");
            let grain = Field::Noise(Pattern { seed: seed + 11, octaves: 4, ..Pattern::new(Kind::Fbm, 0.012) });
            let s = along() + (grain.clone() - num(0.5)) * 0.55 + num(0.03);
            vec![
                Layer { color: Some(Paint::Ramp(s.clone(), vec![[c[0] * 0.34, c[1] * 0.20, c[2] * 0.12], [c[0] * 0.62, c[1] * 0.46, c[2] * 0.30], by(c, 0.92), [c[0], c[1] * 1.04, c[2] * 1.22], [(c[0] * 1.1).min(1.), (c[1] * 1.2).min(1.), (c[2] * 1.6).min(1.)]])),
                    rough: Some(num(rough.unwrap_or(0.24)) + grain.clone() * 0.22), metal: Some(num(0.)), height: Some(n(Kind::Fbm, 0.004, 12) * 1.8e-4 + n(Kind::Ridge, 0.02, 13) * 2e-4), ..Default::default() },
                // Cracks along it with dirt in them, brown spots, and what has dried on at the root.
                Layer { color: one([0.10, 0.05, 0.025]), height: Some(num(-2e-4)), mask: Some(n(Kind::Ridge, 0.017, 14).step(0.965, 1.) * 0.55), ..Default::default() },
                Layer { color: one([0.20, 0.10, 0.04]), mask: Some(n(Kind::Fbm, 0.008, 15).step(0.60, 0.78) * (num(1.) - along()) * 0.6), ..Default::default() },
                Layer { color: one([0.13, 0.018, 0.012]), rough: Some(num(0.2)), mask: Some((along() + (n(Kind::Fbm, 0.009, 16) - num(0.5)) * 0.5).step(0.34, 0.12) * (0.55 + 0.4 * dirt)), ..Default::default() },
            ]
        }
        "horn" => {
            let c = own("#6d5a45");
            let long = Field::Noise(Pattern { seed: seed + 21, octaves: 5, ..Pattern::new(Kind::Fbm, 0.022) });
            let s = along() + (long.clone() - num(0.5)) * 0.5;
            vec![
                Layer { color: Some(Paint::Ramp(s, vec![by(c, 0.42), by(c, 0.9), [c[0] * 1.25, c[1] * 1.2, c[2] * 1.1], by(c, 0.7), by(c, 0.25)])), rough: Some(num(rough.unwrap_or(0.42)) + long * 0.22), metal: Some(num(0.)), height: Some(n(Kind::Fbm, 0.005, 22) * 3.5e-4 + n(Kind::Ridge, 0.018, 23) * 3e-4), ..Default::default() },
                Layer { color: one(by(c, 0.12)), rough: Some(num(0.9)), mask: Some(Field::Cavity(0.01) * 0.85), ..Default::default() },
                Layer { color: one([(c[0] * 1.9 + 0.1).min(1.), (c[1] * 1.9 + 0.09).min(1.), (c[2] * 1.8 + 0.07).min(1.)]), rough: Some(num(0.35)), mask: Some(Field::Edge(0.006) * n(Kind::Fbm, 0.012, 24).step(0.4, 0.7) * 0.55), ..Default::default() },
                Layer { color: one([0.07, 0.03, 0.02]), mask: Some(along().step(0.14, 0.02) * 0.6), ..Default::default() },
            ]
        }
        "bone" => bone(own("#bdb29d"), rough, dirt, seed, along().step(0., 0.7) * 0.45 + num(0.34), None),
        "eyeball" => {
            let c = own("#b98a1f");
            let x = Field::mark("grown") * 2. - num(1.);
            let y = Field::mark("round") * 2. - num(1.);
            // Radians from its front.
            let a = (x.clone() * x + y.clone() * y).pow(0.5) * 3.2;
            let r0 = 0.56;
            let ring = a.clone() * (1. / r0);
            let rays = Field::Noise(Pattern { octaves: 3, seed: seed + 31, ..Pattern::new(Kind::Fbm, 0.0016) });
            vec![
                Layer { color: Some(Paint::Ramp(a.clone().step(0.6, 1.2), vec![h("#e9dccb"), h("#dcb9a4"), h("#a84c3c")])), rough: Some(num(0.05) + n(Kind::Fbm, 0.01, 33) * 0.12), metal: Some(num(0.)), height: Some(num(0.)), ..Default::default() },
                Layer { color: one([0.62, 0.07, 0.05]), mask: Some(n(Kind::Ridge, 0.0048, 32).step(0.86, 0.98) * a.step(0.6, 0.95) * 0.7), ..Default::default() },
                Layer { color: Some(Paint::Ramp(ring.clone() * 0.86 + (rays - num(0.5)) * 0.35, vec![by(c, 0.15), by(c, 0.5), by(c, 1.35), c, by(c, 0.6), by(c, 0.08)])), mask: Some(ring.clone().step(1.06, 0.95)), ..Default::default() },
                Layer { color: one([0.003; 3]), mask: Some(ring.step(0.46, 0.38)), ..Default::default() },
            ]
        }
        _ => return None,
    })
}

/// Old bone, `tone` from dark to pale over it, where `mask` says; all over without one.
fn bone(c: Rgb, rough: Option<f64>, dirt: f64, seed: u32, tone: Field, mask: Option<Field>) -> Vec<Layer> {
    let n = |kind: Kind, size: f64, s: u32| Field::Noise(Pattern { octaves: 5, seed: seed.wrapping_mul(131).wrapping_add(s), ..Pattern::new(kind, size) });
    let num = Field::Num;
    let by = |k: f64, r: f64, b: f64| [(c[0] * k).min(1.), (c[1] * k * r).min(1.), (c[2] * k * b).min(1.)];
    let on = |f: Field| Some(match &mask { Some(m) => f * m.clone(), None => f });
    let s = tone + (n(Kind::Fbm, 0.028, 41) - num(0.5)) * 0.75 + (n(Kind::Fbm, 0.006, 42) - num(0.5)) * 0.35;
    vec![
        Layer { color: Some(Paint::Ramp(s, vec![by(0.30, 0.80, 0.62), by(0.62, 0.92, 0.82), by(0.92, 1., 0.98), by(1.12, 1.02, 1.08)])), rough: Some(num(rough.unwrap_or(0.52)) + n(Kind::Fbm, 0.012, 43) * 0.26), metal: Some(num(0.)),
            height: Some(n(Kind::Fbm, 0.003, 44) * 2.4e-4 + n(Kind::Cells, 0.0022, 45).step(0.45, 0.1) * n(Kind::Fbm, 0.02, 46).step(0.45, 0.6) * -2.8e-4), mask: mask.clone(), ..Default::default() },
        // Hair cracks, dirt where it is low, and edges worn pale.
        Layer { color: Some(Paint::One([0.075, 0.045, 0.03])), height: Some(num(-2.5e-4)), mask: on(n(Kind::Cracks, 0.016, 47).step(0.05, 0.) * n(Kind::Fbm, 0.03, 48).step(0.42, 0.6) * 0.8), ..Default::default() },
        Layer { color: Some(Paint::One([0.085, 0.05, 0.035])), rough: Some(num(0.8)), mask: on(Field::Cavity(0.005) * (0.45 + 0.5 * dirt)), ..Default::default() },
        Layer { color: Some(Paint::One(by(1.28, 1.02, 1.04))), rough: Some(num(0.42)), mask: on(Field::Edge(0.004) * 0.6), ..Default::default() },
    ]
}

/// What a crust is on the skin it grows out of: bone where a plate is, and round it the skin sore and drawn.
pub fn crusted(color: Option<Rgb>, seed: u32) -> Vec<Layer> {
    let num = Field::Num;
    let there = || Field::mark("crust");
    let rough = Field::Noise(Pattern { octaves: 4, seed: seed.wrapping_add(91), ..Pattern::new(Kind::Fbm, 0.005) }) * 0.10 - num(0.05);
    let mut v = vec![
        Layer { color: Some(Paint::One([0.62, 0.36, 0.36])), multiply: true, mask: Some(there().step(0.06, 0.40) * 0.85), ..Default::default() },
        Layer { rough: Some(num(0.34)), mask: Some(there().step(0.2, 0.42) * 0.6), ..Default::default() },
    ];
    let c = color.unwrap_or_else(|| crate::tex::mats::hex("#bdb29d").unwrap_or([0.5; 3]));
    v.extend(bone(c, None, 0.6, seed, Field::mark("plate") * 0.40 + there().step(0.5, 1.) * 0.30 + num(0.08), Some((there() + rough).step(0.42, 0.52))));
    // The cracks between plates go down into the dark.
    v.push(Layer { color: Some(Paint::One([0.16, 0.085, 0.08])), rough: Some(num(0.62)), multiply: true, mask: Some(there().step(0.42, 0.5) * there().step(0.76, 0.60) * 0.92), ..Default::default() });
    // Near its edge what is under it shows through, and all of it is stained in patches.
    let patch = Field::Noise(Pattern { octaves: 5, seed: seed.wrapping_add(92), ..Pattern::new(Kind::Fbm, 0.05) });
    v.push(Layer { color: Some(Paint::One([0.60, 0.44, 0.42])), multiply: true, mask: Some(there().step(0.40, 0.50) * there().step(0.86, 0.52) * 0.75), ..Default::default() });
    v.push(Layer { color: Some(Paint::One([0.66, 0.58, 0.52])), multiply: true, mask: Some(there().step(0.42, 0.5) * patch.step(0.46, 0.72) * 0.7), ..Default::default() });
    v
}
