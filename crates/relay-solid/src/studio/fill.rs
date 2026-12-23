//! Triangles into places: which one is nearest at each of the four samples of a pixel, and the
//! same seen from a light, where only how near matters.

use crate::V3;

/// A tile is worked on by one thread at a time, whole.
pub(super) const WIDE: usize = 64;
pub(super) const HIGH: usize = 32;
/// A pixel's parts, as triangles' corners are kept.
pub(super) const PART: i32 = 256;
/// Where in a pixel its four samples are: no two in one row or column.
pub(super) const SAMPLES: [[i32; 2]; 4] = [[96, 32], [224, 96], [32, 160], [160, 224]];
pub(super) const NONE: u32 = u32::MAX;

pub(super) struct Tile {
    /// The nearer the more; under every number where there is nothing.
    pub deep: [[f32; WIDE * HIGH]; 4],
    pub face: [[u32; WIDE * HIGH]; 4],
}

impl Tile {
    pub fn new() -> Box<Tile> {
        Box::new(Tile { deep: [[f32::NEG_INFINITY; WIDE * HIGH]; 4], face: [[NONE; WIDE * HIGH]; 4] })
    }

    pub fn clear(&mut self) {
        self.deep.iter_mut().for_each(|deep| deep.fill(f32::NEG_INFINITY));
        self.face.iter_mut().for_each(|face| face.fill(NONE));
    }
}

/// A triangle on the picture: its corners in parts of a pixel, and how near each is.
#[derive(Clone, Copy)]
pub(super) struct Flat {
    pub at: [[i32; 2]; 3],
    pub deep: [f32; 3],
    pub face: u32,
}

/// Its edges and how near it is, from a tile's first corner.
struct Edges {
    /// What each edge says at the tile's corner, and what a part of a pixel along and down adds:
    /// inside is where none of the three is under nothing.
    from: [i64; 3],
    along: [i64; 3],
    down: [i64; 3],
    deep: f32,
    deep_along: f32,
    deep_down: f32,
    least: f32,
    most: f32,
    /// The pixels it can be in: left, top, right, foot, the last ones too.
    room: [i32; 4],
}

impl Edges {
    #[inline(always)]
    fn of(flat: &Flat, left: usize, top: usize) -> Option<Edges> {
        let by = [left as i32 * PART, top as i32 * PART];
        let mut p = flat.at.map(|p| [p[0] - by[0], p[1] - by[1]]);
        let mut deep = flat.deep;
        let twice = |p: &[[i32; 2]; 3]| i64::from(p[1][0] - p[0][0]) * i64::from(p[2][1] - p[0][1]) - i64::from(p[2][0] - p[0][0]) * i64::from(p[1][1] - p[0][1]);
        let mut area = twice(&p);
        if area == 0 {
            return None;
        }
        if area < 0 {
            p.swap(1, 2);
            deep.swap(1, 2);
            area = -area;
        }
        let low = [p[0][0].min(p[1][0]).min(p[2][0]), p[0][1].min(p[1][1]).min(p[2][1])];
        let high = [p[0][0].max(p[1][0]).max(p[2][0]), p[0][1].max(p[1][1]).max(p[2][1])];
        let room = [(low[0] >> 8).max(0), (low[1] >> 8).max(0), (high[0] >> 8).min(WIDE as i32 - 1), (high[1] >> 8).min(HIGH as i32 - 1)];
        if room[0] > room[2] || room[1] > room[3] {
            return None;
        }
        let (mut from, mut along, mut down) = ([0; 3], [0; 3], [0; 3]);
        for i in 0..3 {
            let (a, b) = (p[(i + 1) % 3], p[(i + 2) % 3]);
            let (dx, dy) = (i64::from(b[0] - a[0]), i64::from(b[1] - a[1]));
            (along[i], down[i]) = (-dy, dx);
            // A sample on an edge two triangles share is one of theirs, never both or neither.
            let mine = dy < 0 || (dy == 0 && dx > 0);
            from[i] = dy * i64::from(a[0]) - dx * i64::from(a[1]) - i64::from(!mine);
        }
        let over = 1. / area as f32;
        let (d1, d2) = (deep[1] - deep[0], deep[2] - deep[0]);
        let ([x1, y1], [x2, y2]) = ([1, 2].map(|i| [(p[i][0] - p[0][0]) as f32, (p[i][1] - p[0][1]) as f32])).into();
        let (deep_along, deep_down) = ((d1 * y2 - d2 * y1) * over, (d2 * x1 - d1 * x2) * over);
        Some(Edges {
            from, along, down, deep_along, deep_down, room,
            deep: deep[0] - deep_along * p[0][0] as f32 - deep_down * p[0][1] as f32,
            least: deep[0].min(deep[1]).min(deep[2]), most: deep[0].max(deep[1]).max(deep[2]),
        })
    }

