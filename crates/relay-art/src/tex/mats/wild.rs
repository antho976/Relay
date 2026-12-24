//! What grows and what lies outdoors: bark, leaves, grass, moss, snow, crystal, rope, and land painted
//! by its own marks. A leaf and a blade are painted along their UVs, so they want a tile of one metre:
//! `tex.tile("T_Leaves", tex.like("leaf"), size=256, metres=1)` is one leaf.

use super::*;
use crate::tex::field::How;

/// Streaks along the grain, or across it when `long` is under 1; their middle is .5.
fn streak(o: &Of, size: f64, long: f64, octaves: u32, warp: f64, k: u32) -> Field {
    let stretch = if long >= 1. { [long, 1., 1.] } else { [1., 1. / long, 1. / long] };
    Field::Noise(Pattern { stretch, octaves, rough: 0.55, warp, ..o.pattern(Kind::Fibres, size, k) })
}

/// 0 on the lines where a field crosses its middle, 1 from `wide` off them.
fn furrows(f: Field, wide: f64) -> Field {
    f.curve(&[[0.5 - wide, 1.], [0.5 - wide * 0.45, 0.72], [0.5, 0.], [0.5 + wide * 0.45, 0.72], [0.5 + wide, 1.]])
}

/// Longer the way the piece goes that it is on, a bough or a club, not the way the room lies.
fn along(f: Field) -> Field {
    match f { Field::Noise(p) => Field::Noise(Pattern { boards: crate::tex::planks::WHOLE, ..p }), f => f }
}

