//! Metals: worked, rubbed and worn all in one way, each with a skin of its own. What makes one read as metal is what
//! breaks its shine: broad calm places and small crisp marks, little in between.

use super::*;

/// One metal, before anybody used it.
pub(super) struct Kept {
    /// Its fine tile. "brushed": by a machine, in lines all one way.
    pub tile: &'static str,
    pub color: Rgb,
    pub rough: f64,
    /// Its own dull skin, and how readily it comes: 0 never, 1 as on steel.
    pub skin: Rgb,
    pub by: f64,
    /// Beaten to its shape by hand: 0 to 1. What is marked `beaten` (plates of armour, helms) is so by itself.
    pub beaten: f64,
    /// Spots eaten into it.
    pub pits: f64,
}

/// What nothing rubs: under laps, in corners, behind rims.
fn low() -> Field {
    Field::Ao(0.05).turned().step(0.1, 0.8) * 0.55 + Field::Cavity(0.014) * 0.6 + Field::mark("low") * 0.4
}

pub(super) fn metal(o: &Of, m: &Kept) -> Vec<Layer> {
    let l = o.0;
    let (wear, dirt, age) = (l.wear.clamp(0., 1.), l.dirt.clamp(0., 1.), l.age.clamp(0., 1.));
    let (c, r) = (m.color, o.rough(m.rough));
    // "machined" is so fine that only its tile can draw it: no line of it is painted.
    let (brushed, fine) = (matches!(m.tile, "brushed" | "machined"), m.tile == "machined");
    let beaten = || if m.beaten >= 1. { Field::Num(1.) } else { Field::mark("beaten") * (1. - m.beaten) + Field::Num(m.beaten) };
    // The hammer's flats, and hollows from blows that came later. A smith grinds the ridges between them off: what is
    // left are swells the light slides over, with no crease from one to the next.
    let blow = Field::Noise(Pattern { warp: 0.18, ..o.pattern(Kind::Cells, 0.028, 1) }).pow(2.);
    let dent = o.n(Kind::Cells, 0.080, 4).step(0.42, 0.) * (o.cloud(0.30, 0.5, 0.3, 17) + Field::mark("struck") * 0.12).step(0.50, 0.64);
    let strokes = if fine { Field::Num(0.5) } else if brushed { o.hair(0.0011, 55., 0.72, 0., 1) } else { Field::Noise(Pattern { octaves: 0, rough: 0.6, ..o.pattern(Kind::Strokes, 0.085, 2) }) };
    // It dulls where no cloth gets, out from the corners; on the open face it is a stain with an edge, as a drop leaves, here and there. A cloud of
    // it over all is a smear on the lens.
    let film = sum(vec![(o.cloud(0.10, 0.55, 0.4, 7), 0.55), (strokes.clone(), if brushed { 0.42 } else { 0.05 }), (o.cloud(0.006, 0.7, 0., 12), 0.22)]) + low() * 0.62 + Field::Edge(0.006) * (-0.4 * wear);
    let film = film.step(0.66 - 0.18 * age, 0.76 - 0.18 * age);
    let line = if brushed { 0.8 } else { 1.5 };
    let ground = o.hair(0.0010, 70., 0.74, 0., 47);
    let mut v = vec![
        o.on(m.tile, Layer {
            color: Some(Paint::Ramp(sum(vec![(o.cloud(0.16, 0.5, 0.3, 3), 0.8), (strokes.clone(), 0.2)]), vec![shade(c, 0.86, 0.), shade(c, 0.95, 0.), c, shade(c, 1.05, 0.)])),
            // No two pieces were polished alike.
            rough: Some(o.cloud(0.15, 0.40, 0.3, 5) * 0.07 + strokes.clone() * if brushed { 0.12 } else { 0.05 } + o.cloud(0.0025, 0.7, 0., 19) * 0.05 + Field::Part * 0.05 + blow.clone().turned() * beaten() * 0.03 + Field::Num(r - 0.13)),
            metal: Some(Field::Num(1.)),
            height: Some((o.n(Kind::Smooth, 0.034, 6) * 1.05e-3 + o.n(Kind::Smooth, 0.016, 8) * 2.1e-4) * beaten() + dent * beaten() * (-8e-4 * wear) + o.n(Kind::Smooth, 0.06, 9) * 3e-4 + strokes.clone() * (line * 8e-6)),
            ..Default::default()
        }),
        stain([0.84, 0.84, 0.85], Field::Part * 0.6),
        o.on("tarnish", Layer {
            color: Some(Paint::Ramp(o.cloud(0.010, 0.66, 0.3, 11), vec![shade(m.skin, 0.66, 0.), m.skin, to(m.skin, c, 0.25)])),
            rough: Some(strokes * if brushed { 0.16 } else { 0.08 } + Field::Num(r + if brushed { 0.10 } else { 0.13 })),
            metal: Some(Field::Num(1.)),
            mask: Some(film * ((0.25 + 0.9 * age) * m.by).min(0.95) * (Field::mark("ground") * -0.8 + Field::Num(1.))),
            ..Default::default()
        }),
        // A blade is ground from end to end and oiled: lines all one way, no cloud in it.
        Layer {
            color: Some(Paint::Ramp(ground.clone(), vec![shade(c, 0.90, 0.), c, shade(c, 1.05, 0.)])),
            rough: Some(ground.clone() * 0.12 + o.cloud(0.10, 0.5, 0.3, 48) * 0.05 + Field::Num(r - 0.10)),
            height: Some(ground * 1.4e-5),
            mask: Some(Field::mark("ground") * 0.85),
            ..Default::default()
        },
    ];
    if m.pits > 0. {
        // Eaten into it, in swarms. It is dark a little wider than it is dull: half metal and half dirt would shine brighter than either.
        // Swarms first: where there is none the spots are not worked out.
        // No finer than a picture of a whole figure can hold: finer ones come out as its squares.
        let spots = o.cloud(0.0055, 0.55, 0.3, 14);
        let swarm = (o.cloud(0.05, 0.72, 0.3, 15) + low() * 0.25).step(0.81 - 0.16 * age, 0.90 - 0.16 * age) * ((0.7 + age) * m.pits).min(1.);
        // Rust starts in them and bleeds out round the swarm, thinner and paler the farther it goes.
        // Whoever says how much rust there is gets no more of it here.
        let bleeds = (0.25 * wear + 0.55 * dirt + age).min(0.9).min(o.0.rust.map_or(0.9, |r| 1.5 * r)) * m.pits;
        // Brass and gold have none.
        if bleeds > 0. && !fine && (c[0] - c[2]).abs() < 0.12 {
            let round = (o.cloud(0.05, 0.72, 0.3, 15) + low() * 0.25 + (o.cloud(0.006, 0.72, 0.2, 68) + Field::Num(-0.5)) * 0.22).step(0.70 - 0.16 * age, 0.88 - 0.16 * age);
            // Steel that is polished, as worn and dirty as it is with nothing said, has the stain and no more: rust with a body is on what nobody looked after.
            let body = f64::from(bleeds > 0.40);
            // The stain is a breath on the metal; only close round the swarm has it a body, and that is no metal at all: half of each would be copper.
            v.push(Layer { color: one([0.50, 0.32, 0.20]), mask: Some(round.clone().step(0., 0.7) * (0.80 * bleeds)), multiply: true, ..Default::default() });
            // Dark before it is dull: steel's own colour with no metal in it is a pale line round every spot.
            // All of it or none: a seventh part of rust over steel was a pale flake stuck on.
            if body > 0. { v.push(Layer { color: one(h("#2e1b13")), mask: Some(round.clone().step(0.99 - 0.54 * bleeds, 1.04 - 0.54 * bleeds)), ..Default::default() }); }
            if body > 0. { v.push(Layer { color: Some(Paint::Ramp(o.cloud(0.0045, 0.74, 0., 69), vec![h("#22140f"), h("#3b2218"), h("#573321")])), rough: Some(Field::Num(0.86)), metal: Some(Field::Num(0.)), height: Some(Field::Num(-3e-5)), mask: Some(round.step(1.04 - 0.54 * bleeds, 1.09 - 0.54 * bleeds)), ..Default::default() }); }
        }
        v.push(Layer { color: one([0.030, 0.021, 0.016]), mask: Some(swarm.clone() * spots.clone().step(0.54, 0.70) * 0.85), multiply: true, ..Default::default() });
        v.push(Layer { color: one(h("#2c201a")), rough: Some(Field::Num(0.88)), metal: Some(Field::Num(0.)), height: Some(Field::Num(-4e-5)), mask: Some(swarm.step(0.5, 0.8) * spots.step(0.62, 0.76)), ..Default::default() });
    }
    if !fine && !brushed {
        // Every wipe of a cloth leaves its hairlines, seen in the shine alone: lot over lot, each finer, none of them deep.
        let k = 0.30 + 0.70 * wear;
        for (size, wide, share, more, seed) in [(0.110, 0.00026, 0.55, 0.15, 61), (0.046, 0.00020, 0.80, 0.12, 62), (0.019, 0.00016, 0.95, 0.09, 63)] {
            v.push(Layer { color: one(shade(c, 1.05, 0.)), rough: Some(Field::Num(r + more)), height: Some(Field::Num(-4e-6)), mask: Some(o.scratches(size, wide, share * k, seed) * (o.cloud(0.09, 0.55, 0.3, seed + 3).step(0.30, 0.62) * 0.6 + Field::Num(0.4)) * 0.9), ..Default::default() });
        }
    }
    if wear > 0. && !fine {
        // Knocked against things: small dents with a soft lip, in company.
        let knock = Field::Noise(Pattern { share: 0.10 + 0.22 * wear, warp: 0.25, ..o.pattern(Kind::Spots, 0.0115, 66) }) * o.cloud(0.07, 0.6, 0.3, 67).step(0.48, 0.66);
        v.push(Layer { height: Some(knock * (-1.5e-4 * wear)), ..Default::default() });
    }
    if wear > 0. {
        // Scratches come together where it was knocked, a few deep and most faint; strewn evenly they are a pattern.
        let struck = (o.cloud(0.05, 0.66, 0.3, 29) + Field::mark("struck") * 0.16).step(0.36, 0.80);
        v.push(Layer { color: one(shade(c, 1.10, 0.05)), rough: Some(Field::Num(r + 0.08)), metal: Some(Field::Num(1.)), height: Some(Field::Num(-3e-5)), mask: Some((o.scratches(0.085, 0.0006, 0.08 + 0.5 * wear, 21).step(0., 0.7) * struck.clone())
            // Another lot, shorter and finer, at places of its own: one alone is seen to come again.
            .max(o.scratches(0.039, 0.0004, 0.10 + 0.5 * wear, 31).step(0., 0.8) * o.cloud(0.08, 0.6, 0.3, 33).step(0.46, 0.80) * 0.8) * 0.9), ..Default::default() });
        v.push(Layer { color: one(shade(c, 1.06, 0.05)), rough: Some(Field::Num(r + 0.10)), height: Some(Field::Num(-1.5e-5)), mask: Some(o.scratches(0.022, 0.0003, 0.15 + 0.7 * wear, 22) * (struck * 0.6 + Field::Num(0.2))), ..Default::default() });
        v.push(o.on("polished", coat(shade(c, 1.07, 0.02), (r - 0.13).max(0.12), 1., (o.rubbed(0.0011, 34) * 0.92)
            // And where a hand lies all day: polished in the open too, without a border.
            .max(Field::mark("use").step(0.25, 0.9) * (0.75 * wear)))));
    }
    // Oil and soot that stay where no rag gets.
    v.push(o.on("dirt", coat(h("#231c13"), 0.66, 0.15, (low() + (o.cloud(0.03, 0.66, 0.3, 23) + Field::Num(-0.5)) * 0.7).step(0.50, 0.84) * ((0.35 + 0.9 * dirt) * (dirt * 8.).min(1.)).min(0.95))));
    if l.heat > 0. {
        // Straw, bronze, purple, blue, then pale again, as the steel ran hotter.
        let hot = (o.cloud(0.16, 0.5, 0.5, 16) + Field::Num(l.heat - 0.72)).step(-0.05, 0.75);
        v.insert(2, Layer { color: Some(Paint::Ramp(hot.clone(), vec![c, h("#c9a86a"), h("#a8703f"), h("#6d3f5e"), h("#38508c"), h("#7396a8"), h("#8d8f8f")])), rough: Some(Field::Num(r + 0.05)), mask: Some(hot.step(0.06, 0.3) * 0.85), ..Default::default() });
    }
    v
}