    #[inline(always)]
    fn near(&self, x: i32, y: i32) -> f32 {
        (self.deep + self.deep_along * x as f32 + self.deep_down * y as f32).clamp(self.least, self.most)
    }
}

/// Puts a triangle where it is nearer than what a tile holds.
#[inline(always)]
pub(super) fn fill(tile: &mut Tile, flat: &Flat, left: usize, top: usize) {
    let Some(edges) = Edges::of(flat, left, top) else { return };
    let [x0, y0, x1, y1] = edges.room;
    let small = flat.at.iter().all(|p| (p[0] - flat.at[0][0]).abs() < 64 * PART && (p[1] - flat.at[0][1]).abs() < 64 * PART);
    if small {
        // Its edges fit in 32 bits all over it: eight pixels at a time, whichever it is in.
        let (along, first) = (edges.along.map(|n| (n * i64::from(PART)) as i32), (x0 & !7) as usize);
        let climbs = edges.deep_along * PART as f32;
        let steps: [[i32; 8]; 3] = along.map(|along| std::array::from_fn(|k| along.wrapping_mul(k as i32)));
        let rises: [f32; 8] = std::array::from_fn(|k| climbs * k as f32);
        for (s, [sx, sy]) in SAMPLES.into_iter().enumerate() {
            for y in y0..=y1 {
                let (px, py) = (first as i32 * PART + sx, y * PART + sy);
                let mut at: [i32; 3] = std::array::from_fn(|i| (edges.from[i] + edges.along[i] * i64::from(px) + edges.down[i] * i64::from(py)) as i32);
                let mut near = edges.deep + edges.deep_along * px as f32 + edges.deep_down * py as f32;
                let row = y as usize * WIDE;
                let mut x = first;
                while x <= x1 as usize {
                    // Eight of everything: read, worked out side by side, and put back.
                    let (Some(deep), Some(face)) = (tile.deep[s][row + x..].first_chunk_mut::<8>(), tile.face[s][row + x..].first_chunk_mut::<8>()) else { break };
                    let mut inside = [0i32; 8];
                    for k in 0..8 {
                        inside[k] = (at[0].wrapping_add(steps[0][k])) | (at[1].wrapping_add(steps[1][k])) | (at[2].wrapping_add(steps[2][k]));
                    }
                    let (held, faces) = (*deep, *face);
                    let mut here = [0f32; 8];
                    for k in 0..8 {
                        here[k] = (near + rises[k]).min(edges.most).max(edges.least);
                    }
                    let mut wins = [0u32; 8];
                    for k in 0..8 {
                        wins[k] = u32::from(inside[k] >= 0) & u32::from(here[k] > held[k]);
                    }
                    for k in 0..8 {
                        deep[k] = if wins[k] != 0 { here[k] } else { held[k] };
                        face[k] = if wins[k] != 0 { flat.face } else { faces[k] };
                    }
                    for i in 0..3 {
                        at[i] = at[i].wrapping_add(along[i].wrapping_mul(8));
                    }
                    near += climbs * 8.;
                    x += 8;
                }
            }
        }
        return;
    }
    for (s, [sx, sy]) in SAMPLES.into_iter().enumerate() {
        for y in y0..=y1 {
            let Some((from, until)) = run(&edges, sx, y * PART + sy, x0, x1) else { continue };
            let (row, climbs) = (y as usize * WIDE, edges.deep_along * PART as f32);
            let first = edges.deep + edges.deep_along * (from * PART + sx) as f32 + edges.deep_down * (y * PART + sy) as f32;
            let range = row + from as usize..row + until as usize + 1;
            for (k, (deep, face)) in tile.deep[s][range.clone()].iter_mut().zip(&mut tile.face[s][range]).enumerate() {
                let here = (first + climbs * k as f32).min(edges.most).max(edges.least);
                let wins = here > *deep;
                *deep = if wins { here } else { *deep };
                *face = if wins { flat.face } else { *face };
            }
        }
    }
}

