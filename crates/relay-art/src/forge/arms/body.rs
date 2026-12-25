//! What a weapon's parts are drawn with: patches over a grid of points, each corner laid out flat as it is made, whose
//! turns are smooth within a patch and an edge between two of different kinds, as a ground bevel meets a flat.

use crate::forge::loft::{Skin, USED};
use crate::ornament::STRIP;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::f32::consts::{PI, TAU};
use std::sync::Arc;

pub type V2 = [f32; 2];

/// How a patch turns from face to face.
#[derive(Clone, Copy, PartialEq)]
pub enum Kind {
    /// By its angle.
    Angle,
    /// Every turn is an edge: a cut gem.
    Hard,
    /// Smooth in itself, with an edge to any other number.
    Soft(u8),
}

impl Kind {
    fn says(self) -> f32 { match self { Kind::Angle => 0., Kind::Hard => -1., Kind::Soft(k) => 1. + f32::from(k) } }
}

/// How a patch is laid out flat.
#[derive(Clone, Copy)]
pub enum Lay {
    /// Unrolled along its rows; long ones go on beside themselves.
    Strip,
    /// As it is seen along the cross of these two ways, with room for an ornament.
    Panel(V3, V3),
    /// The same with none.
    Flat(V3, V3),
}

/// Triangles of one stuff on one moving part.
#[derive(Default, Clone)]
pub struct Body {
    pub pts: Vec<V3>,
    tris: Vec<[u32; 3]>,
    say: Vec<V3>,
    soft: Vec<f32>,
    wear: Vec<f32>,
    used: Vec<f32>,
    strip: f32,
    panel: f32,
    /// How worn what is made next is, and how much a hand or the ground rubs it, 0 to 1.
    pub rub: f32,
    pub held: f32,
    /// What of it is ground bright, a stuff of its own.
    pub keen: Option<Box<Body>>,
    /// How long a piece of it may be in the picture before the next one goes beside it, metres; 0: half a metre. One long thin piece
    /// leaves most of a square empty, and all the rest is as coarse as it has to be.
    pub cut: f32,
}

impl Body {
    /// Its triangles, as places of its points.
    pub fn tris(&self) -> &[[u32; 3]] { &self.tris }

    pub fn is_empty(&self) -> bool { self.tris.is_empty() }

    fn points(&mut self, p: impl IntoIterator<Item = V3>) -> u32 {
        let first = self.pts.len();
        self.pts.extend(p);
        self.used.resize(self.pts.len(), self.held);
        first as u32
    }