fn bark(o: &Of, kind: &str) -> Vec<Layer> {
    let l = o.0;
    let moss = l.moss.unwrap_or(match kind { "oak" => 0.35, "pine" | "palm" => 0.05, _ => 0.12 });
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    let grain = streak(o, 0.006, 6., 0, 0.2, 604);
    let mut v = match kind {
        "birch" => {
            let c = own("#cfc8ba");
            // Dark slits across it, in bands; and near its foot and its boughs black that has split.
            let slits = streak(o, 0.011, 0.09, 3, 0.15, 601).step(0.66, 0.74) * o.cloud(0.10, 0.5, 0.2, 602).step(0.42, 0.62);
            let split = streak(o, 0.16, 2.2, 0, 0.5, 603);
            vec![
                o.on("finewood", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.14, 0.6, 0.4, 605), 0.8), (streak(o, 0.02, 0.12, 0, 0.2, 606), 0.5)]), vec![shade(c, 0.62, 0.1), shade(c, 0.86, 0.), c, shade(c, 1.12, 0.1), shade(c, 1.2, 0.1)])), rough: Some(between(o.cloud(0.03, 0.66, 0.2, 607), o.rough(0.62) - 0.1, o.rough(0.62) + 0.14)), metal: Some(Field::Num(0.)), height: Some(streak(o, 0.03, 0.1, 0, 0.2, 608) * 6e-4), ..Default::default() }),
                // Where it peels, the pink under it.
                Layer { color: one(h("#b08a6c")), height: Some(Field::Num(-4e-4)), mask: Some(streak(o, 0.07, 0.25, 0, 0.3, 609).step(0.70, 0.78) * 0.7), ..Default::default() },
                Layer { color: one(h("#2c2723")), rough: Some(Field::Num(0.9)), height: Some(Field::Num(5e-4)), mask: Some(slits * 0.92), ..Default::default() },
                o.on("bark", Layer { color: Some(Paint::Ramp(grain.clone(), vec![h("#15120f"), h("#37302a"), h("#6d655a")])), rough: Some(Field::Num(0.93)), height: Some(grain * 5e-3), mask: Some(split.step(0.72, 0.80)), ..Default::default() }),
            ]
        }
        "pine" => {
            let c = own("#7d5038");
            // Plates that flake off in sheets, a darker crack round each.
            let plates = along(Field::Noise(Pattern { stretch: [2.4, 1., 1.], warp: 0.45, ..o.pattern(Kind::Cracks, 0.075, 611) }));
            let ridge = plates.clone().step(0., 0.34);
            let sheets = along(o.long(0.05, [2., 1., 1.], 0.55, 0.4, 612));
            let steps = Field::Op { how: How::Add, of: [0.4, 0.5, 0.6].map(|x| sheets.clone().step(x, x + 0.025)).to_vec() };
            vec![
                o.on("bark", Layer { color: Some(Paint::Ramp(sum(vec![(steps.clone() * 0.33, 0.7), (o.cloud(0.02, 0.72, 0.2, 613), 0.5), (o.cloud(0.4, 0.5, 0.3, 614), 0.4)]), vec![shade(c, 0.5, 0.15), shade(c, 0.8, 0.1), c, to(shade(c, 1.4, 0.), h("#a08c7a"), 0.35), h("#a39787")])), rough: Some(Field::Num(o.rough(0.88))), metal: Some(Field::Num(0.)), height: Some(ridge.clone() * 9e-3 + steps * 1.4e-3 + o.cloud(0.008, 0.7, 0., 615) * 9e-4), ..Default::default() }),
                Layer { color: one(shade(c, 0.16, 0.2)), rough: Some(Field::Num(0.95)), mask: Some(ridge.turned() * 0.92), ..Default::default() },
            ]
        }
        "palm" => {
            let c = own("#85735a");
            // Rings where its old leaves were.
            let rings = Field::Wave { of: Box::new(Field::Flat(0) + o.cloud(0.3, 0.55, 0.3, 621) * 0.05), period: 0.1 }.curve(&[[0., 0.], [0.12, 0.7], [1., 1.]]) * (o.cloud(0.12, 0.6, 0.3, 623) * 0.5 + Field::Num(0.6));
            vec![
                o.on("bark", Layer { color: Some(Paint::Ramp(sum(vec![(rings.clone(), 0.8), (streak(o, 0.010, 8., 0, 0.2, 622), 0.7)]), vec![shade(c, 0.3, 0.1), shade(c, 0.66, 0.), c, shade(c, 1.35, 0.1), shade(c, 1.6, 0.2)])), rough: Some(Field::Num(o.rough(0.88))), metal: Some(Field::Num(0.)), height: Some(rings.clone() * 9e-3 + grain * 1.6e-3), ..Default::default() }),
                Layer { color: one(shade(c, 0.28, 0.1)), mask: Some(rings.step(0.25, 0.08) * 0.85), ..Default::default() },
            ]
        }
        "dead" => {
            let c = own("#837a6d");
            // Ridges that part and meet again round deep furrows, and are cracked across.
            let deep = furrows(streak(o, 0.075, 5., 6, 0.45, 631), 0.17);
            let small = furrows(streak(o, 0.024, 5., 5, 0.4, 632), 0.12);
            let across = furrows(streak(o, 0.05, 0.35, 5, 0.5, 633), 0.05);
            let body = deep * (small * 0.45 + Field::Num(0.55)) * (across * 0.25 + Field::Num(0.75)) * (o.cloud(0.02, 0.74, 0.2, 636) * 0.5 + Field::Num(0.72));
            vec![
                o.on("bark", Layer { color: Some(Paint::Ramp(body.clone(), vec![shade(c, 0.12, 0.1), shade(c, 0.30, 0.05), shade(c, 0.72, 0.), c, to(shade(c, 1.5, 0.3), h("#8c8272"), 0.5)])), rough: Some(between(o.cloud(0.03, 0.7, 0., 634), o.rough(0.9) - 0.08, 0.97)), metal: Some(Field::Num(0.)), height: Some(body.clone() * 5e-3 + grain.clone() * 1.8e-3), ..Default::default() }),
                Layer { color: Some(Paint::Ramp(grain, vec![shade(c, 0.5, 0.), shade(c, 1.7, 0.3)])), mask: Some(body.step(0.5, 0.9) * 0.45), ..Default::default() },
                stain(h("#7d6a56"), o.cloud(0.3, 0.6, 0.4, 635).step(0.45, 0.8) * 0.7),
            ]
        }
        _ => {
            let c = own("#63523f");
            // Long plates side by side, flat on top and cracked themselves, a deep dark cleft round each.
            let plates = |size: f64, long: f64, warp: f64, k: u32| along(Field::Noise(Pattern { stretch: [long, 1., 1.], warp, ..o.pattern(Kind::Cracks, size, k) }));
            let big = plates(0.055, 7., 0.4, 631);
            let small = plates(0.025, 5., 0.52, 632);
            let rough = along(o.long(0.016, [3.5, 1., 1.], 0.8, 0., 633));
            let body = big.clone().step(0., 0.28) * (small.step(0., 0.16) * 0.30 + Field::Num(0.70)) * (along(o.long(0.05, [2.5, 1., 1.], 0.7, 0.5, 636)) * 0.5 + Field::Num(0.75));
            let tone = body.clone() * 0.62 + rough.clone() * 0.55 + o.cloud(0.35, 0.6, 0., 635) * 0.30 + grain.clone() * 0.10 + Field::Num(-0.42);
            vec![
                o.on("bark", Layer { color: Some(Paint::Ramp(tone, vec![shade(c, 0.12, 0.1), shade(c, 0.32, 0.05), shade(c, 0.78, 0.), shade(c, 1.2, 0.05), to(shade(c, 1.75, 0.3), h("#a29480"), 0.5)])), rough: Some(body.clone() * -0.10 + Field::Num(o.rough(0.95))), metal: Some(Field::Num(0.)), height: Some(body * 1.6e-2 + rough * 4e-3 + grain * 1.2e-3), ..Default::default() }),
                Layer { color: one(shade(c, 0.10, 0.1)), mask: Some(big.step(0.06, 0.) * 0.8), ..Default::default() },
                stain(h("#7d6a56"), o.cloud(0.3, 0.6, 0.4, 634).step(0.5, 0.85) * 0.5),
            ]
        }
    };
    if moss > 0. {
        // On one side, in patches, and more where it is sheltered.
        let cut = 0.86 - 0.36 * moss;
        v.push(o.on("moss", Layer { color: Some(Paint::Ramp(o.cloud(0.010, 0.72, 0., 641), vec![h("#23291a"), h("#3d4a24"), h("#65703a"), h("#8b8f56")])), rough: Some(Field::Num(0.96)), height: Some(o.cloud(0.005, 0.7, 0., 642) * 2.5e-3), mask: Some(o.cloud(0.26, 0.7, 0.3, 643).step(cut, cut + 0.14) * 0.85), ..Default::default() }));
        v.push(Layer { color: Some(Paint::Ramp(o.cloud(0.006, 0.7, 0., 644), vec![h("#676d58"), h("#8f947a")])), rough: Some(Field::Num(0.94)), mask: Some(Field::Noise(Pattern { share: 0.12 + 0.3 * moss, warp: 0.6, ..o.pattern(Kind::Spots, 0.026, 645) }).step(0.1, 0.5) * o.cloud(0.006, 0.72, 0., 647).step(0.3, 0.6) * o.cloud(0.4, 0.5, 0.3, 646).step(0.46, 0.66) * 0.6), ..Default::default() });
    }
    v
}

