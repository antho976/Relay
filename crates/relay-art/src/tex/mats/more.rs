//! What had a grain or a name somewhere in the tool and no paint: paper, clear glass, bread, lava.

use super::*;

pub(super) fn made(name: &str, o: &Of) -> Option<Vec<Layer>> {
    let l = o.0;
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    Some(match name {
        "paper" => {
            let c = own("#e6dbc2");
            let pulp = sum(vec![(o.cloud(0.18, 0.55, 0.3, 601), 0.6), (o.cloud(0.007, 0.72, 0., 602), 0.4)]);
            vec![
                Layer { grain: grain("felt", 0.5 * l.scale), color: Some(Paint::Ramp(pulp.clone(), vec![shade(c, 0.55, 0.), shade(c, 0.83, 0.), c, shade(c, 1.09, 0.05)])), rough: Some(pulp * -0.16 + Field::Num(o.rough(0.93) + 0.08)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.03, 0.55, 0.3, 603) * 4e-4), ..Default::default() },
                // It browns from its edges in, and in small round spots.
                stain([0.62, 0.45, 0.26], (Field::Edge(0.025) * 0.8 + (o.cloud(0.05, 0.62, 0.3, 604) + Field::Num(-0.5)) * 0.9).step(0.15, 0.95) * (0.15 + 0.75 * age)),
                stain([0.55, 0.36, 0.20], o.holes(0.014, 0.16, 605).step(0.1, 0.9) * o.cloud(0.12, 0.5, 0.3, 606).step(0.45, 0.65) * (0.55 * age)),
                // Folded and opened again.
                Layer { color: one(shade(c, 0.66, 0.1)), height: Some(Field::Num(-1.6e-4)), mask: Some(o.vein(0.12, 0.5, 0.15, 607).step(0.975, 0.997) * (0.65 * wear)), ..Default::default() },
                coat(h("#4a4034"), 0.95, 0., (o.hidden(0.03) * 0.6).max(o.cloud(0.07, 0.68, 0.3, 608).step(0.62, 0.95) * (0.35 * dirt))),
            ]
        }
        // Its colour is the glass's own; what is painted is what lies on it.
        "glass" => {
            let c = own("#f4f7f6");
            let smear = o.cloud(0.07, 0.62, 0.5, 611).step(0.50, 0.85) * 0.16 * (0.3 + dirt);
            vec![
                Layer { grain: Some((0, 1.)), color: one(c), rough: Some((smear + Field::Num(o.rough(0.03) - 0.01)).max(Field::Num(0.))), metal: Some(Field::Num(0.)), ..Default::default() },
                Layer { rough: Some(Field::Num(0.35)), mask: Some(o.scratches(0.05, 0.0004, 0.4 * wear, 612) * 0.6), ..Default::default() },
                Layer { color: one([0.62, 0.58, 0.50]), rough: Some(Field::Num(0.6)), multiply: true, mask: Some(o.hidden(0.02) * 0.7), ..Default::default() },
            ]
        }
        "bread" => {
            let c = own("#b0692f");
            let up = Field::Facing([0., 0., 1.]).step(-0.3, 1.);
            let baked = sum(vec![(o.cloud(0.055, 0.6, 0.4, 621), 0.55), (o.cloud(0.007, 0.72, 0., 622), 0.35)]) * 0.75 + up.clone() * 0.32;
            let split = o.vein(0.10, 0.52, 0.4, 623).step(0.945, 0.985);
            vec![
                Layer { grain: grain("plaster", l.scale), color: Some(Paint::Ramp(baked, vec![h("#e3bd83"), to(c, h("#e3bd83"), 0.45), c, shade(c, 0.60, 0.), shade(c, 0.30, 0.)])), rough: Some(o.cloud(0.04, 0.6, 0.3, 624) * 0.3 + Field::Num(o.rough(0.62) - 0.15)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.018, 0.64, 0.2, 625) * 1.1e-3 + o.cloud(0.004, 0.74, 0., 626) * 2.4e-4), ..Default::default() },
                // Where the crust tore as it rose, and where it was cut or broken: the pale crumb, full of holes.
                Layer { color: one(h("#e2c18c")), rough: Some(Field::Num(0.95)), height: Some(Field::Num(-1.2e-3)), mask: Some(split.max(Field::mark("broken"))), ..Default::default() },
                Layer { color: one(h("#a57c46")), height: Some(Field::Num(-1.8e-3)), mask: Some(o.holes(0.006, 0.5, 627).step(0.2, 0.7) * Field::mark("broken")), ..Default::default() },
                coat(h("#efe6d6"), 0.98, 0., up * o.cloud(0.022, 0.74, 0.2, 628).step(0.56, 0.82) * (0.25 + 0.5 * dirt)),
            ]
        }
        // A skin of rock that broke and drifts on what is still molten.
        "lava" => {
            let c = own("#1b1715");
            let seam = Field::Noise(Pattern { warp: 0.55, octaves: 4, ..o.pattern(Kind::Cracks, 0.17, 631) }).step(0.20, 0.);
            let heat = (seam * o.cloud(0.45, 0.5, 0.4, 632).step(0.20, 0.55)).max(o.vein(0.05, 0.55, 0.4, 633).step(0.93, 1.) * o.cloud(0.3, 0.5, 0.3, 634).step(0.55, 0.75) * 0.5);
            vec![
                o.on("concrete", Layer { color: Some(Paint::Ramp(sum(vec![(o.cloud(0.09, 0.7, 0.5, 635), 0.7), (o.cloud(0.008, 0.74, 0., 636), 0.4)]), vec![shade(c, 0.5, 0.), c, shade(c, 1.7, 0.1), shade(c, 2.6, 0.2)])), rough: Some(o.cloud(0.05, 0.6, 0.4, 638) * -0.30 + Field::Num(o.rough(0.90) + 0.12)), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.06, 0.72, 0.6, 637) * 7e-3 + heat.clone() * -9e-3), ..Default::default() }),
                Layer { color: one([0.35, 0.05, 0.01]), glow: Some(Paint::Ramp(heat.clone(), vec![[0.10, 0.004, 0.], [0.75, 0.07, 0.004], [1., 0.24, 0.02], [1., 0.62, 0.18]])), mask: Some(heat.step(0.04, 0.35)), ..Default::default() },
            ]
        }
        // Wet, dark and shining where it is deep; brown, thin and dull where it dried, which is from its edges in.
        "blood" => {
            let c = own("#5c0805");
            let dries = o.cloud(0.02, 0.6, 0.4, 641) * 0.35 + Field::Num(-0.17);
            let wet = Field::mark("wet") + dries;
            vec![
                Layer { grain: Some((0, 1.)), color: Some(Paint::Ramp(wet.clone(), vec![shade(c, 0.48, 0.05), shade(c, 0.76, 0.04), shade(c, 1.05, 0.), shade(c, 0.78, 0.), shade(c, 0.55, 0.)])), rough: Some(wet.clone().curve(&[[0., 0.72], [0.18, 0.42], [0.34, 0.09], [1., 0.035]])), metal: Some(Field::Num(0.)), height: Some(o.cloud(0.006, 0.6, 0.2, 642) * wet.step(0.3, 0.) * 1.5e-4), ..Default::default() },
            ]
        }
        _ => return None,
    })
}

fn grain(name: &str, large: f64) -> Option<(u8, f64)> {
    crate::tex::grain::number(name).map(|n| (n, large.clamp(0.25, 4.)))
}