    fn tri(&mut self, t: [u32; 3], say: [V3; 3], kind: Kind) {
        let p = t.map(|v| self.pts[v as usize]);
        if len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) < 1e-11 { return }
        self.tris.push(t);
        self.say.extend(say);
        self.soft.push(kind.says());
        self.wear.push(self.rub);
    }

    fn number(&mut self, fits: bool) -> f32 { if fits { self.panel += 1.; -self.panel } else { self.strip += 1.; self.strip } }

    /// A skin over rows of points that looks the way `out` says at its places. `shut`: the last of each row is joined to its first.
    pub fn patch(&mut self, rows: &[Vec<V3>], shut: bool, kind: Kind, lay: Lay, out: &dyn Fn(V3) -> V3) {
        let n = rows.first().map_or(0, Vec::len);
        if n < 2 || rows.len() < 2 { return }
        let first = self.points(rows.iter().flatten().copied()) as usize;
        let m = if shut { n } else { n - 1 };
        // Which way its faces look when they are taken as they come.
        let mut agree = 0f32;
        for w in rows.windows(2) {
            for i in 0..m {
                let k = (i + 1) % n;
                let c = cross(sub(w[1][k], w[0][i]), sub(w[1][i], w[0][k]));
                agree += dot(c, unit(out(mul(add(add(w[0][i], w[0][k]), add(w[1][i], w[1][k])), 0.25))));
            }
        }
        let turn = agree < 0.;
        let fits = matches!(lay, Lay::Panel(..));
        // A ring that is longer than a picture is well filled with goes into it in lengths, side by side.
        let far = if shut && matches!(lay, Lay::Strip) { (0..n).map(|i| len(sub(rows[0][(i + 1) % n], rows[0][i]))).sum::<f32>() } else { 0. };
        let lengths = if far > 0.7 { (far / 0.5).ceil() as usize } else { 1 };
        let numbers = |b: &mut Body| -> f32 { let first = b.number(fits); for _ in 1..lengths { b.number(fits); } first };
        let mut number = numbers(self);
        let round = |r: &[V3]| -> Vec<f32> { let mut x = vec![0f32]; for i in 0..m { x.push(x[i] + len(sub(r[(i + 1) % n], r[i]))) } let half = x[m] / 2.; x.iter().map(|v| v - half).collect() };
        let mut was = round(&rows[0]);
        let (mut along, mut start) = (0f32, 0f32);
        for j in 1..rows.len() {
            let now = round(&rows[j]);
            let next = along + (0..n).map(|i| len(sub(rows[j][i], rows[j - 1][i]))).sum::<f32>() / n as f32;
            for i in 0..m {
                let k = (i + 1) % n;
                let id = [first + (j - 1) * n + i, first + (j - 1) * n + k, first + j * n + i, first + j * n + k].map(|v| v as u32);
                let p = id.map(|v| self.pts[v as usize]);
                let piece = i * lengths / m;
                let (from, to) = ((piece * m).div_ceil(lengths), ((piece + 1) * m).div_ceil(lengths));
                let (own, a, b) = (number + piece as f32, (was[from] + was[to]) / 2., (now[from] + now[to]) / 2.);
                let q: [V3; 4] = match lay {
                    Lay::Strip => [[was[i] - a, along - start, own], [was[i + 1] - a, along - start, own], [now[i] - b, next - start, own], [now[i + 1] - b, next - start, own]],
                    Lay::Panel(a, b) | Lay::Flat(a, b) => p.map(|p| [dot(p, a), dot(p, b), number]),
                };
                let two = if len(sub(p[0], p[3])) <= len(sub(p[1], p[2])) * 1.002 { [[0, 1, 3], [0, 3, 2]] } else { [[0, 1, 2], [1, 3, 2]] };
                for t in two {
                    let t = if turn { [t[0], t[2], t[1]] } else { t };
                    self.tri(t.map(|c| id[c]), t.map(|c| q[c]), kind);
                }
            }
            was = now;
            along = next;
            if matches!(lay, Lay::Strip) && along - start > if self.cut > 0. { self.cut } else { 0.5 } && j + 1 < rows.len() { number = numbers(self); start = along }
        }
    }

    /// Closes a ring about its middle.
    pub fn cap(&mut self, ring: &[V3], out: V3, kind: Kind) {
        let n = ring.len();
        if n < 3 { return }
        let mid = mul(ring.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / n as f32);
        let x = unit(cross(out, if out[2].abs() < 0.9 { [0., 0., 1.] } else { [0., 1., 0.] }));
        let y = cross(out, x);
        let number = self.number(false);
        let first = self.points(ring.iter().copied().chain([mid]));
        let q = |p: V3| [dot(sub(p, mid), x), dot(sub(p, mid), y), number];
        let turn = (0..n).fold(0f32, |s, i| s + dot(cross(sub(ring[i], mid), sub(ring[(i + 1) % n], mid)), out)) < 0.;
        for i in 0..n {
            let (a, b) = if turn { ((i + 1) % n, i) } else { (i, (i + 1) % n) };
            self.tri([first + n as u32, first + a as u32, first + b as u32], [q(mid), q(ring[a]), q(ring[b])], kind);
        }
    }

    /// Turned about `up` from `at`: (out, up) from one end to the other, closed at both. `side` is where it begins; `flat` presses it across that.
    #[allow(clippy::too_many_arguments)]
    pub fn turned(&mut self, at: V3, up: V3, side: V3, prof: &[V2], n: usize, flat: f32, kind: Kind) {
        let up = unit(up);
        let side = unit(sub(side, mul(up, dot(side, up))));
        let fore = mul(cross(up, side), flat);
        let ring = |[r, z]: V2| -> Vec<V3> { (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); add(at, add(mul(up, z), add(mul(side, c * r), mul(fore, s * r)))) }).collect() };
        let rows: Vec<Vec<V3>> = prof.iter().map(|p| ring(*p)).collect();
        // One that runs up has its outside to the right.
        let area: f32 = prof.windows(2).map(|w| (w[0][0] + w[1][0]) * (w[1][1] - w[0][1])).sum();
        let turn = if area < 0. { -1. } else { 1. };
        self.sheet(&rows, turn > 0., kind);
        if prof[0][0] > 1e-6 { self.cap(&rows[0], mul(up, -turn), kind) }
        if prof[prof.len() - 1][0] > 1e-6 { self.cap(&rows[rows.len() - 1], mul(up, turn), kind) }
    }

    /// Shut rows as they come, or turned over.
    fn sheet(&mut self, rows: &[Vec<V3>], as_is: bool, kind: Kind) {
        let n = rows[0].len();
        let first = self.points(rows.iter().flatten().copied()) as usize;
        let mut number = self.number(false);
        let round = |r: &[V3]| -> Vec<f32> { let mut x = vec![0f32]; for i in 0..n { x.push(x[i] + len(sub(r[(i + 1) % n], r[i]))) } let half = x[n] / 2.; x.iter().map(|v| v - half).collect() };
        let (mut was, mut along, mut start) = (round(&rows[0]), 0f32, 0f32);
        for j in 1..rows.len() {
            let now = round(&rows[j]);
            let next = along + (0..n).map(|i| len(sub(rows[j][i], rows[j - 1][i]))).sum::<f32>() / n as f32;
            for i in 0..n {
                let k = (i + 1) % n;
                let id = [first + (j - 1) * n + i, first + (j - 1) * n + k, first + j * n + i, first + j * n + k].map(|v| v as u32);
                let p = id.map(|v| self.pts[v as usize]);
                let q = [[was[i], along - start, number], [was[i + 1], along - start, number], [now[i], next - start, number], [now[i + 1], next - start, number]];
                let two = if len(sub(p[0], p[3])) <= len(sub(p[1], p[2])) * 1.002 { [[0, 1, 3], [0, 3, 2]] } else { [[0, 1, 2], [1, 3, 2]] };
                for t in two { let t = if as_is { t } else { [t[0], t[2], t[1]] }; self.tri(t.map(|c| id[c]), t.map(|c| q[c]), kind) }
            }
            was = now;
            along = next;
            if along - start > if self.cut > 0. { self.cut } else { 0.5 } && j + 1 < rows.len() { number = self.number(false); start = along }
        }
    }

    /// A section carried along a line, its size by how far along it is; closed at its ends. `side` is the section's first way.
    pub fn sweep(&mut self, line: &[V3], side: V3, section: &dyn Fn(f32) -> Vec<V2>, kind: Kind, ends: bool) {
        let m = line.len();
        if m < 2 { return }
        let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
        let whole = far[m - 1].max(1e-9);
        let way = |i: usize| unit(sub(line[(i + 1).min(m - 1)], line[i.saturating_sub(1)]));
        let mut a = side;
        let rows: Vec<Vec<V3>> = (0..m).map(|i| {
            let w = way(i);
            a = unit(sub(a, mul(w, dot(a, w))));
            let b = cross(w, a);
            section(far[i] / whole).iter().map(|[x, y]| add(line[i], add(mul(a, *x), mul(b, *y)))).collect()
        }).collect();
        // Outward when its outline goes round to the left.
        let s = section(0.5);
        let area: f32 = (0..s.len()).map(|i| { let (p, q) = (s[i], s[(i + 1) % s.len()]); p[0] * q[1] - p[1] * q[0] }).sum();
        self.sheet(&rows, area > 0., kind);
        if ends {
            self.cap(&rows[0], mul(way(0), -1.), kind);
            self.cap(&rows[m - 1], way(m - 1), kind);
        }
    }

    /// A round bar with rounded ends.
    pub fn bar(&mut self, line: &[V3], r: &dyn Fn(f32) -> f32, n: usize) {
        let side = { let w = unit(sub(line[1], line[0])); unit(cross(w, if w[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] })) };
        self.sweep(line, side, &|k| { let r = r(k); (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [c * r, s * r] }).collect() }, Kind::Soft(0), true);
    }

    /// A rivet's or a nail's head: a dome on the surface.
    pub fn dome(&mut self, at: V3, out: V3, r: f32, high: f32, n: usize) {
        let side = if out[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] };
        self.turned(add(at, mul(unit(out), -high * 0.3)), out, side, &[[r, 0.], [r, high * 0.42], [r * 0.80, high * 0.92], [r * 0.42, high * 1.2], [0., high * 1.3]], n, 1., Kind::Soft(0));
    }

    /// A stone cut in facets, or round, standing out of its setting.
    pub fn gem(&mut self, at: V3, out: V3, r: V2, high: f32, cut: bool) {
        let side = if out[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] };
        let flat = r[1] / r[0];
        if cut {
            // Kites and stars between a girdle and a table: each row stands half a step round from the last.
            let up = unit(out);
            let a = unit(sub(side, mul(up, dot(side, up))));
            let b = mul(cross(up, a), flat);
            let high = high * 1.25;
            let row = |q: f32, z: f32, half: f32| -> Vec<V3> { (0..10).map(|i| { let (s, c) = ((i as f32 + half) / 10. * TAU).sin_cos(); add(at, add(mul(up, z), add(mul(a, c * q), mul(b, s * q)))) }).collect() };
            let rows = [row(r[0], -high * 0.3, 0.), row(r[0], high * 0.10, 0.), row(r[0] * 0.86, high * 0.52, 0.5), row(r[0] * 0.60, high * 0.92, 0.)];
            self.sheet(&rows, true, Kind::Hard);
            self.cap(&rows[3], up, Kind::Hard);
            // Shut behind: light goes through a stone, not through a shell.
            self.cap(&rows[0], mul(up, -1.), Kind::Hard);
        } else {
            let p: Vec<V2> = [[0., -high * 0.3], [r[0], -high * 0.3]].into_iter().chain((0..=6).map(|i| { let a = PI / 2. * i as f32 / 6.; [r[0] * a.cos(), high * a.sin()] })).map(|p| if p[0] < 1e-6 { [0., p[1]] } else { p }).collect();
            self.turned(at, out, side, &p, 24, flat, Kind::Soft(0));
        }
    }

    /// Its pieces in the picture are its own, not one with those of the same number in what it lies beside: the line between the two
    /// stuffs is then the edge of a piece, as sharp as the shape is, and not one of whole pixels.
    pub fn apart(&mut self) { self.say.iter_mut().for_each(|s| s[2] += s[2].signum() * if s[2] == 0. { 0. } else { 4096. }) }

    /// All of another's, put where `to` says; `over` if that turns it inside out.
    pub fn put(&mut self, o: &Body, over: bool, to: &dyn Fn(V3) -> V3) {
        let first = self.pts.len() as u32;
        self.pts.extend(o.pts.iter().map(|p| to(*p)));
        self.used.extend(&o.used);
        let (s, p) = (self.strip, self.panel);
        for (k, t) in o.tris.iter().enumerate() {
            let say = [0, 1, 2].map(|c| { let q = o.say[k * 3 + c]; [q[0], q[1], if q[2] > 0. { q[2] + s } else { q[2] - p }] });
            let c = if over { [0, 2, 1] } else { [0, 1, 2] };
            self.tris.push(c.map(|c| t[c] + first));
            self.say.extend(c.map(|c| say[c]));
        }
        self.soft.extend(&o.soft);
        self.wear.extend(&o.wear);
        self.strip += o.strip;
        self.panel += o.panel;
        if let Some(k) = &o.keen { self.keen.get_or_insert_default().put(k, over, to) }
    }

    /// What the smith's other tools make: straps, buckles, stitches.
    pub fn take(&mut self, s: Skin) {
        if s.is_empty() { return }
        let m = s.mesh();
        let (say, n) = (m.v3s(STRIP).expect("laid out"), m.vertices());
        let mut o = Body { pts: m.positions.to_vec(), used: m.f32s(USED).map_or_else(|| vec![0.; n], <[f32]>::to_vec), ..Default::default() };
        o.tris = (0..m.faces()).map(|f| { let v = m.face_verts(f); [v[0], v[1], v[2]] }).collect();
        o.soft = m.f32s("soft").map_or_else(|| vec![0.; m.faces()], <[f32]>::to_vec);
        o.wear = m.f32s("wear").map_or_else(|| vec![0.; m.faces()], <[f32]>::to_vec);
        o.strip = say.iter().fold(0f32, |a, q| a.max(q[2]));
        o.panel = say.iter().fold(0f32, |a, q| a.max(-q[2]));
        o.say = say.to_vec();
        self.put(&o, false, &|p| p);
    }

    pub fn mesh(self) -> Mesh {
        let faces = self.tris.len();
        let mut m = Mesh::from_triangles(self.pts, &self.tris);
        if self.used.iter().any(|u| *u > 0.) { m.set_layer(USED, Domain::Point, Data::F32(Arc::new(self.used))) }
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(self.say.iter().map(|s| [s[0], s[1]]).collect())));
        m.set_layer(STRIP, Domain::Corner, Data::V3(Arc::new(self.say)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(self.wear)));
        if faces > 0 && self.soft.iter().any(|s| *s != 0.) { m.set_layer("soft", Domain::Face, Data::F32(Arc::new(self.soft))) }
        m.weld(2e-7)
    }
}

