//! What a body's skin is the surface of: bars, eggs and limbs whose outline is given all the way
//! along, melted into each other in the order they are said, then raised and dented where a muscle,
//! a bone or a fold shows. All are places in the model; a number below zero is inside.

use super::super::grow::Form;
use super::roll::Roll;
use super::strand::Strand;
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};

/// How wide a limb is at a place along it: outward, inward, ahead and behind its line, how far that
/// line lies outward and ahead of the bone, and how square it is (2 is an ellipse).
#[derive(Debug, Clone, Copy)]
pub struct Ring {
    pub at: f32,
    pub r: [f32; 4],
    pub off: [f32; 2],
    pub square: f32,
}

/// A limb: its outline read along a straight line from `a`.
#[derive(Debug, Clone)]
pub struct Limb {
    a: V3,
    dir: V3,
    out: V3,
    front: V3,
    from: f32,
    to: f32,
    /// How far its two ends stand out.
    ends: [f32; 2],
    table: Vec<([f32; 4], [f32; 2], f32)>,
    most: f32,
}

const STEPS: usize = 40;

/// A smooth curve through `n` values that never swings past them, `t` lying between the `k`th and the next.
pub fn smooth(n: usize, at: &dyn Fn(usize) -> f32, of: &dyn Fn(usize) -> f32, k: usize, t: f32) -> f32 {
    let h = (at(k + 1) - at(k)).max(1e-6);
    let slope = |i: usize| -> f32 {
        if i == 0 || i + 1 == n { return 0. }
        let (s, u) = ((of(i) - of(i - 1)) / (at(i) - at(i - 1)).max(1e-6), (of(i + 1) - of(i)) / (at(i + 1) - at(i)).max(1e-6));
        if s * u <= 0. { 0. } else { 2. * s * u / (s + u) }
    };
    let x = ((t - at(k)) / h).clamp(0., 1.);
    let (x2, x3) = (x * x, x * x * x);
    (2. * x3 - 3. * x2 + 1.) * of(k) + (x3 - 2. * x2 + x) * h * slope(k) + (3. * x2 - 2. * x3) * of(k + 1) + (x3 - x2) * h * slope(k + 1)
}

impl Limb {
    /// `out` need not be square to the line. Rings are at metres along it, in order.
    pub fn new(a: V3, dir: V3, out: V3, rings: &[Ring], ends: [f32; 2]) -> Limb {
        let dir = unit(dir);
        let out = unit(sub(out, mul(dir, dot(out, dir))));
        let front = relay_mesh::math::cross(dir, out);
        let (from, to) = (rings[0].at, rings[rings.len() - 1].at);
        let get = |k: usize, t: f32, of: &dyn Fn(&Ring) -> f32| smooth(rings.len(), &|i| rings[i].at, &|i| of(&rings[i]), k, t);
        let table: Vec<_> = (0..=STEPS).map(|i| {
            let t = from + (to - from) * i as f32 / STEPS as f32;
            let k = rings.windows(2).position(|w| t <= w[1].at).unwrap_or(rings.len() - 2);
            (std::array::from_fn(|j| get(k, t, &|r| r.r[j])), std::array::from_fn(|j| get(k, t, &|r| r.off[j])), get(k, t, &|r| r.square))
        }).collect();
        let most = table.iter().map(|(r, o, _)| r.iter().copied().fold(0., f32::max) + o[0].abs() + o[1].abs()).fold(0., f32::max).max(ends[0]).max(ends[1]);
        Limb { a, dir, out, front, from, to, ends, table, most }
    }

