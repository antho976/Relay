//! What lies out of doors, as pictures that repeat: broken rock, turf, scree, sand and mud. A cliff
//! has no block it was cut from, so its rock is all chips: flat faces in three sizes and the cracks
//! between them.

use super::field::{Field, Kind};
use super::mats::{hex, Look};
use super::{Layer, Paint, Rgb};

/// Ready ones: what `tex.like()` and a cover may be of.
pub const NAMES: [&str; 7] = ["crag", "turf", "scree", "sand", "mud", "snowfield", "masonry"];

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
    let (age, moss) = (l.age.clamp(0., 1.), l.moss.unwrap_or(0.).clamp(0., 1.));
    Some(match name {
        "crag" => {
            let c = own("#827b70");
            let big = o.fbm(1.1, 0.6, 0.5, 1);
            let (f1, f2, f3) = (o.n(Kind::Facets, 0.75, 0.5, 0.25, 2), o.n(Kind::Facets, 0.26, 0.5, 0.25, 3), o.n(Kind::Facets, 0.085, 0.5, 0.2, 4));
            let fine = o.fbm(0.05, 0.76, 0., 5);
            // Joints: long, thin, seldom.
            let crack = o.n(Kind::Cracks, 1.1, 0.5, 0.06, 6).step(0.018, 0.) * o.fbm(0.5, 0.6, 0., 7).step(0.48, 0.66);
            let height = sum(vec![(big.clone(), 0.10), (f1.clone(), 0.16), (f2.clone(), 0.055), (f3.clone(), 0.016), (fine.clone(), 0.012)]) - crack.clone() * 0.022;
            let tone = sum(vec![(big, 0.5), (f1, 0.35), (f2, 0.35), (f3, 0.2), (fine.clone(), 0.55)]);
            vec![
                Layer { color: ramp(tone, vec![by(c, 0.34), by(c, 0.68), c, by(c, 1.32), by(to(c, h("#c9c2b2"), 0.35), 1.45)]), rough: Some(fine.clone() * 0.2 + Field::Num(rough(0.86) - 0.1)), metal: Some(Field::Num(0.)), height: Some(height), ..Default::default() },
                stain(h("#5a5247"), Field::Sunk { wide: 0.16, by: 0.045 } * 0.75),
                stain(h("#4a4238"), (Field::Sunk { wide: 0.03, by: 0.008 } * 0.5).max(crack * 0.75)),
                // Edges that broke last are the palest.
                Layer { color: Some(Paint::One(by(to(c, h("#d6cfbd"), 0.45), 1.35))), mask: Some(Field::Raised { wide: 0.05, by: 0.012 } * o.fbm(0.07, 0.72, 0., 8).step(0.42, 0.7) * 0.5), ..Default::default() },
                stain(h("#8c6844"), o.fbm(0.9, 0.68, 0.5, 9).step(0.55, 0.85) * o.fbm(0.05, 0.74, 0., 10).step(0.3, 0.7) * (0.35 + 0.6 * age)),
                stain(h("#6c7076"), o.fbm(0.7, 0.68, 0.5, 11).step(0.55, 0.8) * (0.7 * age)),
                Layer { color: ramp(o.fbm(0.012, 0.7, 0., 12), vec![h("#74755f"), h("#a6a78f"), h("#c4c2ab")]), rough: Some(Field::Num(0.95)), mask: Some(o.n(Kind::Spots, 0.085, 0.5, 0.6, 13).step(0.05, 0.4) * o.fbm(0.014, 0.72, 0., 14).step(0.32, 0.6) * o.fbm(0.7, 0.5, 0.3, 15).step(0.48, 0.7) * (0.9 * age)), ..Default::default() },
                Layer { color: ramp(o.fbm(0.03, 0.72, 0., 16), vec![h("#23280f"), h("#454c1d"), h("#6f7330")]), rough: Some(Field::Num(0.97)), mask: Some((o.fbm(0.5, 0.7, 0.4, 17) + Field::Sunk { wide: 0.12, by: 0.03 } * 0.4).step(0.95 - 0.55 * moss, 1.1 - 0.55 * moss) * (moss * 3.).min(1.)), ..Default::default() },
            ]
        }
        "turf" => {
            // Seen from above and from a walk off: tufts in tufts, dry blades between green ones, now and then earth.
            let c = own("#5f6a2b");
            let (dry, deep) = (to(c, h("#a89a55"), 0.7), by(to(c, h("#2c3a14"), 0.5), 0.5));
            let (t1, t2) = (o.n(Kind::Cells, 0.21, 0.5, 0.45, 21).turned(), o.n(Kind::Cells, 0.065, 0.5, 0.45, 22).turned());
            let big = o.fbm(1.3, 0.58, 0.5, 23);
            let fine = o.fbm(0.02, 0.8, 0., 24);
            let blade = |k: u32, size: f64| Field::Noise(super::field::Pattern { share: 0.95, wide: size * l.scale * 0.03, seed: l.seed.wrapping_mul(97).wrapping_add(k), ..super::field::Pattern::new(Kind::Scratches, size * l.scale) });
            let blades = blade(25, 0.07).max(blade(26, 0.05)).max(blade(27, 0.04) * 0.8);
            vec![
                Layer { color: ramp(sum(vec![(t1.clone(), 0.45), (t2.clone(), 0.45), (fine.clone(), 0.65), (big.clone(), 0.5)]), vec![deep, by(c, 0.55), c, by(to(c, dry, 0.35), 1.2), by(dry, 1.1)]), rough: Some(Field::Num(rough(0.93))), metal: Some(Field::Num(0.)), height: Some(big * 0.05 + t1 * 0.05 + t2.clone() * 0.02 + fine * 0.012 + blades.clone() * 0.008), ..Default::default() },
                Layer { color: ramp(o.fbm(0.2, 0.6, 0., 28), vec![by(c, 1.25), dry, by(dry, 1.25)]), rough: Some(Field::Num(rough(0.8))), mask: Some(blades * o.fbm(0.4, 0.64, 0.3, 29).step(0.35, 0.7) * 0.75), ..Default::default() },
                stain(h("#4b4a30"), Field::Sunk { wide: 0.08, by: 0.02 } * 0.8),
                Layer { color: ramp(o.fbm(0.04, 0.74, 0., 30), vec![h("#2b2115"), h("#4c3d28"), h("#6d5a3e")]), rough: Some(Field::Num(0.97)), mask: Some((o.fbm(0.6, 0.72, 0.4, 31) + t2.turned() * 0.12).step(0.80, 0.94) * 0.9), ..Default::default() },
            ]
        }
        "scree" => {
            let c = own("#847c6e");
            let stones = |size: f64, k: u32| (o.n(Kind::Cracks, size, 0.5, 0.3, k), o.n(Kind::Crystals, size, 0.5, 0.3, k));
            let ((a, ta), (b, tb), (d, td)) = (stones(0.30, 41), stones(0.11, 42), stones(0.04, 43));
            let fine = o.fbm(0.03, 0.76, 0., 44);
            let tone = |t: &Field| ramp(sum(vec![(t.clone(), 0.7), (fine.clone(), 0.6)]), vec![by(c, 0.42), by(c, 0.75), c, by(c, 1.3)]);
            let on = |cr: Field, t: Field, from: f64| (cr.step(0.03, 0.10) * t.step(from, from + 0.02)).step(0.3, 0.7);
            vec![
                Layer { color: tone(&td), rough: Some(Field::Num(rough(0.92))), metal: Some(Field::Num(0.)), height: Some(d.step(0., 0.4) * 0.010 + td * 0.006 + fine.clone() * 0.004), ..Default::default() },
                Layer { color: tone(&tb), rough: Some(tb.clone() * 0.12 + Field::Num(rough(0.92) - 0.13)), height: Some(b.clone().step(0., 0.4) * 0.028 + tb.clone() * 0.014 + fine.clone() * 0.003), mask: Some(on(b, tb, 0.35)), fill: 1., ..Default::default() },
                Layer { color: tone(&ta), rough: Some(ta.clone() * 0.14 + Field::Num(rough(0.92) - 0.20)), height: Some(a.clone().step(0., 0.35) * 0.06 + ta.clone() * 0.04 + o.n(Kind::Facets, 0.12, 0.5, 0., 45) * 0.03 + fine * 0.004), mask: Some(on(a, ta, 0.62)), fill: 1., ..Default::default() },
                stain(h("#4d453a"), Field::Sunk { wide: 0.05, by: 0.02 } * 0.95),
            ]
        }
        "sand" => {
            let c = own("#b39a72");
            let big = o.fbm(0.9, 0.55, 0.5, 51);
            let ripple = Field::Wave { of: Box::new(Field::Axis(0) + o.fbm(0.7, 0.55, 0.4, 52) * 0.35), period: l.scale * 0.125 };
            let fine = o.fbm(0.01, 0.8, 0., 53);
            vec![Layer { color: ramp(sum(vec![(big.clone(), 0.5), (fine.clone(), 0.5), (ripple.clone(), 0.15)]), vec![by(c, 0.62), c, by(c, 1.3)]), rough: Some(fine.clone().step(0.3, 0.7) * 0.08 + Field::Num(rough(0.94) - 0.06)), metal: Some(Field::Num(0.)), height: Some(big * 0.03 + ripple * 0.010 + fine * 0.0015), ..Default::default() }]
        }
        "mud" => {
            let c = own("#4c3e2b");
            let big = o.fbm(0.8, 0.62, 0.6, 61);
            let fine = o.fbm(0.04, 0.72, 0., 62);
            vec![
                Layer { color: ramp(sum(vec![(big.clone(), 0.7), (fine.clone(), 0.6)]), vec![by(c, 0.5), c, by(c, 1.5)]), rough: Some(big.clone().step(0.35, 0.65) * 0.35 + Field::Num(rough(0.75) - 0.25)), metal: Some(Field::Num(0.)), height: Some(big * 0.05 + fine * 0.012), ..Default::default() },
                Layer { color: ramp(o.fbm(0.02, 0.7, 0., 63), vec![h("#6b6455"), h("#948c7b")]), rough: Some(Field::Num(0.85)), height: Some(Field::Num(0.006)), mask: Some(o.n(Kind::Spots, 0.05, 0.5, 0.4, 64).step(0.2, 0.5) * 0.9), ..Default::default() },
            ]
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
        "snowfield" => {
            let c = own("#dfe6ec");
            let big = o.fbm(1.2, 0.55, 0.5, 71);
            let fine = o.fbm(0.03, 0.7, 0., 72);
            vec![Layer { color: ramp(sum(vec![(big.clone(), 0.6), (fine.clone(), 0.4)]), vec![by(c, 0.8), c, [0.88, 0.9, 0.92]]), rough: Some(fine.clone().step(0.3, 0.7) * 0.12 + Field::Num(rough(0.6) - 0.06)), metal: Some(Field::Num(0.)), height: Some(big * 0.05 + fine * 0.004), ..Default::default() }]
        }
        _ => return None,
    })
}
