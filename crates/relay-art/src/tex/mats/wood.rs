//! A sawn board of any tree: rings and knots, fibres and pores, dirt that stays in the grain, the end grain where it was
//! cut across, and what sun, feet and hands did to it since.

use super::*;
use crate::tex::planks;

pub(super) fn wood(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    let kind = kind_of(o, "wood").unwrap_or("oak");
    // Its colour, how far apart its years are, how dark their lines, how many knots, how open its pores.
    let (own, ring, line, knots, pore) = match kind {
        "pine" => ("#ab9170", 0.0075, 0.82, 0.45, 0.1),
        "walnut" => ("#5d4433", 0.0060, 0.75, 0.12, 0.7),
        "ash" => ("#ab9779", 0.0062, 1., 0.12, 0.8),
        "mahogany" => ("#643621", 0.0055, 0.45, 0.04, 0.7),
        "weathered" => ("#846a4c", 0.0068, 1.1, 0.35, 0.5),
        _ => ("#8d6c48", 0.0058, 0.62, 0.14, 1.),
    };
    let tree = match kind { "pine" => "pine", "walnut" | "mahogany" => "finewood", "weathered" => "weathered", _ => "oak" };
    // Left out in the open: grey thread by thread, and its soft wood gone from between its rings.
    let grey = if kind == "weathered" { (0.45 + age).min(1.) } else { ((age - 0.3).max(0.) / 0.7).powf(1.4) };
    let c = to(l.color.unwrap_or_else(|| h(own)), h("#5c5347"), 0.55 * grey);
    // What is wider than a tree is joined of boards, each of another log.
    let boards = match l.boards { None => planks::WIDE * l.scale, Some(w) if w > 0. => w, Some(_) => planks::WHOLE };
    let log = |k| Field::Noise(Pattern { wide: knots, share: 0.5, seed: l.seed, boards, ..Pattern::new(k, ring * l.scale) });
    let of = |k| Field::Noise(Pattern { boards, ..Pattern::new(k, 1.) });
    let hair = |size: f64, long: f64, gain: f64, warp: f64, k: u32| match o.hair(size, long, gain, warp, k) { Field::Noise(p) => Field::Noise(Pattern { boards, ..p }), f => f };
    let (rings, knot, end, joint, board) = (log(Kind::Rings), log(Kind::Knots), of(Kind::End), of(Kind::Joint), of(Kind::Board));
    let (fibre, broad, thin) = (hair(0.0032, 34., 0.80, 0.05, 61), hair(0.024, 14., 0.62, 0.15, 67), hair(0.0012, 22., 0.65, 0., 70));
    // A year's line is sharp on one side; the open pores lie along it, short and dark.
    let year = rings.clone().step(0.30, 0.95);
    let pores = hair(0.0008, 11., 0.5, 0., 62).step(0.50, 0.62) * (rings.clone() * 0.9 + broad.clone() * 0.45).step(0.30, 0.66) * (0.72 * pore);
    let checks = Field::Noise(Pattern { octaves: 5, rough: 0.5, warp: 0.1, stretch: [26., 1., 1.], boards, ..o.pattern(Kind::Fibres, 0.011, 68) });
    let rays = if kind == "oak" { hair(0.0026, 5., 0.5, 0.35, 75).step(0.64, 0.78) * o.cloud(0.12, 0.5, 0.3, 76).step(0.48, 0.66) } else { Field::Num(0.) };
    // A crack is where that noise crosses its middle.
    let checks = checks.curve(&[[0.474, 0.], [0.496, 1.], [0.504, 1.], [0.526, 0.]]) * hair(0.05, 6., 0.5, 0., 69).step(0.58 - 0.05 * age, 0.72 - 0.05 * age);
    let low = Field::Ao(0.05).turned().step(0.1, 0.8) * 0.55 + Field::Cavity(0.012) * 0.6 + Field::mark("low") * 0.4;
    // The soft wood between, which goes first.
    let groove = sum(vec![(fibre.clone(), 0.6), (thin.clone(), 0.3), (rings.clone(), -0.1)]);
    let tone = o.cloud(0.28, 0.5, 0.3, 63);
    // Mahogany is furniture: varnished, and rubbed for years.
    let r = o.rough(if kind == "mahogany" { 0.46 } else { 0.62 });
    let fibre_all = fibre.clone();
    let mut v = vec![
        o.on(tree, Layer {
            color: Some(Paint::Ramp(year * (0.56 * line) + fibre.clone() * 0.36 + thin.clone() * 0.34 + broad.clone() * 0.16 + tone.clone() * 0.12 + Field::Num(-0.18), vec![shade(c, 1.5, 0.20), shade(c, 1.18, 0.12), shade(c, 0.92, 0.08), shade(c, 0.56, 0.10), shade(c, 0.24, 0.2)])),
            rough: Some(fibre.clone() * 0.16 + o.cloud(0.06, 0.62, 0.3, 64) * 0.16 + Field::Num(r - 0.16)),
            metal: Some(Field::Num(0.)),
            height: Some(rings.clone() * -(6e-5 + 6e-4 * grey) + fibre.clone() * -(1.6e-4 + 5e-4 * grey) + broad.clone() * 1.6e-4),
            ..Default::default()
        }),
        // Each board is of another tree, or another side of it: one half as dark again, one paler by a third, redder or greyer.
        Layer { color: Some(Paint::Ramp(board.clone(), vec![[0.50, 0.46, 0.42], [0.72, 0.69, 0.66], [0.94, 0.92, 0.90], [1.10, 1.09, 1.06], [1.36, 1.35, 1.30]])), mask: Some(Field::Num(0.88)), multiply: true, ..Default::default() },
        stain([0.74, 0.56, 0.42], Field::Wave { of: Box::new(board.clone()), period: 0.14 }.step(0.35, 1.0) * 0.55),
        Layer { color: one([0.72, 0.78, 0.84]), mask: Some(Field::Wave { of: Box::new(board), period: 0.31 }.step(0.55, 1.0) * (0.45 + 0.4 * age)), multiply: true, ..Default::default() },
        Layer { color: one(shade(to(c, h("#5a2f16"), 0.5), 0.42, 0.)), rough: Some(Field::Num(r - 0.06)), mask: Some(knot * 0.8), ..Default::default() },
        Layer { color: one(shade(c, 0.20, 0.2)), height: Some(Field::Num(-1.5e-4)), mask: Some(pores), ..Default::default() },
        // Oak's rays, cut through: small pale flakes that shine, a swarm on one side of a board and none on another.
        Layer { color: one(to(shade(c, 1.45, 0.05), h("#c9a878"), 0.25)), rough: Some(Field::Num(r - 0.20)), mask: Some(rays * (0.24 * (1. - grey))), ..Default::default() },
        // Where two boards meet: their edges a little round, a dark line between, and what collects along it.
        Layer { height: Some(joint.clone().curve(&[[0.25, 0.], [0.72, -3.5e-4], [0.86, -1.5e-3], [1., -1.6e-3]])), ..Default::default() },
        stain([0.30, 0.24, 0.19], joint.clone().step(0.05, 0.95) * (broad.clone() * 0.8 + Field::Num(0.45)) * (0.35 + 0.5 * dirt)),
        Layer { color: one(shade(c, 0.07, 0.35)), rough: Some(Field::Num(0.9)), mask: Some(joint.clone().step(0.62, 0.84) * 0.94), ..Default::default() },
        // What was wiped over it for years stays in the grain.
        Layer { color: one([0.075, 0.05, 0.036]), rough: Some(Field::Num(r + 0.14)), height: Some(Field::Num(-6e-5)), mask: Some((groove.clone() + (o.cloud(0.30, 0.5, 0.3, 77) + Field::Num(-0.5)) * 0.35 + (broad.clone() + Field::Num(-0.5)) * 0.25 + low.clone() * 0.25).step(0.50, 0.74) * (0.10 + 0.42 * dirt)), multiply: true, ..Default::default() },
        // Cut across it drinks what falls on it: darker, dull, rough.
        Layer { color: one([0.38, 0.30, 0.24]), rough: Some(Field::Num(0.88)), height: Some(o.cloud(0.0016, 0.7, 0., 60) * 3e-4), mask: Some(end * 0.75), multiply: true, ..Default::default() },
        Layer { color: one(shade(c, 0.10, 0.3)), height: Some(Field::Num(-6e-4)), mask: Some(checks * (0.25 + 0.7 * age.max(grey)).min(1.)), ..Default::default() },
    ];
    if grey > 0. {
        let sun = (sum(vec![(tone, 0.28), (broad.clone(), 0.30), (fibre.clone(), 0.55)]) + low.clone() * -0.45).step(0.72 - 0.80 * grey, 1.12 - 0.80 * grey) * Field::mark("broken").turned();
        v.push(o.on("weathered", Layer { color: Some(Paint::Ramp(sum(vec![(fibre.clone(), 0.8), (broad.clone(), 0.3), (rings, 0.25)]), vec![h("#a09a8f"), h("#8b847a"), h("#6f695f"), h("#4f4a43"), h("#2d2a26")])), rough: Some(Field::Num(0.88)), mask: Some(sun * (grey * 1.5).min(0.9)), ..Default::default() }));
    }
    // Where it broke it is as it was inside: pale, dry and all fibres.
    v.push(o.on("weathered", Layer { color: Some(Paint::Ramp(hair(0.0024, 30., 0.7, 0.05, 71), vec![shade(c, 0.7, 0.), shade(c, 1.35, 0.05), shade(c, 1.7, 0.1)])), rough: Some(Field::Num(0.88)), mask: Some(Field::mark("broken") * 0.9), ..Default::default() }));
    if wear > 0. {
        let k = (wear * 3.).min(1.);
        // Handled: its pores closed, darker, a little shine. Then the edges, worn round and pale, fibre by fibre.
        let held = Field::mark("use") * (o.cloud(0.07, 0.5, 0.3, 60) * 0.5 + Field::Num(0.65)) * ((0.45 + 0.5 * wear) * (1. - 0.5 * grey));
        v.push(Layer { color: one([0.55, 0.46, 0.37]), rough: Some(Field::Num(r - 0.22)), mask: Some(((o.cloud(0.13, 0.5, 0.3, 59) + Field::Edge(0.03) * 0.25).step(0.55, 0.85) * ((0.1 + 0.5 * wear) * (1. - 0.8 * grey))).max(held)), multiply: true, ..Default::default() });
        let fibre_ = fibre.clone();
        let chew = (Field::Rim(0.0036) * (o.proud() * 0.7 + Field::Num(0.3)) * (o.lengths(83) * 0.75 + Field::Num(0.35))).max(Field::mark("edge") * 0.9).max(joint.curve(&[[0.20, 0.], [0.45, 0.62], [0.62, 0.62], [0.72, 0.]])) * (0.55 + 0.5 * wear) + (fibre.clone() + Field::Num(-0.5)) * 0.7 + (o.cloud(0.035, 0.66, 0.3, 73) + Field::Num(-0.5)) * 0.9;
        v.push(Layer { color: Some(Paint::Ramp(sum(vec![(fibre_, 0.7), (thin, 0.3)]), vec![to(shade(c, 1.9, 0.15), h("#c2ae8e"), 0.35), shade(c, 1.35, 0.12), shade(c, 0.8, 0.)])), rough: Some(Field::Num(r + 0.10)), mask: Some(chew.step(0.62 - 0.34 * wear, 0.98 - 0.34 * wear) * (0.8 * k)), ..Default::default() });
        // Knocks come where a thing is knocked: a swarm of nicks at an edge or where it was set down, clean wood elsewhere. A nick is
        // short and dark with old dirt; a scrape is long, faint and pale, its fibres torn and not yet soiled.
        let struck = (o.cloud(0.13, 0.58, 0.3, 74).step(0.62, 0.74) + Field::Edge(0.025) * o.lengths(83) * 0.5 + Field::mark("use") * 0.4).most(1.);
        v.push(Layer { color: one([0.17, 0.13, 0.10]), height: Some(Field::Num(-2.2e-4)), mask: Some(o.scratches(0.034, 0.0008, 0.25 + 0.5 * wear, 65).step(0., 0.7) * struck.clone() * (0.5 * k)), multiply: true, ..Default::default() });
        v.push(Layer { color: one(shade(c, 1.45, 0.12)), rough: Some(Field::Num(r + 0.08)), height: Some(Field::Num(-8e-5)), mask: Some(o.scratches(0.15, 0.0009, 0.15 + 0.35 * wear, 78) * (fibre.clone().step(0.35, 0.65) * 0.6 + Field::Num(0.2)) * (0.42 * k)), ..Default::default() });
        v.push(Layer { height: Some(Field::Num(-4.5e-4)), color: one([0.62, 0.56, 0.50]), multiply: true, mask: Some(Field::Noise(Pattern { share: 0.10 + 0.22 * wear, warp: 0.15, ..o.pattern(Kind::Spots, 0.014, 66) }) * o.cloud(0.09, 0.6, 0.3, 58).step(0.54, 0.66) * k), ..Default::default() });
    }
    // Spilt, wet and dried again; and dirt in the corners, more of it along the grain.
    v.push(stain([0.20, 0.145, 0.095], hair(0.05, 7., 0.66, 0.1, 57).step(0.60 - 0.12 * dirt, 0.92 - 0.12 * dirt) * (0.45 * dirt)));
    v.push(o.on("dirt", coat(h("#17120d"), 0.86, 0., (low + (o.cloud(0.04, 0.68, 0.3, 72) + Field::Num(-0.5)) * 0.6 + (groove + Field::Num(-0.5)) * 0.35).step(0.25, 0.95) * ((0.25 + 0.85 * dirt) * (dirt * 8.).min(1.)).min(0.95))));
    // Iron and the oak's own acid make ink: blue-black close round a strap or a nail, and grime that no brush reaches beside it.
    let iron = Field::Beside { r: 0.030, of: Vec::new() };
    let uneven = (o.cloud(0.018, 0.66, 0.3, 81) + Field::Num(-0.5)) * 0.8 + (fibre_all + Field::Num(-0.5)) * 0.5;
    v.push(Layer { color: one([0.26, 0.24, 0.24]), rough: Some(Field::Num(r + 0.12)), mask: Some((iron.clone() + uneven.clone() * iron.clone().step(0., 0.3)).step(0.42, 1.05) * (0.60 + 0.35 * dirt.max(age))), multiply: true, ..Default::default() });
    v.push(stain([0.52, 0.45, 0.38], (iron.clone() + uneven * iron.step(0., 0.2)).step(0.05, 0.80) * (0.25 + 0.45 * dirt)));
    if l.moss.unwrap_or(0.) > 0. {
        v.extend(stone::aged(&Of(&Look { age: 0., wear: 0., dirt: 0., ..l.clone() }), c, l.moss.unwrap_or(0.)));
    }
    v
}
