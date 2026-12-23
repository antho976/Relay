//! The studio a model stands in: soft boxes round it in a grey room, held as what they throw on a
//! rough surface and as what a smooth one mirrors.
//!
//! The big one, the key, is held apart from the rest: what stands in its way shades it, on
//! the surface and in its reflection.

use crate::{add, cross, dot, mul, share, unit, V3};
use std::sync::OnceLock;

/// The middle of the key light, with the studio unturned: up, to the left and in front.
const KEY: V3 = [-0.52, 0.66, 0.54];
/// How far it reaches to each side of that, as tangents.
const KEY_ACROSS: f32 = 0.52;
const KEY_UP: f32 = 0.36;
const KEY_GLOW: f32 = 9.6;
/// How much of the light a rough surface is shown to take, so that a white one that faces the
/// key is just white. What is mirrored keeps all of it: a lamp in polished gold is past white.
const EXPOSED: f32 = 0.45;
/// The mirrored studio, a square folded out of a ball: places a side, and one more all round.
const SIDE: usize = 96;
const WIDE: usize = SIDE + 2;
/// How rough what each copy is mirrored in is.
const ROUGH: [f32; 6] = [0.03, 0.14, 0.28, 0.46, 0.7, 1.];

pub(super) struct Studio {
    /// The room without the key light on a surface that faces each way: nine numbers a colour.
    around: [V3; 9],
    /// The key light's way and what it gives a surface that faces it.
    pub key: V3,
    pub key_light: V3,
    /// A copy for each of [`ROUGH`]: the room's colour, a nothing, the key's colour, a nothing.
    mirrored: Vec<[f32; 8]>,
}

/// A soft box: 1 inside, falling to 0 across its edge.
fn boxed(way: V3, middle: V3, across: f32, up: f32, soft: f32) -> f32 {
    let middle = unit(middle);
    let side = unit(cross([0., 1., 0.], middle));
    let over = cross(middle, side);
    let ahead = dot(way, middle);
    if ahead <= 0.05 {
        return 0.;
    }
    let edge = |at: f32, reach: f32| smooth((reach + soft - (at / ahead).abs()) / soft);
    edge(dot(way, side), across) * edge(dot(way, over), up)
}

pub(super) fn smooth(n: f32) -> f32 {
    let n = n.clamp(0., 1.);
    n * n * (3. - 2. * n)
}

fn key(way: V3) -> V3 {
    // A little brighter in its middle, as a lamp behind a cloth is.
    let lit = boxed(way, KEY, KEY_ACROSS, KEY_UP, 0.07);
    if lit == 0. {
        return [0.; 3];
    }
    let middle = dot(way, unit(KEY)).max(0.).powi(12);
    mul([1., 0.965, 0.91], lit * KEY_GLOW * (0.72 + 0.4 * middle))
}

fn room(way: V3) -> V3 {
    let up = way[1];
    // A grey room: light above, dark at the walls' foot, a floor that throws a little back.
    let wall = if up > 0. { 0.10 + 0.30 * smooth(up * 1.1) } else { 0.10 + 0.07 * smooth(-up * 1.6) };
    let mut out = mul(if up > 0. { [0.96, 0.98, 1.04] } else { [1.05, 1., 0.95] }, wall);
    let mut lamp = |middle: V3, across: f32, high: f32, soft: f32, glow: f32, color: V3| {
        out = add(out, mul(color, glow * boxed(way, middle, across, high, soft)));
    };
    // The fill at the right, the two strips behind that draw the edges, and one overhead.
    lamp([0.86, 0.22, 0.46], 0.42, 0.75, 0.22, 0.85, [0.90, 0.96, 1.08]);
    lamp([0.80, 0.30, -0.62], 0.16, 1.05, 0.07, 7.0, [0.93, 0.97, 1.06]);
    lamp([-0.84, 0.24, -0.50], 0.12, 1.0, 0.07, 5.4, [1.04, 1., 0.95]);
    lamp([0.10, 1., -0.12], 0.62, 0.20, 0.12, 2.3, [1., 1., 1.]);
    lamp([0.05, 0.05, 1.], 0.20, 0.85, 0.3, 0.55, [1., 1., 1.]);
    out
}

