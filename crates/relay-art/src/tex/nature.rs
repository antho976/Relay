//! What lies out of doors, as pictures that repeat: broken rock, turf, scree, sand and mud. A cliff
//! has no block it was cut from, so its rock is all chips: flat faces in three sizes and the cracks
//! between them.

use super::field::{Field, Kind};
use super::mats::{hex, Look};
use super::scan::{self, Is, Tint};
use super::{Layer, Paint, Rgb};

/// Ready ones: what `tex.like()` and a cover may be of.
pub const NAMES: [&str; 14] = ["oak bark", "pine bark", "hewn", "cobbles", "crag", "turf", "scree", "shingle", "sand", "mud", "snowfield", "masonry", "dripstone", "litter"];

fn h(c: &str) -> Rgb {
    hex(c).expect("a colour of this file")
}

fn by(c: Rgb, k: f64) -> Rgb {
    c.map(|x| (x * k).min(0.95))
}

fn to(c: Rgb, d: Rgb, t: f64) -> Rgb {
    std::array::from_fn(|k| c[k] + (d[k] - c[k]) * t)
}

struct Of<'a>(&'a Look);

impl Of<'_> {
    fn n(&self, kind: Kind, size: f64, rough: f64, warp: f64, k: u32) -> Field {
        use super::field::Pattern;
        let rich = matches!(kind, Kind::Fbm | Kind::Ridge);
        Field::Noise(Pattern { seed: self.0.seed.wrapping_mul(97).wrapping_add(k), octaves: if rich { 0 } else { Pattern::new(kind, 1.).octaves }, rough, warp, ..Pattern::new(kind, size * self.0.scale) })
    }

    fn fbm(&self, size: f64, rough: f64, warp: f64, k: u32) -> Field {
        self.n(Kind::Fbm, size, rough, warp, k)
    }
}

/// Fields added up round their middles.
fn sum(of: Vec<(Field, f64)>) -> Field {
    let mid: f64 = of.iter().map(|x| x.1 * 0.5).sum();
    Field::Op { how: super::field::How::Add, of: std::iter::once(Field::Num(0.5 - mid)).chain(of.into_iter().map(|(f, k)| f * k)).collect() }
}

fn stain(c: Rgb, mask: Field) -> Layer {
    Layer { color: Some(Paint::One(c)), mask: Some(mask), multiply: true, ..Default::default() }
}

fn ramp(f: Field, c: Vec<Rgb>) -> Option<Paint> {
    Some(Paint::Ramp(f, c))
}