fn leaf(o: &Of, kind: &str) -> Vec<Layer> {
    let c = o.0.color.unwrap_or_else(|| h(match kind { "spring" => "#6f8f35", "autumn" => "#b0632a", "dry" => "#8a6a42", "needle" => "#38542e", "willow" => "#6d8246", _ => "#4d6b2b" }));
    // Along it and across it.
    let (u, x) = (Field::Flat(0), Field::Flat(1));
    let off = x.clone().curve(&[[0., 0.5], [0.5, 0.], [1., 0.5]]);
    let rib = x.curve(&[[0.455, 0.], [0.49, 1.], [0.51, 1.], [0.545, 0.]]);
    let side = Field::Wave { of: Box::new(u.clone() - off.clone() * 0.85), period: 0.105 }.step(0.93, 0.995) * off.clone().step(0.46, 0.30);
    let vein = if kind == "needle" { rib * 0.5 } else { rib.max(side * 0.55) };
    let warm = to(shade(c, 1.3, 0.), h("#a08f3a"), if kind == "autumn" { 0.55 } else { 0.35 });
    let r = o.rough(0.52);
    let mut v = vec![
        o.on("leaf", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.45, 0.62, 0.4, 651), 0.9), (o.cloud(0.05, 0.7, 0., 652), 0.35)]), vec![shade(c, 0.56, 0.), shade(c, 0.82, 0.), c, shade(c, 1.24, 0.), warm])), rough: Some(between(o.cloud(0.1, 0.65, 0.2, 653), r - 0.12, r + 0.16)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.08, 0.6, 0., 654) * 4e-3), ..Default::default() }),
        // Yellower toward its edge and tip, darker by its stalk.
        Layer { color: one(warm), mask: Some((off * 1.2 + u.clone() * 0.5 + (o.cloud(0.2, 0.66, 0.3, 655) + Field::Num(-0.5)) * 0.8).step(0.55, 1.25) * 0.6), ..Default::default() },
        stain([0.55, 0.62, 0.5], u.step(0.35, 0.) * 0.6),
        Layer { color: one(to(shade(c, 1.7, 0.1), h("#b9b878"), 0.35)), rough: Some(Field::Num(r + 0.1)), height: Some(Field::Num(6e-3)), mask: Some(vein * 0.7), ..Default::default() },
    ];
    let brown = match kind { "autumn" => 0.35, "dry" => 0.6, _ => 0.12 * o.0.age };
    v.push(Layer { color: Some(Paint::Ramp(o.cloud(0.04, 0.7, 0.2, 656), vec![h("#3b2a19"), h("#7c5a34")])), rough: Some(Field::Num(0.85)), mask: Some(o.patches(0.22, brown, 657) * 0.8), ..Default::default() });
    v
}