pub fn ease(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }
pub fn mix(a: f32, b: f32, t: f32) -> f32 { a + (b - a) * t }
pub fn mix2(a: V2, b: V2, t: f32) -> V2 { [mix(a[0], b[0], t), mix(a[1], b[1], t)] }
/// A turned outline through these places without a corner, for what is seen against the sky: `per` steps from each to the next.
pub fn smooth(p: &[V2], per: usize) -> Vec<V2> {
    let l = crate::forge::loft::curve(&p.iter().map(|p| [p[0], p[1], 0.]).collect::<Vec<_>>(), per.max(1));
    let mut l: Vec<V2> = l.iter().map(|q| [q[0].max(0.), q[1]]).collect();
    if p[p.len() - 1][0] <= 0. { let e = l.len() - 1; l[e][0] = 0. }
    l
}
/// From `a` to `b` in `n` steps.
pub fn steps(a: f32, b: f32, n: usize) -> Vec<f32> { (0..=n.max(1)).map(|i| a + (b - a) * i as f32 / n.max(1) as f32).collect() }

/// A smooth line through places in a plane, at 0 to 1 along it.
pub struct Way { at: Vec<V2>, far: Vec<f32> }

impl Way {
    pub fn new(p: &[V2]) -> Way {
        let l = if p.len() > 2 { crate::forge::loft::curve(&p.iter().map(|p| [p[0], p[1], 0.]).collect::<Vec<_>>(), 10) } else { p.iter().map(|p| [p[0], p[1], 0.]).collect() };
        let far = std::iter::once(0.).chain(l.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
        Way { at: l.iter().map(|p| [p[0], p[1]]).collect(), far }
    }

    /// Round and back to where it began, as smooth there as anywhere: its last place is its first.
    pub fn shut(p: &[V2]) -> Way {
        let n = p.len();
        let w = Way::new(&[&p[n - 3..n - 1], p, &p[1..3]].concat());
        let (a, b) = (20, 20 + 10 * (n - 1));
        Way { at: w.at[a..=b].to_vec(), far: w.far[a..=b].iter().map(|f| f - w.far[a]).collect() }
    }

    /// Straight from place to place.
    pub fn new_line(p: &[V2]) -> Way {
        let far = std::iter::once(0.).chain(p.windows(2).scan(0f32, |a, w| { *a += (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1]); Some(*a) })).collect();
        Way { at: p.to_vec(), far }
    }

