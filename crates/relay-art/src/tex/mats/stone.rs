//! Quarried stone: relief that light can lie in, one calm tone a block and no two blocks alike, and the same years over all
//! of it: breaks, a dark skin where no rain comes, streaks where it runs, lichen, and moss in the joints.

use super::*;

/// Blocks of one quarry are not of one bed: some darker, some warmer.
fn each_block() -> [Layer; 2] {
    [stain([0.40, 0.35, 0.28], Field::Part * 0.55), stain([0.69, 0.51, 0.32], Field::Wave { of: Box::new(Field::Part), period: 0.175 } * 0.42)]
}

/// Hairline cracks far apart, dark and sharp.
fn cracks(o: &Of, c: Rgb, k: u32) -> Layer {
    let line = Field::Noise(Pattern { octaves: 6, rough: 0.5, warp: 0.35, ..o.pattern(Kind::Ridge, 0.55, k) }).step(0.991, 0.997);
    Layer { color: one(shade(c, 0.14, 0.)), height: Some(Field::Num(-2e-3)), mask: Some(line * o.cloud(0.4, 0.5, 0.3, k + 1).step(0.52, 0.60) * (0.3 + 0.7 * o.0.age.clamp(0., 1.))), ..Default::default() }
}

pub(super) fn limestone(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let c = l.color.unwrap_or_else(|| h("#8c8474"));
    let r = o.rough(0.85);
    let (mott, grit) = (o.cloud(0.045, 0.66, 0.3, 402), o.cloud(0.0070, 0.78, 0.2, 401));
    let mut v = vec![o.on("limestone", Layer {
        color: Some(Paint::Ramp(sum(vec![(o.cloud(0.35, 0.55, 0.3, 403), 0.45), (mott.clone(), 0.30), (grit.clone(), 0.35)]), vec![shade(c, 0.62, 0.), shade(c, 0.84, 0.), c, shade(c, 1.14, 0.04), shade(c, 1.36, 0.1)])),
        rough: Some(mott.clone() * 0.14 + Field::Num(r - 0.05)),
        metal: Some(Field::Num(0.)),
        height: Some(o.cloud(0.075, 0.62, 0.3, 405) * 4.5e-3 + mott * 1.8e-3 + grit * 1.5e-3),
        ..Default::default()
    })];
    v.extend(each_block());
    v.extend([
        // Iron in some beds.
        Layer { color: one(to(c, h("#8c6a42"), if l.color.is_some() { 0.3 } else { 0.55 })), mask: Some(o.cloud(0.17, 0.66, 0.3, 406).step(0.60, 0.86) * 0.35), ..Default::default() },
        // Where shells were: pits, in some places more than others.
        Layer { color: one(shade(c, 0.22, 0.)), rough: Some(Field::Num(0.95)), height: Some(Field::Num(-2.6e-3)), mask: Some(Field::Noise(Pattern { share: 0.5, warp: 0.5, ..o.pattern(Kind::Spots, 0.011, 409) }).step(0.2, 0.8) * o.cloud(0.13, 0.6, 0.3, 410).step(0.44, 0.66) * 0.9), ..Default::default() },
        cracks(o, c, 384),
    ]);
    v.extend(aged(o, c, l.moss.unwrap_or(0.10)));
    v
}