/// The pixels of a row whose sample a triangle is on: the first and the last.
#[inline(always)]
fn run(edges: &Edges, sx: i32, y: i32, x0: i32, x1: i32) -> Option<(i32, i32)> {
    let (mut from, mut until) = (i64::from(x0), i64::from(x1));
    for i in 0..3 {
        let (here, step) = (edges.from[i] + edges.along[i] * i64::from(sx) + edges.down[i] * i64::from(y), edges.along[i] * i64::from(PART));
        if step > 0 {
            from = from.max((-here).div_euclid(step) + i64::from((-here).rem_euclid(step) != 0));
        } else if step < 0 {
            until = until.min(here.div_euclid(-step));
        } else if here < 0 {
            return None;
        }
    }
    (from <= until).then_some((from as i32, until as i32))
}

/// Each pixel a triangle is on nearer than what the tile holds, with which of its samples and
/// how near: for one that is seen through, and one with holes.
#[inline(always)]
pub(super) fn cover(tile: &Tile, flat: &Flat, left: usize, top: usize, mut each: impl FnMut(usize, usize, [bool; 4], [f32; 4])) {
    let Some(edges) = Edges::of(flat, left, top) else { return };
    let [x0, y0, x1, y1] = edges.room;
    for y in y0..=y1 {
        let runs = SAMPLES.map(|[sx, sy]| run(&edges, sx, y * PART + sy, x0, x1).unwrap_or((1, 0)));
        let (Some(from), Some(until)) = (runs.iter().filter(|run| run.0 <= run.1).map(|run| run.0).min(), runs.iter().filter(|run| run.0 <= run.1).map(|run| run.1).max()) else { continue };
        for x in from..=until {
            let place = y as usize * WIDE + x as usize;
            let near = SAMPLES.map(|[sx, sy]| edges.near(x * PART + sx, y * PART + sy));
            let on: [bool; 4] = std::array::from_fn(|s| (runs[s].0..=runs[s].1).contains(&x) && near[s] > tile.deep[s][place]);
            if on != [false; 4] {
                each(x as usize, y as usize, on, near);
            }
        }
    }
}

// --- as a light sees it ---------------------------------------------------------------------

/// How near everything is to a light, from its side: a square of places.
#[derive(Default)]
pub(super) struct Shade {
    pub side: usize,
    /// How far along the light's way the first thing in it is; as far as any number where none is.
    pub deep: Vec<f32>,
    /// Across, up and along the light's way, and where the middle of the square is of each.
    pub ways: [V3; 3],
    pub middle: V3,
    /// Places to a metre.
    pub scale: f32,
}

impl Shade {
    /// Seen along `way` (towards the light), a square that holds the ball given.
    pub fn aim(&mut self, way: V3, middle: V3, reach: f32, side: usize) {
        let (across, up) = super::light::beside(way);
        self.ways = [across, up, way];
        self.middle = middle;
        self.side = side;
        self.scale = (side as f32 / 2. - 2.) / reach.max(1e-6);
    }

    /// Where a point is on it, and how far from the light.
    #[inline(always)]
    pub fn place(&self, p: V3) -> V3 {
        let off = crate::sub(p, self.middle);
        let half = self.side as f32 / 2.;
        [crate::dot(off, self.ways[0]) * self.scale + half, crate::dot(off, self.ways[1]) * self.scale + half, -crate::dot(off, self.ways[2])]
    }