    fn far(&self, p: V3) -> f32 {
        let d = sub(p, self.a);
        let along = dot(d, self.dir);
        let t = along.clamp(self.from, self.to);
        let x = (t - self.from) / (self.to - self.from) * STEPS as f32;
        let i = (x as usize).min(STEPS - 1);
        let k = x - i as f32;
        let (a, b) = (&self.table[i], &self.table[i + 1]);
        let mix = |x: f32, y: f32| x + (y - x) * k;
        let (u, v) = (dot(d, self.out) - mix(a.1[0], b.1[0]), dot(d, self.front) - mix(a.1[1], b.1[1]));
        let ru = if u > 0. { mix(a.0[0], b.0[0]) } else { mix(a.0[1], b.0[1]) }.max(1e-4);
        let rv = if v > 0. { mix(a.0[2], b.0[2]) } else { mix(a.0[3], b.0[3]) }.max(1e-4);
        let end = if along < self.from { self.ends[0] } else { self.ends[1] }.max(1e-4);
        round_off(u / ru, v / rv, (along - t) / end, [ru, rv, end], mix(a.2, b.2))
    }

    fn bounds(&self) -> (V3, V3) {
        let e = [add(self.a, mul(self.dir, self.from)), add(self.a, mul(self.dir, self.to))];
        (std::array::from_fn(|k| e[0][k].min(e[1][k]) - self.most), std::array::from_fn(|k| e[0][k].max(e[1][k]) + self.most))
    }
}

/// A shape alike on both sides, known by how far off it is at the points of a grid over its left half.
#[derive(Debug, Clone)]
pub struct Cast {
    pub lo: V3,
    pub cell: f32,
    pub n: [usize; 3],
    pub far: std::sync::Arc<Vec<f32>>,
}

impl Cast {
    pub fn far(&self, p: V3) -> f32 {
        let q = [p[0].abs(), p[1], p[2]];
        let mut off = 0f32;
        let (mut i, mut t) = ([0usize; 3], [0f32; 3]);
        for k in 0..3 {
            let x = (q[k] - self.lo[k]) / self.cell;
            let c = x.clamp(0., (self.n[k] - 1) as f32 - 1e-3);
            off += (x - c) * (x - c);
            i[k] = c as usize;
            t[k] = c - i[k] as f32;
        }
        let at = |x: usize, y: usize, z: usize| self.far[((i[2] + z) * self.n[1] + i[1] + y) * self.n[0] + i[0] + x];
        let mix = |a: f32, b: f32, t: f32| a + (b - a) * t;
        let row = |y: usize, z: usize| mix(at(0, y, z), at(1, y, z), t[0]);
        let flat = |z: usize| mix(row(0, z), row(1, z), t[1]);
        mix(flat(0), flat(1), t[2]) + off.sqrt() * self.cell
    }

    fn bounds(&self) -> (V3, V3) {
        let hi: V3 = std::array::from_fn(|k| self.lo[k] + (self.n[k] - 1) as f32 * self.cell);
        ([-hi[0], self.lo[1], self.lo[2]], hi)
    }
}

/// How wide a [`Path`] is at one of its places: outward, inward, over and under its line, and how square.
#[derive(Debug, Clone, Copy)]
pub struct Node {
    pub at: V3,
    pub r: [f32; 4],
    pub square: f32,
}

#[derive(Debug, Clone, Copy)]
struct Knot {
    at: V3,
    along: V3,
    out: V3,
    over: V3,
    r: [f32; 4],
    square: f32,
}

/// An outline along a curve: a trunk, a neck, a leg through its joints, a tail.
#[derive(Debug, Clone)]
pub struct Path {
    knots: Vec<Knot>,
    ends: [f32; 2],
    most: f32,
}

/// Knots from one place of a path to the next.
const KNOTS: usize = 6;

impl Path {
    /// `over`: which way is up from its line, anywhere along it; what is outward is then toward +x.
    pub fn new(nodes: &[Node], over: V3, ends: [f32; 2]) -> Path {
        let mut p = Path::laid(nodes, &vec![over; nodes.len()], ends);
        p.knots.iter_mut().filter(|k| k.out[0] < 0.).for_each(|k| k.out = mul(k.out, -1.));
        p
    }