    /// Through places that are each at a share of its own.
    pub fn by(p: &[(f32, V2)]) -> Way {
        let l = crate::forge::loft::curve(&p.iter().map(|(_, p)| [p[0], p[1], 0.]).collect::<Vec<_>>(), 10);
        let far = (0..l.len()).map(|i| { let k = (i / 10).min(p.len() - 2); mix(p[k].0, p[k + 1].0, (i - k * 10) as f32 / 10.) }).collect();
        Way { at: l.iter().map(|p| [p[0], p[1]]).collect(), far }
    }

    pub fn at(&self, t: f32) -> V2 {
        let n = self.at.len();
        let x = self.far[n - 1] * t.clamp(0., 1.);
        let k = self.far.partition_point(|f| *f <= x).clamp(1, n - 1);
        mix2(self.at[k - 1], self.at[k], ((x - self.far[k - 1]) / (self.far[k] - self.far[k - 1]).max(1e-9)).clamp(0., 1.))
    }
}

/// A side of a plate: how broad its bevel is, and how thick (half) it is left where that ends.
#[derive(Clone, Copy)]
pub struct Side { pub wide: f32, pub left: f32 }

impl Side {
    /// Ground to an edge.
    pub fn sharp(wide: f32) -> Side { Side { wide, left: 0.00012 } }
    /// Its corner taken off by `wide`.
    pub fn eased(wide: f32) -> Side { Side { wide, left: -1. } }
}