pub(super) fn sandstone(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let c = l.color.unwrap_or_else(|| h("#8c7f69"));
    let r = o.rough(0.9);
    // Laid down in water, a thin bed at a time; the softer ones wash out.
    let (beds, bands) = (o.long(0.024, [22., 22., 1.], 0.62, 0.10, 301), o.long(0.11, [9., 9., 1.], 0.5, 0.3, 302));
    let grit = o.cloud(0.0050, 0.78, 0.2, 303);
    let mut v = vec![o.on("sandstone", Layer {
        color: Some(Paint::Ramp(sum(vec![(beds.clone(), 0.46), (bands.clone(), 0.46), (o.cloud(0.06, 0.68, 0.3, 304), 0.30), (grit.clone(), 0.30)]), vec![shade(c, 0.60, 0.), shade(c, 0.83, 0.), c, shade(c, 1.16, 0.05), shade(c, 1.38, 0.12)])),
        rough: Some(o.cloud(0.03, 0.7, 0., 305) * 0.12 + Field::Num(r - 0.05)),
        metal: Some(Field::Num(0.)),
        height: Some(beds * 2.4e-3 + bands.clone() * 2.2e-3 + o.cloud(0.055, 0.64, 0.3, 306) * 2.6e-3 + grit * 1.2e-3),
        ..Default::default()
    })];
    v.extend(each_block());
    v.extend([
        Layer { color: one(to(c, h("#7a5138"), if l.color.is_some() { 0.3 } else { 0.5 })), mask: Some(bands.step(0.60, 0.80) * o.cloud(0.02, 0.7, 0., 307).step(0.3, 0.65) * 0.5), ..Default::default() },
        Layer { color: one(shade(c, 0.3, 0.)), height: Some(Field::Num(-2.2e-3)), mask: Some(o.holes(0.013, 0.35, 309).step(0.25, 0.85) * o.cloud(0.2, 0.5, 0., 310).step(0.48, 0.66) * 0.8), ..Default::default() },
        cracks(o, c, 386),
    ]);
    v.extend(aged_of(o, "sandstone", c, l.moss.unwrap_or(0.08)));
    v
}

pub(super) fn granite(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let c = l.color.unwrap_or_else(|| h("#83817c"));
    let r = o.rough(0.66);
    let grown = |size, k| Field::Noise(Pattern { warp: 0.5, ..o.pattern(Kind::Crystals, size, k) });
    let (big, small) = (grown(0.0066, 321), grown(0.0032, 322));
    let mut v = vec![
        // Grey quartz and pale feldspar, grown into each other.
        o.on("granite", Layer {
            color: Some(Paint::Ramp(sum(vec![(big.clone(), 0.62), (small.clone(), 0.55), (o.cloud(0.25, 0.55, 0.4, 323), 0.3)]), vec![shade(c, 0.46, 0.), shade(c, 0.76, 0.), c, shade(c, 1.28, 0.1), shade(c, 1.60, 0.2)])),
            rough: Some(sum(vec![(small.clone(), 0.2), (o.cloud(0.05, 0.68, 0.2, 328), 0.25)]) + Field::Num(r - 0.5)),
            metal: Some(Field::Num(0.)),
            // Split, not polished: it stands in steps.
            height: Some(o.cloud(0.070, 0.62, 0.3, 324) * 4.0e-3 + o.cloud(0.014, 0.72, 0.3, 326) * 2.0e-3 + small.clone() * 5e-4),
            ..Default::default()
        }),
        // The rosy feldspar, larger; and black mica, which shines.
        Layer { color: one(to(shade(c, 1.25, 0.), h("#a98a7c"), 0.45)), mask: Some(big.step(0.74, 0.78) * o.cloud(0.02, 0.6, 0., 325).step(0.35, 0.55) * 0.5), ..Default::default() },
        Layer { color: Some(Paint::Ramp(o.cloud(0.0022, 0.7, 0., 329), vec![h("#1b1a1b"), h("#2d2b2b"), h("#4a4644")])), rough: Some(Field::Num(r - 0.25)), height: Some(Field::Num(-2e-4)), mask: Some((small + (o.cloud(0.0014, 0.7, 0., 330) + Field::Num(-0.5)) * 0.16).step(0.21, 0.09) * 0.8), ..Default::default() },
    ];
    v.extend(each_block());
    v.push(cracks(o, c, 388));
    v.extend(aged_of(o, "granite", c, l.moss.unwrap_or(0.)));
    v
}

/// What the years do to any stone, brick, plaster or fired clay whose own colour is `c`.
pub(super) fn aged(o: &Of, c: Rgb, moss: f64) -> Vec<Layer> {
    aged_of(o, "limestone", c, moss)
}

