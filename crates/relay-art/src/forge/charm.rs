//! Small things that hang: a tassel under its bead, a medallion with a crescent below it and chains with stars at their ends.
//! Each hangs from its origin, down z, its face to -y.

use super::horned::{gem, Blade};
use super::loft::{Edge, Skin};
use relay_mesh::math::{add, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Charm {
    pub kind: String,
    /// All of a tassel; across a medallion.
    pub size: f64,
    /// How many chains hang under a medallion, and how long the longest is.
    pub chains: u32,
    pub drop: f64,
    pub crescent: bool,
    pub gem: String,
    pub fine: f64,
}

pub const KINDS: [&str; 2] = ["tassel", "medallion"];

/// What is drawn with x right, y up and z out, as it hangs.
fn hung(at: V3) -> impl Fn(V3) -> V3 { move |p| add(at, [p[0], -p[2], p[1]]) }

fn ball(to: &mut Skin, at: V3, r: f32, n: usize) {
    let prof: Vec<[f32; 2]> = (0..=n / 2).map(|i| { let (s, c) = (i as f32 / (n / 2) as f32 * PI).sin_cos(); [s * r, -c * r] }).collect();
    to.turned(at, [0., 0., 1.], [1., 0., 0.], &prof, n, 1., Edge::Smooth);
}

/// One link in the plane of `x` or across it, its middle at `at`.
fn link(to: &mut Skin, at: V3, r: f32, across: bool) {
    let line: Vec<V3> = (0..10).map(|i| { let (s, c) = (i as f32 / 10. * TAU).sin_cos(); let x = c * r * 0.7; add(at, if across { [0., x, s * r] } else { [x, 0., s * r] }) }).collect();
    let up = if across { [1., 0., 0.] } else { [0., 1., 0.] };
    let shape: Vec<[f32; 2]> = (0..5).map(|i| { let (s, c) = (i as f32 / 5. * TAU).sin_cos(); [c * r * 0.26, s * r * 0.26] }).collect();
    to.hoop(&line, up, &shape, Edge::Smooth);
}

/// A chain straight down from `at`, so long; where it ends.
fn chain(to: &mut Skin, at: V3, long: f32, r: f32) -> V3 {
    let step = r * 1.5;
    let n = ((long / step) as usize).max(1);
    for i in 0..n { link(to, add(at, [0., 0., -step * (i as f32 + 0.5)]), r, i % 2 == 1) }
    add(at, [0., 0., -step * n as f32])
}

impl Charm {
    pub fn mats(&self) -> &'static [&'static str] { match (self.kind.as_str(), self.gem.as_str()) { ("tassel", _) => &["Thread", "Bead"], (_, "none") => &["Metal"], _ => &["Metal", "Gem"] } }

    pub fn parts(&self) -> [Skin; 2] {
        let mut out: [Skin; 2] = Default::default();
        let (l, f) = (self.size as f32, self.fine as f32);
        if self.kind == "tassel" {
            // A cord, a bead, a bound head, and a skirt of threads that opens a little.
            let r = l * 0.095;
            let n = ((30. * f) as usize).max(16) / 2 * 2;
            out[0].bar(&[[0., 0., l * 0.02], [0., 0., -l * 0.1], [0., 0., -l * 0.3]], |_| l * 0.012, 6);
            ball(&mut out[1], [0., 0., -l * 0.1 - r * 0.9], r * 0.95, 14);
            let top = -l * 0.1 - r * 1.7;
            let long = l + top;
            let ring = |x: f32, k: f32, z: f32, deep: f32| -> Vec<V3> {
                (0..n).map(|i| {
                    let a = i as f32 / n as f32 * TAU;
                    // Threads: one stands out, the next lies back, and no two end alike.
                    let g = 1. - deep * (i % 2) as f32;
                    let q = r * k * g;
                    let z = z - if x > 0.99 { long * 0.025 * ((i * 7) % 5) as f32 / 4. } else { 0. };
                    [a.cos() * q, a.sin() * q, z]
                }).collect()
            };
            let mut rings = vec![ring(0., 0.05, top, 0.), ring(0., 0.62, top - r * 0.12, 0.05), ring(0., 0.86, top - r * 0.5, 0.08), ring(0., 0.8, top - r * 0.95, 0.1), ring(0., 0.62, top - r * 1.2, 0.1)];
            let from = top - r * 1.55;
            for i in 0..=8 { let x = i as f32 / 8.; rings.push(ring(x, 0.68 + 0.42 * x.powf(0.6), from - (from + l) * x, 0.16 + 0.12 * x)) }
            rings.push(ring(0., 0.12, -l + long * 0.05, 0.));
            rings.reverse();
            out[0].rings(&rings, true, false, Edge::Plain);
            // The thread that binds its neck.
            for i in 0..3 {
                let z = top - r * (1.13 + 0.138 * i as f32);
                let line: Vec<V3> = (0..16).map(|i| { let (s, c) = (i as f32 / 16. * TAU).sin_cos(); [c * r * 0.68, s * r * 0.68, z] }).collect();
                let shape: Vec<[f32; 2]> = (0..6).map(|i| { let (s, c) = (i as f32 / 6. * TAU).sin_cos(); [c * r * 0.075, s * r * 0.075] }).collect();
                out[1].hoop(&line, [0., 0., 1.], &shape, Edge::Smooth);
            }
            return out;
        }
        let r = l * 0.5;
        let wire = (l * 0.045).clamp(0.0012, 0.004);
        let [metal, stone] = &mut out;
        // From two short chains, side by side, to its rim.
        let hook = r * 0.42;
        for x in [-0.5f32, 0.5] { chain(metal, [x * r, 0., 0.], hook, wire); }
        let mid = [0., 0., -hook - r * 0.9];
        let to = hung(mid);
        let n = ((44. * f) as usize).max(24);
        let ring = |k: f32, z: f32| -> Vec<V3> { (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [c * r * k, s * r * k, z * r] }).collect() };
        let mut disc = Skin::default();
        disc.rings(&[ring(0.02, -0.06), ring(0.94, -0.05), ring(1., 0.), ring(0.99, 0.09), ring(0.93, 0.135), ring(0.86, 0.09), ring(0.83, 0.035), ring(0.62, 0.05), ring(0.6, 0.09), ring(0.56, 0.1), ring(0.52, 0.06), ring(0.02, 0.09)], true, true, Edge::Plain);
        // A star on it, of eight, and a stone in that or a boss.
        for i in 0..8 {
            let long = r as f64 * if i % 2 == 0 { 0.8 } else { 0.5 };
            Blade { turn: 45. * i as f64, wide: r as f64 * 0.24, high: r as f64 * 0.12, lift: [0., 0.], bend: 0., at: [0., 0., r as f64 * 0.05], fine: 0.7, ..Blade::new("spike", long) }.onto(&mut disc);
        }
        let mut own = Skin::default();
        if self.gem == "none" { disc.rings(&[ring(0.17, 0.05), ring(0.16, 0.16), ring(0.1, 0.22), ring(0.01, 0.24)], true, false, Edge::Smooth) } else { gem(&self.gem, r * 0.2, [0., 0., r * 0.12], &mut disc, &mut own, 0.9) }
        metal.add(&disc, &to);
        stone.add(&own, &to);
        let mut low = -r * 0.9;
        if self.crescent {
            // Its horns up on either side of the rim.
            let mut moon = Skin::default();
            let q = r as f64 * 1.24;
            let spine: Vec<[f64; 3]> = (0..=16).map(|i| { let a = (200. + 140. * i as f64 / 16.).to_radians(); [q * a.cos(), q * a.sin() * 1.02 - r as f64 * 0.2, 0.] }).collect();
            Blade { wide: r as f64 * 0.42, high: r as f64 * 0.12, spine, ..Blade::new("crescent", r as f64 * 3.) }.onto(&mut moon);
            metal.add(&moon, &to);
            low = -r * 1.62;
        }
        for i in 0..self.chains {
            let x = if self.chains > 1 { i as f32 / (self.chains - 1) as f32 * 2. - 1. } else { 0. };
            let from = add(mid, [x * r * 0.62, 0., low + if self.crescent { r * 0.34 * x * x } else { -r * 0.02 + r * 0.24 * x * x }]);
            // The middle one hangs the lowest.
            let end = chain(metal, from, self.drop as f32 * (1. - 0.38 * x.abs()), wire * 0.8);
            let size = l as f64 * 0.15;
            let mut star = Skin::default();
            for k in 0..4 {
                Blade { turn: 90. * k as f64, wide: size * 0.42, high: size * 0.2, lift: [0., 0.], at: [0., 0., 0.], bend: 0., fine: 0.6, ..Blade::new("spike", size * if k == 2 { 1.7 } else { 1. }) }.onto(&mut star);
            }
            metal.add(&star, hung(add(end, [0., 0., -size as f32 * 0.9])));
        }
        out
    }
}