/// A flat thing of steel: a place (across, up) for each (u, v), as thick as `half` says, each of its four sides ground or eased.
/// u goes from where it is held to its edge, v from its lower side to its upper.
pub struct Plate<'a> {
    pub at: &'a dyn Fn(f32, f32) -> V2,
    pub half: &'a dyn Fn(f32, f32) -> f32,
    pub us: Vec<f32>,
    pub vs: Vec<f32>,
    /// u = 0, u = 1, v = 0, v = 1. None: nothing is there to close, something covers it.
    pub sides: [Option<Side>; 4],
    /// Where along u an ornament may be, if anywhere.
    pub room: Option<V2>,
    /// That room is pointed at both ends, from v = 0 to at most this share of the width; 0: all of it.
    pub leaf: f32,
    /// Told from its neighbours by this: two of the same number that meet are one smooth face.
    pub kin: u8,
}

impl Plate<'_> {
    pub fn draw(&self, o: &mut Body, to: &dyn Fn(V3) -> V3) { self.lay(o, false, to) }

    /// The same laid out along its own length, so that what it is brushed with goes round its bends with it.
    pub fn bent(&self, o: &mut Body, to: &dyn Fn(V3) -> V3) { self.lay(o, true, to) }

    fn lay(&self, o: &mut Body, bent: bool, to: &dyn Fn(V3) -> V3) {
        let long = |v: f32| -> f32 { let p: Vec<V2> = (0..=16).map(|i| (self.at)(i as f32 / 16., v)).collect(); p.windows(2).map(|w| (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])).sum() };
        let high = |u: f32| -> f32 { let p: Vec<V2> = (0..=16).map(|i| (self.at)(u, i as f32 / 16.)).collect(); p.windows(2).map(|w| (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])).sum() };
        // A share of the way, by which side's bevel it is in.
        // Where it is narrow a bevel gives way little by little: a line with no corner in it from its root to its point.
        let share = |s: &Option<Side>, l: f32| s.map_or(0., |s| { let r = s.wide / l.max(1e-6); r / (1. + (r / 0.47).powi(4)).powf(0.25) });
        // Stations: (segment, share within it).
        let line = |body: &[f32], a: bool, b: bool| -> Vec<Vec<(u8, f32)>> {
            let mut l = Vec::new();
            if a { l.push(vec![(0, 0.), (0, 1.)]) }
            l.push(body.iter().map(|x| (1, *x)).collect());
            if b { l.push(vec![(2, 0.), (2, 1.)]) }
            l
        };
        let (us, vs) = (line(&self.us, self.sides[0].is_some(), self.sides[1].is_some()), line(&self.vs, self.sides[2].is_some(), self.sides[3].is_some()));
        let on = |(k, t): (u8, f32), a: f32, b: f32| -> f32 { match k { 0 => a * t, 1 => a + (1. - a - b) * t, _ => 1. - b + b * t } };
        let place = |s: (u8, f32), q: (u8, f32)| -> (V2, f32) {
            let v0 = on(q, 0., 0.);
            let l = long(v0);
            let u = on(s, share(&self.sides[0], l), share(&self.sides[1], l));
            let h = high(u);
            let v = on(q, share(&self.sides[2], h), share(&self.sides[3], h));
            let full = (self.half)(u, v);
            let mut t = full;
            for (k, side) in self.sides.iter().enumerate() {
                let Some(side) = side else { continue };
                let (l, d) = match k { 0 => (l, u * l), 1 => (l, (1. - u) * l), 2 => (h, v * h), _ => (h, (1. - v) * h) };
                let w = (share(&Some(*side), l) * l).max(1e-7);
                let left = if side.left < 0. { (full - side.wide).max(full * 0.4) } else { side.left.min(full) };
                t = t.min(mix(left, full, (d / w).clamp(0., 1.)));
            }
            ((self.at)(u, v), t)
        };
        for su in &us {
            for sv in &vs {
                let (ku, kv) = (su[0].0, sv[0].0);
                let grid: Vec<Vec<(V2, f32)>> = su.iter().map(|s| sv.iter().map(|q| place(*s, *q)).collect()).collect();
                let body = ku == 1 && kv == 1;
                let sharp = |k: usize| self.sides[k].is_some_and(|s| s.left >= 0. && s.left < 0.0003 && s.wide > 0.003);
                let keen = ku == 0 && sharp(0) || ku == 2 && sharp(1) || kv == 0 && sharp(2) || kv == 2 && sharp(3);
                let kind = Kind::Soft(self.kin * 10 + if body { 1 } else if ku != 1 { 2 + ku } else { 5 + kv });
                // An ornament's room is a panel of its own on the same smooth face.
                let mut cuts: Vec<(usize, usize, bool)> = vec![(0, su.len() - 1, false)];
                if let (true, Some([a, b])) = (body, self.room) {
                    let near = |x: f32| (0..su.len()).min_by(|p, q| (su[*p].1 - x).abs().total_cmp(&(su[*q].1 - x).abs())).unwrap_or(0);
                    let (a, b) = (near(a), near(b));
                    if b > a { cuts = [(0, a, false), (a, b, true), (b, su.len() - 1, false)].into_iter().filter(|c| c.1 > c.0).collect() }
                }
                // A pointed one is bounded by a line of its own across the face, with bare steel beyond it.
                let split = |su: (u8, f32), fits: bool| -> f32 { let Some([a, b]) = self.room.filter(|_| fits) else { return 0. }; let x = ((su.1 - a) / (b - a)).clamp(0., 1.); self.leaf * (ease(x / 0.30) * (1. - ease((x - 0.45) / 0.55)).powf(0.8)).clamp(0., 1.) };
                for side in [-1f32, 1.] {
                    for (a, b, fits) in &cuts {
                        let x = [-side, 0., 0.];
                        let up = [0., 0., 1.];
                        let look = sub(to([0., side, 0.]), to([0.; 3]));
                        let turn = |v: V3| sub(to(v), to([0.; 3]));
                        let o = if keen { &mut **o.keen.get_or_insert_default() } else { &mut *o };
                        let real = |(p, t): (V2, f32)| to([p[0], side * t, p[1]]);
                        let mut lay = |rows: Vec<Vec<V3>>, fits: bool| o.patch(&rows, false, kind, if fits { Lay::Panel(turn(x), turn(up)) } else if bent { Lay::Strip } else { Lay::Flat(turn(x), turn(up)) }, &|_| look);
                        if *fits && self.leaf > 0. {
                            // The ends of its band are its points, and its rows there the neighbours' own.
                            let ends = [su[*a].1, su[*b].1];
                            let cut = |s: (u8, f32)| if s.1 <= ends[0] + 1e-6 || s.1 >= ends[1] - 1e-6 { 0. } else { split(s, true).max(0.02) };
                            lay(su[*a..=*b].iter().map(|s| { let g = cut(*s); (0..=4).map(|j| real(place(*s, (1, g * j as f32 / 4.)))).collect() }).collect(), true);
                            lay(su[*a..=*b].iter().map(|s| { let g = cut(*s); sv.iter().map(|q| real(place(*s, (1, g + (1. - g) * q.1)))).collect() }).collect(), false);
                        } else { lay(grid[*a..=*b].iter().map(|r| r.iter().map(|c| real(*c)).collect()).collect(), *fits) }
                    }
                }
            }
        }
        // What is left of its thickness, all round.
        let all = |l: &[Vec<(u8, f32)>]| -> Vec<(u8, f32)> { let mut a: Vec<(u8, f32)> = Vec::new(); l.iter().flatten().for_each(|x| if a.last() != Some(x) { a.push(*x) }); a };
        let (u, v) = (all(&us), all(&vs));
        for (k, side) in self.sides.iter().enumerate() {
            let Some(side) = side else { continue };
            let l: Vec<(V2, f32)> = match k { 0 => v.iter().map(|q| place(u[0], *q)).collect(), 1 => v.iter().map(|q| place(u[u.len() - 1], *q)).collect(), 2 => u.iter().map(|s| place(*s, v[0])).collect(), _ => u.iter().map(|s| place(*s, v[v.len() - 1])).collect() };
            let rows: Vec<Vec<V3>> = l.iter().map(|(p, t)| vec![to([p[0], -t, p[1]]), to([p[0], *t, p[1]])]).collect();
            let inner: Vec<V2> = match k { 0 => v.iter().map(|q| place(u[1], *q).0).collect(), 1 => v.iter().map(|q| place(u[u.len() - 2], *q).0).collect(), 2 => u.iter().map(|s| place(*s, v[1]).0).collect(), _ => u.iter().map(|s| place(*s, v[v.len() - 2]).0).collect() };
            let keen = side.left >= 0. && side.left < 0.0003 && side.wide > 0.003;
            let o = if keen { &mut **o.keen.get_or_insert_default() } else { &mut *o };
            let was = o.rub;
            if side.left >= 0. { o.rub = 0.6 }
            // Away from the row next to it.
            let c = l.iter().zip(&inner).fold([0f32; 2], |s, (a, b)| [s[0] + a.0[0] - b[0], s[1] + a.0[1] - b[1]]);
            let on: Vec<V3> = l.iter().map(|(p, _)| to([p[0], 0., p[1]])).collect();
            let ways: Vec<V3> = l.iter().zip(&inner).map(|(a, b)| { let d = [a.0[0] - b[0], a.0[1] - b[1]]; let d = if d[0].hypot(d[1]) < 1e-9 { c } else { d }; sub(to([d[0], 0., d[1]]), to([0.; 3])) }).collect();
            o.patch(&rows, false, Kind::Soft(9), Lay::Strip, &|p| { let i = (0..on.len()).min_by(|a, b| len(sub(on[*a], p)).total_cmp(&len(sub(on[*b], p)))).unwrap_or(0); ways[i] });
            o.rub = was;
        }
    }
}

