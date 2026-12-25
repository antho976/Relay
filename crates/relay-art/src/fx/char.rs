//! What a fire does to what stands in it and round it: wood in it is black char, split in blocks, that glows only deep in the
//! cracks where it is hottest, with grey ash on top; cloth is a black crust with thin lines of ember that creep over it; stone
//! and iron stay what they are and get soot. It is worked out in the metres of the world where a ray meets a surface and
//! changes that surface itself, so that it is lit as everything else is, and lies on no picture that could be drawn out.
//!
//! Written twice, here and in gpu/wgsl/char.wgsl: a change to one is a change to the other, and `tests/gpu.rs` holds them together.

use super::glow::heat;
use super::noise::step;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// What a thing is, for a fire.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
#[repr(u8)]
pub enum Stuff {
    /// Stone, earth, what is not known: it is sooted.
    #[default]
    Other = 0,
    Wood = 1,
    Cloth = 2,
    Metal = 3,
}

const WOOD: &[&str] = &["oak", "finewood", "pine", "weathered", "endgrain", "bark"];
const CLOTH: &[&str] = &["leather", "suede", "linen", "cotton", "canvas", "twill", "denim", "wool", "felt", "satin", "velvet", "knit", "rope", "hair", "leaf"];
const METAL: &[&str] = &["brushed", "polished", "forged", "cast", "tarnish", "rust", "verdigris", "mail"];

/// What lies on something else: it is that which burns.
const COATS: &[&str] = &["earth", "dirt", "moss", "matted", "snow", "sprayed", "wax"];

/// Of the fine tiles ([`crate::tex::grain`]) those of wood, of cloth and of metal, and those that are a coat on something: a bit for each by its number.
pub fn tiles() -> [u64; 4] {
    static T: std::sync::OnceLock<[u64; 4]> = std::sync::OnceLock::new();
    *T.get_or_init(|| [WOOD, CLOTH, METAL, COATS].map(|names| names.iter().filter_map(|n| crate::tex::grain::number(n)).fold(0, |a, n| a | 1 << n)))
}

/// By the number of the fine tile that lies there.
pub fn of_tile(n: u8) -> Stuff {
    let [wood, cloth, metal, _] = tiles();
    let has = |x: u64| x >> (n & 63) & 1 == 1;
    if has(wood) { Stuff::Wood } else if has(cloth) { Stuff::Cloth } else if has(metal) { Stuff::Metal } else { Stuff::Other }
}

/// By what a material is called, for one that has no tiles.
pub fn of_name(name: &str) -> Stuff {
    let low = name.to_lowercase();
    let has = |w: &[&str]| w.iter().any(|w| low.contains(w));
    if has(&["iron", "steel", "metal", "brass", "copper", "bronze", "gold", "silver"]) { Stuff::Metal }
    else if has(&["wood", "log", "bark", "oak", "pine", "plank", "stick", "branch", "twig", "timber", "handle", "firewood", "beam", "endgrain"]) { Stuff::Wood }
    else if has(&["rag", "cloth", "linen", "canvas", "rope", "wrap", "wool", "cotton", "fabric", "leather", "straw", "leaves"]) { Stuff::Cloth }
    else { Stuff::Other }
}

/// One fire, as what stands in it sees it.
#[derive(Debug, Clone, PartialEq)]
pub struct Char {
    pub foot: V3,
    /// How wide the fire is on its foot, half of it, and how high, in metres.
    pub round: f32,
    pub high: f32,
    /// How large a block of char is, in metres.
    pub block: f32,
    pub seed: u32,
    /// How far through its loop it is times how often the embers in it breathe: 0 to 1.
    pub breath: f32,
    pub ramp: [V3; 3],
    /// What the light of its embers is times.
    pub by: f32,
}

/// What a fire makes of a place on a surface.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Made {
    pub color: V3,
    pub rough: f32,
    pub metal: f32,
    pub glow: V3,
    pub n: V3,
    /// What is left of its shine: soot swallows light.
    pub dull: f32,
}

fn mixed(at: [i32; 3], seed: u32) -> u32 {
    let h = (at[0] as u32).wrapping_mul(0x9e37_79b1) ^ (at[1] as u32).wrapping_mul(0x85eb_ca77) ^ (at[2] as u32).wrapping_mul(0xc2b2_ae3d) ^ seed;
    let h = (h ^ (h >> 15)).wrapping_mul(0x2c1b_3c6d);
    let h = (h ^ (h >> 12)).wrapping_mul(0x297a_2d39);
    h ^ (h >> 15)
}

