//! Skin of any colour. Every tint in it follows its own tone, so dark skin gets no pale skin's red and yellow.

use super::*;

pub(super) fn skin(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let (wear, dirt) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.));
    // The dead skin on top takes some of the colour out of what is under it.
    let c = shade(l.color.unwrap_or_else(|| h("#c4947a")), 1., 0.17);
    let by = |k: Rgb| [0, 1, 2].map(|i| (c[i] * k[i]).min(1.));
    let r = o.rough(0.42);
    // Blood shows less through dark skin.
    let red = 0.45 + 0.55 * ((0.3 * c[0] + 0.6 * c[1] + 0.1 * c[2]) / 0.35).min(1.);
    let less = |x: f64| 1. - x * red;
    let (flush, deep, sallow) = (by([1., less(0.32), less(0.34)]), by([0.86, less(0.46), less(0.44)]), by([1.05, 1.03, 0.86]));
    let pores = o.fine(Pattern { warp: 0.25, ..o.pattern(Kind::Cracks, 0.0011, 101) }).step(0.03, 0.4);
    let lines = Field::Noise(Pattern { warp: 0.35, stretch: [1.8, 1.8, 1.], ..o.pattern(Kind::Cracks, 0.0036, 120) }).step(0., 0.22);
    let blood = sum(vec![(o.cloud(0.055, 0.55, 0.4, 102), 0.85), (o.cloud(0.014, 0.60, 0.3, 108), 0.24), (o.cloud(0.0024, 0.7, 0., 110), 0.07)]) + Field::Num(-0.08);
    let thin = (Field::Thin(0.02) * 0.5 + Field::Cavity(0.012) * 0.5).step(0., 1.1);
    // Oil comes up in patches; between them it is dry.
    let oil = o.cloud(0.06, 0.55, 0.4, 103) * 0.7 + o.cloud(0.012, 0.66, 0.2, 111) * 0.3;
    let spots = |size: f64, share: f64, warp: f64, k: u32| Field::Noise(Pattern { share, warp, ..o.pattern(Kind::Spots, size, k) });
    vec![
        o.on("skin", Layer {
            color: Some(Paint::Ramp(blood, vec![to(c, flush, 0.5), to(c, flush, 0.2), c, to(c, sallow, 0.6), sallow])),
            rough: Some(oil.step(0.70, 0.34) * 0.20 + o.cloud(0.0034, 0.68, 0., 109) * 0.10 + Field::Num(r - 0.13)),
            metal: Some(Field::Num(0.)),
            height: Some(pores.clone() * 1.8e-5 + lines.clone() * 3e-5 + o.cloud(0.012, 0.5, 0.3, 104) * 1.1e-4 + o.cloud(0.0040, 0.66, 0.2, 112) * 0.3e-4),
            ..Default::default()
        }),
        // Blood nearer the skin where it is thin, and in its folds.
        Layer { color: one(deep), mask: Some(thin * 0.55), ..Default::default() },
        Layer { color: one(shade(c, 0.55, 0.)), mask: Some(lines.step(0.6, 0.) * 0.09 + pores.step(0.5, 0.) * 0.06), ..Default::default() },
        // Small red places.
        Layer { color: one(deep), mask: Some(spots(0.010, 0.18, 0.5, 113).step(0., 0.8) * o.cloud(0.05, 0.55, 0.3, 105).step(0.5, 0.7) * (0.35 * red)), ..Default::default() },
        // Freckles, many and faint; moles, few, dark and two to six millimetres wide (a spot is 0.3 to 1 of its place).
        Layer { color: one(by([0.62, 0.52, 0.46])), mask: Some(spots(0.0042, 0.30, 0.5, 106).step(0.1, 1.) * o.cloud(0.06, 0.6, 0.3, 107).step(0.42, 0.72) * (0.08 + 0.55 * wear)), ..Default::default() },
        Layer { color: one(by([0.40, 0.25, 0.18])), height: Some(Field::Num(1.5e-4)), mask: Some(spots(0.008, 0.002 + 0.004 * wear, 0.3, 114).step(0.1, 0.8) * 0.8), ..Default::default() },
        Layer { color: one(shade(to(c, h(DIRT), 0.4), 0.30, 0.2)), rough: Some(Field::Num(r + 0.1)), mask: Some((Field::Cavity(0.010) * 0.8 + Field::Ao(0.02).turned().step(0.2, 0.9) * 0.4 + Field::mark("low") * 0.3 + (o.cloud(0.02, 0.68, 0.3, 115) + Field::Num(-0.5)) * 0.6).step(0.25, 0.95) * (0.65 * dirt)), ..Default::default() },
    ]
}
