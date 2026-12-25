//! How a carpenter would have made each thing of wood: which way its grain runs, whether its ends are sawn across, and of
//! how many boards a wide one is. No tree gives a board a metre wide, so what is wider than one is joined of several, each
//! from another log; and the end wall of a chest is boards too, not one great slice of a trunk.

use super::noise::{hash, unit as share};
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};
use relay_mesh::Mesh;

/// How wide a board is when nothing is said, in metres; one alone goes up to twice that.
pub const WIDE: f64 = 0.16;
/// Said for "of one piece".
pub const WHOLE: f64 = 1e6;

/// One piece of wood, or one thing joined of them.
#[derive(Debug, Clone)]
pub struct Plank {
    mid: V3,
    /// Its three ways, the longest first, and how far it goes along each.
    pub axes: [V3; 3],
    pub size: [f32; 3],
    /// It is a board, a beam or a trunk: the grain runs through it and shows its rings at both ends. If not, every side is
    /// of boards that run along that side.
    pub cut: bool,
    /// It has flat sides, which boards can be joined to; what is carved or round is of one trunk.
    flat: bool,
    /// Grooves cut into it across its second and third way, where its maker had one board end.
    grooves: [Vec<f32>; 2],
    seed: u32,
}

/// Where a place is in its board.
#[derive(Debug, Clone, Copy, Default)]
pub struct At {
    /// Along the grain, across it from the board's middle, and out of it.
    pub p: V3,
    /// Which board.
    pub seed: u32,
    /// How far from the line where it meets the next, in metres; large where there is none, or one is cut into the shape.
    pub off: f32,
}

/// The board over a width at `y` (from one edge): which, where in it, and how far the next is.
fn over(y: f32, wide: f32, w: f32, seed: u32) -> (i32, f32, f32) {
    let n = if wide > 2.1 * w { (wide / w).round().max(1.) } else { 1. };
    let one = wide / n;
    // No two are quite as wide.
    let line = |k: i32| (k as f32 + if k > 0 && k < n as i32 { 0.34 * (share(hash(k, 5, 1, seed)) - 0.5) } else { 0. }) * one;
    let k = ((y / one).floor() as i32).clamp(0, n as i32 - 1);
    let k = if y < line(k) && k > 0 { k - 1 } else if y >= line(k + 1) && k + 1 < n as i32 { k + 1 } else { k };
    let (a, b) = (line(k), line(k + 1));
    let off = (if k > 0 { (y - a).abs() } else { f32::MAX }).min(if k + 1 < n as i32 { (b - y).abs() } else { f32::MAX });
    (k, y - (a + b) / 2., off)
}

/// The same on a sheet that repeats every `tile` metres.
pub fn on_sheet(p: V3, tile: f32, w: f64, seed: u32) -> At {
    let w = w as f32;
    if tile <= 2.1 * w { return At { p, seed, off: f32::MAX } }
    let n = (tile / w).round().max(1.) as i32;
    let one = tile / n as f32;
    let line = |k: i32| (k as f32 + 0.34 * (share(hash(k.rem_euclid(n), 5, 1, seed)) - 0.5)) * one;
    let k = (p[1] / one).floor() as i32;
    let k = if p[1] < line(k) { k - 1 } else if p[1] >= line(k + 1) { k + 1 } else { k };
    let (a, b) = (line(k), line(k + 1));
    At { p: [p[0], p[1] - (a + b) / 2., 0.], seed: hash(k.rem_euclid(n), 9, 2, seed), off: (p[1] - a).abs().min((b - p[1]).abs()) }
}

impl Plank {
    /// The way its grain runs on a side that faces so.
    pub fn along(&self, n: V3) -> V3 {
        if !self.cut && self.side(n) == 0 { self.axes[1] } else { self.axes[0] }
    }

    /// Which of its ways a face looks along.
    fn side(&self, n: V3) -> usize {
        let m = self.axes.map(|a| dot(a, n).abs());
        if m[0] > m[1] && m[0] > m[2] { 0 } else if m[1] > m[2] { 1 } else { 2 }
    }

