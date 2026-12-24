//! Woven and knitted cloth: threads thick and thin, dye that took unevenly, and a fade that goes thread by thread where it
//! is bent and rubbed, never in a line.

use super::*;

/// `like(weave=)`: how it was made.
pub const WEAVES: [&str; 6] = ["plain", "twill", "denim", "knit", "wool", "canvas"];

pub(super) fn cloth(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    let c = l.color.unwrap_or_else(|| h("#5d6147"));
    let r = o.rough(0.89);
    let kind = |k, size: f64, over: u32| o.fine(Pattern { octaves: over, ..Pattern::new(k, size * l.scale) });
    // Its fine tile; where a thread lies on top; which thread that is; how deep between them; the other thread's colour;
    // how coarse and how hairy the yarn is.
    let two = |size: f64, over: u32, deep: f64, second: Rgb| (kind(Kind::Weave, size, over), kind(Kind::Warp, size, over), deep, second);
    let (tile, (weave, up, deep, second), yarn, nap) = match l.weave.as_str() {
        "twill" => ("twill", two(0.0011, 2, 1.9e-4, shade(c, 0.82, 0.)), 1., 0.),
        "denim" => ("denim", two(0.0011, 3, 2.1e-4, to(c, h("#c9cbc8"), 0.32)), 1., 0.),
        "wool" => ("wool", two(0.0023, 2, 3.0e-4, shade(c, 0.86, 0.)), 1.4, 1.),
        "canvas" => ("canvas", two(0.0023, 1, 3.2e-4, shade(c, 0.9, 0.)), 1.5, 0.),
        "knit" => ("knit", (o.fine(Pattern { stretch: [1., 0.8, 1.], ..Pattern::new(Kind::Knit, 0.0042 * l.scale) }), Field::Num(1.), 9e-4, c), 1.6, 1.),
        _ => ("linen", two(0.0011, 1, 1.8e-4, shade(c, 0.88, 0.)), 1., 0.),
    };
    let slub = |x: f64, z: f64, k| Field::Noise(Pattern { octaves: 4, rough: 0.7, stretch: [x, x, z], ..o.pattern(Kind::Fbm, 0.0030 * yarn, k) });
    let (along, over) = (slub(1., 16., 92), slub(16., 1., 95));
    let thread = along.clone() * 0.5 + over.clone() * 0.5;
    let (fuzz, dye) = (o.cloud(0.0022, 0.78, 0.2, 96), o.cloud(0.16, 0.55, 0.5, 93));
    let off = |f: &Field, by: f64| (f.clone() + Field::Num(-0.5)) * by;
    let low = Field::Ao(0.035).turned().step(0.08, 0.8) * 0.55 + Field::Cavity(0.012) * 0.6 + Field::mark("low") * 0.4;
    let out = Field::Edge(0.022) * 0.5 + Field::Edge(0.007) * 0.3 + Field::mark("edge").max(Field::mark("use")) * 0.45;
    let tones = |c: Rgb| vec![shade(c, 0.55, 0.), shade(c, 0.80, 0.), c, shade(c, 1.16, 0.03), shade(c, 1.42, 0.08)];
    let tone = along * 0.45 + over * 0.45 + dye.clone() * 0.35 + fuzz.clone() * 0.15 + Field::Num(-0.2);
    let mut v = vec![
        o.on(tile, Layer {
            color: Some(Paint::Ramp(tone.clone(), tones(second))),
            // Pressed and handled smoother here than there.
            rough: Some(fuzz.clone() * 0.08 + dye.clone() * 0.09 + o.cloud(0.035, 0.5, 0.3, 91) * 0.08 + Field::Num(r - 0.125)),
            metal: Some(Field::Num(0.)),
            height: Some(weave.clone() * deep + thread.clone() * 3.4e-4 + fuzz.clone() * (1.6e-4 * (1. + nap)) + o.cloud(0.035, 0.5, 0.3, 91) * 5e-4),
            ..Default::default()
        }),
        Layer { color: Some(Paint::Ramp(tone, tones(c))), mask: Some(up), ..Default::default() },
        // Between the threads it is dark.
        stain([0.36, 0.36, 0.38], weave.step(0.62, 0.15) * 0.85),
        // Dye and grease lie deeper where nothing rubs.
        Layer { color: one(shade(c, 0.38, 0.05)), mask: Some((low.clone() * 1.1 + off(&thread, -0.9) + off(&dye, 0.4)).step(0.30, 1.) * (0.30 + 0.45 * age.max(dirt))), ..Default::default() },
    ];
    if wear > 0. {
        let fade = out + off(&thread, 1.7) + off(&o.cloud(0.045, 0.62, 0.3, 94), 1.5);
        v.push(Layer { color: one(to(shade(c, 1.30, 0.12), h("#b0a48e"), 0.05)), rough: Some(Field::Num(r + 0.04)), mask: Some(fade.step(0.50 - 0.30 * wear, 1.30 - 0.30 * wear) * ((0.15 + 0.75 * wear) * (wear * 4.).min(1.))), ..Default::default() });
    }
    // Sweat and dust, and what gathers in the folds.
    v.push(stain(h("#8c7a60"), (o.cloud(0.13, 0.62, 0.5, 99) + low.clone() * 0.25 + off(&fuzz, 0.35)).step(0.70 - 0.22 * dirt, 1.08 - 0.2 * dirt) * (0.65 * dirt)));
    v.push(coat(h("#2c241a"), 0.95, 0., (low + off(&o.cloud(0.03, 0.68, 0.3, 72), 0.8) + off(&thread, -0.4)).step(0.45, 1.1) * ((0.15 + 0.6 * dirt) * (dirt * 8.).min(1.))));
    v
}
