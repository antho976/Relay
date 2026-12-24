//! The coats that show a skin's marks: what stands out of it, then blood, shade, scars and thread
//! over its colour. They darken and tint what is there, so they suit a skin of any colour.

use super::marks::{Is, Marks};
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::{Layer, Paint, Texture};
use std::sync::Arc;

fn say(is: Is) -> Field {
    Field::Hide { of: None, is }
}

/// Every coat, with the marks still to be put in ([`filled`]). `seed` is the paint's own.
pub fn coats(seed: u32) -> Vec<Layer> {
    let stain = |c: [f64; 3], mask: Field| Layer { color: Some(Paint::One(c)), multiply: true, mask: Some(mask), ..Default::default() };
    let n = |kind: Kind, size: f64, s: u32| Field::Noise(Pattern { seed: seed.wrapping_mul(97).wrapping_add(s), ..Pattern::new(kind, size) });
    // A pore is the small middle of a cell, not every cell having one as deep.
    let pore = n(Kind::Cells, 0.00125, 301).step(0.52, 0.10) * (n(Kind::Fbm, 0.004, 302) + Field::Num(0.35));
    let small = n(Kind::Cells, 0.00062, 303).step(0.55, 0.12);
    // Small fields between fine furrows, as on the back of a hand.
    let field = n(Kind::Cracks, 0.0014, 304).step(0.0, 0.34) + n(Kind::Cracks, 0.0007, 305).step(0., 0.4) * 0.35;
    // A nail has neither.
    let bare = Field::Num(1.) - say(Is::Nail);
    let mut v = vec![
        Layer { height: Some((pore.clone() * say(Is::Pore) * -2.1e-4 + small * say(Is::Pore) * -6e-5 + field * say(Is::Grain) * 6.5e-5 + n(Kind::Fbm, 0.0045, 306) * say(Is::Pore) * 1.3e-4) * bare.clone() + say(Is::Tall)), ..Default::default() },
        stain([0.80, 0.62, 0.55], pore * say(Is::Pore) * bare * 0.55),
        stain([0.95, 0.60, 0.55], say(Is::Red) * 0.75),
        stain([0.50, 0.30, 0.26], say(Is::Dark) * 0.62),
        stain([0.66, 0.80, 0.92], say(Is::Blue) * 0.55),
        stain([0.52, 0.32, 0.20], say(Is::Brown) * 0.85),
        // A scar is paler than the skin and smoother.
        Layer { color: Some(Paint::One([1.22, 1.16, 1.14])), multiply: true, mask: Some(say(Is::Pale) * 0.8), ..Default::default() },
        Layer { rough: Some(Field::Num(0.36)), mask: Some(say(Is::Pale) * 0.7), ..Default::default() },
    ];
    let flesh = n(Kind::Fbm, 0.004, 307);
    v.push(Layer { color: Some(Paint::Ramp(flesh.clone(), vec![[0.055, 0.004, 0.005], [0.22, 0.018, 0.014], [0.36, 0.07, 0.045]])), rough: Some(flesh.clone() * 0.2 + Field::Num(0.12)), metal: Some(Field::Num(0.)), height: Some(flesh * 5e-4), mask: Some(say(Is::Raw)), ..Default::default() });
    v.push(Layer { color: Some(Paint::One([0.012, 0.011, 0.012])), rough: Some(Field::Num(0.6)), mask: Some(say(Is::Ink)), ..Default::default() });
    v
}

/// Whether a coat waits for a skin's marks.
fn waits(l: &Layer) -> bool {
    let mut any = false;
    l.fields().for_each(|f| f.each(&mut |x| any |= matches!(x, Field::Hide { of: None, .. })));
    any
}

/// The marks put in wherever a field waits for them.
fn put(f: &mut Field, m: &Arc<Marks>) {
    match f {
        Field::Hide { of, .. } if of.is_none() => *of = Some(m.clone()),
        Field::Op { of, .. } => of.iter_mut().for_each(|x| put(x, m)),
        Field::Step { of, .. } | Field::Curve { of, .. } | Field::Wave { of, .. } | Field::Pow { of, .. } => put(of, m),
        _ => {}
    }
}

/// A texture with the marks in it: in the coats that wait for them, or over the paint of `skins` that has none.
pub fn filled(t: &Texture, m: Arc<Marks>, skins: &[String], seed: u32) -> Texture {
    let mut t = t.clone();
    for (name, mat) in &mut t.mats {
        if !mat.layers.iter().any(waits) && skins.contains(name) { mat.layers.extend(coats(seed)) }
        for l in mat.layers.iter_mut() {
            for f in [&mut l.rough, &mut l.metal, &mut l.height, &mut l.mask, &mut l.alpha].into_iter().flatten() { put(f, &m) }
            for p in [&mut l.color, &mut l.glow].into_iter().flatten() { if let Paint::Ramp(f, _) = p { put(f, &m) } }
        }
    }
    t
}
