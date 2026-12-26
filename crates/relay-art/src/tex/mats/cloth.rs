//! Woven and knitted cloth: threads thick and thin, dye that took unevenly, and a fade that goes thread by thread where it
//! is bent and rubbed, never in a line.

use super::*;

/// `like(weave=)`: how it was made.
pub const WEAVES: [&str; 9] = ["plain", "twill", "denim", "knit", "wool", "canvas", "cotton", "felt", "velvet"];

pub(super) fn cloth(o: &Of) -> Vec<Layer> {
    let l = o.0;
    if l.weave == "velvet" { return velvet(o) }
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    // However deep it is dyed, the light a thread turns back at its own surface is white: a dark cloth is never a pure colour.
    let c = shade(l.color.unwrap_or_else(|| h("#5d6147")), 1., 0.24).map(|x| x + 0.011);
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
        // It shows no thread: hairs pressed together.
        "felt" => ("felt", (Field::Num(0.8), Field::Num(1.), 0., c), 1.2, 1.),
        _ => ("linen", two(0.0011, 1, 1.8e-4, shade(c, 0.88, 0.)), 1., 0.),
    };
    // How it is sewn: denim in two rows of its yellow thread, heavy cloth with a heavier one.
    let (denim, heavy) = (l.weave == "denim", matches!(l.weave.as_str(), "wool" | "canvas"));
    let work = Work { thread: if denim { h("#b98544") } else { shade(c, 1.12, 0.) }, thick: if denim || heavy { 0.0011 } else { 0.0008 }, long: 0.0024, gap: 0.0008, wide: if denim || heavy { 0.0007 } else { 0.0005 }, seams: if denim { &[0.0025, 0.0085] } else { &[0.0025] }, second: denim.then_some(0.006), pucker: 0.0009, size: 0.014, pale: (shade(c, 1.6, 0.3), (0.25 + 0.75 * wear) * if denim { 1. } else { 0.5 }) };
    // Thick places in its threads, long and thin: how wide, how long, and how much is seen of those along it and across it. In both
    // ways alike they are a plaid. Hairy and close cloth has none that are seen, and denim's lie along it.
    let (thick, long, seen) = match tile { "linen" => (0.0015, 24., [0.13, 0.17]), "canvas" => (0.0021, 12., [0.08, 0.10]), "denim" => (0.0014, 30., [0.14, 0.02]), "twill" => (0.0012, 9., [0.05, 0.03]), "cotton" => (0.0010, 7., [0.03, 0.03]), _ => (0.0036 * yarn, 1.7, [0.05, 0.07]) };
    let slub = |x: f64, y: f64, k| Field::Noise(Pattern { octaves: 4, rough: 0.7, stretch: [x, y, 1.], laid: Lie::Piece, ..o.pattern(Kind::Fbm, thick, k) });
    let (along, over) = (slub(long, 1., 92), slub(1., long, 95));
    let (fuzz, dye) = (o.cloud(0.0022, 0.78, 0.2, 96), o.cloud(0.16, 0.55, 0.5, 93));
    let all = seen[0] + seen[1] + 0.10;
    let thread = along.clone() * (seen[0] / all) + over.clone() * (seen[1] / all) + fuzz.clone() * (0.10 / all);
    let off = |f: &Field, by: f64| (f.clone() + Field::Num(-0.5)) * by;
    let low = Field::Ao(0.035).turned().step(0.08, 0.8) * 0.55 + Field::Cavity(0.012) * 0.6 + Field::mark("low") * 0.4;
    // On a garment a sharp bend is a fold, and nothing wore it.
    let out = (Field::Edge(0.022) * 0.5 + Field::Edge(0.007) * 0.3) * sewn::loose() + Field::mark("edge").max(Field::mark("use")) * 0.45;
    let tones = |c: Rgb| vec![shade(c, 0.55, 0.), shade(c, 0.80, 0.), c, shade(c, 1.16, 0.03), shade(c, 1.42, 0.08)];
    // From two metres one sees the cloth and no thread: those are a tint. On wool one sees the hairs, cloudy.
    let hairy = if nap > 0. { 0.34 } else { 0.07 };
    let tone = along * seen[0] + over * seen[1] + dye.clone() * 0.30 + fuzz.clone() * hairy + Field::Num(0.35 - (seen[0] + seen[1] + hairy) / 2.);
    let mut v = vec![
        o.on(tile, Layer {
            color: Some(Paint::Ramp(tone.clone(), tones(second))),
            // Pressed and handled smoother here than there.
            rough: Some(fuzz.clone() * 0.08 + dye.clone() * 0.09 + o.cloud(0.035, 0.5, 0.3, 91) * 0.08 + Field::Num(r - 0.125)),
            metal: Some(Field::Num(0.)),
            height: Some(weave.clone() * deep + thread.clone() * (1.0e-3 * all.min(0.24)) + fuzz.clone() * (0.7e-4 + 2.5e-4 * nap) + o.cloud(0.035, 0.5, 0.3, 91) * 5e-4),
            ..Default::default()
        }),
        Layer { color: Some(Paint::Ramp(tone, tones(c))), mask: Some(up), ..Default::default() },
        // Between the threads it is dark.
        stain([0.36, 0.36, 0.38], weave.step(0.62, 0.15) * 0.85),
        // Dye and grease lie deeper where nothing rubs. A garment's folds move, and are dark by their shade: paint there is a blurry stripe.
        Layer { color: one(shade(c, 0.38, 0.05)), mask: Some((low.clone() * 1.1 + off(&thread, -0.9) + off(&dye, 0.4)).step(0.38, 1.05) * (0.24 + 0.45 * age.max(dirt)) * (sewn::loose() * 0.75 + Field::Num(0.25))), ..Default::default() },
    ];
    v.extend(creased(o));
    // Hand-spun flax: a thread swells where the fibres bunched and thins out again, no two alike.
    if tile == "linen" || tile == "canvas" {
        let bunch = |x: f64, y: f64, k| Field::Noise(Pattern { octaves: 2, rough: 0.6, stretch: [x, y, 1.], laid: Lie::Piece, ..o.pattern(Kind::Fbm, thick * 0.8, k) }).step(0.62, 0.80);
        let (a, b) = (bunch(13., 1., 101), bunch(1., 17., 102));
        v.push(Layer { color: one(shade(c, 1.20, 0.04)), height: Some(Field::Num(1.0e-4)), mask: Some(a.max(b) * 0.55), ..Default::default() });
        let gap = |x: f64, y: f64, k| Field::Noise(Pattern { octaves: 2, rough: 0.6, stretch: [x, y, 1.], laid: Lie::Piece, ..o.pattern(Kind::Fbm, thick * 0.7, k) }).step(0.36, 0.20);
        v.push(stain([0.66, 0.63, 0.58], gap(30., 1., 103).max(gap(1., 30., 104)) * 0.6));
    }
    if wear > 0. {
        // Threadbare at elbow, knee and seat: the nap gone, the bare weave pale and a little shiny.
        let bare = Field::mark("use") + off(&o.cloud(0.022, 0.66, 0.3, 102), 0.9) + off(&thread, 0.8);
        v.push(Layer { color: one(to(shade(c, 1.45, 0.22), h("#b8a88e"), 0.12)), rough: Some(Field::Num(r - 0.10)), height: Some(Field::Num(-1.2e-4)), mask: Some(bare.step(0.62 - 0.25 * wear, 1.05 - 0.25 * wear) * Field::mark("use").step(0.02, 0.25) * (0.2 + 0.7 * wear)), ..Default::default() });
        let fade = out + off(&thread, 1.7) + off(&o.cloud(0.045, 0.62, 0.3, 94), 1.5);
        v.push(Layer { color: one(to(shade(c, 1.30, 0.12), h("#b0a48e"), 0.05)), rough: Some(Field::Num(r + 0.04)), mask: Some(fade.step(0.50 - 0.30 * wear, 1.30 - 0.30 * wear) * ((0.15 + 0.75 * wear) * (wear * 4.).min(1.))), ..Default::default() });
    }
    // Sweat and dust, and what gathers in the folds.
    v.push(stain(h("#8c7a60"), (o.cloud(0.13, 0.62, 0.5, 99) + low.clone() * 0.25 + off(&fuzz, 0.35)).step(0.70 - 0.22 * dirt, 1.08 - 0.2 * dirt) * (0.65 * dirt) * sewn::handled()));
    // Dried sweat: darker cloth to an uneven line, and along that a pale tide of salt.
    if dirt > 0.05 {
        let much = (dirt * 2.2).min(1.);
        let wet = Field::mark("sweat") + off(&o.cloud(0.045, 0.6, 0.35, 103), 0.5) + off(&fuzz, 0.06);
        let on = Field::mark("sweat").step(0.02, 0.12);
        v.push(stain([0.66, 0.61, 0.52], wet.clone().step(0.40, 0.56) * on.clone() * (0.8 * much)));
        v.push(coat(to(c, h("#c9bfa9"), 0.55), 0.95, 0., wet.clone().step(0.36, 0.41) * wet.step(0.47, 0.42) * on * (0.32 * much)));
    }
    v.push(coat(h("#2c241a"), 0.95, 0., (low + off(&o.cloud(0.03, 0.68, 0.3, 72), 0.8) + off(&thread, -0.4)).step(0.45, 1.1) * ((0.15 + 0.6 * dirt) * (dirt * 8.).min(1.))));
    // What is worn trails near the ground: road dust from its hem up, thick there and gone at the knee, in uneven tongues, and a dark damp edge.
    let up = Field::Axis(2) + off(&o.cloud(0.05, 0.72, 0.4, 97), 0.22) + off(&fuzz, 0.10);
    let ground = Field::Sewn { kind: sewn::Kind::Hem, is: sewn::Is::Cloth } * (dirt * 6.).min(1.);
    v.push(coat(h("#8a7a61"), 0.96, 0., up.clone().step(0.50, 0.06) * ground.clone() * (0.10 + 0.42 * dirt)));
    v.push(stain(h("#4a3d2e"), up.step(0.27, 0.08) * sewn::handled() * ground * (0.20 + 0.60 * dirt)));
    v.extend(sewn::coats(&work, [0.42, 0.42, 0.44]));
    v
}