    /// Whether the grain comes out of a face there: 0 to 1.
    pub fn end(&self, n: V3) -> f32 {
        if !self.cut { return 0. }
        let t = ((dot(n, self.axes[0]).abs() - 0.6) / 0.25).clamp(0., 1.);
        t * t * (3. - 2. * t)
    }

    /// Where a place is in its board, boards being `w` wide.
    pub fn at(&self, p: V3, n: V3, w: f64) -> At {
        let d = sub(p, self.mid);
        let q = self.axes.map(|a| dot(d, a));
        // Along, across, out: and how far it goes across.
        let (l, a, o) = if self.cut { (0, 1, 2) } else { match self.side(n) { 0 => (1, 2, 0), 1 => (0, 2, 1), _ => (0, 1, 2) } };
        // What is hollow or joined shows the face of its boards, so they are looked at from their own surface.
        let out = if self.cut { q[o] } else { q[o] - self.size[o] / 2. * q[o].signum() };
        let own = self.seed ^ if self.cut { 0 } else { hash(o as i32, i32::from(q[o] > 0.), 3, 1) };
        let (y, wide) = (q[a] + self.size[a] / 2., self.size[a]);
        let cuts = &self.grooves[a - 1];
        let (k, y, off) = if !cuts.is_empty() && w < WHOLE {
            let k = cuts.iter().filter(|c| **c <= y).count();
            let (lo, hi) = (if k == 0 { 0. } else { cuts[k - 1] }, cuts.get(k).copied().unwrap_or(wide));
            (k as i32, y - (lo + hi) / 2., f32::MAX)
        } else if self.flat { over(y, wide, w as f32, own) } else { (0, q[a], f32::MAX) };
        let seed = hash(k, 7, 4, own);
        // No two begin at the same place of their log.
        At { p: [q[l] + share(seed) * 7., y, out], seed, off }
    }
}

/// Every piece of a mesh, and which of them each face is of.
#[derive(Debug, Clone, Default)]
pub struct Planks {
    pub of: Vec<u32>,
    pub all: Vec<Plank>,
}

impl Planks {
    /// `is`: whether a face is wood. What hangs together is one piece.
    pub fn new(m: &Mesh, is: impl Fn(usize) -> bool) -> Planks {
        let faces: Vec<usize> = (0..m.faces()).filter(|f| is(*f)).collect();
        if faces.is_empty() { return Planks::default() }
        // Points at one place are one point, whatever seams run there.
        let mut order: Vec<u32> = { let mut on = vec![false; m.positions.len()]; for f in &faces { for v in m.face_verts(*f) { on[*v as usize] = true } } (0..m.positions.len() as u32).filter(|v| on[*v as usize]).collect() };
        let key = |v: u32| m.positions[v as usize].map(|x| (x as f64 * 2e4).round() as i64);
        order.sort_by_cached_key(|v| (key(*v), *v));
        let mut up: Vec<u32> = (0..m.positions.len() as u32).collect();
        fn top(up: &mut [u32], mut v: u32) -> u32 {
            while up[v as usize] != v { up[v as usize] = up[up[v as usize] as usize]; v = up[v as usize] }
            v
        }
        for w in order.windows(2) { if key(w[0]) == key(w[1]) { let (a, b) = (top(&mut up, w[0]), top(&mut up, w[1])); up[a.max(b) as usize] = a.min(b) } }
        for f in &faces { let v = m.face_verts(*f); for x in &v[1..] { let (a, b) = (top(&mut up, v[0]), top(&mut up, *x)); up[a.max(b) as usize] = a.min(b) } }
        let mut number = vec![u32::MAX; m.positions.len()];
        let mut own: Vec<Vec<u32>> = Vec::new();
        let mut of = vec![u32::MAX; m.faces()];
        for f in &faces {
            let t = top(&mut up, m.face_verts(*f)[0]) as usize;
            if number[t] == u32::MAX { number[t] = own.len() as u32; own.push(Vec::new()) }
            of[*f] = number[t];
            own[number[t] as usize].push(*f as u32);
        }
        let all = own.iter().enumerate().map(|(i, f)| one(m, f, i as u32)).collect();
        Planks { of, all }
    }

    pub fn get(&self, face: u32) -> Option<&Plank> {
        self.all.get(*self.of.get(face as usize)? as usize)
    }
}

