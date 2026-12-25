//! Woven and knitted cloth: threads thick and thin, dye that took unevenly, and a fade that goes thread by thread where it
//! is bent and rubbed, never in a line.

use super::*;

/// `like(weave=)`: how it was made.
pub const WEAVES: [&str; 9] = ["plain", "twill", "denim", "knit", "wool", "canvas", "cotton", "felt", "velvet"];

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
        "cotton" => ("cotton", two(0.0009, 1, 1.4e-4, shade(c, 0.94, 0.)), 0.8, 0.),
        // Neither shows a thread: hairs pressed together, and hairs that stand.
        "felt" => ("felt", (Field::Num(0.8), Field::Num(1.), 0., c), 1.2, 1.),
        "velvet" => ("velvet", (Field::Num(0.8), Field::Num(1.), 0., c), 0.6, 0.),
        _ => ("linen", two(0.0011, 1, 1.8e-4, shade(c, 0.88, 0.)), 1., 0.),
    };
    // How it is sewn: denim in two rows of its yellow thread, heavy cloth with a heavier one.
    let (denim, heavy) = (l.weave == "denim", matches!(l.weave.as_str(), "wool" | "canvas"));
    let work = Work { thread: if denim { h("#b98544") } else { shade(c, 1.12, 0.) }, thick: if denim || heavy { 0.0011 } else { 0.0008 }, long: 0.0024, gap: 0.0008, wide: if denim || heavy { 0.0007 } else { 0.0005 }, seams: if denim { &[0.0025, 0.0085] } else { &[0.0025] }, second: denim.then_some(0.006), pucker: 0.0009, size: 0.014, pale: (shade(c, 1.6, 0.3), (0.25 + 0.75 * wear) * if denim { 1. } else { 0.5 }) };
    // A thick place in linen is one thread, long and thin: any wider and it reads as a plaid.
    let (thick, long) = if tile == "linen" { (0.0015, 34.) } else { (0.0030 * yarn, 16.) };
    let slub = |x: f64, z: f64, k| Field::Noise(Pattern { octaves: 4, rough: 0.7, stretch: [x, x, z], ..o.pattern(Kind::Fbm, thick, k) });
    let (along, over) = (slub(1., long, 92), slub(long, 1., 95));
    let thread = along.clone() * 0.5 + over.clone() * 0.5;
    let (fuzz, dye) = (o.cloud(0.0022, 0.78, 0.2, 96), o.cloud(0.16, 0.55, 0.5, 93));
    let off = |f: &Field, by: f64| (f.clone() + Field::Num(-0.5)) * by;
    let low = Field::Ao(0.035).turned().step(0.08, 0.8) * 0.55 + Field::Cavity(0.012) * 0.6 + Field::mark("low") * 0.4;
    // On a garment a sharp bend is a fold, and nothing wore it.
    let out = (Field::Edge(0.022) * 0.5 + Field::Edge(0.007) * 0.3) * sewn::loose() + Field::mark("edge").max(Field::mark("use")) * 0.45;
    let tones = |c: Rgb| vec![shade(c, 0.55, 0.), shade(c, 0.80, 0.), c, shade(c, 1.16, 0.03), shade(c, 1.42, 0.08)];
    // Its threads are a tint and no grid: from two metres one sees the cloth. Of wool one sees the hairs on it, cloudy, before any thread.
    let (each, hairy) = if nap > 0. { (0.10, 0.34) } else { (0.17, 0.15) };
    let tone = along * each + over * each + dye.clone() * 0.30 + fuzz.clone() * hairy + Field::Num(0.35 - each - hairy / 2.);
    let mut v = vec![
        o.on(tile, Layer {
            color: Some(Paint::Ramp(tone.clone(), tones(second))),
            // Pressed and handled smoother here than there.
            rough: Some(fuzz.clone() * 0.08 + dye.clone() * 0.09 + o.cloud(0.035, 0.5, 0.3, 91) * 0.08 + Field::Num(r - 0.125)),
            metal: Some(Field::Num(0.)),
            height: Some(weave.clone() * deep + thread.clone() * (if nap > 0. { 2.4e-4 } else { 1.8e-4 }) + fuzz.clone() * (1.6e-4 * (1. + nap)) + o.cloud(0.035, 0.5, 0.3, 91) * 5e-4),
            ..Default::default()
        }),
        Layer { color: Some(Paint::Ramp(tone, tones(c))), mask: Some(up), ..Default::default() },
        // Between the threads it is dark.
        stain([0.36, 0.36, 0.38], weave.step(0.62, 0.15) * 0.85),
        // Dye and grease lie deeper where nothing rubs. A garment's folds move, and are dark by their shade: paint there is a blurry stripe.
        Layer { color: one(shade(c, 0.38, 0.05)), mask: Some((low.clone() * 1.1 + off(&thread, -0.9) + off(&dye, 0.4)).step(0.38, 1.05) * (0.24 + 0.45 * age.max(dirt)) * (sewn::loose() * 0.75 + Field::Num(0.25))), ..Default::default() },
    ];
    // Velvet is dark where its pile leans to the eye, in broad strokes left by whatever passed over it.
    if tile == "velvet" { v.push(stain([0.42, 0.38, 0.42], (o.cloud(0.11, 0.55, 0.6, 98) + o.cloud(0.03, 0.6, 0.4, 99) * 0.3).step(0.55, 0.85) * 0.75)) }
    if wear > 0. {
        let fade = out + off(&thread, 1.7) + off(&o.cloud(0.045, 0.62, 0.3, 94), 1.5);
        v.push(Layer { color: one(to(shade(c, 1.30, 0.12), h("#b0a48e"), 0.05)), rough: Some(Field::Num(r + 0.04)), mask: Some(fade.step(0.50 - 0.30 * wear, 1.30 - 0.30 * wear) * ((0.15 + 0.75 * wear) * (wear * 4.).min(1.))), ..Default::default() });
    }
    // Sweat and dust, and what gathers in the folds.
    v.push(stain(h("#8c7a60"), (o.cloud(0.13, 0.62, 0.5, 99) + low.clone() * 0.25 + off(&fuzz, 0.35)).step(0.70 - 0.22 * dirt, 1.08 - 0.2 * dirt) * (0.65 * dirt) * sewn::handled()));
    v.push(coat(h("#2c241a"), 0.95, 0., (low + off(&o.cloud(0.03, 0.68, 0.3, 72), 0.8) + off(&thread, -0.4)).step(0.45, 1.1) * ((0.15 + 0.6 * dirt) * (dirt * 8.).min(1.))));
    v.extend(sewn::coats(&work, [0.42, 0.42, 0.44]));
    v
}