/// Creased where a limb bends, always at the same places: sharp lines across it, dark in them and paler on their backs.
fn creased(o: &Of) -> [Layer; 2] {
    let line = Field::Noise(Pattern { octaves: 3, rough: 0.5, warp: 0.35, stretch: [2.4, 2.4, 0.9], ..o.pattern(Kind::Ridge, 0.024, 101) });
    let set = Field::mark("bend") * (0.45 + 0.55 * o.0.wear.max(o.0.age).clamp(0., 1.));
    [Layer { height: Some(line.clone().step(0.55, 1.0) * set.clone() * -7e-4), ..Default::default() }, stain([0.62, 0.60, 0.58], line.step(0.66, 0.98) * set * 0.55)]
}

/// Hairs that stand: where they lie toward the eye one looks into them and it is dark, where a hand or a chair pressed them
/// over it is light, in long soft strokes with one sharper side. No thread shows. Its bright edge is not paint: it is the sheen
/// of [`crate::tex::stuff`], which this word brings with it.
fn velvet(o: &Of) -> Vec<Layer> {
    let l = o.0;
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    let c = l.color.unwrap_or_else(|| h("#5a1420"));
    let r = o.rough(0.86);
    let work = Work { thread: shade(c, 0.9, 0.), thick: 0.0008, long: 0.0024, gap: 0.0008, wide: 0.0005, seams: &[0.0025], second: None, pucker: 0.0009, size: 0.014, pale: (shade(c, 1.5, 0.2), 0.2 + 0.4 * wear) };
    let low = Field::Ao(0.035).turned().step(0.08, 0.8) * 0.55 + Field::Cavity(0.012) * 0.6 + Field::mark("low") * 0.4;
    // How it was stroked: each patch lies one way, with a clear border where the hand turned; inside it, streaks as fingers leave them. That
    // is no paint but how the hairs lean: from another side the light patches are the dark ones.
    let lay = |k| o.cloud(0.075, 0.30, 0.55, k).step(0.36, 0.64);
    let (one_way, other) = (lay(98), lay(110));
    let finger = o.laid(0.0075, 7., 0.40, 0.30, 99);
    let tuft = o.laid(0.0016, 5., 0.75, 0., 105);
    let off = |f: &Field, by: f64| (f.clone() + Field::Num(-0.5)) * by;
    let tone = sum(vec![(one_way.clone(), 0.12), (finger.clone(), 0.16), (tuft.clone(), 0.10), (o.cloud(0.18, 0.5, 0.4, 106), 0.12)]);
    let lean = [off(&one_way, 0.56) + Field::Num(0.16) + off(&tuft, 0.12), off(&other, 0.58) + off(&finger, 0.55), off(&one_way, -0.36) + off(&other, 0.30) + off(&finger, 0.24)];
    let mut v = vec![
        o.on("velvet", Layer {
            color: Some(Paint::Ramp(tone, vec![shade(c, 0.26, 0.), shade(c, 0.44, 0.), shade(c, 0.62, 0.), shade(c, 0.82, 0.), shade(c, 1.04, 0.)])),
            rough: Some(Field::Num(r + 0.06) - one_way * 0.06),
            metal: Some(Field::Num(0.)),
            height: Some(finger * 6e-5 + tuft * 4e-5),
            lean: Some(Box::new(lean)),
            ..Default::default()
        }),
        Layer { color: one(shade(c, 0.30, 0.05)), mask: Some((low.clone() * 1.1 + Field::Num(-0.1)).step(0.1, 0.9) * 0.55), ..Default::default() },
    ];
    if wear > 0. {
        // Worn it loses its hairs, on what stands out first: flat, pale and a little shiny.
        let bald = (Field::Edge(0.016) * 0.7 * sewn::loose()).max(Field::mark("edge").max(Field::mark("use")) * 0.8) + (o.cloud(0.03, 0.66, 0.3, 107) + Field::Num(-0.5)) * 1.1;
        v.push(Layer { color: one(shade(c, 1.25, 0.12)), rough: Some(Field::Num(r - 0.16)), mask: Some(bald.step(0.95 - 0.5 * wear, 1.40 - 0.5 * wear) * (0.60 * (wear * 3.).min(1.))), ..Default::default() });
    }
    v.push(stain(h("#8c7a60"), o.cloud(0.13, 0.62, 0.5, 108).step(0.66 - 0.1 * dirt, 1.0) * (0.45 * dirt.max(0.4 * age)) * sewn::handled()));
    v.push(coat(h("#5d5447"), 0.95, 0., (low + (o.cloud(0.02, 0.7, 0.3, 109) + Field::Num(-0.5)) * 0.9).step(0.5, 1.1) * (0.55 * dirt)));
    v.extend(creased(o));
    v.extend(sewn::coats(&work, [0.42, 0.42, 0.44]));
    v
}