/// The way a place of the folded-out ball looks: `0..1` both ways, past it over the fold.
fn way_of(u: f32, v: f32) -> V3 {
    let (mut u, mut v) = (u, v);
    // Over an edge is the same edge the other way round.
    if !(0. ..=1.).contains(&u) {
        (u, v) = (if u < 0. { -u } else { 2. - u }, 1. - v);
    }
    if !(0. ..=1.).contains(&v) {
        (u, v) = (1. - u, if v < 0. { -v } else { 2. - v });
    }
    let (x, z) = (u * 2. - 1., v * 2. - 1.);
    let y = 1. - x.abs() - z.abs();
    if y >= 0. {
        return unit([x, y, z]);
    }
    let fold = |a: f32, b: f32| (1. - b.abs()) * if a < 0. { -1. } else { 1. };
    unit([fold(x, z), y, fold(z, x)])
}

/// Points spread evenly over a square, the same ones each time.
pub(super) fn spread(i: usize) -> [f32; 2] {
    // The two-dimensional golden ratio.
    let i = i as f64;
    [((0.5 + i * 0.754_877_666_246_692_7) % 1.) as f32, ((0.5 + i * 0.569_840_290_998_053_2) % 1.) as f32]
}

/// Two ways across `n`.
pub(super) fn beside(n: V3) -> (V3, V3) {
    let side = unit(cross(if n[1].abs() < 0.95 { [0., 1., 0.] } else { [1., 0., 0.] }, n));
    (side, cross(n, side))
}

impl Studio {
    /// Made once, when the first model is shown.
    pub fn get() -> &'static Studio {
        static MADE: OnceLock<Studio> = OnceLock::new();
        MADE.get_or_init(Studio::new)
    }

    fn new() -> Studio {
        // What falls on a surface that faces each way, from the whole ball.
        const RINGS: usize = 96;
        let (mut around, mut light, mut toward) = ([[0f32; 3]; 9], [0f32; 3], [0f32; 3]);
        for i in 0..RINGS * RINGS * 2 {
            let up = 1. - 2. * ((i / (RINGS * 2)) as f32 + 0.5) / RINGS as f32;
            let turn = ((i % (RINGS * 2)) as f32 + 0.5) / (RINGS * 2) as f32 * std::f32::consts::TAU;
            let flat = (1. - up * up).sqrt();
            let way = [flat * turn.cos(), up, flat * turn.sin()];
            let share = 4. * std::f32::consts::PI / (RINGS * RINGS * 2) as f32;
            let (rest, lamp) = (room(way), key(way));
            for (held, by) in around.iter_mut().zip(waves(way)) {
                *held = add(*held, mul(rest, by * share));
            }
            light = add(light, mul(lamp, share));
            toward = add(toward, mul(way, lamp[1] * share));
        }
        // How much of each wave a surface that takes light from half the ball still sees, over pi.
        for (i, held) in around.iter_mut().enumerate() {
            *held = mul(*held, EXPOSED * [1., 2. / 3., 0.25][match i { 0 => 0, 1..4 => 1, _ => 2 }]);
        }
        let mut mirrored = vec![[0f32; 8]; WIDE * WIDE * ROUGH.len()];
        share(mirrored.chunks_mut(WIDE).enumerate().collect(), || (), |_, (row, places)| {
            let rough = ROUGH[row / WIDE];
            let v = ((row % WIDE) as f32 - 0.5) / SIDE as f32;
            for (x, place) in places.iter_mut().enumerate() {
                *place = blurred(way_of((x as f32 - 0.5) / SIDE as f32, v), rough);
            }
        });
        Studio { around, key: unit(toward), key_light: mul(light, EXPOSED / std::f32::consts::PI), mirrored }
    }

    /// What the room throws on a surface that faces `n`, for each bit of it that is white.
    #[inline(always)]
    pub fn thrown(&self, n: V3) -> V3 {
        let by = waves(n);
        let mut out = [0f32; 3];
        for (held, by) in self.around.iter().zip(by) {
            for k in 0..3 {
                out[k] += held[k] * by;
            }
        }
        out.map(|n| n.max(0.01))
    }

    /// What a surface as rough as `rough` mirrors, looking `way`: the room, and the key light.
    #[inline(always)]
    pub fn mirrored(&self, way: V3, rough: f32) -> (V3, V3) {
        let long = 1. / (way[0].abs() + way[1].abs() + way[2].abs()).max(1e-9);
        let (mut x, mut z) = (way[0] * long, way[2] * long);
        if way[1] < 0. {
            (x, z) = ((1. - z.abs()).copysign(x), (1. - x.abs()).copysign(z));
        }
        let place = |n: f32| ((n * 0.5 + 0.5) * SIDE as f32 + 0.5).clamp(0., (SIDE + 1) as f32 - 0.001);
        let (u, v) = (place(x), place(z));
        let (left, top) = (u as usize, v as usize);
        let (fx, fy) = (u - left as f32, v - top as f32);
        let mut level = 0;
        while level + 2 < ROUGH.len() && rough > ROUGH[level + 1] {
            level += 1;
        }
        let by = ((rough - ROUGH[level]) / (ROUGH[level + 1] - ROUGH[level])).clamp(0., 1.);
        let mut out = [0f32; 8];
        for (level, by) in [(level, 1. - by), (level + 1, by)] {
            let at = level * WIDE * WIDE + top * WIDE + left;
            let (upper, lower) = (&self.mirrored[at..at + 2], &self.mirrored[at + WIDE..at + WIDE + 2]);
            let four = [(1. - fx) * (1. - fy) * by, fx * (1. - fy) * by, (1. - fx) * fy * by, fx * fy * by];
            for k in 0..8 {
                out[k] += upper[0][k] * four[0] + upper[1][k] * four[1] + lower[0][k] * four[2] + lower[1][k] * four[3];
            }
        }
        ([out[0], out[1], out[2]], [out[4], out[5], out[6]])
    }
}