    /// The same where which way is up changes along it, a way for each node: a muscle that winds round a limb. What is outward
    /// never turns over from one knot to the next, as it would where it goes from left to right: it is as wide to both sides.
    pub fn laid(nodes: &[Node], over: &[V3], ends: [f32; 2]) -> Path {
        let n = nodes.len();
        let mut far = vec![0f32; n];
        for i in 1..n { far[i] = far[i - 1] + len(sub(nodes[i].at, nodes[i - 1].at)).max(1e-5) }
        let place = |i: i64| -> V3 {
            // One more at each end, as far on as the last two are apart.
            if i < 0 { sub(mul(nodes[0].at, 2.), nodes[1].at) } else if i as usize >= n { sub(mul(nodes[n - 1].at, 2.), nodes[n - 2].at) } else { nodes[i as usize].at }
        };
        let mut knots: Vec<Knot> = Vec::with_capacity((n - 1) * KNOTS + 1);
        for i in 0..n - 1 {
            let (a, b, c, d) = (place(i as i64 - 1), place(i as i64), place(i as i64 + 1), place(i as i64 + 2));
            let h = far[i + 1] - far[i];
            // Its slopes by how far apart its neighbours are, so that uneven steps make no loops.
            let (h0, h2) = (len(sub(b, a)).max(1e-5), len(sub(d, c)).max(1e-5));
            let m = |p: V3, q: V3, r: V3, u: f32, v: f32| -> V3 { std::array::from_fn(|k| ((q[k] - p[k]) / u * v + (r[k] - q[k]) / v * u) / (u + v)) };
            let (m0, m1) = (m(a, b, c, h0, h), m(b, c, d, h, h2));
            for s in 0..if i + 2 == n { KNOTS + 1 } else { KNOTS } {
                let x = s as f32 / KNOTS as f32;
                let (x2, x3) = (x * x, x * x * x);
                let at: V3 = std::array::from_fn(|k| (2. * x3 - 3. * x2 + 1.) * b[k] + (x3 - 2. * x2 + x) * h * m0[k] + (3. * x2 - 2. * x3) * c[k] + (x3 - x2) * h * m1[k]);
                let of = |f: &dyn Fn(&Node) -> f32| smooth(n, &|i| far[i], &|i| f(&nodes[i]), i, far[i] + x * h);
                knots.push(Knot { at, along: [0.; 3], out: [0.; 3], over: [0.; 3], r: std::array::from_fn(|k| of(&|n| n.r[k])), square: of(&|n| n.square) });
            }
        }
        let last = knots.len() - 1;
        for i in 0..=last {
            let along = unit(sub(knots[(i + 1).min(last)].at, knots[i.saturating_sub(1)].at));
            let k = (i / KNOTS).min(n - 2);
            let over = relay_mesh::math::lerp(over[k], over[k + 1], (i - k * KNOTS) as f32 / KNOTS as f32);
            let up = unit(sub(over, mul(along, dot(over, along))));
            let out = relay_mesh::math::cross(along, up);
            let k = &mut knots[i];
            (k.along, k.over, k.out) = (along, up, out);
        }
        let most = knots.iter().map(|k| k.r.iter().copied().fold(0., f32::max)).fold(0., f32::max).max(ends[0]).max(ends[1]);
        Path { knots, ends, most }
    }

    /// The place along it nearest to a point: which knot, how far to the next, and how far off.
    fn nearest(&self, p: V3) -> (usize, f32, f32) {
        let mut best = (0, 0., f32::MAX);
        for (i, w) in self.knots.windows(2).enumerate() {
            let (d, e) = (sub(w[1].at, w[0].at), sub(p, w[0].at));
            let t = (dot(e, d) / dot(d, d).max(1e-12)).clamp(0., 1.);
            let o = sub(e, mul(d, t));
            let far = dot(o, o);
            if far < best.2 { best = (i, t, far) }
        }
        best
    }

