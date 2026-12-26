//! Leather: dye that went in unevenly, folds where it bends, edges burnished dark and then rubbed through to the pale hide.

use super::*;

pub(super) fn leather(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    let c = l.color.unwrap_or_else(|| h("#5b3a24"));
    let hide = h("#b98d5e");
    let r = o.rough(0.46);
    let work = Work { thread: to(shade(c, 1.7, 0.1), h("#b79c74"), 0.45), thick: 0.0011, long: 0.0036, gap: 0.0011, wide: 0.0008, seams: &[0.003], second: None, pucker: 0.0005, size: 0.022, pale: (to(shade(c, 2.0, 0.08), hide, 0.3), 0.7 * wear) };
    let grain = o.fine(Pattern { warp: 0.22, ..o.pattern(Kind::Cracks, 0.0015, 81) }).step(0.0, 0.42);
    // Its own pebbles: cells of two to four millimetres with a fold round each, flat where the hide lay over a bone and deep on the belly.
    let cell = o.fine(Pattern { warp: 0.30, ..o.pattern(Kind::Cracks, 0.0034, 79) }).step(0.0, 0.34);
    let belly = o.cloud(0.10, 0.55, 0.4, 78).step(0.30, 0.66) * 0.8 + Field::Num(0.2);
    let low = Field::Ao(0.03).turned().step(0.1, 0.8) * 0.5 + Field::Cavity(0.008) * 0.7 + Field::mark("low") * 0.4;
    // What stands out broadly is what hands and other things touch. On a garment a sharp bend is a fold, and nothing wore it.
    let (edge, out) = ((Field::Edge(0.007) * sewn::loose()).max(Field::mark("edge") * 0.8), (Field::Edge(0.030) * sewn::handled()).max(Field::mark("use")));
    // Where it bends: soft valleys side by side, and small wrinkles between.
    let line = |size: f64, st: [f64; 3], octaves: u32, k| Field::Noise(Pattern { octaves, rough: 0.45, warp: 0.45, stretch: st, laid: Lie::Piece, ..o.pattern(Kind::Ridge, size, k) });
    // It creases in the hollow of a bend and beside it, and hardly on an open face.
    let bent = (Field::Cavity(0.030) * 0.9 + Field::Edge(0.045) * 0.35).most(1.);
    let bend = o.cloud(0.085, 0.45, 0.3, 84) * 0.72 + bent * 0.34 + out.clone() * 0.06;
    let crease = line(0.017, [3.2, 0.8, 1.], 3, 93).step(0.70, 1.0) * bend.clone().step(0.58 - 0.10 * age, 0.84 - 0.10 * age);
    let wrinkle = line(0.0052, [2.6, 0.8, 1.], 3, 83).step(0.60, 1.0) * bend.step(0.62 - 0.14 * age, 0.84 - 0.14 * age);
    let ragged = (o.cloud(0.030, 0.7, 0.3, 71) + Field::Num(-0.5)) * 0.9 + (o.cloud(0.0036, 0.74, 0., 72) + Field::Num(-0.5)) * 0.7;
    let dye = o.cloud(0.12, 0.55, 0.5, 95) + out.clone() * -0.12 + low.clone() * 0.15 + (o.cloud(0.006, 0.72, 0., 12) + Field::Num(-0.5)) * 0.16;
    let mut v = vec![
        o.on("leather", Layer {
            color: Some(Paint::Ramp(sum(vec![(o.cloud(0.16, 0.5, 0.5, 85), 0.7), (o.cloud(0.007, 0.72, 0., 90), 0.3), (grain.clone(), 0.12)]), vec![shade(c, 0.55, 0.), shade(c, 0.82, 0.), c, to(shade(c, 1.35, 0.), hide, 0.06)])),
            rough: Some(o.cloud(0.05, 0.55, 0.3, 86) * 0.20 + o.cloud(0.004, 0.7, 0., 88) * 0.10 + Field::Num(r - 0.15)),
            metal: Some(Field::Num(0.)),
            height: Some(grain * 1.2e-4 + cell.clone() * belly.clone() * 1.9e-4 + o.n(Kind::Smooth, 0.022, 87) * 5e-4 + crease.clone() * -3.4e-4 + wrinkle.clone() * -1.5e-4),
            ..Default::default()
        }),
        // Wax and dirt stay in the folds between the pebbles.
        Layer { color: one([0.60, 0.55, 0.50]), rough: Some(Field::Num(r + 0.16)), mask: Some(cell.turned() * belly * 0.8), multiply: true, ..Default::default() },
        // Dye and grease went in unevenly.
        Layer { color: one(shade(c, 0.36, 0.)), rough: Some(Field::Num(r - 0.08)), mask: Some(dye.step(0.44, 0.80) * (0.25 + 0.6 * age)), ..Default::default() },
        // Dry and pale with the years, but not where grease is.
        Layer { color: one(shade(c, 1.5, 0.2)), rough: Some(Field::Num(r + 0.18)), mask: Some(o.cloud(0.10, 0.55, 0.4, 97).step(0.52, 0.90) * (0.45 * age)), ..Default::default() },
        // What is handled turns lighter and shines.
        Layer { color: one(to(shade(c, 1.5, 0.), hide, 0.10)), rough: Some(Field::Num(r - 0.15)), mask: Some((out.clone() * 0.8 + o.cloud(0.10, 0.5, 0.4, 96) + Field::Num(-0.5) + ragged.clone() * 0.25).step(0.10, 0.60) * sewn::handled() * (0.15 + 0.6 * wear)), ..Default::default() },
        Layer { color: one(shade(c, 0.25, 0.)), rough: Some(Field::Num(r + 0.1)), mask: Some((crease.clone() * 0.35 + wrinkle * 0.45).most(1.)), ..Default::default() },
        // Edges are burnished dark first, and then rubbed through.
        Layer { color: one(shade(c, 0.38, 0.)), rough: Some(Field::Num(r - 0.16)), mask: Some(edge.clone().step(0.10, 0.5) * 0.65), ..Default::default() },
    ];
    // Beside a crease its lip is pressed smooth and shines.
    let lip = line(0.017, [3.2, 0.8, 1.], 3, 93).curve(&[[0.30, 0.], [0.52, 1.], [0.64, 1.], [0.76, 0.]]) * o.cloud(0.085, 0.45, 0.3, 84).step(0.40, 0.70);
    v.push(Layer { color: one(shade(c, 0.86, 0.)), rough: Some(Field::Num(r - 0.14)), mask: Some(lip * (Field::Cavity(0.030) * 0.9 + Field::Edge(0.045) * 0.35).most(1.) * 0.7), ..Default::default() });
    if wear > 0. {
        let rub = edge * (0.62 + 0.45 * wear) + out.clone() * 0.20 + crease * 0.10 + ragged;
        let k = (wear * 3.).min(1.);
        v.push(Layer { color: Some(Paint::Ramp(o.cloud(0.0030, 0.74, 0., 98), vec![to(c, hide, 0.10), to(c, hide, 0.38), to(c, hide, 0.75)])), rough: Some(Field::Num(r + 0.08)), mask: Some(rub.step(0.80 - 0.42 * wear, 1.20 - 0.42 * wear) * (0.85 * k)), ..Default::default() });
        v.push(Layer { color: one(to(shade(c, 1.5, 0.1), hide, 0.25)), rough: Some(Field::Num(r + 0.20)), height: Some(Field::Num(-2e-5)), mask: Some(o.scratches(0.026, 0.0006, 0.15 + 0.7 * wear, 89).step(0., 0.7) * (o.cloud(0.06, 0.6, 0.3, 99) + out * 0.25).step(0.48, 0.66) * (0.6 * k)), ..Default::default() });
    }
    v.push(o.on("dirt", coat(shade(to(c, h(DIRT), 0.5), 0.12, 0.3), 0.8, 0., (low + (o.cloud(0.02, 0.68, 0.3, 91) + Field::Num(-0.5)) * 0.7).step(0.25, 0.95) * ((0.3 + 0.9 * dirt) * (dirt * 8.).min(1.)).min(0.95))));
    v.extend(sewn::coats(&work, [0.35, 0.32, 0.3]));
    v
}