/// Bare rock, scree, turf and water's ways, each where the land's own marks say.
fn land(o: &Of, kind: &str) -> Vec<Layer> {
    let l = o.0;
    let [rock, scree, turf, dry, wet] = match kind {
        "alpine" => ["#7d7a76", "#8f8a82", "#5a6238", "#8a8459", "#6b6f6c"],
        "desert" => ["#a5714c", "#c09468", "#b38a5c", "#cfa777", "#94714e"],
        "coast" => ["#7a7266", "#8d7d64", "#4d5a2a", "#7f7a42", "#6a604e"],
        "volcanic" => ["#3f3b3a", "#4f4843", "#5b5a3c", "#6d5b48", "#33302f"],
        _ => ["#7a7266", "#8d7d64", "#4d5a2a", "#7f7a42", "#6a604e"],
    }.map(h);
    let turf = l.color.unwrap_or(turf);
    let (bare, soil, flow, high) = (Field::mark("rock"), Field::mark("soil"), Field::mark("flow"), Field::mark("high"));
    let grain = o.cloud(9., 0.76, 0.3, 671);
    let ragged = |f: Field, by: f64| f + (o.cloud(30., 0.74, 0.3, 672) + Field::Num(-0.5)) * by;
    // Beds in the rock, seen on its steep sides.
    let beds = o.long(16., [12., 12., 1.], 0.62, 0.25, 673);
    let mut v = vec![
        // Turf, greener in the hollows and by the water, dry on the open ground.
        o.on("earth", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(140., 0.62, 0.5, 674), 0.9), (grain.clone(), 0.5)]), vec![shade(turf, 0.55, 0.), shade(turf, 0.8, 0.), turf, to(turf, dry, 0.6), dry])), rough: Some(between(grain.clone(), o.rough(0.92) - 0.06, 0.97)), metal: Some(Field::Num(0.)), height: Some(grain.clone() * 0.8), ..Default::default() }),
        Layer { color: one(shade(turf, 0.62, 0.)), mask: Some(ragged(flow.clone() * 1.1, 0.5).step(0.30, 0.62) * 0.7), ..Default::default() },
        // What slid down and came to rest.
        Layer { color: Some(Paint::Ramp(grain.clone(), vec![shade(scree, 0.55, 0.), scree, shade(scree, 1.35, 0.1)])), mask: Some(ragged(soil, 0.9).step(0.55, 0.95) * 0.85), ..Default::default() },
        o.on("limestone", Layer { color: Some(Paint::Ramp(sum(vec![(beds.clone(), 0.9), (grain, 0.6)]), vec![shade(rock, 0.4, 0.), shade(rock, 0.72, 0.), rock, shade(rock, 1.3, 0.05), shade(rock, 1.6, 0.15)])), rough: Some(Field::Num(0.86)), height: Some(beds * 2.2), mask: Some(ragged(bare.clone(), 0.55).step(0.30, 0.55)), ..Default::default() }),
        // Gravel where water runs.
        Layer { color: Some(Paint::Ramp(o.cloud(12., 0.7, 0., 676), vec![shade(wet, 0.55, 0.), wet, shade(wet, 1.4, 0.15)])), rough: Some(Field::Num(0.7)), height: Some(Field::Num(-0.6)), mask: Some(ragged(flow, 0.16).step(0.56, 0.70) * 0.9), ..Default::default() },
    ];
    if kind == "coast" {
        // Sand from the sea's floor to a little over its shore.
        v.push(Layer { color: Some(Paint::Ramp(o.cloud(20., 0.7, 0.2, 677), vec![h("#b9a47c"), h("#d8c69c")])), rough: Some(Field::Num(0.9)), mask: Some((Field::mark("high") + (o.cloud(60., 0.7, 0.3, 678) + Field::Num(-0.5)) * 0.05).step(0.15, 0.115) * (bare.clone() * 0.8).turned()), ..Default::default() });
    }
    let snow = l.moss.unwrap_or(if kind == "alpine" { 0.5 } else { 0. });
    if snow > 0. {
        // Snow lies high, and slides off what is steep.
        let line = 1. - 0.95 * snow;
        v.push(o.on("snow", Layer { color: one(h("#e6ebf0")), rough: Some(Field::Num(0.6)), height: Some(Field::Num(0.5)), mask: Some((ragged(high, 0.35) - bare * 0.28).step(line - 0.03, line + 0.05) * 0.96), ..Default::default() }));
    }
    v
}