    /// How far along it the nearest place is, from 0 to 1, by its knots.
    pub fn along(&self, p: V3) -> f32 {
        let (i, t, _) = self.nearest(p);
        (i as f32 + t) / (self.knots.len() - 1) as f32
    }

    fn far(&self, p: V3) -> f32 {
        let (i, t, _) = self.nearest(p);
        let (a, b) = (&self.knots[i], &self.knots[i + 1]);
        let mix = |x: f32, y: f32| x + (y - x) * t;
        let of = |f: &dyn Fn(&Knot) -> V3| -> V3 { let (x, y) = (f(a), f(b)); std::array::from_fn(|k| mix(x[k], y[k])) };
        let d = sub(p, of(&|k| k.at));
        let (u, v) = (dot(d, of(&|k| k.out)), dot(d, of(&|k| k.over)));
        let ru = if u > 0. { mix(a.r[0], b.r[0]) } else { mix(a.r[1], b.r[1]) }.max(1e-4);
        let rv = if v > 0. { mix(a.r[2], b.r[2]) } else { mix(a.r[3], b.r[3]) }.max(1e-4);
        let (first, last) = (i == 0 && t <= 0., i + 2 == self.knots.len() && t >= 1.);
        let end = if first { self.ends[0] } else { self.ends[1] }.max(1e-4);
        let w = if first || last { dot(d, of(&|k| k.along)) / end } else { 0. };
        round_off(u / ru, v / rv, w, [ru, rv, end], mix(a.square, b.square))
    }

    fn bounds(&self) -> (V3, V3) {
        self.knots.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi), k| {
            let r = k.r.iter().copied().fold(0., f32::max).max(self.ends[0].min(self.most));
            (std::array::from_fn(|i| lo[i].min(k.at[i] - r)), std::array::from_fn(|i| hi[i].max(k.at[i] + r)))
        })
    }

    fn over(&self, turn: &dyn Fn(V3) -> V3) -> Path {
        Path { knots: self.knots.iter().map(|k| Knot { at: turn(k.at), along: turn(k.along), out: turn(k.out), over: turn(k.over), ..*k }).collect(), ends: self.ends, most: self.most }
    }
}

/// How far a point is from an outline of half sizes `r`, told by its shares of them, about.
fn round_off(p: f32, q: f32, w: f32, r: [f32; 3], n: f32) -> f32 {
    let flat = if (n - 2.).abs() < 0.01 { p * p + q * q } else { (p.abs().powf(n) + q.abs().powf(n)).powf(2. / n) };
    let k0 = (flat + w * w).sqrt();
    // Its steepness there: that of an egg of the same half sizes.
    let k1 = ((p / r[0]).powi(2) + (q / r[1]).powi(2) + (w / r[2]).powi(2)).sqrt();
    if k1 < 1e-4 { -r[0].min(r[1]) } else { k0 * (k0 - 1.) / k1 }
}

#[derive(Debug, Clone)]
pub enum Shape {
    Lump(Form),
    Limb(Box<Limb>),
    Cast(Cast),
    /// A whole body's skin, both its sides.
    Stand(std::sync::Arc<super::stand::Stand>),
    Roll(Box<Roll>),
    Path(Box<Path>),
    /// A muscle that lies on what is there: to be raised.
    Strand(Box<Strand>),
}

#[derive(Debug, Clone)]
pub enum What {
    /// Melted into what there is, this far round where they meet; or out of it.
    Join(f32),
    Take(f32),
    /// No flesh of its own: it only says whose the skin near it is.
    Mark,
    /// A roll of flesh, joined as softly as it says at each place on it.
    Hang,
    /// The surface raised by so much in the middle of an egg, to nothing at its rim; less than 0 dents.
    Raise(f32),
    /// The surface raised inside the shape's box by what a function says of each place.
    Press(Press),
}