/// Smooth, about -1 to 1.
fn cloud(p: V3, seed: u32) -> f32 {
    let i = p.map(f32::floor);
    let f: V3 = std::array::from_fn(|k| p[k] - i[k]);
    let w = f.map(|t| t * t * (3. - 2. * t));
    let i = i.map(|x| x as i32);
    let v = |x: i32, y: i32, z: i32| (mixed([i[0] + x, i[1] + y, i[2] + z], seed) >> 8) as f32 / 8_388_608. - 1.;
    let row = |y: i32, z: i32| { let a = v(0, y, z); a + (v(1, y, z) - a) * w[0] };
    let face = |z: i32| { let a = row(0, z); a + (row(1, z) - a) * w[1] };
    let a = face(0);
    a + (face(1) - a) * w[2]
}

/// Blocks: how far off the wall to the next one is, in their size, and a number of this one's own.
fn blocks(p: V3, seed: u32) -> (f32, f32) {
    let i = p.map(f32::floor);
    let f: V3 = std::array::from_fn(|k| p[k] - i[k]);
    let i = i.map(|x| x as i32);
    let (mut a, mut b, mut pa, mut pb, mut own) = (9f32, 9f32, [0f32; 3], [0f32; 3], 0f32);
    for k in 0..27 {
        let o = [k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1];
        let h = mixed([i[0] + o[0], i[1] + o[1], i[2] + o[2]], seed);
        let q: V3 = std::array::from_fn(|j| o[j] as f32 + 0.12 + 0.76 * (h >> (10 * j) & 1023) as f32 / 1023. - f[j]);
        let d = dot(q, q);
        if d < a { (b, pb, a, pa, own) = (a, pa, d, q, (h >> 22) as f32 / 1023.) } else if d < b { (b, pb) = (d, q) }
    }
    ((b - a) * 0.5 / len(sub(pb, pa)).max(1e-4), own)
}

/// Char at a place, measured in blocks: how high it stands, how near a crack is, and the block's own number.
fn cracked(p: V3, seed: u32) -> (f32, f32, f32) {
    // Pushed about, so that no crack is a ruled line.
    let bent = [cloud([p[0] * 1.9, p[1] * 1.9, p[2] * 1.9], seed ^ 1), cloud([p[1] * 1.9, p[2] * 1.9, p[0] * 1.9], seed ^ 2), cloud([p[2] * 1.9, p[0] * 1.9, p[1] * 1.9], seed ^ 3)];
    let q = add(p, mul(bent, 0.17));
    let (wall, own) = blocks(q, seed);
    let (small, _) = blocks(mul(q, 2.7), seed ^ 5);
    let fine = cloud(mul(p, 9.), seed ^ 7);
    (0.17 * step(0., 0.13, wall) + 0.045 * step(0., 0.16, small) + 0.014 * fine + 0.07 * own, wall, own)
}

