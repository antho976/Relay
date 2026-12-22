//! Where a model's light does not reach: made once for a mesh, whichever side it is seen from.

use crate::mesh::Mesh;
use crate::draw::rows;
use crate::{self as solid, cross, dot, share, sub, unit, V3};

/// Towards the light: above, to the right and in front.
pub const LIGHT: V3 = [0.4155, 0.7616, 0.4974];
const SIDE: usize = 768;
const FLOOR: usize = 96;
/// How far the floor's map goes beyond the model, as a share of its reach.
const SPREAD: f32 = 1.5;

pub struct Shadows {
    /// How near the light the first thing is, for each place across it.
    near: Vec<u16>,
    across: V3,
    up: V3,
    middle: V3,
    reach: f32,
    floor: Vec<u8>,
    /// The places of the floor's map that are dark at all: left, top, right and bottom.
    dark: [f32; 4],
}

/// A row of a picture as it crosses the floor's map.
pub struct Crossed {
    start: [f32; 2],
    step: [f32; 2],
}

impl Shadows {
    pub fn new(mesh: &Mesh) -> Shadows {
        let across = unit(cross([0., 1., 0.], LIGHT));
        let mut made = Shadows { near: vec![0; SIDE * SIDE], across, up: cross(LIGHT, across), middle: mesh.middle, reach: mesh.reach * 1.02, floor: Vec::new(), dark: [0.; 4] };
        let seen: Vec<V3> = mesh.at.iter().map(|p| made.lit(*p)).collect();
        lay(mesh, &seen, &mut made.near, SIDE, |places, near, across| {
            // Straight to 16 bits, which stops at 0 and 65535: through 32, a place behind the light
            // wrapped round to one right by it.
            places.iter_mut().enumerate().for_each(|(i, had)| *had = (*had).max((near + i as i32 as f32 * across) as u16));
        });
        made.floor = floor(mesh);
        let dark = |along: usize, across: usize| {
            let some = |line: &usize| (0..FLOOR).any(|i| made.floor[line * along + i * across] > 0);
            let (first, last) = ((0..FLOOR).find(some), (0..FLOOR).rev().find(some));
            (first.map_or(0., |n| n as f32 - 1.).max(0.), last.map_or(0., |n| n as f32 + 1.).min((FLOOR - 1) as f32))
        };
        let ((left, right), (top, foot)) = (dark(1, FLOOR), dark(FLOOR, 1));
        made.dark = [left, top, right, foot];
        made
    }

    pub fn bytes(&self) -> usize {
        self.near.len() * 2 + self.floor.len()
    }

    /// A point as the light sees it: across its map, and how near.
    fn lit(&self, p: V3) -> V3 {
        let by = sub(p, self.middle);
        let on = |way: V3| dot(by, way) / self.reach * 0.5 + 0.5;
        [on(self.across) * SIDE as f32, on(self.up) * SIDE as f32, on(LIGHT) * 65000.]
    }

    /// How much of the light reaches a point, 0 to 1. `slope`: how far its face is turned from it.
    pub fn light(&self, p: V3, slope: f32) -> f32 {
        let [x, y, near] = self.lit(p);
        let near = near + 260. + 700. * (1. - slope);
        let (x, y) = (x - 1., y - 1.);
        let (left, top) = (solid::floor(x), solid::floor(y));
        let (fx, fy) = (x - left as f32, y - top as f32);
        let mut light = 0.;
        // Nine places, the outer ones by how far the point is towards them: an edge as soft as
        // the map is coarse, with no steps in it.
        for (row, wy) in [1. - fy, 1., fy].into_iter().enumerate() {
            for (col, wx) in [1. - fx, 1., fx].into_iter().enumerate() {
                // A place before the map's first is, unsigned, past its last.
                let (x, y) = (left.wrapping_add(col as i32) as usize, top.wrapping_add(row as i32) as usize);
                let lit = x >= SIDE || y >= SIDE || f32::from(self.near[y * SIDE + x]) <= near;
                light += if lit { wx * wy } else { 0. };
            }
        }
        light / 4.
    }

