//! Flat pieces put side by side in a square, as large as they all fit.
//!
//! Each is drawn on a coarse grid as rows of bits. A row of the square is tried against a row
//! of the piece at every place across at once, by shifting whole words, so holes inside and
//! between pieces are found and used.

use rayon::prelude::*;
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};

type V2 = [f32; 2];
/// Cells a side of the grid at most, and in words.
const CELLS: usize = 512;
const WORDS: usize = CELLS / 64;
type Row = [u64; WORDS];

/// A piece ready to be put: its triangles about its middle, turned to its tightest box.
pub struct Shape {
    tris: Vec<[V2; 3]>,
    middle: V2,
    /// The turn that lays it in that box.
    turn: V2,
    size: V2,
    area: f32,
}

/// Where a piece goes: about its middle turned, then moved.
#[derive(Debug, Clone, Copy)]
pub struct Put {
    middle: V2,
    turn: V2,
    to: V2,
}

impl Put {
    pub fn place(&self, p: V2, scale: f32) -> V2 {
        let (x, y) = ((p[0] - self.middle[0]) * scale, (p[1] - self.middle[1]) * scale);
        [x * self.turn[0] - y * self.turn[1] + self.to[0], x * self.turn[1] + y * self.turn[0] + self.to[1]]
    }
}

pub struct Packed {
    pub puts: Vec<Put>,
    /// Of the square a metre.
    pub scale: f32,
    /// The share of the square that is covered.
    pub fill: f32,
}

fn turned(p: V2, t: V2) -> V2 {
    [p[0] * t[0] - p[1] * t[1], p[0] * t[1] + p[1] * t[0]]
}

impl Shape {
    /// `at`: three corners a triangle, in metres; `dense`: how many times larger it is laid.
    pub fn new(at: &[V2], dense: f32) -> Shape {
        let hull = hull(at);
        // One side of the tightest box round a hull lies along one of its edges.
        let (mut best, mut turn) = (f32::MAX, [1., 0.]);
        for i in 0..hull.len() {
            let (a, b) = (hull[i], hull[(i + 1) % hull.len()]);
            let (dx, dy) = (b[0] - a[0], b[1] - a[1]);
            let l = dx.hypot(dy);
            if l < 1e-9 {
                continue;
            }
            let t = [dx / l, -dy / l];
            let (lo, hi) = bounds(hull.iter().map(|p| turned(*p, t)));
            let area = (hi[0] - lo[0]) * (hi[1] - lo[1]);
            if area < best * 0.999 {
                (best, turn) = (area, t);
            }
        }
        let (lo, hi) = bounds(hull.iter().map(|p| turned(*p, turn)));
        let c = [(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2.];
        let middle = turned(c, [turn[0], -turn[1]]);
        let tris: Vec<[V2; 3]> = at.as_chunks::<3>().0.iter().map(|t| t.map(|p| turned([(p[0] - middle[0]) * dense, (p[1] - middle[1]) * dense], turn))).collect();
        let area = tris.iter().map(|[a, b, c]| ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])).abs() / 2.).sum();
        Shape { tris, middle, turn, size: [(hi[0] - lo[0]) * dense, (hi[1] - lo[1]) * dense], area }
    }

    pub fn long(&self) -> f32 {
        self.size[0].max(self.size[1])
    }
}

fn bounds(p: impl Iterator<Item = V2>) -> (V2, V2) {
    p.fold(([f32::MAX; 2], [f32::MIN; 2]), |(lo, hi), p| ([lo[0].min(p[0]), lo[1].min(p[1])], [hi[0].max(p[0]), hi[1].max(p[1])]))
}