/// Steel by the way it was finished.
pub(super) fn steel(o: &Of, kind: &str) -> Vec<Layer> {
    let l = o.0;
    let gun = matches!(kind, "blued" | "browned" | "parkerized");
    let c = l.color.filter(|_| !gun).unwrap_or_else(|| h("#bcbcbd"));
    let mut v = metal(o, &Kept { tile: if gun { "machined" } else if kind == "brushed" { "brushed" } else { "polished" }, color: c, rough: 0.30, skin: h("#87827b"), by: 1., beaten: f64::from(kind == "plate"), pits: if kind == "polished" { 0.45 } else { 1. } });
    // A skin made on the steel, no thicker than a breath: left as it came from the fire and oiled, or given to a gun against rust. How it goes
    // from its dark to its light, and how dull it is. It is bright only where it was rubbed or struck since.
    let skin = match kind {
        "black" => Some((["#34302e", "#454140", "#565250", "#6f675f"], 0.42)),
        "blued" => Some((["#15181f", "#1c2029", "#262b36", "#5b5a5c"], 0.24)),
        "browned" => Some((["#291a14", "#38241b", "#4a3022", "#75655a"], 0.38)),
        "parkerized" => Some((["#2f322f", "#3d403c", "#4a4d48", "#6e6f6a"], 0.62)),
        _ => None,
    };
    if let Some((tones, dull)) = skin {
        let at = v.iter().rposition(|x| x.color == one([0.030, 0.021, 0.016])).map_or(v.len(), |i| i + 2);
        // It goes from the sharp edges first, down to white steel in a line; where a hand carries the thing it thins over a palm's breadth, brown
        // and then grey; and where it was knocked, in a few small spots with a border. The open sides keep it whole.
        let fine = (o.cloud(0.0030, 0.70, 0., 28) + Field::Num(-0.5)) * 0.30;
        let held = Field::mark("use") * (0.35 + 0.75 * l.wear) + (o.cloud(0.028, 0.60, 0.3, 27) + Field::Num(-0.5)) * 0.55 + fine.clone();
        let knocked = (o.holes(0.0030, 0.10 + 0.25 * l.wear, 37) + fine.clone()).step(0.42, 0.62) * o.cloud(0.045, 0.55, 0.3, 38).step(0.72 - 0.12 * l.wear, 0.78 - 0.12 * l.wear) * 0.85;
        let bare = o.rubbed(0.0013, 35).max(held.clone().step(0.80, 1.05)).max(knocked);
        // Hair by hair, where cloth and a holster drew over it.
        let drawn = o.scratches(0.045, 0.00022, 0.15 + 0.5 * l.wear, 39).max(o.scratches(0.021, 0.00016, 0.10 + 0.4 * l.wear, 40)) * (o.cloud(0.07, 0.55, 0.3, 41).step(0.48, 0.62) * 0.7 + o.proud() * 0.3) * 0.8;
        let thin = (Field::Rim(0.0035) * o.proud() * (o.lengths(35) * 0.7 + Field::Num(0.3)) * (0.35 + 0.6 * l.wear) + fine).step(0.15, 0.75).max(held.step(0.35, 0.85));
        // The colour that was asked for is the skin's, and it stays as dark from place to place as it would be.
        let tones: Vec<Rgb> = match l.color.filter(|_| kind != "black") { Some(c) => vec![shade(c, 0.75, 0.), c, shade(c, 1.3, 0.), to(shade(c, 1.9, 0.2), h("#8a7f74"), 0.25)], None => tones.iter().map(|t| h(t)).collect() };
        // The skin is as thin as light: what was ground under it is what one sees in it.
        v.insert(at, o.on(if gun { "machined" } else { "tarnish" }, Layer {
            color: Some(Paint::Ramp(sum(vec![(o.cloud(0.12, 0.55, 0.4, 24), 0.8), (o.cloud(0.012, 0.72, 0., 25), 0.35)]), tones)),
            rough: Some(o.cloud(0.08, 0.6, 0.3, 26) * 0.2 + Field::Num(o.rough(dull) - 0.1)),
            metal: Some(Field::Num(0.95)),
            mask: Some((bare.max(drawn)).turned()),
            ..Default::default()
        }));
        // The brown of old steel, between the two.
        v.insert(at + 1, Layer { color: one([1.55, 1.36, 1.20]), rough: Some(Field::Num(o.rough(dull) + 0.04)), mask: Some(thin * (0.75 * (l.wear * 3.).min(1.))), multiply: true, ..Default::default() });
    }
    v.extend(rust(o, l.rust.unwrap_or(0.12 * l.age.clamp(0., 1.))));
    v
}