/// The nine waves light round a ball is told by.
#[inline(always)]
fn waves([x, y, z]: V3) -> [f32; 9] {
    [0.282_095, 0.488_603 * y, 0.488_603 * z, 0.488_603 * x, 1.092_548 * x * y, 1.092_548 * y * z, 0.315_392 * (3. * z * z - 1.), 1.092_548 * x * z, 0.546_274 * (x * x - y * y)]
}

/// The studio seen in a surface so rough that faces the way it is seen from.
fn blurred(way: V3, rough: f32) -> [f32; 8] {
    let a = (rough * rough).max(1e-4);
    let many = if rough < 0.1 { 24 } else { 160 };
    let (side, over) = beside(way);
    let (mut out, mut sum) = ([0f32; 8], 0.);
    for i in 0..many {
        let [one, two] = spread(i);
        let turn = two * std::f32::consts::TAU;
        let up = ((1. - one) / (1. + (a * a - 1.) * one)).sqrt();
        let flat = (1. - up * up).max(0.).sqrt();
        let half = add(add(mul(side, flat * turn.cos()), mul(over, flat * turn.sin())), mul(way, up));
        let to = crate::sub(mul(half, 2. * dot(way, half)), way);
        let faces = dot(way, to);
        if faces > 0. {
            let (room, key) = (room(to), key(to));
            for k in 0..3 {
                out[k] += room[k] * faces;
                out[k + 4] += key[k] * faces;
            }
            sum += faces;
        }
    }
    out.map(|n| n / sum.max(1e-6))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_folded_ball_comes_back_to_the_way_it_was_asked() {
        let studio = Studio::get();
        for i in 0..200 {
            let [a, b] = spread(i);
            let up = 1. - 2. * a;
            let flat = (1. - up * up).sqrt();
            let way = [flat * (b * std::f32::consts::TAU).cos(), up, flat * (b * std::f32::consts::TAU).sin()];
            // What a nearly smooth surface mirrors is what stands that way, save at the edge of a lamp.
            let ((room_seen, _), there) = (studio.mirrored(way, 0.03), room(way));
            let near = |k: usize| { let mut to = way; to[k % 3] += if k < 3 { 0.05 } else { -0.05 }; (room(unit(to))[1] - there[1]).abs() < 0.03 };
            if (0..6).all(near) {
                assert!((room_seen[1] / there[1] - 1.).abs() < 0.2, "{way:?}: {room_seen:?} for {there:?}");
            }
        }
    }

    #[test]
    fn a_white_wall_in_the_light_is_near_white_and_one_in_the_dark_is_not_black() {
        let studio = Studio::get();
        let lit = studio.thrown(studio.key)[1] + studio.key_light[1];
        assert!((1.0..1.4).contains(&lit), "{lit}");
        for n in [[0., -1., 0.], [0., 0., -1.], [1., 0., 0.], [-1., 0., 0.], [0., 1., 0.]] {
            assert!((0.04..0.8).contains(&studio.thrown(n)[1]), "{n:?} {:?}", studio.thrown(n));
        }
    }
}