fn hull(at: &[V2]) -> Vec<V2> {
    let mut p = at.to_vec();
    p.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
    p.dedup();
    if p.len() < 3 {
        return p;
    }
    let turn = |a: V2, b: V2, c: V2| (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
    let mut out: Vec<V2> = Vec::new();
    for pass in 0..2 {
        let floor = out.len() + 1;
        let mut add = |q: V2| {
            while out.len() > floor && turn(out[out.len() - 2], out[out.len() - 1], q) <= 0. {
                out.pop();
            }
            out.push(q);
        };
        if pass == 0 { p.iter().for_each(|q| add(*q)) } else { p.iter().rev().for_each(|q| add(*q)) }
        out.pop();
    }
    out
}

/// A piece on the grid: the cells it touches, and those with the gap round it.
struct Mask {
    /// How long a free run each of its rows needs at least.
    need: Vec<u16>,
    /// First and last cell of each run of a row with the gap, and the cells themselves without.
    wide: Vec<Vec<(u16, u16)>>,
    own: Vec<Row>,
    w: usize,
    h: usize,
    /// Where the piece's middle is in it, in cells.
    middle: V2,
}

fn set(row: &mut Row, from: usize, to: usize) {
    for i in from..=to {
        row[i / 64] |= 1 << (i % 64);
    }
}

/// The longest run of free places in a row.
fn open(row: &Row, cells: usize) -> u16 {
    let (mut most, mut i) = (0, 0);
    while i < cells {
        // Over what is taken, then over what is free, a word at a time.
        let taken = (!(row[i / 64] >> (i % 64))).trailing_zeros() as usize;
        if taken > 0 { i += taken.min(64 - i % 64); continue }
        let from = i;
        while i < cells {
            let run = ((row[i / 64] >> (i % 64)).trailing_zeros() as usize).min(64 - i % 64);
            i += run;
            if run == 0 || i % 64 != 0 { break }
        }
        most = most.max(i.min(cells) - from);
    }
    most as u16
}

/// Every place across moved down by `by`: what is at `x + by` comes to `x`.
fn down(r: &Row, by: usize) -> Row {
    let (w, b) = (by / 64, by % 64);
    std::array::from_fn(|i| {
        let a = r.get(i + w).copied().unwrap_or(0) >> b;
        if b == 0 { a } else { a | r.get(i + w + 1).copied().unwrap_or(0) << (64 - b) }
    })
}

impl Mask {
    /// `None` when it is larger than the grid.
    fn new(s: &Shape, quarter: usize, scale: f32, gap: usize, cells: usize) -> Option<Mask> {
        let t = [[1., 0.], [0., 1.], [-1., 0.], [0., -1.]][quarter];
        let half = if quarter.is_multiple_of(2) { s.size } else { [s.size[1], s.size[0]] }.map(|x| x * scale / 2.);
        let middle = half.map(|x| x + gap as f32);
        let (w, h) = ((2. * middle[0]).ceil() as usize, (2. * middle[1]).ceil() as usize);
        if w > cells || h > cells {
            return None;
        }
        let mut own = vec![[0u64; WORDS]; h.max(1)];
        for tri in &s.tris {
            let p = tri.map(|p| { let q = turned(p, t); [q[0] * scale + middle[0], q[1] * scale + middle[1]] });
            let (low, high) = (p[0][1].min(p[1][1]).min(p[2][1]), p[0][1].max(p[1][1]).max(p[2][1]));
            for (y, row) in own.iter_mut().enumerate().take((high as usize).min(h - 1) + 1).skip(low.max(0.) as usize) {
                let (y0, y1) = (y as f32, y as f32 + 1.);
                let (mut left, mut right) = (f32::MAX, f32::MIN);
                for k in 0..3 {
                    let (a, b) = (p[k], p[(k + 1) % 3]);
                    if a[1] >= y0 && a[1] <= y1 {
                        (left, right) = (left.min(a[0]), right.max(a[0]));
                    }
                    for y in [y0, y1] {
                        if (a[1] - y) * (b[1] - y) < 0. {
                            let x = a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]);
                            (left, right) = (left.min(x), right.max(x));
                        }
                    }
                }
                if left <= right {
                    set(row, left.max(0.) as usize, (right as usize).min(w - 1));
                }
            }
        }
        let wide = (0..h).map(|y| {
            let mut row = [0u64; WORDS];
            for r in &own[y.saturating_sub(gap)..=(y + gap).min(h - 1)] {
                row.iter_mut().zip(r).for_each(|(a, b)| *a |= b);
            }
            let mut runs: Vec<(u16, u16)> = Vec::new();
            for x in (0..w).filter(|x| row[x / 64] >> (x % 64) & 1 == 1) {
                let (a, b) = (x.saturating_sub(gap) as u16, (x + gap).min(w - 1) as u16);
                match runs.last_mut() {
                    Some(l) if a <= l.1 + 1 => l.1 = b,
                    _ => runs.push((a, b)),
                }
            }
            runs
        }).collect::<Vec<Vec<(u16, u16)>>>();
        let need = wide.iter().map(|r| r.iter().map(|(a, b)| b - a + 1).max().unwrap_or(0)).collect();
        Some(Mask { need, wide, own, w, h, middle })
    }

    /// The lowest place it fits, then the leftmost. `free_run`: the longest free run of each row of the square.
    fn find(&self, square: &[Row], free_run: &[u16], cells: usize, under: usize) -> Option<(usize, usize)> {
        let mut all = [0u64; WORDS];
        set(&mut all, 0, cells - self.w);
        for y in 0..=(cells - self.h).min(under.saturating_sub(self.h)) {
            if self.need.iter().zip(&free_run[y..]).any(|(n, f)| n > f) { continue }
            let mut free = all;
            for (r, runs) in self.wide.iter().enumerate() {
                let row = &square[y + r];
                if row.iter().all(|w| *w == 0) {
                    continue;
                }
                for (a, b) in runs {
                    // The row with every filled cell drawn out as long as the run, by doubling.
                    let long = usize::from(b - a) + 1;
                    let mut d = *row;
                    let mut had = 1;
                    while had < long {
                        let by = had.min(long - had);
                        let s = down(&d, by);
                        d.iter_mut().zip(s).for_each(|(x, y)| *x |= y);
                        had += by;
                    }
                    let s = down(&d, usize::from(*a));
                    free.iter_mut().zip(s).for_each(|(x, y)| *x &= !y);
                }
                if free.iter().all(|w| *w == 0) {
                    break;
                }
            }
            if let Some(i) = free.iter().position(|w| *w != 0) {
                return Some((i * 64 + free[i].trailing_zeros() as usize, y));
            }
        }
        None
    }
}