    /// A row of pixels across the floor, from what its first shows and what each is past the one
    /// before, both in the model's units: the pixels that show any of the shadow, and the row in
    /// places of the shadow's map.
    pub fn across(&self, first: [f32; 2], step: [f32; 2], count: usize) -> Option<(usize, usize, Crossed)> {
        let by = 0.5 * FLOOR as f32 / (self.reach * SPREAD);
        let start = [(first[0] - self.middle[0]) * by, (first[1] - self.middle[2]) * by].map(|n| n + 0.5 * FLOOR as f32 - 0.5);
        let step = step.map(|n| n * by);
        let (mut from, mut until) = (0f32, count as f32);
        for k in 0..2 {
            let [low, high] = [self.dark[k], self.dark[k + 2]].map(|edge| (edge - start[k]) / step[k]);
            if step[k] == 0. {
                if start[k] <= self.dark[k] || start[k] >= self.dark[k + 2] {
                    return None;
                }
            } else {
                (from, until) = (from.max(low.min(high)), until.min(low.max(high)));
            }
        }
        let (from, until) = (solid::ceil(from) as usize, solid::ceil(until).max(0) as usize);
        (from < until).then_some((from, until, Crossed { start, step }))
    }

    /// How dark the floor is at a pixel of a row across it, 0 to 1.
    pub fn floor(&self, row: &Crossed, at: usize) -> f32 {
        let [x, z] = [0, 1].map(|k| (row.start[k] + row.step[k] * at as f32).clamp(0., (FLOOR - 1) as f32 - 0.01));
        let (left, top) = (x as usize, z as usize);
        let (fx, fz) = (x - left as f32, z - top as f32);
        let cell = |x: usize, z: usize| f32::from(self.floor[z * FLOOR + x]);
        ((cell(left, top) * (1. - fx) + cell(left + 1, top) * fx) * (1. - fz) + (cell(left, top + 1) * (1. - fx) + cell(left + 1, top + 1) * fx) * fz) / 255.
    }
}

/// What stands over the floor, darker the nearer it is to it, blurred.
fn floor(mesh: &Mesh) -> Vec<u8> {
    let low = mesh.bounds().0[1];
    let reach = mesh.reach * 1.02 * SPREAD;
    let seen: Vec<V3> = mesh.at.iter().map(|p| {
        let on = |n: f32, middle: f32| ((n - middle) / reach * 0.5 + 0.5) * FLOOR as f32;
        [on(p[0], mesh.middle[0]), on(p[2], mesh.middle[2]), (1. - (p[1] - low) / (mesh.reach * 0.9)) * 255.]
    }).collect();
    let mut dark = vec![0f32; FLOOR * FLOOR];
    lay(mesh, &seen, &mut dark, FLOOR, |places, near, across| places.iter_mut().enumerate().for_each(|(i, had)| *had = had.max(near + i as i32 as f32 * across)));
    // Three passes of a box either way: near enough a soft round one.
    let wide = 3isize;
    for _ in 0..3 {
        for (step, row) in [(1, FLOOR), (FLOOR, 1)] {
            let had = dark.clone();
            for line in 0..FLOOR {
                for i in 0..FLOOR as isize {
                    let sum: f32 = (-wide..=wide).filter(|by| (0..FLOOR as isize).contains(&(i + by))).map(|by| had[line * row + (i + by) as usize * step]).sum();
                    dark[line * row + i as usize * step] = sum / (2 * wide + 1) as f32;
                }
            }
        }
    }
    dark.into_iter().map(|n| n as u8).collect()
}

/// Lays every triangle of `mesh`, its corners where `seen` puts them, on a square map: `each`
/// is given a row's places and the third number at its first and from one to the next. The map is
/// done in strips, several at a time.
fn lay<T: Send>(mesh: &Mesh, seen: &[V3], map: &mut [T], side: usize, each: impl Fn(&mut [T], f32, f32) + Sync) {
    let high = side.div_ceil(8);
    share(map.chunks_mut(high * side).enumerate().collect(), || (), |_, (at, strip)| {
        let (first, count) = (at * high, strip.len() / side);
        let (low, foot) = (first as f32, (first + count) as f32);
        for corners in &mesh.made.corners {
            let corners = corners.map(|i| seen[i as usize]);
            let [a, b, c] = corners.map(|p| p[1]);
            if a.max(b).max(c) > low && a.min(b).min(c) < foot {
                rows(corners, side, first as i32, count, |row, start, end, near, across| each(&mut strip[row * side + start..row * side + end], near, across));
            }
        }
    });
}