/// How far out the skin stands at a place, in metres: for what has an outline of its own, as lips have.
#[derive(Clone)]
pub struct Press(pub std::sync::Arc<dyn Fn(V3) -> f32 + Send + Sync>);

impl std::fmt::Debug for Press {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str("Press")
    }
}

/// Which part of the body a shape is of: a point belongs to the part it is nearest.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum Part {
    Trunk,
    /// Flesh of the trunk that hangs over the legs.
    Flesh,
    Head,
    Arm,
    Leg,
    /// Thumb to little finger.
    Finger(u8),
    /// Something the recipe added: it hangs on this bone.
    Own(u16),
    /// All of a body's skin in one: whose a place on it is, the [`What::Mark`]s say.
    Whole,
    /// What a beast has and a person has not: its tail, an ear, a wing's arm.
    Tail,
    Ear,
    Wing,
}

#[derive(Debug, Clone)]
pub struct Piece {
    pub shape: Shape,
    pub what: What,
    pub part: Part,
    lo: V3,
    hi: V3,
}

impl Piece {

    pub fn new(shape: Shape, what: What, part: Part) -> Piece {
        let (a, b) = match &shape {
            Shape::Lump(f) => f.bounds(),
            Shape::Limb(l) => l.bounds(),
            Shape::Cast(c) => c.bounds(),
            Shape::Stand(c) => c.bounds(),
            Shape::Roll(r) => r.bounds(),
            Shape::Path(l) => l.bounds(),
            Shape::Strand(r) => r.bounds(),
        };
        let m = match (&what, &shape) { (What::Join(m) | What::Take(m), _) => *m, (What::Hang, Shape::Roll(r)) => r.above.max(r.under), _ => 0. };
        Piece { shape, what, part, lo: a.map(|x| x - m), hi: b.map(|x| x + m) }
    }

    fn far(&self, p: V3) -> f32 {
        match &self.shape {
            Shape::Lump(f) => f.far(p),
            Shape::Limb(l) => l.far(p),
            Shape::Cast(c) => c.far(p),
            Shape::Stand(c) => c.far(p),
            Shape::Roll(r) => r.on(p).far,
            Shape::Path(l) => l.far(p),
            Shape::Strand(_) => 1.,
        }
    }

    /// The same, only to say whose the skin near it is.
    pub fn marking(self) -> Piece { Piece { what: What::Mark, ..self } }

    /// Whether it lies on the right alone.
    pub fn left_out(&self) -> bool { self.lo[0] + self.hi[0] < 0. }

    /// Whether it is flesh, not a dent or a fold in some.
    fn solid(&self) -> bool {
        matches!(self.what, What::Join(_) | What::Hang | What::Mark)
    }

    /// The same on the other side.
    pub fn across(&self) -> Piece {
        let m = |v: V3| [-v[0], v[1], v[2]];
        let shape = match &self.shape {
            Shape::Lump(Form::Bar { a, b, ra, rb }) => Shape::Lump(Form::Bar { a: m(*a), b: m(*b), ra: *ra, rb: *rb }),
            Shape::Lump(Form::Egg { at, r, turn }) => Shape::Lump(Form::Egg { at: m(*at), r: *r, turn: turn.map(m) }),
            Shape::Limb(l) => Shape::Limb(Box::new(Limb { a: m(l.a), dir: m(l.dir), out: m(l.out), front: m(l.front), ..(**l).clone() })),
            Shape::Cast(c) => Shape::Cast(c.clone()),
            Shape::Stand(c) => Shape::Stand(c.clone()),
            Shape::Roll(r) => Shape::Roll(Box::new(r.across())),
            Shape::Path(l) => Shape::Path(Box::new(l.over(&m))),
            Shape::Strand(r) => Shape::Strand(Box::new(r.across())),
        };
        let what = match &self.what { What::Press(h) => { let h = h.0.clone(); What::Press(Press(std::sync::Arc::new(move |p| h([-p[0], p[1], p[2]])))) } w => w.clone() };
        Piece { shape, what, part: self.part, lo: [-self.hi[0], self.lo[1], self.lo[2]], hi: [-self.lo[0], self.hi[1], self.hi[2]] }
    }
}