impl Char {
    /// What it makes of a place `at` that faces `n`, of such a stuff; none where it does nothing. `whole`: only its colour on
    /// the whole matters.
    #[allow(clippy::too_many_arguments)]
    pub fn on(&self, at: V3, n: V3, of: Stuff, color: V3, rough: f32, metal: f32, whole: bool) -> Option<Made> {
        let q = sub(at, self.foot);
        let (r, h) = (self.round, self.high);
        if q[2] < -1.2 * r || q[2] > 1.3 * h || q[0] * q[0] + q[1] * q[1] > 6.3 * r * r { return None }
        let rho = q[0].hypot(q[1]) / r;
        let uneven = cloud(mul(q, 3.1 / r), self.seed ^ 11);
        // How far what it is made of has burnt there, and how hot it is just now.
        let faces = dot(n, unit(sub([0., 0., 0.3 * h], q)));
        let z = q[2] / h;
        let burnt = step(-0.75 * r, 0.05 * r, q[2] + 0.2 * r * uneven) * (1. - step(0.6, 1.05, z + 0.12 * uneven)) * (1. - step(0.8, 1.5, rho + 0.2 * uneven));
        let near = 1. - step(0.3, 0.8, rho);
        let side = near + (1. - near) * (0.12 + 0.88 * step(-0.3, 0.5, faces));
        let hot = step(-0.1 * r, 0.45 * r, q[2]) * (1. - step(0.12, 0.62, z + 0.1 * uneven)) * (1. - step(0.35, 1.2, rho)) * side;
        if of == Stuff::Other || of == Stuff::Metal {
            let soot = (1. - step(0.9, 2.4, rho + 0.35 * uneven)) * step(-1.1 * r, 0., q[2]) * (1. - step(0.7, 1.25, z)) * (0.3 + 0.7 * step(-0.35, 0.5, faces));
            if soot <= 0.004 { return None }
            let k = 1. - 0.82 * soot;
            return Some(Made { color: mul(color, k), rough: rough + (0.88 - rough).max(0.) * soot * 0.8, metal: metal * (1. - 0.75 * soot), glow: [0.; 3], n, dull: 1. - 0.6 * soot });
        }
        if burnt <= 0.004 { return None }
        // It goes brown before it goes black.
        let brown = step(0., 0.45, burnt);
        let brown = |c: V3| -> V3 { std::array::from_fn(|k| c[k] * (1. + ([0.30, 0.20, 0.14][k] - 1.) * brown)) };
        if whole {
            let c = step(0.3, 0.6, burnt);
            return Some(Made { color: brown(color).map(|x| x + (0.022 - x) * c), rough: rough + (0.75 - rough) * c, metal, glow: [0.; 3], n, dull: 1. - 0.75 * c });
        }
        let p = mul(q, 1. / self.block);
        let (color, up) = (brown(color), n[2]);
        let puff = cloud(mul(p, 0.55), self.seed ^ 13) + 0.5 * cloud(mul(p, 1.7), self.seed ^ 17);
        let breath = 0.8 + 0.2 * (std::f32::consts::TAU * (self.breath + 0.5 * puff)).sin();
        if of == Stuff::Cloth {
            let c = step(0.12, 0.4, burnt + 0.12 * puff);
            // Embers creep over it in thin lines; behind them it is ash.
            let f = cloud(mul(p, 0.9), self.seed ^ 19) + 0.5 * cloud(mul(p, 2.3), self.seed ^ 23) + 0.25 * cloud(mul(p, 5.9), self.seed ^ 29);
            let line = 1. - step(0.02, 0.10, f.abs());
            let hot = hot.max(0.8 * side * step(-0.8 * r, 0.1 * r, q[2]) * (1. - step(0.12, 0.62, z)));
            let ash = step(0.08, 0.3, f) * step(0.2, 0.75, hot + 0.25 * puff) * (0.35 + 0.65 * step(-0.2, 0.6, up));
            let deep = line * step(0.25, 0.7, hot + 0.2 * puff) * breath;
            let to = 0.009 + 0.14 * ash;
            let glow = mul(heat(&self.ramp, 0.2 + 0.42 * deep), 1.5 * deep * c * self.by);
            return Some(Made { color: std::array::from_fn(|k| color[k] + (to * [1., 0.97, 0.93][k] - color[k]) * c), rough: rough + (0.86 - rough) * c, metal, glow, n, dull: 1. - 0.8 * c });
        }
        let (high, wall, own) = cracked(p, self.seed);
        // It ends unevenly, and block by block a little: no line goes round a log there, and no block lies on whole wood.
        let c = step(0.1, 0.62, burnt + 0.14 * (own - 0.5) + 0.12 * puff);
        let wide = 0.025 + 0.045 * (0.5 + 0.5 * puff).clamp(0., 1.);
        let crack = 1. - step(0.25 * wide, wide, wall);
        let deep = crack * step(0.27, 0.9, 0.85 * hot + 0.42 * puff + 0.12 * (own - 0.5)) * breath;
        // What is next to it is red with it, and hardly more.
        let round = (-wall / 0.09).exp() * step(0.55, 1., hot + 0.2 * puff) * 0.22;
        let g = deep.max(round);
        let glow = mul(heat(&self.ramp, 0.16 + 0.5 * g), 2.4 * g * g.sqrt() * c * self.by);
        // Ash lies on what looks up, and rims the blocks that burn.
        let top = step(0.3, 1., up + 0.4 * puff) * step(0.1, 0.6, burnt);
        let rim = (1. - step(0.05, 0.17, wall)) * step(0.35, 0.8, hot);
        let ash = (0.75 * top * step(-0.35, 0.5, puff + 0.5 * cloud(mul(p, 6.), self.seed ^ 31)) + 0.25 * rim).min(0.9) * (1. - crack);
        let black = (0.006 + 0.012 * own) * (1. - 0.75 * crack);
        let to: V3 = std::array::from_fn(|k| (black + (0.13 - black) * ash) * [1., 0.98, 0.96][k]);
        // Char has the dull silk of coal, one block more than the next.
        let sheen = 0.6 + 0.26 * own;
        let shines = sheen + (0.92 - sheen) * ash.max(crack);
        // How it leans, from how high it stands beside the place.
        const E: f32 = 0.045;
        let u = unit(cross(if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }, n));
        let v = cross(n, u);
        let lean = [u, v].map(|w| (cracked(add(p, mul(w, E)), self.seed).0 - high) / E * c);
        let n = unit(sub(n, add(mul(u, lean[0]), mul(v, lean[1]))));
        Some(Made { color: std::array::from_fn(|k| color[k] + (to[k] - color[k]) * c), rough: rough + (shines - rough) * c, metal: metal * (1. - c), glow, n, dull: 1. - 0.75 * c })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn fire() -> Char {
        Char { foot: [0.; 3], round: 0.3, high: 0.9, block: 0.022, seed: 5, breath: 0.2, ramp: super::super::flame::TORN, by: 1. }
    }

