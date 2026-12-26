//! What lies out of doors, as pictures that repeat: broken rock, turf, scree, sand and mud. A cliff
//! has no block it was cut from, so its rock is all chips: flat faces in three sizes and the cracks
//! between them.

use super::field::{Field, Kind};
use super::mats::{hex, Look};
use super::{Layer, Paint, Rgb};

/// Ready ones: what `tex.like()` and a cover may be of.
pub const NAMES: [&str; 11] = ["cobbles", "crag", "turf", "scree", "shingle", "sand", "mud", "snowfield", "masonry", "dripstone", "litter"];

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
            // Seen from above: blades every way over each other, dark between them, dry ones among green, tufts in tufts.
            let c = own("#66702c");
            let (dry, deep) = (to(c, h("#b3a45e"), 0.7), by(to(c, h("#26340f"), 0.55), 0.42));
            let (t1, t2) = (o.n(Kind::Cells, 0.26, 0.5, 0.45, 21).turned(), o.n(Kind::Cells, 0.075, 0.5, 0.45, 22).turned());
            let big = o.fbm(1.1, 0.58, 0.5, 23);
            let fine = o.fbm(0.02, 0.8, 0., 24);
            let blade = |k: u32, size: f64| Field::Noise(super::field::Pattern { share: 0.97, wide: size * l.scale * 0.042, seed: l.seed.wrapping_mul(97).wrapping_add(k), ..super::field::Pattern::new(Kind::Scratches, size * l.scale) });
            let some = |a: Field, b: Field, c: Field| a.max(b).max(c);
            // Three beds of them, each over the last and lighter.
            let low = some(blade(25, 0.10), blade(26, 0.085), blade(27, 0.12));
            let mid = some(blade(32, 0.11), blade(33, 0.09), blade(34, 0.13));
            let top = some(blade(35, 0.12), blade(36, 0.14), blade(37, 0.10));
            let tone = |k: u32| sum(vec![(o.fbm(0.11, 0.7, 0., k), 0.9), (big.clone(), 0.5)]);
            vec![
                Layer { color: ramp(sum(vec![(t1.clone(), 0.35), (t2.clone(), 0.45), (fine.clone(), 0.6), (big.clone(), 0.4)]), vec![by(deep, 0.5), by(deep, 0.8), by(c, 0.34), by(c, 0.52)]), rough: Some(Field::Num(rough(0.88)) + t2.clone() * 0.10), metal: Some(Field::Num(0.)), height: Some(big.clone() * 0.03 + t1 * 0.020 + t2.clone() * 0.010 + low.clone() * 0.002 + mid.clone() * 0.0035 + top.clone() * 0.005), ..Default::default() },
                Layer { color: ramp(tone(38), vec![by(c, 0.55), by(c, 0.8), by(to(c, dry, 0.2), 0.95)]), mask: Some(low * 0.95), ..Default::default() },
                Layer { color: ramp(tone(39), vec![by(c, 0.75), c, by(to(c, dry, 0.45), 1.1)]), mask: Some(mid * 0.95), ..Default::default() },
                Layer { color: ramp(tone(28), vec![by(c, 1.1), by(c, 1.5), by(to(c, dry, 0.6), 1.5), by(dry, 1.7)]), mask: Some(top * o.fbm(0.5, 0.64, 0.3, 29).step(0.25, 0.6)), ..Default::default() },
                Layer { color: ramp(o.fbm(0.04, 0.74, 0., 30), vec![h("#2b2115"), h("#4c3d28"), h("#6d5a3e")]), rough: Some(Field::Num(0.97)), mask: Some((o.fbm(0.6, 0.72, 0.4, 31) + t2.turned() * 0.12).step(0.82, 0.96) * 0.75), ..Default::default() },
            ]
        }
        "litter" => {
            // What an old wood drops: black earth, needles and broken stalks, and leaves over leaves, the last to fall the reddest.
            let c = own("#8a5a2c");
            let (big, fine) = (o.fbm(1.0, 0.6, 0.5, 101), o.fbm(0.016, 0.78, 0., 102));
            let strew = |k: Kind, seed: u32, size: f64, wide: f64, share: f64| Field::Noise(super::field::Pattern { share, wide, seed: l.seed.wrapping_mul(97).wrapping_add(seed), ..super::field::Pattern::new(k, size * l.scale) });
            let needle = |k: u32, size: f64| strew(Kind::Scratches, k, size, size * l.scale * 0.018, 0.98);
            let needles = needle(103, 0.09).max(needle(104, 0.075)).max(needle(105, 0.10));
            let sticks = strew(Kind::Scratches, 106, 0.42, 0.011 * l.scale, 0.55);
            // A bed of them: its shape, and its tones from the darkest that rots to the last that fell.
            let bed = |k: u32, size: f64, share: f64, tones: Vec<Rgb>, deep: f64| {
                let (h, id) = (strew(Kind::Leaves, k, size, 0.52, share), strew(Kind::Leaf, k, size, 0.52, share));
                Layer { color: ramp(sum(vec![(id.clone(), 1.0), (fine.clone(), 0.55), (h.clone(), 0.30)]), tones), rough: Some(Field::Num(rough(0.72) - 0.06) + fine.clone() * 0.22), height: Some(h.clone() * 0.012 + id * 0.008 + Field::Num(deep)), mask: Some(h.step(0.06, 0.12)), ..Default::default() }
            };
            let (dark, pale, red) = (by(to(c, h("#2a1c10"), 0.6), 0.6), to(c, h("#c9a266"), 0.6), to(c, h("#a5431c"), 0.6));
            vec![
                Layer { color: ramp(sum(vec![(big.clone(), 0.5), (fine.clone(), 0.8)]), vec![h("#20170e"), h("#3a2a1a"), h("#574027")]), rough: Some(Field::Num(rough(0.93))), metal: Some(Field::Num(0.)), height: Some(big.clone() * 0.03 + fine.clone() * 0.010), ..Default::default() },
                Layer { color: ramp(o.fbm(0.05, 0.7, 0., 107), vec![h("#4a331d"), h("#7a5530"), h("#a07a4a")]), height: Some(needles.clone() * 0.004), mask: Some(needles * 0.9), ..Default::default() },
                bed(108, 0.095, 0.97, vec![by(dark, 0.6), dark, by(dark, 1.7), by(c, 0.6)], 0.002),
                bed(109, 0.105, 0.80, vec![by(dark, 1.1), by(c, 0.5), by(c, 0.8), by(pale, 0.7)], 0.006),
                Layer { color: ramp(o.fbm(0.03, 0.74, 0., 110), vec![h("#2f2419"), h("#5d4a36"), h("#867258")]), height: Some(sticks.clone() * 0.012), mask: Some(sticks.step(0.02, 0.30)), ..Default::default() },
                bed(111, 0.115, 0.42, vec![by(c, 0.6), by(red, 0.8), c, by(pale, 0.85), pale], 0.010),
                stain(h("#3a2c1e"), Field::Sunk { wide: 0.045, by: 0.012 } * 0.95),
            ]
        }
        "scree" => {
            let c = own("#847c6e");
            let stones = |size: f64, k: u32| (o.n(Kind::Cracks, size, 0.5, 0.3, k), o.n(Kind::Crystals, size, 0.5, 0.3, k));
            let ((a, ta), (b, tb), (d, td)) = (stones(0.30, 41), stones(0.11, 42), stones(0.04, 43));
            let fine = o.fbm(0.03, 0.76, 0., 44);
            // Broken off many beds: grey beside brown beside pale, as each has it and not as the light falls.
            let tone = |t: &Field| ramp(sum(vec![(t.clone(), 0.9), (fine.clone(), 0.5)]), vec![by(c, 0.36), by(to(c, h("#5f666c"), 0.5), 0.75), by(to(c, h("#8a6a48"), 0.4), 0.85), c, by(to(c, h("#b9b2a2"), 0.5), 1.25)]);
            let on = |cr: Field, t: Field, from: f64| (cr.step(0.03, 0.10) * t.step(from, from + 0.02)).step(0.3, 0.7);
            vec![
                Layer { color: tone(&td), rough: Some(Field::Num(rough(0.92) - 0.06) + td.clone() * 0.12), metal: Some(Field::Num(0.)), height: Some(d.step(0., 0.4) * 0.010 + td * 0.006 + fine.clone() * 0.004), ..Default::default() },
                Layer { color: tone(&tb), height: Some(b.clone().step(0., 0.4) * 0.028 + tb.clone() * 0.014 + fine.clone() * 0.003), mask: Some(on(b, tb, 0.35)), fill: 1., ..Default::default() },
                Layer { color: tone(&ta), height: Some(a.clone().step(0., 0.35) * 0.040 + ta.clone() * 0.022 + o.n(Kind::Facets, 0.12, 0.5, 0., 45) * 0.018 + fine * 0.004), mask: Some(on(a, ta, 0.62)), fill: 1., ..Default::default() },
                stain(h("#4d453a"), Field::Sunk { wide: 0.05, by: 0.02 } * 0.95),
            ]
        }
        "shingle" => {
            // What a stream has rolled: round stones of a hand, an egg and a nut, each of the rock it came from, in grit and sand.
            let c = own("#7d766a");
            let fine = o.fbm(0.018, 0.76, 0., 144);
            let speck = o.fbm(0.006, 0.8, 0., 145);
            let tones = vec![by(c, 0.34), by(to(c, h("#4d565e"), 0.6), 0.62), by(to(c, h("#7d5a3e"), 0.55), 0.74), by(c, 0.92), by(to(c, h("#8f8265"), 0.5), 1.0), by(to(c, h("#b5ae9e"), 0.5), 0.96)];
            // One bed: its stones stand `high`, and `some` of the places have one.
            let bed = |size: f64, k: u32, high: f64, some: f64| {
                let (mid, edge, id) = (o.n(Kind::Cells, size, 0.5, 0.12, k), o.n(Kind::Cracks, size, 0.5, 0.12, k), o.n(Kind::Crystals, size, 0.5, 0.12, k));
                let dome = mid.step(0.74, 0.08) * edge.step(0.0, 0.34);
                // Those that are there are of all tones, whatever their number.
                let own = id.clone().step(1. - some, 1.);
                Layer {
                    color: ramp(sum(vec![(own, 0.95), (fine.clone(), 0.28), (speck.clone(), 0.30)]), tones.clone()), rough: Some(Field::Num(rough(0.74) - 0.08) + speck.clone() * 0.16),
                    height: Some(dome.clone() * high + id.clone() * high * 0.35 + speck.clone() * 0.0006), mask: Some(dome.step(0.10, 0.17) * id.step(1. - some, 1.02 - some)), fill: 1., ..Default::default()
                }
            };
            vec![
                Layer { color: ramp(sum(vec![(fine.clone(), 0.7), (speck.clone(), 0.7)]), vec![h("#2c251b"), h("#54483a"), h("#7d6f5a"), h("#a29277")]), rough: Some(Field::Num(rough(0.94))), metal: Some(Field::Num(0.)), height: Some(fine.clone() * 0.005 + speck.clone() * 0.002), ..Default::default() },
                bed(0.026, 141, 0.005, 0.88),
                bed(0.062, 142, 0.013, 0.74),
                bed(0.15, 143, 0.030, 0.50),
                stain(h("#3b3226"), Field::Sunk { wide: 0.03, by: 0.010 } * 0.85),
            ]
        }
        "sand" => {
            let c = own("#b39a72");
            let big = o.fbm(0.9, 0.55, 0.5, 51);
            let ripple = Field::Wave { of: Box::new(Field::Axis(0) + o.fbm(0.7, 0.55, 0.4, 52) * 0.35), period: l.scale * 0.125 };
            let fine = o.fbm(0.01, 0.8, 0., 53);
            vec![Layer { color: ramp(sum(vec![(big.clone(), 0.5), (fine.clone(), 0.5), (ripple.clone(), 0.15)]), vec![by(c, 0.62), c, by(c, 1.3)]), rough: Some(Field::Num(rough(0.94) - 0.06) + fine.clone() * 0.12), metal: Some(Field::Num(0.)), height: Some(big * 0.03 + ripple * 0.010 + fine * 0.0015), ..Default::default() }]
        }
        "mud" => {
            let c = own("#4c3e2b");
            // Earth: crumbs upon crumbs, dark where they lie deep, root hairs through them, and a stone here and there.
            let big = o.fbm(0.8, 0.60, 0.2, 61);
            let fine = o.fbm(0.02, 0.76, 0., 62);
            let crumbs = |size: f64, k: u32| o.n(Kind::Cells, size, 0.5, 0.5, k).step(0.85, 0.15);
            let (clod, crumb) = (crumbs(0.055, 65) * o.fbm(0.22, 0.6, 0.2, 66).step(0.36, 0.58), crumbs(0.017, 67));
            let hair = |k: u32, size: f64| Field::Noise(super::field::Pattern { share: 0.7, wide: size * l.scale * 0.016, warp: 0.5, seed: l.seed.wrapping_mul(97).wrapping_add(k), ..super::field::Pattern::new(Kind::Scratches, size * l.scale) });
            let hairs = hair(68, 0.16).max(hair(69, 0.11));
            let (dome, id) = (o.n(Kind::Cells, 0.07, 0.5, 0.35, 64).step(0.55, 0.12), o.n(Kind::Crystals, 0.07, 0.5, 0.35, 64));
            vec![
                Layer { color: ramp(sum(vec![(big.clone(), 0.5), (fine.clone(), 0.5), (crumb.clone(), 0.35), (clod.clone(), 0.35)]), vec![by(c, 0.36), by(c, 0.72), c, by(to(c, h("#8a7452"), 0.35), 1.45)]), rough: Some(big.clone().step(0.35, 0.65) * 0.22 + Field::Num(rough(0.75) - 0.08)), metal: Some(Field::Num(0.)), height: Some(big * 0.025 + clod * 0.010 + crumb * 0.004 + fine.clone() * 0.004), ..Default::default() },
                Layer { color: ramp(o.fbm(0.05, 0.7, 0., 70), vec![by(c, 0.8), h("#7a6244"), h("#a58d66")]), height: Some(hairs.clone() * 0.0015), mask: Some(hairs * 0.8), ..Default::default() },
                Layer { color: ramp(sum(vec![(id.clone().step(0.8, 1.), 0.9), (fine, 0.4)]), vec![h("#36322c"), h("#5a5449"), h("#6e5d47"), h("#7d7669")]), rough: Some(Field::Num(0.85)), height: Some(dome.clone() * 0.012), mask: Some(dome.step(0.12, 0.25) * id.step(0.80, 0.82)), ..Default::default() },
            ]
        }
        "cobbles" => {
            // Setts of hard stone in rows, their heads rounded and polished by wheels, no two of one tone or one height; dirt in the joints.
            let c = own("#6f6a63");
            let row = 0.165;
            // Hewn by eye: no row runs quite straight, no joint is square.
            let laid = |k: Kind| Field::Noise(super::field::Pattern { stretch: [1.22, 1., 1.], shift: 0.5, warp: 0.34, seed: l.seed, ..super::field::Pattern::new(k, row * l.scale) });
            let (one, big, mid, fine) = (laid(Kind::Brick), o.fbm(0.7, 0.62, 0.5, 281), o.fbm(0.06, 0.7, 0.3, 282), o.fbm(0.010, 0.76, 0., 283));
            let edge = laid(Kind::Bricks) - (mid.clone() + Field::Num(-0.35)) * 0.022;
            vec![
                Layer { color: ramp(mid.clone(), vec![h("#2b251d"), h("#443a2c"), h("#5a4e3c")]), rough: Some(Field::Num(0.95)), metal: Some(Field::Num(0.)), height: Some(fine.clone() * 0.002), ..Default::default() },
                Layer {
                    color: ramp(sum(vec![(one.clone(), 0.75), (big, 0.20), (mid.clone(), 0.22), (fine.clone(), 0.30)]), vec![by(c, 0.42), by(c, 0.72), c, by(to(c, h("#8d7a66"), 0.5), 1.15), by(c, 1.5)]),
                    rough: Some(fine.clone() * 0.20 + Field::Num(rough(0.72) - 0.10)),
                    height: Some(edge.clone().step(-0.004, 0.030) * 0.012 + laid(Kind::Heads) * 0.022 + one * 0.009 + mid * 0.005 + fine * 0.0012),
                    mask: Some(edge.step(0.004, 0.012)),
                    fill: 1.,
                    ..Default::default()
                },
                stain(h("#3c3529"), Field::Sunk { wide: 0.03, by: 0.005 } * 0.8),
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