    /// How much of the light gets to a point `room` nearer than what is in its way: between four places.
    #[inline(always)]
    pub fn lit(&self, p: V3, room: f32) -> f32 {
        let [x, y, far] = self.place(p);
        let (x, y) = (x - 0.5, y - 0.5);
        let most = (self.side - 2) as f32;
        if !(x >= 0. && y >= 0. && x < most && y < most) {
            return 1.;
        }
        let (left, top) = (x as usize, y as usize);
        let (fx, fy) = (x - left as f32, y - top as f32);
        let (upper, lower) = (&self.deep[top * self.side + left..][..2], &self.deep[(top + 1) * self.side + left..][..2]);
        let far = far - room;
        let free = |deep: f32| if far <= deep { 1. } else { 0. };
        (free(upper[0]) * (1. - fx) + free(upper[1]) * fx) * (1. - fy) + (free(lower[0]) * (1. - fx) + free(lower[1]) * fx) * fy
    }

    /// How far off what is in the light's way of a point is; under nothing when nothing is.
    pub fn off(&self, p: V3) -> f32 {
        let [x, y, far] = self.place(p);
        let on = |n: f32| (n >= 0. && n < self.side as f32).then_some(n as usize);
        match (on(x), on(y)) {
            (Some(x), Some(y)) => far - self.deep[y * self.side + x].min(1e30),
            _ => -1.,
        }
    }

    /// The same over a wider square, its edge soft.
    #[inline(always)]
    pub fn softly(&self, p: V3, room: f32) -> f32 {
        let [x, y, far] = self.place(p);
        let (x, y) = (x - 1.5, y - 1.5);
        let most = (self.side - 5) as f32;
        if !(x >= 0. && y >= 0. && x < most && y < most) {
            return 1.;
        }
        let (left, top) = (x as usize, y as usize);
        let (fx, fy) = (x - left as f32, y - top as f32);
        let far = far - room;
        let across = [1. - fx, 1., 1., fx];
        let mut sum = 0.;
        for (row, by) in [1. - fy, 1., 1., fy].into_iter().enumerate() {
            let held: &[f32; 4] = self.deep[(top + row) * self.side + left..][..4].try_into().unwrap();
            let mut line = 0.;
            for k in 0..4 {
                line += if far <= held[k] { across[k] } else { 0. };
            }
            sum += line * by;
        }
        sum / 9.
    }
}