/// The layers of one of these, or none if it is not one.
pub(super) fn made(name: &str, l: &Look) -> Option<Vec<Layer>> {
    let o = &Of(l);
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    Some(match name {
        "bark" => bark(o, l.kind.as_deref().unwrap_or("oak")),
        "leaf" => leaf(o, l.kind.as_deref().unwrap_or("summer")),
        "land" => land(o, l.kind.as_deref().unwrap_or("temperate")),
        "grass" => {
            let c = own("#5f7a2e");
            let u = Field::Flat(0);
            let lines = Field::Noise(Pattern { stretch: [14., 1., 1.], octaves: 3, rough: 0.6, ..o.pattern(Kind::Fbm, 0.12, 661) });
            vec![
                o.on("leaf", Layer { color: Some(Paint::Ramp(sum(vec![(u.clone(), 0.9), (lines.clone(), 0.45), (o.cloud(0.5, 0.6, 0.3, 662), 0.3)]), vec![shade(c, 0.34, 0.), shade(c, 0.62, 0.), c, to(shade(c, 1.35, 0.), h("#b0a85a"), 0.35), h("#b9a866")])), rough: Some(between(lines.clone(), o.rough(0.6) - 0.1, o.rough(0.6) + 0.12)), metal: Some(Field::Num(0.)), height: Some(lines * 6e-3), ..Default::default() }),
                Layer { color: one(h("#9c8a55")), mask: Some((u + (o.cloud(0.3, 0.7, 0., 663) + Field::Num(-0.5)) * 0.5).step(0.86, 1.05) * 0.8), ..Default::default() },
            ]
        }
        "moss" => {
            let c = own("#4c5a24");
            // Cushions of tufts, each a little higher in its middle.
            let hills = Field::Noise(Pattern { warp: 0.4, ..o.pattern(Kind::Cells, 0.045, 681) }).turned();
            let tufts = o.cloud(0.006, 0.76, 0., 682);
            vec![
                o.on("moss", Layer { color: Some(Paint::Ramp(sum(vec![(tufts.clone(), 0.9), (hills.clone(), 0.5), (o.cloud(0.2, 0.55, 0.4, 683), 0.5)]), vec![shade(c, 0.22, 0.), shade(c, 0.6, 0.), c, shade(c, 1.7, 0.), h("#a3a558")])), rough: Some(between(tufts.clone(), o.rough(0.94) - 0.08, 0.98)), metal: Some(Field::Num(0.)), height: Some(hills * 8e-3 + tufts * 4e-3), ..Default::default() }),
                o.on("earth", Layer { color: one(h("#4a3a24")), height: Some(Field::Num(-4e-3)), mask: Some(o.patches(0.12, 0.08 + 0.2 * l.age, 684) * 0.8), ..Default::default() }),
            ]
        }
        "snow" => {
            let c = own("#d6dde4");
            let wind = o.long(0.25, [3., 1., 1.], 0.55, 0.35, 691);
            let grain = o.cloud(0.004, 0.78, 0., 692);
            vec![
                o.on("snow", Layer { color: Some(Paint::Ramp(sum(vec![(wind.clone(), 1.), (grain.clone(), 0.5)]), vec![shade(c, 0.76, 0.), shade(c, 0.92, 0.), c, shade(c, 1.1, 0.3)])), rough: Some(between(grain.clone(), o.rough(0.62) - 0.2, o.rough(0.62) + 0.2)), metal: Some(Field::Num(0.)), height: Some(wind * 9e-3 + grain * 1.2e-3), ..Default::default() }),
                coat(h("#6b6152"), 0.8, 0., o.patches(0.2, 0.12 * l.dirt, 693) * 0.35),
            ]
        }
        "crystal" => {
            let c = own("#7c5aa8");
            let r = o.rough(0.12);
            // Lines across it where it stopped growing, clouds inside, clearer toward its point.
            let lines = streak(o, 0.010, 0.05, 0, 0.05, 701);
            let cloud = o.cloud(0.07, 0.62, 0.8, 702);
            vec![
                o.on("glaze", Layer { color: Some(Paint::Ramp(sum(vec![(cloud.clone(), 1.1), (lines.clone(), 0.3)]), vec![shade(c, 0.35, 0.), shade(c, 0.7, 0.), c, shade(c, 1.6, 0.1), shade(c, 2.4, 0.3)])), rough: Some(between(lines.clone(), (r - 0.05).max(0.06), r + 0.12)), metal: Some(Field::Num(0.)), height: Some(lines * 2.5e-4), ..Default::default() }),
                Layer { color: one(shade(c, 2.6, 0.35)), rough: Some(Field::Num(r + 0.1)), mask: Some(o.vein(0.09, 0.5, 0.6, 703).step(0.965, 0.995) * 0.6), ..Default::default() },
                coat(h("#6a6258"), 0.85, 0., o.hidden(0.03) * 0.6),
            ]
        }
        // Rope, twine and straw: fibres along each strand.
        "rope" => {
            let c = own("#a08558");
            let fibre = streak(o, 0.0022, 16., 0, 0.25, 711);
            vec![
                o.on("rope", Layer { color: Some(Paint::Ramp(sum(vec![(fibre.clone(), 1.), (o.cloud(0.08, 0.6, 0.3, 712), 0.5)]), vec![shade(c, 0.32, 0.), shade(c, 0.66, 0.), c, shade(c, 1.4, 0.05), shade(c, 1.75, 0.15)])), rough: Some(between(fibre.clone() * 0.6 + o.cloud(0.02, 0.7, 0.2, 714) * 0.4, o.rough(0.86) - 0.22, 0.98)), metal: Some(Field::Num(0.)), height: Some(fibre * 9e-4), ..Default::default() }),
                stain(h("#6f5b3e"), o.cloud(0.06, 0.68, 0.3, 713).step(0.44, 0.8) * l.dirt),
                Layer { color: one(shade(c, 1.8, 0.2)), rough: Some(Field::Num(0.95)), mask: Some(o.worn(0.004, 0.01) * 0.6), ..Default::default() },
                o.on("dirt", coat(h(DIRT), 0.95, 0., o.hidden(0.012) * 0.8)),
            ]
        }
        _ => return None,
    })
}