fn one(m: &Mesh, faces: &[u32], i: u32) -> Plank {
    // Of each face: how large, where, and the way it looks.
    let each: Vec<(f64, V3, V3)> = faces.iter().map(|f| {
        let v = m.face_verts(*f as usize);
        let c = mul(v.iter().fold([0.; 3], |s, v| add(s, m.positions[*v as usize])), 1. / v.len().max(1) as f32);
        (m.face_area(*f as usize) as f64, c, m.face_normal(*f as usize))
    }).collect();
    let (mut w, mut c, mut s) = (0f64, [0f64; 3], [0f64; 6]);
    for f in faces {
        let v = m.face_verts(*f as usize);
        let a = m.face_area(*f as usize) as f64 / v.len().max(1) as f64;
        for k in 0..v.len() {
            let (p, q) = (m.positions[v[k] as usize], m.positions[v[(k + 1) % v.len()] as usize]);
            let p: [f64; 3] = std::array::from_fn(|i| (p[i] as f64 + q[i] as f64) / 2.);
            w += a;
            (0..3).for_each(|i| c[i] += a * p[i]);
            for (i, (x, y)) in [(0, 0), (1, 1), (2, 2), (0, 1), (0, 2), (1, 2)].into_iter().enumerate() { s[i] += a * p[x] * p[y] }
        }
    }
    let w = w.max(1e-12);
    let at = c.map(|x| x / w);
    let cov = |k: usize, x: usize, y: usize| s[k] / w - at[x] * at[y];
    let found = super::paint::ways([[cov(0, 0, 0), cov(3, 0, 1), cov(4, 0, 2)], [cov(3, 0, 1), cov(1, 1, 1), cov(5, 1, 2)], [cov(4, 0, 2), cov(5, 1, 2), cov(2, 2, 2)]]);
    // Flat sides say which way it lies better than its weight does.
    let flat = |axes: &[V3; 3]| each.iter().filter(|(_, _, n)| axes.iter().any(|a| dot(*a, *n).abs() > 0.95)).map(|x| x.0).sum::<f64>() / each.iter().map(|x| x.0).sum::<f64>().max(1e-12);
    let square = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
    let (a, b) = (flat(&found), flat(&square));
    let (mut axes, share) = if b > a + 0.02 { (square, b) } else { (found, a) };
    let span = |a: V3| faces.iter().flat_map(|f| m.face_verts(*f as usize).iter()).fold((f32::MAX, f32::MIN), |(lo, hi), v| { let x = dot(m.positions[*v as usize], a); (lo.min(x), hi.max(x)) });
    if axes == square {
        let mut by = axes.map(|a| { let (lo, hi) = span(a); (hi - lo, a) });
        by.sort_by(|x, y| y.0.total_cmp(&x.0));
        axes = [by[0].1, by[1].1, unit(cross(by[0].1, by[1].1))];
    }
    let spans = axes.map(span);
    let size = spans.map(|(lo, hi)| (hi - lo).max(1e-6));
    let mid = (0..3).fold([0.; 3], |s, k| add(s, mul(axes[k], (spans[k].0 + spans[k].1) / 2.)));
    // A round bar has about half its side within that of some way; a chest's half-round lid is as wide as two of its heights.
    let is_flat = share > if size[1] < 1.5 * size[2] { 0.62 } else { 0.35 };
    let cut = !is_flat || size[2] <= 0.12 || (size[1] <= 0.36 && size[0] >= 2.2 * size[1]);
    let grooves = [1, 2].map(|k| if is_flat && size[k] > 0.10 && (k == 1 || !cut) { grooves(&each, axes[k], spans[k].0, size, k) } else { Vec::new() });
    Plank { mid, axes, size, cut, flat: is_flat, grooves, seed: hash(i as i32, 11, 5, 77) }
}