/// Melts two distances into one over `k` metres.
fn melt(a: f32, b: f32, k: f32) -> f32 {
    let h = (k - (a - b).abs()).max(0.) / k.max(1e-6);
    a.min(b) - h * h * k * 0.25
}

const BLOCK: f32 = 0.05;

/// All the pieces, with those that matter in each small block of space.
pub struct Field {
    pub pieces: Vec<Piece>,
    lo: V3,
    n: [usize; 3],
    near: Vec<Vec<u16>>,
    block: f32,
}

impl Field {
    pub fn new(pieces: Vec<Piece>) -> Field {
        let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
        for p in pieces.iter().filter(|p| p.solid()) {
            (0..3).for_each(|k| { lo[k] = lo[k].min(p.lo[k]); hi[k] = hi[k].max(p.hi[k]); });
        }
        let block = BLOCK * ((hi[2] - lo[2]) / 1.8).max(0.05);
        let lo = lo.map(|x| x - block);
        let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] + block - lo[k]) / block).ceil() as usize);
        // One is felt as far off as the widest melt of those that come after it by its side: cut off nearer, the skin
        // has a step there.
        let melts = |p: &Piece| match (&p.what, &p.shape) { (What::Join(k) | What::Take(k), Shape::Lump(_) | Shape::Limb(_) | Shape::Path(_)) => *k, _ => 0. };
        let felt: Vec<(V3, V3)> = pieces.par_iter().enumerate().map(|(i, p)| {
            if melts(p) <= 0. { return (p.lo, p.hi) }
            let more = pieces[i + 1..].iter().map(|q| (melts(q) - melts(p), q)).filter(|(k, q)| *k > 0. && (0..3).all(|x| p.lo[x] < q.hi[x] && p.hi[x] > q.lo[x])).fold(0f32, |a, (k, _)| a.max(k));
            (p.lo.map(|x| x - more), p.hi.map(|x| x + more))
        }).collect();
        let near = (0..n[0] * n[1] * n[2]).into_par_iter().map(|i| {
            let c = [i % n[0], i / n[0] % n[1], i / n[0] / n[1]];
            let a: V3 = std::array::from_fn(|k| lo[k] + (c[k] as f32 - 0.6) * block);
            let b = a.map(|x| x + block * 2.2);
            felt.iter().enumerate().filter(|(i, p)| (0..3).all(|k| p.0[k] < b[k] && p.1[k] > a[k]) && match &pieces[*i].shape {
                // One that goes round the body is in few of the blocks its box has.
                Shape::Roll(r) => r.about(mul(add(a, b), 0.5)) < 1.1 * 1.8 * block + r.above.max(2. * block),
                _ => true,
            }).map(|(i, _)| i as u16).collect()
        }).collect();
        Field { pieces, lo, n, near, block }
    }

    pub fn bounds(&self) -> (V3, V3) {
        (self.lo, std::array::from_fn(|k| self.lo[k] + self.n[k] as f32 * self.block))
    }

    /// The box round the pieces of some parts.
    pub fn round(&self, is: impl Fn(Part) -> bool) -> (V3, V3) {
        self.pieces.iter().filter(|p| is(p.part) && p.solid()).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p.lo[k])), std::array::from_fn(|k| b[k].max(p.hi[k]))))
    }

    fn close(&self, p: V3) -> &[u16] {
        let c: [i64; 3] = std::array::from_fn(|k| ((p[k] - self.lo[k]) / self.block).floor() as i64);
        if (0..3).any(|k| c[k] < 0 || c[k] >= self.n[k] as i64) {
            return &[];
        }
        &self.near[(c[2] as usize * self.n[1] + c[1] as usize) * self.n[0] + c[0] as usize]
    }

    /// How far a place is from the skin, about; below zero inside. Far from it, only far.
    pub fn at(&self, p: V3) -> f32 {
        self.of(p, self.close(p), true)
    }

    /// The same of some pieces only. `slits`: with those too narrow to be seen filled.
    fn of(&self, p: V3, close: &[u16], slits: bool) -> f32 {
        let mut d = 1f32;
        for (n, i) in close.iter().enumerate() {
            let q = &self.pieces[*i as usize];
            d = match &q.what {
                What::Join(k) => melt(d, q.far(p), *k),
                What::Take(k) => -melt(-d, q.far(p), *k),
                What::Mark => d,
                What::Hang => {
                    let Shape::Roll(r) = &q.shape else { continue };
                    // Between two walls that face each other nothing is seen, and a slit narrower than the skin's
                    // triangles has them go through each other: there it is flesh. A crease that opens stays a line.
                    let wide = if q.part == Part::Head { 0.5 } else { 1. } * self.block;
                    let Some(on) = r.within(p, d + r.above.max(r.under).max(0.62 * wide)) else { continue };
                    let mut k = r.melt(on.up);
                    let gap = d + on.far;
                    if slits && gap < wide * 1.2 && d > -0.15 * wide && on.far > -0.15 * wide {
                        // Felt over some way: a jump in what it says would be a step in the skin.
                        let e = 0.26 * wide;
                        let facing = ((d - self.of(add(p, mul(on.out, e)), &close[..n], false)) / e).clamp(0., 1.);
                        k = k.max(0.62 * wide * facing * (1. - gap.max(0.) / (1.2 * wide)));
                    }
                    melt(d, on.far, k)
                }
                What::Press(h) => if (0..3).all(|k| p[k] > q.lo[k] && p[k] < q.hi[k]) { d - h.0(p) } else { d },
                What::Raise(h) => {
                    if let Shape::Strand(r) = &q.shape { d -= h * r.at(p); continue }
                    let Shape::Lump(Form::Egg { at, r, turn }) = &q.shape else { continue };
                    let v = sub(p, *at);
                    let s: f32 = (0..3).map(|k| (dot(turn[k], v) / r[k]).powi(2)).sum();
                    if s >= 1. { d } else { d - h * (1. - s) * (1. - s) }
                }
            };
        }
        d
    }

    /// Which way out is, and how steep the field is there.
    pub fn slope(&self, p: V3, e: f32) -> V3 {
        std::array::from_fn(|k| { let (mut q, mut r) = (p, p); q[k] += e; r[k] -= e; (self.at(q) - self.at(r)) / (2. * e) })
    }

    /// The nearest place on the skin, about.
    pub fn onto(&self, p: V3, e: f32, most: f32) -> V3 {
        self.steps(p, e, most, 3)
    }

    /// The same in so many steps: each is nearer.
    pub fn steps(&self, p: V3, e: f32, most: f32, steps: usize) -> V3 {
        let mut p = p;
        for _ in 0..steps {
            let d = self.at(p);
            if d.abs() < e * 0.01 { break }
            let g = self.slope(p, e);
            let l = dot(g, g);
            if l < 1e-3 { break }
            let step = mul(g, d / l);
            let far = len(step);
            p = sub(p, if far > most { mul(step, most / far) } else { step });
        }
        p
    }

    /// How far a place on the skin is from a crease that a roll makes with what is under it, about; 1 with none near.
    pub fn crease(&self, p: V3) -> f32 {
        let (mut d, mut near) = (1f32, 1f32);
        for i in self.close(p) {
            let q = &self.pieces[*i as usize];
            let (far, m) = match (&q.what, &q.shape) {
                (What::Hang, Shape::Roll(r)) => { let on = r.on(p); if on.up < 0.55 { near = near.min((d - on.far).abs() + on.up * r.above * 0.5) } else { near = near.min((d - on.far).abs() + r.above) } (on.far, r.melt(on.up)) }
                (What::Join(k), _) => (q.far(p), *k),
                _ => continue,
            };
            // A later one over the crease hides it.
            if far < d - m { near = 1. }
            d = melt(d, far, m);
        }
        near
    }

    /// Where on the body what hangs at a place hangs from: the place itself where nothing does.
    pub fn from_where(&self, p: V3) -> V3 {
        let (mut d, mut best, mut out) = (1f32, 0f32, p);
        for i in self.close(p) {
            let q = &self.pieces[*i as usize];
            if let (What::Hang, Shape::Roll(r)) = (&q.what, &q.shape) {
                let on = r.on(p);
                // Nothing at the crease, where it goes with the skin beside it, all of it at the tip.
                let k = ((d - on.far) / (1.1 * on.r).max(1e-6)).clamp(0., 1.);
                if k > best {
                    best = k;
                    out = add(p, mul(on.lift, (1. - on.up) * k));
                }
                d = d.min(on.far);
            } else if q.solid() {
                d = d.min(q.far(p));
            }
        }
        out
    }

    /// How far a place is from the shapes of some parts alone, not melted.
    pub fn from_part(&self, p: V3, is: impl Fn(Part) -> bool) -> f32 {
        self.close(p).iter().map(|i| &self.pieces[*i as usize]).filter(|q| q.solid() && is(q.part)).map(|q| q.far(p)).fold(1., f32::min)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_path_is_as_wide_as_its_nodes_round_a_bend() {
        let node = |at: V3, over: f32| Node { at, r: [0.05, 0.05, over, 0.06], square: 2. };
        let l = Path::new(&[node([0., 0.4, 0.], 0.1), node([0., 0., 0.], 0.1), node([0., -0.3, 0.3], 0.1)], [0., 0., 1.], [0.05; 2]);
        for (p, want) in [([0., 0.3, 0.1], 0.), ([0., 0.3, -0.06], 0.), ([0.05, 0.3, 0.], 0.), ([0.09, 0.3, 0.], 0.04), ([0., 0.45, 0.], 0.)] {
            assert!((l.far(p) - want).abs() < 0.012, "{p:?} {}", l.far(p));
        }
        assert!(l.far([0., -0.15, 0.13]) < -0.03 && l.along([0., 0.4, 0.]) < 0.01 && l.along([0., -0.3, 0.3]) > 0.99);
        let p = Piece::new(Shape::Path(Box::new(l)), What::Join(0.01), Part::Trunk);
        assert!((p.across().far([-0.05, 0.3, 0.])).abs() < 0.006);
    }

    #[test]
    fn a_limb_is_as_wide_as_its_rings() {
        let ring = |at, r: f32| Ring { at, r: [r, r * 0.5, r, r], off: [0.; 2], square: 2. };
        let l = Limb::new([0.; 3], [0., 0., -1.], [1., 0., 0.], &[ring(0., 0.1), ring(0.2, 0.06), ring(0.4, 0.05)], [0.05; 2]);
        let f = Field::new(vec![Piece::new(Shape::Limb(Box::new(l.clone())), What::Join(0.01), Part::Leg)]);
        for (p, want) in [([0.06, 0., -0.2], 0.), ([-0.03, 0., -0.2], 0.), ([0., 0., 0.05], 0.), ([0.1, 0., -0.2], 0.04)] {
            assert!((l.far(p) - want).abs() < 0.004, "{p:?} {}", l.far(p));
        }
        // Put back on it from either side.
        assert!(f.at(f.onto([0.09, 0.02, -0.1], 0.001, 0.05)).abs() < 1e-3 && f.at([0.; 3]) < -0.03);
        assert!((f.pieces[0].across().far([-0.06, 0., -0.2])).abs() < 0.004);
    }
}