/// A patch over four lines that meet at their ends: u from `held` to `edge`, v from `low` to `top`.
pub fn between(held: &Way, edge: &Way, low: &Way, top: &Way, u: f32, v: f32) -> V2 {
    let (h, e, l, t) = (held.at(v), edge.at(v), low.at(u), top.at(u));
    let c = [held.at(0.), held.at(1.), edge.at(0.), edge.at(1.)];
    [0, 1].map(|k| (1. - u) * h[k] + u * e[k] + (1. - v) * l[k] + v * t[k] - ((1. - u) * (1. - v) * c[0][k] + (1. - u) * v * c[1][k] + u * (1. - v) * c[2][k] + u * v * c[3][k]))
}

/// What a hand holds: a pole along z whose middle and halves (across x, through y) go with the height.
pub struct Stem<'a> {
    pub mid: &'a dyn Fn(f32) -> V2,
    pub half: &'a dyn Fn(f32) -> V2,
    /// How square it is: 1 an oval, less than that flatter sides.
    pub round: f32,
}

impl Stem<'_> {
    pub fn at(&self, z: f32, a: f32, lift: f32) -> V3 {
        let ([x, y], [rx, ry], (s, c)) = ((self.mid)(z), (self.half)(z), a.sin_cos());
        [x + (rx + lift) * c.signum() * c.abs().powf(self.round), y + (ry + lift) * s.signum() * s.abs().powf(self.round), z]
    }

    pub fn ring(&self, z: f32, lift: f32, n: usize) -> Vec<V3> { (0..n).map(|i| self.at(z, (i as f32 + 0.5) / n as f32 * TAU, lift)).collect() }

    /// Itself, closed at both ends, its surface moved by `lift(z, angle)`.
    pub fn draw(&self, o: &mut Body, zs: &[f32], n: usize, lift: &dyn Fn(f32, f32) -> f32) {
        let rows: Vec<Vec<V3>> = zs.iter().map(|z| (0..n).map(|i| { let a = (i as f32 + 0.5) / n as f32 * TAU; self.at(*z, a, lift(*z, a)) }).collect()).collect();
        o.sheet(&rows, zs[zs.len() - 1] > zs[0], Kind::Soft(0));
        let up = if zs[zs.len() - 1] > zs[0] { 1. } else { -1. };
        o.cap(&rows[0], [0., 0., -up], Kind::Soft(1));
        o.cap(&rows[rows.len() - 1], [0., 0., up], Kind::Soft(1));
    }

    /// A band round it at `z`: its outline (lift, up).
    pub fn collar(&self, o: &mut Body, z: f32, prof: &[V2], n: usize, kind: Kind) {
        let rows: Vec<Vec<V3>> = prof.iter().map(|[l, dz]| (0..n).map(|i| { let mut p = self.at(z, (i as f32 + 0.5) / n as f32 * TAU, *l); p[2] = z + dz; let [x, y] = (self.mid)(z + dz); let m = (self.mid)(z); p[0] += x - m[0]; p[1] += y - m[1]; p }).collect()).collect();
        let area: f32 = prof.windows(2).map(|w| (w[0][0] + w[1][0]) * (w[1][1] - w[0][1])).sum();
        o.sheet(&rows, area > 0., kind);
    }

    /// A plain sleeve of metal with rolled lips.
    pub fn sleeve(&self, o: &mut Body, a: f32, b: f32, thick: f32, n: usize) {
        let l = b - a;
        let e = (thick * 0.6).min(l * 0.12);
        let r = (thick * 0.55).min(l * 0.1);
        self.collar(o, a, &[[-0.0004, 0.], [thick * 0.6, 0.], [thick + r, e * 0.6], [thick + r, e * 1.6], [thick, e * 2.6], [thick, l - e * 2.6], [thick + r, l - e * 1.6], [thick + r, l - e * 0.6], [thick * 0.6, l], [-0.0004, l]], n, Kind::Angle);
    }

    /// A ring of a round section.
    pub fn bead(&self, o: &mut Body, z: f32, r: f32, n: usize) {
        let p: Vec<V2> = (0..=6).map(|i| { let a = -PI / 2. + PI * i as f32 / 6.; [a.cos() * r * 1.1 - 0.0003, a.sin() * r] }).collect();
        self.collar(o, z, &p, n, Kind::Soft(0));
    }

    /// Pearls set round it.
    pub fn pearls(&self, o: &mut Body, z: f32, r: f32, many: usize) {
        for i in 0..many {
            let a = i as f32 / many as f32 * TAU;
            let (p, q) = (self.at(z, a, 0.), self.at(z, a, 0.01));
            let out = sub(q, p);
            // Too small for any row that would not be seen.
            o.turned(add(p, mul(unit(out), -r * 0.2)), out, [0., 0., 1.], &[[r, 0.], [r * 0.80, r * 0.86], [0., r * 1.28]], 6, 1., Kind::Soft(0));
        }
    }

    /// Something wound round it from `a` to `b`: a strip whose rows across are (share of the pitch, lift). It starts at an angle
    /// and goes round one way (1) or the other (-1).
    pub fn wound(&self, o: &mut Body, [a, b]: V2, pitch: f32, per: usize, section: &[V2], (start, way): (f32, f32)) {
        // From a turn before its start to its end, cut off level at both, and pressed flat there.
        let turns = (b - a) / pitch + 1.;
        let n = (turns * per as f32).ceil() as usize;
        let rows: Vec<Vec<V3>> = (0..=n).map(|i| {
            let t = i as f32 / per as f32 - 1.;
            let ang = start + t * TAU * way;
            section.iter().map(|[s, l]| { let z = (a + (t + s) * pitch).clamp(a, b); let k = ((z - a).min(b - z) / (pitch * 0.25)).clamp(0., 1.); self.at(z, ang, mix(0.0002 + 0.00002 * (t + 1.).rem_euclid(7.), *l, k)) }).collect()
        }).collect();
        let mid = |z: f32| (self.mid)(z);
        o.patch(&rows, false, Kind::Soft(0), Lay::Strip, &|p| { let m = mid(p[2]); [p[0] - m[0], p[1] - m[1], 0.] });
    }

    /// A strip of leather wound with each turn over the last; `cord`: thin cord side by side; `wire`: a twist of two.
    pub fn grip(&self, o: &mut Body, span: V2, how: &str, detail: f32) {
        let per = ((20. * detail).round() as usize).max(8);
        let thin = ((14. * detail).round() as usize).max(7);
        // A long hold is wound with thicker stuff, as it would be: no more than so many turns.
        let pitch = |usual: f32, most: f32| usual.max((span[1] - span[0]).abs() / most);
        match how {
            "cord" => { let r = pitch(0.0030, 42.) / 2.; self.wound(o, span, r * 2., thin, &[[0., -0.0002], [0.24, r * 1.05], [0.76, r * 1.05], [1., -0.0002]], (0., 1.)) }
            "wire" => { let r = pitch(0.0021, 46.) / 2.6; self.wound(o, span, r * 2.6, thin, &[[0.0, -0.0002], [0.20, r * 1.1], [0.46, r * 1.2], [0.64, r * 0.4], [0.84, r * 0.9], [1., -0.0002]], (0., 1.)) }
            _ => { let t = 0.0017; self.wound(o, span, 0.0195, per, &[[0., t * 0.2], [0.03, t * 1.05], [0.10, t * 1.35], [0.5, t * 1.12], [0.95, t * 0.95], [1.06, t * 0.4]], (0.7, 1.)) }
        }
    }
}