/// Every piece put at this scale (cells a metre), or `None` when one does not fit, or it is not `wanted` any more.
fn at_scale(shapes: &[Shape], order: &[usize], scale: f32, gap: usize, cells: usize, wanted: impl Fn() -> bool) -> Option<Vec<(usize, V2)>> {
    let mut square = vec![[0u64; WORDS]; cells];
    let mut free = vec![cells as u16; cells];
    let mut out = vec![(0, [0.; 2]); shapes.len()];
    for &i in order {
        if !wanted() { return None }
        let mut best: Option<(usize, usize, usize, usize, Mask)> = None;
        for q in 0..4 {
            let Some(m) = Mask::new(&shapes[i], q, scale, gap, cells) else { continue };
            let under = best.as_ref().map_or(cells, |b| b.0);
            if let Some((x, y)) = m.find(&square, &free, cells, under) {
                if best.as_ref().is_none_or(|b| (y + m.h, y, x) < (b.0, b.1, b.2)) {
                    best = Some((y + m.h, y, x, q, m));
                }
            }
        }
        let (_, y, x, q, m) = best?;
        for (r, row) in m.own.iter().enumerate() {
            // Up the row by `x`.
            let (w, b) = (x / 64, x % 64);
            for k in (0..WORDS).rev().filter(|k| *k >= w) {
                let v = row[k - w] << b | if b > 0 && k > w { row[k - w - 1] >> (64 - b) } else { 0 };
                square[y + r][k] |= v;
            }
            free[y + r] = open(&square[y + r], cells);
        }
        out[i] = (q, [x as f32 + m.middle[0], y as f32 + m.middle[1]]);
    }
    Some(out)
}