    /// The mean colour, the mean glow and how much of it glows at all of a log that leans in the fire, over its hot or its far side.
    fn over(of: Stuff, facing: f32, x: f32) -> (f32, f32, f32) {
        let c = fire();
        let (mut color, mut glow, mut some) = (0., 0., 0.);
        for i in 0..60 {
            for j in 0..60 {
                let at = [x, (i as f32 - 30.) * 0.002, 0.05 + j as f32 * 0.002];
                let m = c.on(at, [-facing, 0., 0.], of, [0.3, 0.2, 0.1], 0.7, 0., false).unwrap_or(Made { color: [0.3, 0.2, 0.1], rough: 0.7, metal: 0., glow: [0.; 3], n: [1., 0., 0.], dull: 1. });
                color += m.color[0] / 3600.;
                glow += m.glow[0] / 3600.;
                some += f32::from(m.glow[0] > 0.15) / 3600.;
            }
        }
        (color, glow, some)
    }

    #[test]
    fn burnt_wood_is_black_and_glows_only_in_its_cracks_and_on_the_hot_side() {
        let (color, glow, some) = over(Stuff::Wood, 1., 0.2);
        assert!(color < 0.09, "it is char, not wood: {color}");
        assert!(glow > 0.01 && some > 0.02 && some < 0.3, "only the cracks glow: {glow}, {some} of it");
        let far = over(Stuff::Wood, -1., 0.3);
        assert!(far.1 < 0.35 * glow, "its far side is dark: {} for {glow}", far.1);
        // Beyond the fire it is wood.
        assert!(over(Stuff::Wood, 1., 0.6).0 > 0.29);
    }

    #[test]
    fn iron_and_stone_are_sooted_and_never_glow() {
        for of in [Stuff::Metal, Stuff::Other] {
            let (color, glow, _) = over(of, 1., 0.25);
            assert!(glow == 0. && color < 0.2 && color > 0.03, "{of:?}: {color} {glow}");
        }
        assert!(of_name("Iron") == Stuff::Metal && of_name("Rag") == Stuff::Cloth && of_name("Log") == Stuff::Wood && of_name("Stone") == Stuff::Other);
        assert!(of_tile(crate::tex::grain::number("bark").unwrap()) == Stuff::Wood && of_tile(crate::tex::grain::number("forged").unwrap()) == Stuff::Metal && of_tile(0) == Stuff::Other);
    }

    #[test]
    fn its_blocks_are_as_long_as_they_are_wide() {
        // Along each way the cracks are met as often: nothing is drawn out.
        let met = |w: V3| (0..40_000).filter(|i| { let t = *i as f32 * 0.02; let at = |t: f32| cracked(add([0.3, 7.7, 3.1], mul(w, t)), 5).1 < 0.06; at(t) != at(t + 0.02) }).count() as f32;
        let all = [met([1., 0., 0.]), met([0., 1., 0.]), met([0., 0., 1.]), met(unit([1., 0.4, 1.]))];
        let (lo, hi) = all.iter().fold((f32::MAX, 0f32), |a, x| (a.0.min(*x), a.1.max(*x)));
        assert!(hi < lo * 1.15, "{all:?}");
    }
}