/// Puts triangles into rows of a light's square: `rows` is some of them, the first `top`.
#[inline(always)]
pub(super) fn shade(rows: &mut [f32], side: usize, top: usize, at: &[V3], faces: impl Iterator<Item = [u32; 3]>) {
    let high = rows.len() / side;
    for face in faces {
        let [a, b, c] = face.map(|i| at[i as usize]);
        let (y0, y1) = ((a[1].min(b[1]).min(c[1]) - 0.5).max(top as f32), (a[1].max(b[1]).max(c[1]) - 0.5).min((top + high) as f32 - 1.));
        if y0 > y1 + 0.999 {
            continue;
        }
        let (x0, x1) = ((a[0].min(b[0]).min(c[0]) - 0.5).max(0.), (a[0].max(b[0]).max(c[0]) - 0.5).min(side as f32 - 1.));
        let (fx, fy) = (crate::ceil(x0), crate::ceil(y0));
        let (lx, ly) = (crate::floor(x1), crate::floor(y1));
        if fx > lx || fy > ly {
            continue;
        }
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
        if area.abs() < 1e-9 {
            continue;
        }
        let over = 1. / area;
        // How much of the second and of the third corner a place is, along and down.
        let (bx, by) = ((c[1] - a[1]) * over, -(c[0] - a[0]) * over);
        let (cx, cy) = (-(b[1] - a[1]) * over, (b[0] - a[0]) * over);
        let (db, dc) = (b[2] - a[2], c[2] - a[2]);
        const CLOSE: f32 = -1e-4;
        for y in fy..=ly {
            let row = &mut rows[(y as usize - top) * side..][..side];
            let (px, py) = (fx as f32 + 0.5 - a[0], y as f32 + 0.5 - a[1]);
            let (mut b, mut c) = (px * bx + py * by, px * cx + py * cy);
            for held in &mut row[fx as usize..=lx as usize] {
                if b >= CLOSE && c >= CLOSE && b + c <= 1. - CLOSE {
                    let far = a[2] + db * b + dc * c;
                    if far < *held {
                        *held = far;
                    }
                }
                b += bx;
                c += cx;
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Two triangles of one square, at any place: each sample in it is one's or the other's.
    #[test]
    fn a_shared_edge_leaves_no_hole_and_no_sample_twice() {
        for turn in 0..40 {
            let (sin, cos) = (turn as f32 * 0.37).sin_cos();
            for size in [7.3f32, 40., 900.] {
                let corner = |x: f32, y: f32| [((32. + (x * cos - y * sin) * size) * 256.).round() as i32, ((16. + (x * sin + y * cos) * size) * 256.).round() as i32];
                let square = [corner(-1., -1.), corner(1., -1.), corner(1., 1.), corner(-1., 1.)];
                let mut count = [0u32; 3];
                let mut both = Tile::new();
                for (i, face) in [[0, 1, 2], [0, 2, 3]].into_iter().enumerate() {
                    let flat = Flat { at: face.map(|k| square[k]), deep: [1.; 3], face: i as u32 };
                    let mut one = Tile::new();
                    fill(&mut one, &flat, 0, 0);
                    fill(&mut both, &flat, 0, 0);
                    count[i] = one.face.iter().flatten().filter(|face| **face != NONE).count() as u32;
                }
                count[2] = both.face.iter().flatten().filter(|face| **face != NONE).count() as u32;
                assert_eq!(count[0] + count[1], count[2], "turned {turn}, {size} wide");
                if size == 900. {
                    assert_eq!(count[2] as usize, WIDE * HIGH * 4);
                }
            }
        }
    }

    #[test]
    fn the_small_way_and_the_long_way_find_the_same_places() {
        let points = |i: usize| super::super::light::spread(i).map(|n| (n * 90. * 256.) as i32 - 3000);
        for i in 0..300 {
            let flat = Flat { at: [points(i * 3), points(i * 3 + 1), points(i * 3 + 2)], deep: [1., 2., 3.], face: 7 };
            let (mut tile, empty) = (Tile::new(), Tile::new());
            fill(&mut tile, &flat, 0, 0);
            let mut held = [[false; WIDE * HIGH]; 4];
            cover(&empty, &flat, 0, 0, |x, y, on, _| (0..4).for_each(|s| held[s][y * WIDE + x] = on[s]));
            for s in 0..4 {
                assert!(tile.face[s].iter().zip(&held[s]).all(|(face, on)| (*face == 7) == *on), "{i}");
            }
        }
    }

    #[test]
    fn a_light_sees_the_nearest_thing_and_what_is_behind_it_is_dark() {
        let mut shade_map = Shade::default();
        shade_map.aim([0., 1., 0.], [0.; 3], 1., 64);
        let corners = [[-0.5, 0.5, -0.5], [0.5, 0.5, -0.5], [0.5, 0.5, 0.5], [-0.5, 0.5, 0.5]].map(|p| shade_map.place(p));
        shade_map.deep = vec![f32::MAX; 64 * 64];
        let mut rows = std::mem::take(&mut shade_map.deep);
        shade(&mut rows, 64, 0, &corners, [[0, 1, 2], [0, 2, 3]].into_iter());
        shade_map.deep = rows;
        assert_eq!(shade_map.lit([0., 0., 0.], 0.01), 0.);
        assert_eq!(shade_map.lit([0.2, 0.7, 0.1], 0.01), 1.);
        assert_eq!(shade_map.lit([0.9, 0., 0.9], 0.01), 1.);
        assert_eq!(shade_map.softly([0., 0., 0.], 0.01), 0.);
        let edge = shade_map.softly([0.5, 0., 0.], 0.01);
        assert!((0.2..0.8).contains(&edge), "{edge}");
    }
}