pub fn layers(name: &str, l: &Look) -> Option<Vec<Layer>> {
    let o = Of(l);
    let own = |c: &str| l.color.unwrap_or_else(|| h(c));
    let rough = |x: f64| l.rough.unwrap_or(x);
    let age = l.age.clamp(0., 1.);
    // One of them in the colour said, or in its usual one.
    let scan = |of: &'static str, usual: &str, earth: Option<&str>| {
        let field = |is: Is| Field::Scan { of, is, scale: l.scale };
        let tint = Tint { to: Some(own(usual)), earth: earth.map(h) };
        vec![Layer { color: Some(Paint::Scan { of, tint, scale: l.scale }), rough: Some(field(Is::Rough) + Field::Num(l.rough.map_or(0., |r| r - scan::rough(of)))), metal: Some(Field::Num(0.)), height: Some(field(Is::Height)), ..Default::default() }]
    };
    Some(match name {
        // Real ones, scanned: what they are of is seen at arm's length.
        "litter" => scan("litter", "#7d5c3b", None),
        "shingle" => scan("shingle", "#857d72", None),
        "scree" => scan("scree", "#847c6e", None),
        "mud" => scan("mud", "#4c3e2b", None),
        "crag" => scan("crag", "#827b70", None),
        "cobbles" => scan("cobbles", "#6f6a63", None),
        "hewn" => scan("hewn", "#9c9280", None),
        "oak bark" => scan("bark", "#7a6d5e", None),
        "pine bark" => scan("pine bark", "#6b5546", None),
        // Its blades take the colour of the grass, and the earth between them its own.
        "turf" => scan("turf", "#66702c", Some("#46361f")),
        "sand" => {
            let c = own("#b39a72");
            let big = o.fbm(0.9, 0.55, 0.5, 51);
            let ripple = Field::Wave { of: Box::new(Field::Axis(0) + o.fbm(0.7, 0.55, 0.4, 52) * 0.35), period: l.scale * 0.125 };
            let fine = o.fbm(0.01, 0.8, 0., 53);
            vec![Layer { color: ramp(sum(vec![(big.clone(), 0.5), (fine.clone(), 0.5), (ripple.clone(), 0.15)]), vec![by(c, 0.62), c, by(c, 1.3)]), rough: Some(Field::Num(rough(0.94) - 0.06) + fine.clone() * 0.12), metal: Some(Field::Num(0.)), height: Some(big * 0.03 + ripple * 0.010 + fine * 0.0015), ..Default::default() }]
        }
        "masonry" => {
            // Hewn blocks in courses, each its own tone and a little in or out, their edges gone and their joints washed out.
            let c = own("#9c9280");
            let row = 0.42;
            let wall = |k: Kind| Field::Noise(super::field::Pattern { stretch: [1.95, 1., 1.], shift: 0.5, seed: l.seed, ..super::field::Pattern::new(k, row * l.scale) });
            let (one, big, mid, fine) = (wall(Kind::Brick), o.fbm(0.9, 0.62, 0.5, 81), o.fbm(0.16, 0.7, 0.3, 82), o.fbm(0.03, 0.76, 0., 83));
            // How far in from the joint, ragged as edges are that lost their corners.
            let edge = wall(Kind::Bricks) - (mid.clone() + Field::Num(-0.35)) * 0.045;
            let pits = o.n(Kind::Spots, 0.045, 0.5, 0.5, 84).step(0.25, 0.6) * o.fbm(0.35, 0.6, 0.3, 85).step(0.42, 0.65);
            vec![
                Layer { color: ramp(mid.clone(), vec![h("#4d463b"), h("#6b6252"), h("#857b69")]), rough: Some(Field::Num(0.97)), metal: Some(Field::Num(0.)), height: Some(fine.clone() * 0.004), ..Default::default() },
                Layer {
                    color: ramp(sum(vec![(one.clone(), 0.50), (big, 0.30), (mid.clone(), 0.42), (fine.clone(), 0.45)]), vec![by(c, 0.45), by(c, 0.74), c, by(c, 1.26), by(to(c, h("#d8cfba"), 0.4), 1.35)]),
                    rough: Some(fine.clone() * 0.16 + Field::Num(rough(0.88) - 0.08)),
                    height: Some(edge.clone().step(0.004, 0.034) * 0.020 + one * 0.010 + mid * 0.010 + fine * 0.004),
                    mask: Some(edge.step(0.003, 0.011)),
                    fill: 1.,
                    ..Default::default()
                },
                Layer { color: Some(Paint::One(by(c, 0.42))), height: Some(Field::Num(-0.006)), mask: Some(pits * 0.8), ..Default::default() },
                stain(h("#5a5144"), Field::Sunk { wide: 0.10, by: 0.012 } * 0.85),
                stain(h("#8c7350"), o.fbm(0.8, 0.68, 0.5, 86).step(0.56, 0.85) * (0.35 + 0.4 * age)),
                stain(h("#61666a"), o.fbm(0.6, 0.68, 0.5, 87).step(0.55, 0.8) * (0.30 + 0.5 * age)),
            ]
        }
        "dripstone" => {
            // What water left where it ran down: ribs beside ribs, each beaded, pale where it still runs and brown where it dried.
            let c = own("#d3c3a2");
            let run = |k: Kind, size: f64, long: f64, seed: u32| Field::Noise(super::field::Pattern { stretch: [1., long, 1.], seed: l.seed.wrapping_mul(97).wrapping_add(seed), octaves: 3, ..super::field::Pattern::new(k, size * l.scale) });
            let (wide, rib, thin) = (run(Kind::Smooth, 0.17, 7., 91), run(Kind::Ridge, 0.055, 9., 92), run(Kind::Smooth, 0.018, 14., 93));
            let bead = o.n(Kind::Cells, 0.028, 0.5, 0.4, 94).turned();
            let (big, fine) = (o.fbm(0.7, 0.62, 0.4, 95), o.fbm(0.014, 0.76, 0., 96));
            let tone = sum(vec![(rib.clone(), 0.55), (wide.clone(), 0.55), (thin.clone(), 0.35), (fine.clone(), 0.45), (bead.clone(), 0.25)]);
            vec![
                Layer { color: ramp(tone, vec![by(c, 0.36), by(c, 0.66), c, by(c, 1.18), by(to(c, h("#efe8d8"), 0.6), 1.22)]), rough: Some(Field::Num(rough(0.72) - 0.10) + fine.clone() * 0.2), metal: Some(Field::Num(0.)), height: Some(wide.clone() * 0.030 + rib.clone() * 0.022 + thin.clone() * 0.005 + bead * 0.004 + fine.clone() * 0.002), ..Default::default() },
                stain(h("#7a5226"), run(Kind::Smooth, 0.23, 8., 97).step(0.58, 0.80) * big.clone().step(0.40, 0.62) * 0.75),
                stain(h("#4f5a3a"), run(Kind::Smooth, 0.12, 9., 98).step(0.62, 0.82) * o.fbm(0.9, 0.62, 0.4, 99).step(0.50, 0.70) * 0.6),
                stain(h("#5d4a30"), Field::Sunk { wide: 0.05, by: 0.010 } * 0.75),
            ]
        }
        "snowfield" => {
            let c = own("#dfe6ec");
            let big = o.fbm(1.2, 0.55, 0.5, 71);
            let fine = o.fbm(0.03, 0.7, 0., 72);
            vec![Layer { color: ramp(sum(vec![(big.clone(), 0.6), (fine.clone(), 0.4)]), vec![by(c, 0.8), c, [0.88, 0.9, 0.92]]), rough: Some(Field::Num(rough(0.6) - 0.08) + big.clone() * 0.16), metal: Some(Field::Num(0.)), height: Some(big * 0.05 + fine * 0.004), ..Default::default() }]
        }
        _ => return None,
    })
}