/// A thing drawn up z through these: (height, half its breadth, half its depth, 1 round and 2 square on its corner), one skin from end to end.
pub fn drawn(o: &mut Body, at: V3, p: &[[f32; 4]], per: usize, n: usize, kind: Kind) {
    let zs: Vec<f32> = p.windows(2).flat_map(|w| (0..per).map(move |i| mix(w[0][0], w[1][0], i as f32 / per as f32))).chain([p[p.len() - 1][0]]).collect();
    let (a, whole) = (zs[0], zs[zs.len() - 1] - zs[0]);
    let line: Vec<V3> = zs.iter().map(|z| [at[0], at[1], at[2] + z]).collect();
    o.sweep(&line, [1., 0., 0.], &|k| {
        let z = a + k * whole;
        let i = p.partition_point(|p| p[0] < z - 1e-6).clamp(1, p.len() - 1);
        let t = ((z - p[i - 1][0]) / (p[i][0] - p[i - 1][0])).clamp(0., 1.);
        let [x, y, s] = [1, 2, 3].map(|j| mix(p[i - 1][j], p[i][j], t));
        oval(x, y, s, n)
    }, kind, true);
}

/// A round outline of a section, squared by `round` less than 1.
pub fn oval(rx: f32, ry: f32, round: f32, n: usize) -> Vec<V2> { (0..n).map(|i| { let (s, c) = ((i as f32 + 0.5) / n as f32 * TAU).sin_cos(); [rx * c.signum() * c.abs().powf(round), ry * s.signum() * s.abs().powf(round)] }).collect() }

/// A box's outline with its corners cut by `c`.
pub fn boxed(x: f32, y: f32, c: f32) -> Vec<V2> { vec![[x, -y + c], [x, y - c], [x - c, y], [-x + c, y], [-x, y - c], [-x, -y + c], [-x + c, -y], [x - c, -y]] }

/// The middle of two places, for lines drawn point by point.
pub fn line(a: V3, b: V3, n: usize) -> Vec<V3> { (0..=n).map(|i| lerp(a, b, i as f32 / n as f32)).collect() }