/// Puts every piece in the square, all at one scale. `margin`: pixels between two of them.
/// `quick`: at the largest of the first scales that fits.
pub fn pack(shapes: &[Shape], size: u32, margin: u32, quick: bool) -> Packed {
    let area: f32 = shapes.iter().map(|s| s.area).sum();
    if shapes.is_empty() || area <= 0. {
        return Packed { puts: shapes.iter().map(|s| Put { middle: s.middle, turn: s.turn, to: [0.5; 2] }).collect(), scale: 1., fill: 0. };
    }
    let cells = CELLS.min(size as usize);
    // The outermost gap is half in each neighbour's; the grid's own coarseness is within it.
    let gap = (margin as f32 * cells as f32 / size as f32).ceil().max(1.) as usize;
    let mut order: Vec<usize> = (0..shapes.len()).collect();
    order.sort_by(|a, b| shapes[*b].long().total_cmp(&shapes[*a].long()).then(a.cmp(b)));
    let longest = shapes.iter().map(|s| s.size[0].min(s.size[1]).max(s.long())).fold(0., f32::max);
    let mut high = ((0.95 / area).sqrt()).min(1. / longest.max(1e-9)) * cells as f32;
    let mut step = 0.92f32;
    let mut found = None;
    // Eight scales at once, the largest that fits, then eight between it and the next.
    for round in 0..12 {
        let tries: Vec<f32> = (0..8).map(|i| high * step.powi(i)).collect();
        // Where a larger one has fitted nobody asks after the smaller ones.
        let fits = AtomicUsize::new(tries.len());
        let hits: Vec<Option<Vec<(usize, V2)>>> = tries.par_iter().enumerate().map(|(i, s)| {
            let at = at_scale(shapes, &order, *s, gap, cells, || i < fits.load(Relaxed));
            if at.is_some() { fits.fetch_min(i, Relaxed); }
            at
        }).collect();
        match hits.into_iter().enumerate().find_map(|(i, h)| h.map(|h| (i, h))) {
            Some((i, h)) => {
                found = Some((tries[i], h));
                if quick || step > 0.985 {
                    break;
                }
                high = if i == 0 { tries[0] } else { tries[i - 1] * step.powf(0.125) };
                step = step.powf(0.125);
            }
            None if found.is_some() => break,
            None => high = tries[7] * step,
        }
        if round == 11 {
            break;
        }
    }
    let (scale, places) = found.unwrap_or_else(|| (1e-3, vec![(0, [cells as f32 / 2.; 2]); shapes.len()]));
    let puts = shapes.iter().zip(places).map(|(s, (q, to))| {
        let t = [[1., 0.], [0., 1.], [-1., 0.], [0., -1.]][q];
        Put { middle: s.middle, turn: turned(s.turn, t), to: to.map(|x| x / cells as f32) }
    }).collect();
    let scale = scale / cells as f32;
    Packed { puts, scale, fill: area * scale * scale }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_row_that_cannot_take_a_piece_is_passed_over_and_nothing_else() {
        let mut n = 9u64;
        let mut roll = move || { n ^= n << 13; n ^= n >> 7; n ^= n << 17; n };
        for cells in [200, 512] {
            // Rows with fewer and fewer free places.
            let square: Vec<Row> = (0..cells).map(|y| { let mut r = [0u64; WORDS]; for _ in 0..(cells - y) / 9 { let a = roll() as usize % cells; set(&mut r, a, (a + roll() as usize % 40).min(cells - 1)) } r }).collect();
            let slow = |r: &Row| (0..cells).fold((0u16, 0u16), |(most, run), x| { let run = if r[x / 64] >> (x % 64) & 1 == 0 { run + 1 } else { 0 }; (most.max(run), run) }).0;
            let free: Vec<u16> = square.iter().map(|r| open(r, cells)).collect();
            assert_eq!(free, square.iter().map(slow).collect::<Vec<_>>());
            for _ in 0..40 {
                let [w, h] = [0, 1].map(|_| 3. + (roll() % 60) as f32);
                let m = Mask::new(&Shape::new(&[[0., 0.], [w, 0.], [w * 0.4, h]], 1.), 0, 1., 1, cells).unwrap();
                assert_eq!(m.find(&square, &free, cells, cells), m.find(&square, &vec![cells as u16; cells], cells, cells));
            }
        }
    }
}