/// Grooves cut across a way: places where walls that look either way along it stand close together all round the thing.
fn grooves(each: &[(f64, V3, V3)], a: V3, from: f32, size: [f32; 3], k: usize) -> Vec<f32> {
    const BIN: f32 = 0.003;
    let n = ((size[k] / BIN).ceil() as usize).clamp(1, 4000);
    let mut wall = [vec![0f64; n], vec![0f64; n]];
    for (area, c, face) in each {
        let d = dot(*face, a);
        if d.abs() > 0.55 { wall[usize::from(d > 0.)][(((dot(*c, a) - from) / BIN) as usize).min(n - 1)] += area }
    }
    let round = 2. * (size[0] + size[3 - k]) as f64;
    let near = |w: &[f64], i: usize| w[i.saturating_sub(2)..(i + 3).min(n)].iter().sum::<f64>();
    // As much wall as a groove of a millimetre all round has, and no more than one of three centimetres.
    let deep = |i: usize| { let (x, y) = (near(&wall[0], i), near(&wall[1], i)); let (lo, hi) = (x.min(y), x.max(y)); if lo > 0.0010 * round && hi < 0.03 * round && hi < 4. * lo { lo } else { 0. } };
    let edge = (0.012f32.max(0.05 * size[k]) / BIN) as usize;
    let mut out: Vec<f32> = Vec::new();
    let mut i = edge;
    while i + edge < n {
        let to = (i + 7).min(n - edge);
        let best = (i..to).max_by(|x, y| deep(*x).total_cmp(&deep(*y)).then(y.cmp(x))).unwrap_or(i);
        if deep(best) > 0. { out.push((best as f32 + 0.5) * BIN); i = best + 8 } else { i = to }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn boxed(size: [f32; 3]) -> Mesh {
        let p: Vec<V3> = (0..8).map(|i| std::array::from_fn(|k| if i >> k & 1 == 1 { size[k] / 2. } else { -size[k] / 2. })).collect();
        let f = [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]];
        Mesh::from_triangles(p, &f.iter().flat_map(|q: &[u32; 4]| [[q[0], q[1], q[2]], [q[0], q[2], q[3]]]).collect::<Vec<_>>())
    }

    fn only(size: [f32; 3]) -> Plank {
        let p = Planks::new(&boxed(size), |_| true);
        assert_eq!(p.all.len(), 1);
        p.all[0].clone()
    }

    #[test]
    fn a_board_ends_in_rings_and_a_chest_in_boards() {
        let board = only([1.2, 0.2, 0.03]);
        assert!(board.cut && board.end([1., 0., 0.]) == 1. && board.end([0., 0., 1.]) == 0.);
        assert_eq!(board.at([0., 0.02, 0.015], [0., 0., 1.], WIDE).off, f32::MAX, "one board has no line in it");
        let chest = only([0.8, 0.48, 0.36]);
        assert!(!chest.cut && chest.end([1., 0., 0.]) == 0.);
        assert!(dot(chest.along([1., 0., 0.]), [0., 1., 0.]).abs() > 0.99, "its end wall's boards lie across it");
        let post = only([0.2, 0.2, 2.4]);
        assert!(post.cut && post.end([0., 0., 1.]) == 1.);
    }

    #[test]
    fn a_wide_thing_is_of_boards_no_wider_than_a_tree() {
        let table = only([1.6, 0.8, 0.04]);
        let seeds: std::collections::BTreeSet<u32> = (0..160).map(|i| table.at([0.1, -0.399 + i as f32 * 0.005, 0.02], [0., 0., 1.], WIDE).seed).collect();
        assert_eq!(seeds.len(), 5);
        assert!((0..800).any(|i| table.at([0.1, -0.4 + i as f32 * 0.001, 0.02], [0., 0., 1.], WIDE).off < 0.001));
        assert!((0..800).all(|i| table.at([0.1, -0.4 + i as f32 * 0.001, 0.02], [0., 0., 1.], WHOLE).off == f32::MAX), "unless told it is one");
    }

    #[test]
    fn a_sheet_of_boards_comes_out_even() {
        for y in [0., 0.03, 0.31, 0.777] {
            let (a, b) = (on_sheet([0.2, y, 0.], 1.2, WIDE, 4), on_sheet([0.2, y + 1.2, 0.], 1.2, WIDE, 4));
            assert!(a.seed == b.seed && (a.p[1] - b.p[1]).abs() < 1e-5 && (a.off - b.off).abs() < 1e-5);
        }
    }
}