/// The same, broken faces having the fine grain `tile`.
fn aged_of(o: &Of, tile: &str, c: Rgb, moss: f64) -> Vec<Layer> {
    let l = o.0;
    let (age, wear, dirt) = (l.age.clamp(0., 1.), l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.));
    let up = Field::Facing([0., 0., 1.]);
    let low = Field::Ao(0.10).turned().step(0.05, 0.75) * 0.6 + Field::Cavity(0.03) * 0.5 + Field::mark("low") * 0.6;
    let mut v = vec![
        // A fresh break: cleaner, paler, with a grain of its own.
        o.on(tile, Layer { color: Some(Paint::Ramp(o.cloud(0.012, 0.74, 0.3, 201), vec![shade(c, 0.9, 0.), shade(c, 1.3, 0.05), shade(c, 1.6, 0.1)])), rough: Some(Field::Num((o.rough(0.9) + 0.03).min(0.96))), height: Some(o.cloud(0.010, 0.72, 0.3, 202) * 2.0e-3), mask: Some(Field::mark("broken") * 0.9), ..Default::default() }),
    ];
    if age > 0. {
        // What the air leaves: a dark skin where rain never comes; and what rain washed down the sides.
        v.push(stain([0.070, 0.061, 0.048], (low.clone() * 0.9 + o.cloud(0.22, 0.6, 0.3, 204) * 0.55 + (o.cloud(0.012, 0.75, 0., 205) + Field::Num(-0.5)) * 0.5 + Field::Num(-0.1)).step(0.42, 0.95) * (0.12 + 0.80 * age)));
        v.push(stain([0.159, 0.136, 0.102], up.clone().curve(&[[-0.3, 0.], [0., 1.], [0.45, 0.]]) * o.long(0.030, [1., 1., 11.], 0.6, 0.12, 208).step(0.54, 0.78) * o.cloud(0.3, 0.5, 0.3, 209).step(0.40, 0.66) * (0.65 * age)));
    }
    if wear > 0. {
        // Rubbed and washed pale on what stands out.
        let out = Field::Edge(0.016).max(Field::mark("edge")).max(Field::mark("use")) * 0.8 + Field::Raised { wide: 0.02, by: 2.2e-3 } * 0.35 + (o.cloud(0.02, 0.7, 0.3, 210) + Field::Num(-0.5)) * 1.1;
        v.push(Layer { color: one(to(shade(c, 1.5, 0.1), h("#cfc6b2"), 0.2)), rough: Some(Field::Num(o.rough(0.8) - 0.06)), mask: Some(out.step(0.75 - 0.45 * wear, 1.25 - 0.45 * wear) * (0.5 * (wear * 3.).min(1.))), ..Default::default() });
    }
    if moss > 0. {
        // Lichen: pale crusts with a ragged rim, on open faces, a swarm here and none there.
        let crust = o.n(Kind::Cells, 0.034, 216).turned() + (o.cloud(0.006, 0.75, 0., 217) + Field::Num(-0.5)) * 0.55;
        v.push(Layer { color: Some(Paint::Ramp(o.cloud(0.005, 0.72, 0.3, 218), vec![h("#726b5b"), h("#928a74"), h("#ada48b")])), rough: Some(Field::Num(0.95)), height: Some(Field::Num(2.5e-4)), mask: Some(crust.step(0.70, 0.78) * o.cloud(0.16, 0.6, 0.3, 219).step(0.74 - 0.3 * moss, 0.84 - 0.3 * moss) * Field::Ao(0.08).step(0.5, 0.9) * 0.6), ..Default::default() });
    }
    if dirt > 0. {
        v.push(o.on("dirt", coat(h(DIRT), 0.95, 0., (low.clone() + (o.cloud(0.03, 0.7, 0.3, 72) + Field::Num(-0.5)) * 0.9).step(0.35, 1.0) * ((0.2 + 0.8 * dirt) * (dirt * 8.).min(1.)))));
    }
    if moss > 0. {
        // It starts in the joints and on ledges, where water stays, and only with much of it does it climb the open face.
        let wet = low * 0.80 + Field::Cavity(0.05) * 0.25 + up.step(-0.2, 0.8) * 0.18;
        let cut = 1.06 - 0.46 * moss;
        v.push(o.on("moss", Layer {
            color: Some(Paint::Ramp(sum(vec![(o.cloud(0.012, 0.72, 0., 214), 0.8), (o.cloud(0.09, 0.6, 0.3, 220), 0.5)]), vec![h("#191b12"), h("#2a2c1c"), h("#403f29"), h("#5c5840")])), rough: Some(Field::Num(0.97)), height: Some(o.cloud(0.006, 0.7, 0., 215) * 2.2e-3 + Field::Num(6e-4)),
            mask: Some((o.cloud(0.22, 0.52, 0.3, 212) + wet + (o.cloud(0.014, 0.72, 0., 213) + Field::Num(-0.5)) * 0.42).step(cut, cut + 0.07)), ..Default::default()
        }));
    }
    v
}