/// Rust: a brown film that bleeds out thin, orange powder at the rim of each patch, and inside it a dark
/// crust with a body of its own, pitted. It starts where water stays: corners, joints, low places; a little of it is only there.
pub(super) fn rust(o: &Of, by: f64) -> Vec<Layer> {
    if by <= 0. {
        return Vec::new();
    }
    let cut = 0.92 - 0.50 * by;
    let shy = (1. - 2.2 * by).max(0.);
    let wet = (Field::Cavity(0.016) * 0.5 + Field::mark("low") * 0.3 + Field::Ao(0.05).turned().step(0.08, 0.7) * 0.4).most(1.);
    let place = o.cloud(0.07, 0.70, 0.35, 31) + wet * (0.34 + 0.20 * shy) + Field::Num(-0.24 * shy) + Field::mark("struck") * -0.07 + (o.cloud(0.0045, 0.74, 0., 32) + Field::Num(-0.5)) * 0.5 + Field::Edge(0.004) * 0.05;
    let deep = place.clone().step(cut, cut + 0.24);
    let tone = sum(vec![(deep.clone(), -0.5), (o.cloud(0.0036, 0.76, 0.2, 33), 0.8), (o.cloud(0.035, 0.62, 0.3, 36), 0.55)]) + Field::Num(-0.18 * shy);
    vec![
        Layer { color: one(h("#71563c")), rough: Some(Field::Num(0.62)), metal: Some(Field::Num(0.6)), mask: Some(place.clone().step(cut - 0.20, cut + 0.02) * (0.75 - 0.25 * shy)), multiply: true, ..Default::default() },
        o.on("rust", Layer {
            color: Some(Paint::Ramp(tone, vec![h("#1c120e"), h("#33201a"), h("#4b2b1e"), h("#663b25"), h("#875533")])),
            rough: Some(between(o.cloud(0.007, 0.7, 0., 37), 0.80, 0.97)),
            metal: Some(Field::Num(0.)),
            height: Some(deep * 2.4e-4 + o.cloud(0.0034, 0.74, 0., 34) * 3.0e-4),
            mask: Some(place.clone().step(cut, cut + 0.07)),
            fill: 0.7,
            ..Default::default()
        }),
        Layer { color: one(h("#170e0b")), height: Some(Field::Num(-2.0e-4)), mask: Some(place.step(cut + 0.08, cut + 0.2) * o.holes(0.0036, 0.5, 35).step(0.2, 0.7) * 0.65), ..Default::default() },
    ]
}
