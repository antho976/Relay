//! Water as a thing to be seen: the top of what a land's streams and pools hold, falls that come down a
//! rock as water does (thrown out, met by a ledge, thrown out again), and terraces of round pools.
//!
//! What a point's colour says here is not wear and dirt but, in red, how white the water is there (on a
//! fall: how much of it there is), and in blue how fast it goes. UVs are metres: u across it, v the way it
//! flows, so that one moving picture serves all of it, in the tracer and in a game.

use super::course::Still;
use super::land::{self, Land};
use crate::finish::OWN;
use crate::model::curve::{inner, long, minus, outer, plus, small, times, way};
use crate::model::Dice;
use crate::recipe::Shape;
use crate::sculpt::grid::smoothstep;
use crate::tex::noise;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{D3, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::f64::consts::TAU;
use std::sync::Arc;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Falls {
    pub high: f64,
    pub wide: f64,
    pub seed: u64,
    /// What it comes down, from which side of it (degrees round from -y) and from how high up it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub on: Option<Shape>,
    pub face: f64,
    /// Where it ends.
    pub low: f64,
    /// How fast it leaves its lip.
    pub out: f64,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Terraces {
    pub wide: f64,
    pub drop: f64,
    pub run: f64,
    pub n: u32,
    /// How large one is across, about.
    pub size: f64,
    pub seed: u64,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum Water {
    /// What a land holds.
    Of(Land),
    Falls(Falls),
    Terraces(Terraces),
    /// What comes down a flight of steps.
    Down(Down),
}

/// A stream over steps that go up along +y from x = 0: `size` how wide, long and high they are, `wide` how much of that is wet.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Down {
    pub size: D3,
    pub n: u32,
    pub wide: f64,
    /// Where its middle is along x, and how far it goes on falling past the lowest step.
    pub at: f64,
    pub low: f64,
    /// How high over the foot of the steps still water stands that it runs into: its foam lies on that.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub pool: Option<f64>,
    pub seed: u64,
}

impl Water {
    pub fn mats(&self) -> &'static [&'static str] {
        match self { Water::Of(l) if l.marks.streams.is_empty() => &["Water"], Water::Down(_) => &["Water", "Wet"], Water::Of(_) => &["Water", "Falls", "Stone"], Water::Falls(_) => &["Falls"], Water::Terraces(_) => &["Stone", "Water", "Falls"] }
    }

    /// The stuff one of its parts is of, where a recipe says nothing.
    pub fn stuff(&self, part: u8) -> Option<&'static str> {
        match self.mats()[part as usize % self.mats().len()] { "Water" => Some("water"), "Falls" => Some("falls"), "Wet" => Some("wet"), _ => None }
    }
}

/// Points in rows, joined; each with what its colour says.
#[derive(Default)]
pub(super) struct Sheet {
    pub(super) p: Vec<V3>,
    uv: Vec<[f32; 2]>,
    white: Vec<f32>,
    fast: Vec<f32>,
    /// From which point on it is how small a water: 0 a river, a half a brook, 1 a film over a step.
    small: Vec<(usize, f32)>,
    tris: Vec<[u32; 3]>,
}

/// How small water so many metres wide is.
fn small_of(wide: f32) -> f32 {
    0.5 - 0.5 * smoothstep(3., 18., wide)
}

impl Sheet {
    pub(super) fn put(&mut self, p: V3, uv: [f32; 2], white: f32, fast: f32) -> u32 {
        self.p.push(p);
        self.uv.push(uv);
        self.white.push(white.clamp(0., 1.));
        self.fast.push(fast.clamp(0., 1.));
        self.p.len() as u32 - 1
    }

    fn small_here(&mut self, small: f32) {
        self.small.push((self.p.len(), small));
    }

    /// Rows of as many points each, a row under the one before and its first point on the left, on the side it is seen from.
    pub(super) fn rows(&mut self, first: u32, rows: usize, across: usize) {
        for i in 0..rows - 1 {
            for j in 0..across - 1 {
                let a = first + (i * across + j) as u32;
                let (b, c, d) = (a + 1, a + across as u32, a + across as u32 + 1);
                self.tris.extend([[a, c, b], [b, c, d]]);
            }
        }
    }

    fn mesh(self) -> Mesh {
        let n = self.tris.len();
        let uv: Vec<[f32; 2]> = self.tris.iter().flatten().map(|v| self.uv[*v as usize]).collect();
        let mut small = vec![0f32; self.p.len()];
        for (from, much) in &self.small { small[*from..].fill(*much) }
        let mut m = Mesh::from_triangles(self.p, &self.tris);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        m.set_layer("soft", Domain::Face, Data::F32(Arc::new(vec![1.; n])));
        m.set_layer(OWN[0], Domain::Point, Data::F32(Arc::new(self.white)));
        m.set_layer(OWN[1], Domain::Point, Data::F32(Arc::new(small)));
        m.set_layer(OWN[2], Domain::Point, Data::F32(Arc::new(self.fast)));
        m
    }
}

/// A still top: a middle and rings out to past its shore.
fn still(s: &mut Sheet, w: &Still, over: f32, cell: f32) {
    let [x, y, z] = w.at;
    let r = w.rim.iter().sum::<f32>() / w.rim.len() as f32;
    let (seg, rings) = (((r * std::f32::consts::TAU / cell) as usize).clamp(24, 160), ((r / cell / 2.) as usize).clamp(4, 40));
    s.small_here(small_of(2. * r));
    let mid = s.put([x, y, z], [x, y], 0., 0.);
    let first = s.p.len() as u32;
    for i in 1..=rings {
        let t = i as f32 / rings as f32;
        for j in 0..seg {
            let a = std::f32::consts::TAU * j as f32 / seg as f32;
            let q = w.out(a) * over * t;
            let p = [x + a.cos() * q, y + a.sin() * q];
            s.put([p[0], p[1], z], p, 0.30 * smoothstep(0.90, 1., t), 0.);
        }
    }
    let seg = seg as u32;
    for j in 0..seg { s.tris.push([mid, first + j, first + (j + 1) % seg]) }
    for i in 0..rings as u32 - 1 {
        for j in 0..seg {
            let (a, b) = (first + i * seg + j, first + i * seg + (j + 1) % seg);
            s.tris.extend([[a, a + seg, b + seg], [a, b + seg, b]]);
        }
    }
}

/// How white it is about the stones that stand out of the water there.
fn about(p: V3, way: [f32; 2], near: &[&super::spill::Stone], wide: f32) -> f32 {
    near.iter().filter(|s| s.at[2] + s.half[2] > p[2]).map(|s| {
        let (x, y) = (p[0] - s.at[0], p[1] - s.at[1]);
        let r = s.half[0].max(s.half[1]) * 0.9;
        // A ring before it, and a tail that goes off with the water.
        let along = x * way[0] + y * way[1];
        let d = if along > 0. { ((along * 0.32).powi(2) + (x * way[1] - y * way[0]).powi(2)).sqrt() } else { x.hypot(y) };
        0.44 * (-(((d - r).max(0.)) / (0.13 * wide.min(4.) * (0.3 + r / wide * 4.).min(1.))).powi(2)).exp()
    }).fold(0., f32::max)
}

fn of_land(l: &Land, part: u8, level: u8) -> Result<Mesh, String> {
    let m = land::map(l)?;
    if part == 2 { return super::spill::pile(&m.laid.stones, level) }
    let less = 1.8f32.powi(level.min(4) as i32);
    let mut s = Sheet::default();
    if part == 0 { for w in &m.laid.stills { still(&mut s, w, 1.12, (w.rim[0] / 14.).clamp(0.15, 3.) * less) } }
    for (k, line) in m.laid.lines.iter().enumerate() {
        let long = line.long();
        let wide = line.half.iter().copied().fold(0., f32::max) * 2.;
        let across = ((25. / less) as usize).max(5) | 1;
        let xs: Vec<f32> = (0..across).map(|j| 2. * j as f32 / (across - 1) as f32 - 1.).collect();
        let seed = l.seed as u32 ^ (k as u32 * 977) ^ 0x3a7e;
        let ds = (wide / 19.).clamp(0.08, 4.) * less;
        if long / ds > 60_000. { return Err("a stream this long and narrow would be millions of triangles: make it wider or shorter".into()) }
        // It is laid from the right of the way it runs to its left, a stretch and a leap in turn: each thread leaves a lip where the lip is on its side.
        let mut from = vec![0f32; across];
        let mut run = vec![0f32; across];
        let mut fell = vec![0f32; across];
        s.small_here(small_of(wide));
        let first = s.p.len() as u32;
        let mut rows = 0;
        for i in 0..=line.leaps.len() {
            let leap = (i < line.leaps.len()).then(|| super::spill::spill(line, &m, &m.laid.stones, i, &xs, &from, seed));
            let to: Vec<f32> = leap.as_ref().map_or(vec![long; across], |l| l.from.clone());
            if let (1, Some(leap)) = (part, &leap) { leap.white(&mut s, 2. * line.half(line.leaps[i].at) * line.over(), less) }
            if part == 0 {
                let n = (to.iter().zip(&from).map(|(a, b)| a - b).fold(0., f32::max) / ds).ceil().max(1.) as usize;
                for r in 0..=n {
                    let u = r as f32 / n as f32;
                    if r == 0 && i > 0 { continue }
                    let near: Vec<&super::spill::Stone> = { let q = line.place(from[across / 2] + (to[across / 2] - from[across / 2]) * u); m.laid.stones.iter().filter(|s| s.kind < 6 && (s.at[0] - q[0]).hypot(s.at[1] - q[1]) < wide * 1.4 + s.half[0] * 3.).collect() };
                    for (j, x) in xs.iter().enumerate() {
                        let at = from[j] + (to[j] - from[j]) * u;
                        let h = line.half(at) * line.over();
                        let q = line.across(at, x * h);
                        let mut p = [q[0], q[1], line.flat(at, i)];
                        let since = at - from[j];
                        // White where it fell in, for some way after; and it goes faster to the next lip.
                        let foam = fell[j] * (-since / (wide * 0.30)).exp();
                        let lump = noise::smooth([p[0] / wide * 9., p[1] / wide * 9., since / wide * 3.], seed, [0; 3]);
                        p[2] += wide * 0.014 * foam * lump;
                        let pull = leap.as_ref().map_or(0., |l| l.wet[j] * (-(to[j] - at) / (wide * 0.16)).exp());
                        let shore = 0.15 * smoothstep(0.70, 0.90, x.abs()) * (0.6 + 0.8 * noise::smooth([at / wide * 2.6, x.signum(), 0.7], seed ^ 3, [0; 3])).max(0.);
                        run[j] += if r == 0 { 0. } else { (to[j] - from[j]) / n as f32 };
                        let steep = if line.leaps.is_empty() { smoothstep(0.02, 0.25, (line.high(at) - line.high(at + ds)) / ds) } else { 0. };
                        let white = (foam * 0.95).max(shore).max(about(p, line.way(at), &near, wide)).max(steep * 0.35).max(pull * 0.10);
                        s.put(p, [x * h, run[j]], white, (0.24 + 0.30 * foam + 0.32 * pull + 0.3 * steep).min(1.));
                    }
                    rows += 1;
                }
                if let Some(l) = &leap {
                    let n = ((line.leaps[i].high / (ds * 0.6)).ceil() as usize).clamp(4, 24);
                    for r in 1..=n {
                        let u = r as f32 / n as f32;
                        for (j, x) in xs.iter().enumerate() {
                            let (p, white) = l.clear(j, u);
                            run[j] += line.leaps[i].high / n as f32;
                            let h = line.half(l.from[j]) * line.over();
                            s.put(p, [x * h, run[j]], white, 0.56 + 0.44 * smoothstep(0., 0.4, u));
                        }
                        rows += 1;
                    }
                }
            }
            if let Some(l) = leap { fell = l.wet; from = l.to }
        }
        if part == 0 { s.rows(first, rows, across) }
    }
    if let (0, Some(z)) = (part, m.laid.lake) {
        let h = l.size as f32 / 2.;
        let n = 24usize;
        s.small_here(0.);
        let first = s.p.len() as u32;
        for i in 0..n { for j in 0..n {
            let (x, y) = (2. * h * j as f32 / (n - 1) as f32 - h, h - 2. * h * i as f32 / (n - 1) as f32);
            s.put([x, y, z], [x, y], 0., 0.05);
        } }
        s.rows(first, n, n);
    }
    if part == 0 && s.tris.is_empty() { return Err("world.water(land): the land has none; world.terrain(streams=[(x, y)], pools=[(x, y, r)], lake=z) makes some".into()) }
    Ok(s.mesh())
}

/// How one thread of water came down: where it was, how long it had been under way, and how hard it had just been met.
type Drop = (D3, f64, f64);

/// What a fall is made of: its threads from side to side, and where it lands or is thrown up.
struct Fell {
    threads: Vec<Vec<Drop>>,
    /// Places of spray: where, how wide, how much.
    feet: Vec<(V3, f32, f32)>,
}

/// Where a fall lands and is thrown up. What was asked last is kept: a place asks each time it is laid.
pub fn feet(f: &Falls) -> Result<Vec<(V3, f32, f32)>, String> {
    static LAST: super::last::Last<Vec<(V3, f32, f32)>> = super::last::Last::new(64);
    LAST.get(f, || fall(f).map(|f| f.feet)).map(|v| v.to_vec())
}

fn fall(f: &Falls) -> Result<Fell, String> {
    let across = ((f.wide / (f.high * 0.012).max(0.12)) as usize).clamp(7, 33) | 1;
    let (sn, cs) = f.face.to_radians().sin_cos();
    let (out, side) = ([sn, -cs, 0.], [cs, sn, 0.]);
    let mut d = Dice::new(f.seed, 0xFA11);
    let wild = d.from(0., 100.) as f32;
    let seed = f.seed as u32;
    let xs: Vec<f64> = (0..across).map(|j| (j as f64 / (across - 1) as f64 - 0.5) * f.wide).collect();
    let ds = (f.high / 320.).clamp(0.02, 1.);
    let gap = (f.wide * 0.05).clamp(0.03, 0.6);
    let tree = match &f.on {
        Some(s) => {
            let m = crate::model::thinned(s, &Default::default(), 120_000)?.weld(1e-6).triangulate();
            Some((Bvh::of(&m).wide(), m.bounds().ok_or("world.falls(on=) is of nothing")?, m))
        }
        None => None,
    };
    let corner = |m: &Mesh, t: u32| m.face_verts(t as usize).iter().map(|v| m.positions[*v as usize].map(f64::from)).collect::<Vec<_>>();
    let starts: Vec<D3> = match &tree {
        None => xs.iter().map(|x| [x * side[0], x * side[1], f.high]).collect(),
        Some((tree, (lo, hi), _)) => {
            let far = (0..2).map(|k| (hi[k] - lo[k]) as f64).sum::<f64>() + f.wide;
            let mid = [(lo[0] + hi[0]) as f64 / 2., (lo[1] + hi[1]) as f64 / 2.];
            let hit = |x: f64, z: f64| -> Option<f64> {
                let o = [mid[0] + out[0] * far + side[0] * x, mid[1] + out[1] * far + side[1] * x, z];
                tree.first(small(o), small(times(out, -1.)), 2. * far as f32, |_| true).map(|m| far - m.t as f64)
            };
            // Its middle first, lower and lower until there is rock; the rest no farther in or out than it can be thrown.
            let mut z = f.high.min(hi[2] as f64 - ds);
            let step = (f.high - f.low) * 0.01;
            let r = loop {
                if let Some(r) = hit(0., z) { break r }
                z -= step;
                if z < f.low { return Err(format!("world.falls(on=): there is no rock at {} degrees round it; face= is counted from -y, as rock's hollows are", f.face)) }
            };
            let mut r: Vec<f64> = xs.iter().map(|x| hit(*x, z).unwrap_or(r - f.wide).clamp(r - f.wide * 0.6, r + f.wide * 0.6)).collect();
            for _ in 0..2 { let o = r.clone(); for j in 1..across - 1 { r[j] = (o[j - 1] + 2. * o[j] + o[j + 1]) / 4. } }
            xs.iter().zip(&r).map(|(x, r)| [mid[0] + out[0] * (r + gap) + side[0] * x, mid[1] + out[1] * (r + gap) + side[1] * x, z]).collect()
        }
    };
    let mut threads = Vec::with_capacity(across);
    let mut met: Vec<(D3, f64)> = Vec::new();
    for (j, from) in starts.iter().enumerate() {
        let mut p = *from;
        let x = xs[j] / f.wide * 2.;
        let mut v = plus(times(out, f.out * (0.85 + 0.3 * noise::smooth([j as f32 * 0.35 + wild, 0.2, 0.7], seed, [0; 3]) as f64)), times(side, 0.25 * f.out * x));
        let mut line: Vec<Drop> = vec![(p, 0., 0.)];
        let mut t = 0.;
        for _ in 0..4000 {
            if p[2] <= f.low { break }
            let fast = long(v).max(0.6);
            let dt = ds / fast;
            t += dt;
            v[2] -= 9.81 * dt;
            // The air holds back what falls far: it breaks into threads and then hangs.
            let k = 1. - (0.022 * fast * dt).min(0.5);
            v = times(v, k);
            // It holds together: what goes off to a side is drawn back in.
            let aside = inner(minus(p, *from), side);
            let to = -aside * 1.2 - inner(v, side) * 1.6;
            v = plus(v, times(side, to * dt));
            let q = plus(p, times(v, dt));
            let mut hard = 0.;
            let mut next = q;
            if let Some((tree, _, m)) = &tree {
                let to = minus(q, p);
                let l = long(to);
                let hit = if l > 1e-9 { tree.first(small(p), small(times(to, 1. / l)), (l + gap) as f32, |_| true) } else { None };
                if let Some(h) = hit {
                    let c = corner(m, h.tri);
                    let mut n = way(outer(minus(c[1], c[0]), minus(c[2], c[0])));
                    if inner(n, to) > 0. { n = times(n, -1.) }
                    let at = plus(p, times(to, h.t as f64 / l));
                    let into = -inner(v, n);
                    if into > 0. {
                        hard = into;
                        // What came in goes on along the rock, some of it thrown off.
                        v = plus(v, times(n, into * 1.12));
                        v = times(v, 0.80);
                    }
                    next = plus(at, times(n, gap));
                }
                // On a ledge it runs to the edge of it. In the air nothing carries it: what goes out from there goes out ever farther.
                if next[2] > p[2] - ds * 0.12 && tree.first(small(next), [0., 0., -1.], (gap * 2.5 + ds) as f32, |_| true).is_some() { v = plus(times(v, 0.7), times(out, 1.3)); if inner(v, out) < 0.8 { v = plus(v, times(out, 1.)) } }
            }
            // It is never behind the face of the rock, whatever it slid into: seen from before it, it is before it.
            if let Some((tree, (lo, hi), _)) = &tree {
                let mid = [(lo[0] + hi[0]) as f64 / 2., (lo[1] + hi[1]) as f64 / 2., next[2]];
                let far = (0..2).map(|k| (hi[k] - lo[k]) as f64).sum::<f64>() + f.wide;
                let from = minus(next, mid);
                let o = plus(mid, plus(times(out, far), times(side, inner(from, side))));
                if let Some(face) = tree.first(small(o), small(times(out, -1.)), 2. * far as f32, |_| true).map(|m| far - m.t as f64) {
                    let deep = face + gap * 0.5 - inner(from, out);
                    if deep > 0. { next = plus(next, times(out, deep + gap * 0.5)); if inner(v, out) < 0.4 { v = plus(v, times(out, 0.4)) } }
                }
            }
            p = next;
            line.push((p, t, hard));
            if hard > 3.5 { met.push((p, hard)) }
        }
        if let Some(l) = line.last_mut() { l.0[2] = l.0[2].max(f.low) }
        threads.push(line);
    }
    // Where it lands, and the ledges that throw it.
    let ends: Vec<D3> = threads.iter().map(|t| t[t.len() - 1].0).collect();
    let mid = times(ends.iter().fold([0.; 3], |a, b| plus(a, *b)), 1. / ends.len() as f64);
    let mut feet = vec![(small(mid), (f.wide * 0.9 + f.high * 0.06) as f32, 1.7)];
    met.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0[2].total_cmp(&b.0[2])));
    for (p, h) in met {
        if feet.len() > 6 { break }
        let r = f.wide * 0.55 + f.high * 0.012;
        if feet.iter().any(|(q, _, _)| long(minus(q.map(f64::from), p)) < r * 2.5 + f.high * 0.05) { continue }
        feet.push((small(p), r as f32, (h / 14.).min(0.7) as f32));
    }
    Ok(Fell { threads, feet })
}

fn falls(f: &Falls, level: u8) -> Result<Mesh, String> {
    let fell = fall(f)?;
    let threads = &fell.threads;
    let across = threads.len();
    let less = 1.7f64.powi(level.min(4) as i32);
    let high = threads.iter().map(|t| t[0].0[2]).fold(0., f64::max) - f.low;
    let rows = ((high / (f.wide * 0.10).clamp(high / 260., high / 24.) / less) as usize).clamp(8, 260);
    // Each thread by height: where it is at each of the rows, and how long it took.
    let at: Vec<Vec<(D3, f64, f64)>> = threads.iter().map(|t| {
        let mut k = 0;
        let top = t[0].0[2];
        (0..rows).map(|i| {
            let z = top + (f.low - top) * i as f64 / (rows - 1) as f64;
            while k + 1 < t.len() && t[k + 1].0[2] > z { k += 1 }
            let (a, b) = (t[k], t[(k + 1).min(t.len() - 1)]);
            let u = if a.0[2] - b.0[2] > 1e-9 { ((a.0[2] - z) / (a.0[2] - b.0[2])).clamp(0., 1.) } else { 0. };
            let hard = t[k.saturating_sub(3)..(k + 1).min(t.len())].iter().map(|d| d.2).fold(0., f64::max);
            (plus(a.0, times(minus(b.0, a.0), u)), a.1 + (b.1 - a.1) * u, hard)
        }).collect()
    }).collect();
    let (sn, cs) = f.face.to_radians().sin_cos();
    let (out, side) = ([sn, -cs, 0.], [cs, sn, 0.]);
    let seed = f.seed as u32 ^ 0xFA;
    let n = |x: f64, y: f64, k: u32| noise::smooth([x as f32, y as f32, k as f32 * 1.7 + 0.3], seed, [0; 3]) as f64;
    let mut s = Sheet::default();
    for (k, (narrow, off)) in [(1., 0.), (0.78, 0.09), (0.5, 0.20)].into_iter().enumerate().take(if level > 1 { 1 } else { 3 }) {
        let first = s.p.len() as u32;
        let shift = if k == 0 { 0. } else { f.wide * 0.18 * n(k as f64, 9.1, 3) };
        for (i, down) in (0..rows).map(|i| (i, i as f64 / (rows - 1) as f64)) {
            for j in 0..across {
                let x = j as f64 / (across - 1) as f64 * 2. - 1.;
                // Narrower ones in front are read off the same threads.
                let y = ((x * narrow + shift / f.wide * 2.).clamp(-1., 1.) + 1.) / 2. * (across - 1) as f64;
                let a = (y as usize).min(across - 2);
                let u = y - a as f64;
                let (p, q) = (at[a][i], at[a + 1][i]);
                let (pos, t, hard) = (plus(p.0, times(minus(q.0, p.0), u)), p.1 + (q.1 - p.1) * u, p.2.max(q.2));
                let m = y / (across - 1) as f64 * f.wide;
                // It wanders and swells as it goes down, and spreads after it was met.
                let loose = smoothstep(0., 0.12, down as f32) as f64;
                let wave = f.wide * 0.10 * loose * (n(m / f.wide * 2., t * 1.7, k as u32 + 1) + 0.5 * n(m / f.wide * 5., t * 4., k as u32 + 5));
                let pos = plus(pos, plus(times(out, off * f.wide * loose + wave.abs() * 0.6 + 0.02 * f.wide * (hard / 6.).min(1.)), times(side, wave * 0.8 + x * f.wide * 0.09 * down)));
                let edge = 1. - smoothstep(0.55 + 0.25 * n(t * 1.3, k as f64 + x.signum(), 8) as f32, 1., x.abs() as f32) as f64;
                let there = edge * (0.72 + 0.35 * n(t * 0.9, m / f.wide * 1.3, 11 + k as u32)) * (1. - 0.35 * down) + 0.35 * (hard / 8.).min(1.) * edge;
                let there = if i == 0 && f.on.is_some() { there * 0.4 } else { there };
                // Its end is torn into its own spray, not cut off.
                let there = there * (1. - 0.75 * smoothstep(0.90, 1., (down + 0.05 * n(m / f.wide * 6., 0.4, 17)) as f32) as f64);
                s.put(small(pos), [(m + k as f64 * 1.37) as f32, (t * 6. + k as f64 * 2.9) as f32], there.clamp(0., 1.) as f32, (0.5 + 0.5 * down) as f32);
            }
        }
        // Seen from in front its first point is on the left.
        s.rows(first, rows, across);
    }
    Ok(s.mesh())
}

/// A round pool of the terraces: its middle at the height of its rim, how far out, how high it stands.
struct Dish { at: D3, r: f64, wild: f32 }

impl Dish {
    fn out(&self, a: f64) -> f64 {
        let (y, x) = a.sin_cos();
        self.r * (1. + 0.15 * noise::smooth([x as f32 * 1.2 + self.wild, y as f32 * 1.2, 0.2], 71, [0; 3]) as f64 + 0.06 * noise::smooth([x as f32 * 3.6 + self.wild, y as f32 * 3.6, 0.8], 72, [0; 3]) as f64)
    }
}

/// Round pools down a slope, the last of them at the origin and the rest behind it and higher, along +y.
fn dishes(t: &Terraces) -> Vec<Dish> {
    let mut d = Dice::new(t.seed, 0x7E44);
    let mut all: Vec<Dish> = Vec::new();
    // The large ones first, then smaller ones into what is left between them, brim to brim.
    let n = t.n as usize;
    let step = (t.drop / (t.run / t.size).max(1.)).max(t.size * 0.05);
    for (upto, least, most, tries) in [(n / 4 + 1, 0.40, 0.62, 4000), (n * 2 / 3 + 1, 0.24, 0.40, 8000), (n, 0.10, 0.24, 16000)] {
        let mut left = tries;
        while all.len() < upto && left > 0 {
            left -= 1;
            let v = d.next();
            let wide = t.wide / 2. * (0.80 + 0.20 * ((v * 5.3 + t.seed as f64).sin()));
            let (x, y) = (d.from(-1., 1.) * wide, v * t.run);
            let r = t.size * d.from(least, most);
            if all.iter().any(|o| (o.at[0] - x).hypot(o.at[1] - y) < (o.r + r) * 0.90) { continue }
            // A small one hangs on another: none stands by itself.
            if !all.is_empty() && !all.iter().any(|o| (o.at[0] - x).hypot(o.at[1] - y) < (o.r + r) * if least > 0.3 { 1.35 } else { 1.06 }) { continue }
            let z = t.drop * v + step * d.from(-0.10, 0.10);
            all.push(Dish { at: [x, y, z.max(0.) + r * 0.08 + 0.05 * t.size], r, wild: d.from(0., 100.) as f32 });
        }
    }
    all
}

fn terraces(t: &Terraces, part: u8, level: u8) -> Result<Mesh, String> {
    let all = dishes(t);
    if all.is_empty() { return Err("world.terraces() came to nothing: larger, or with smaller pools (size=)".into()) }
    let less = 1.7f64.powi(level.min(4) as i32);
    let mut s = Sheet::default();
    let slope = t.drop / t.run.max(1e-6);
    let mut wear = Vec::new();
    if part == 0 {
        // The ground they grew on, down to under the land at its rim.
        let (nx, ny) = (((56. / less) as usize).max(10), ((48. / less) as usize).max(10));
        let reach = t.size * 1.1;
        let first = s.p.len() as u32;
        for i in 0..ny { for j in 0..nx {
            let (u, v) = (j as f64 / (nx - 1) as f64, i as f64 / (ny - 1) as f64);
            let (x, y) = ((u - 0.5) * (t.wide + 2. * reach), t.run + reach - v * (t.run + 2. * reach));
            // Under the pools it is a little lower than they are, and away from them it goes down into the land.
            let off = all.iter().map(|o| (o.at[0] - x).hypot(o.at[1] - y) - o.r).fold(f64::MAX, f64::min).max(0.) / t.size;
            let w = noise::smooth([(x / t.size * 1.1) as f32, (y / t.size * 1.1) as f32, 0.4], t.seed as u32, [0; 3]) as f64;
            let z = slope * y.clamp(-reach, t.run) + t.size * 0.07 * w * (1. + 3. * off) - t.size * (0.45 * off + 1.9 * off * off) - 0.02 * t.size;
            // No pool has it stand in its water.
            let cell = (t.wide + 2. * reach) / nx as f64 * 0.8;
            let z = all.iter().filter(|o| (o.at[0] - x).hypot(o.at[1] - y) < o.r + cell).fold(z, |z, o| z.min(o.at[2] - o.r * 0.36));
            s.put(small([x, y, z]), [x as f32, y as f32], 0., 0.);
        } }
        s.rows(first, ny, nx);
        wear.extend(std::iter::repeat_n(0f32, s.tris.len()));
    }
    for (k, o) in all.iter().enumerate() {
        let seg = ((72. / less) as usize).max(12);
        let lip = (o.r * 0.055).clamp(0.02, 0.35);
        let deep = o.r * 0.30;
        match part {
            0 => {
                // A pad that grew outward at its brim, hollow under it; its foot is under the ground behind and in front of it.
                let foot = -(slope * o.r * 2.2 + o.r * 0.35 + 0.2);
                let shape: [(f64, f64); 13] = [
                    (0.80, foot), (0.80, foot * 0.62), (0.84, foot * 0.36), (0.93, foot * 0.18 - lip * 2.2), (1.045, -lip * 2.4), (1.075, -lip * 1.0), (1.05, -lip * 0.1), (1.012, lip * 0.30), (0.985, lip * 0.22),
                    (0.955, -lip * 0.5), (0.90, -deep * 0.40), (0.62, -deep * 0.9), (0.0, -deep),
                ];
                let first = s.p.len() as u32;
                for (i, (f, z)) in shape.iter().enumerate() {
                    for j in 0..=seg {
                        let a = TAU * j as f64 / seg as f64;
                        let (y, x) = a.sin_cos();
                        // Water left flutes down its side and a wavy brim.
                        let flute = if i < 6 { 0.11 * (noise::smooth([(x * 12.) as f32 + o.wild, (y * 12.) as f32, *z as f32 * 0.4], 73, [0; 3]) as f64) * (1. - i as f64 / 6.).max(0.35) } else { 0. };
                        let r = o.out(a) * (f + flute);
                        let brim = if (4..10).contains(&i) { lip * 0.5 * noise::smooth([(x * 2.5) as f32 + o.wild, (y * 2.5) as f32, 0.5], 74, [0; 3]) as f64 } else { 0. };
                        s.put(small([o.at[0] + x * r, o.at[1] + y * r, o.at[2] + z + brim]), [(a * o.r) as f32, (*z + f * o.r) as f32], 0., 0.);
                    }
                }
                // Up its outside and in over its brim: the outside looks out.
                let n = (seg + 1) as u32;
                for i in 0..shape.len() as u32 - 1 { for j in 0..seg as u32 {
                    let a = first + i * n + j;
                    s.tris.extend([[a, a + 1, a + n], [a + 1, a + n + 1, a + n]]);
                    wear.extend([if (5..8).contains(&i) { 0.7f32 } else { 0. }; 2]);
                } }
            }
            1 => {
                let rim: Vec<f32> = (0..64).map(|j| (o.out(TAU * j as f64 / 64.) * 0.975) as f32).collect();
                still(&mut s, &Still { at: small([o.at[0], o.at[1], o.at[2] - lip * 0.10]), rim }, 1., (o.r as f32 / 8.).max(0.05) * less as f32);
            }
            _ => {
                let mut d = Dice::new(t.seed ^ (k as u64 * 31), 0x0F);
                for q in 0..2 + (d.next() * 3.) as usize {
                    // Over its brim on the low side.
                    let a = -TAU / 4. + d.from(-1.1, 1.1);
                    let half = d.from(0.08, 0.26);
                    let down = o.r * d.from(0.35, 0.6) + slope * o.r;
                    let (rows, across) = (((12. / less) as usize).max(4), 5);
                    let first = s.p.len() as u32;
                    for i in 0..rows {
                        let u = i as f64 / (rows - 1) as f64;
                        for j in 0..across {
                            let x = j as f64 / (across - 1) as f64 * 2. - 1.;
                            let e = a + half * x * (1. - 0.35 * u);
                            let (y, c) = e.sin_cos();
                            let r = o.out(e) * (0.985 + 0.105 * (u * 5.).min(1.) - 0.02 * u);
                            let z = o.at[2] + lip * 0.2 - down * (u - 0.06).max(0.) * (0.4 + 0.6 * u);
                            let there = (1. - x.abs().powi(3)) * (0.85 - 0.45 * u);
                            s.put(small([o.at[0] + c * r, o.at[1] + y * r, z]), [(x * half * o.r + q as f64 * 1.7 + k as f64) as f32, (u * down * 1.4 + k as f64 * 0.7) as f32], there as f32, 0.5);
                        }
                    }
                    s.rows(first, rows, across);
                }
            }
        }
    }
    let plain = part == 0;
    let mut m = s.mesh();
    if plain {
        m.layers.retain(|l| !OWN.contains(&&*l.name));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(wear)));
        m = m.weld(1e-6);
    }
    Ok(m)
}

pub fn water(w: &Water, part: u8, level: u8) -> Result<Mesh, String> {
    match w {
        Water::Of(l) => of_land(l, part, level),
        Water::Falls(f) => falls(f, level),
        Water::Terraces(t) => terraces(t, part, level),
        Water::Down(d) => Ok(if part == 1 { wet(d, level) } else { down(d, level) }),
    }
}

/// The stone about water over steps, dark with wet: a skin over treads and risers, a hand to two feet wider than the water, its edge as uneven
/// as where spray and seeping stop.
fn wet(d: &Down, level: u8) -> Mesh {
    let [_, ly, lz] = d.size.map(|x| x as f32);
    let n = d.n.max(1) as usize;
    let (rise, run, off) = (lz / n as f32, ly / n as f32, 0.006);
    let seed = d.seed as u32 ^ 0x3e7;
    let (each, across) = if level > 1 { (1, 9) } else { (14, 33) };
    // On a tread it is no wider than the sheet that lies there: what stands on a level beside water is a dark slab. Down a riser it spreads.
    let mut line = Vec::new();
    let mut wider = Vec::new();
    for i in (1..=n).rev() {
        let (z, back, nose) = (rise * i as f32 + off, run * i as f32, run * (i - 1) as f32 - 0.012 - off);
        wider.extend((0..=each).map(|k| if k == each || level > 1 { 1. } else { 0.12 + 0.3 * (k as f32 / each as f32).powi(6) }));
        line.extend((0..=each).map(|k| [back + (nose - back) * k as f32 / each as f32, z]));
        let foot = if i == 1 { -d.low as f32 } else { z - rise + 0.002 };
        line.extend((1..each).map(|k| [nose, z + (foot - z) * k as f32 / each as f32]));
        if i == 1 { line.push([nose, foot]) }
        wider.resize(line.len(), 1f32);
    }
    let mut s = Sheet::default();
    let mut gone = 0f32;
    for (k, p) in line.iter().enumerate() {
        if k > 0 { gone += (p[0] - line[k - 1][0]).hypot(p[1] - line[k - 1][1]) }
        let edge = |side: f32| {
            let w = |x: f32, o: u32| noise::smooth([gone * x, side * 3.1, 0.7], seed ^ o, [0; 3]);
            // Wider the farther down, where more of it has been thrown about.
            (d.at as f32 + side * (d.wide as f32 * 0.5 + 0.08 * wider[k] + wider[k] * (0.10 + 0.14 * k as f32 / line.len() as f32) * (0.8 + w(1.7, 1) + 0.7 * w(5.3, 2) + 0.55 * w(17., 3)).max(0.))).clamp(0.005, d.size[0] as f32 - 0.005)
        };
        let (a, b) = (edge(-1.), edge(1.));
        for j in 0..across { let x = a + (b - a) * j as f32 / (across - 1) as f32; s.put([x, p[0], p[1]], [x, gone], 0., 0.); }
    }
    s.rows(0, line.len(), across);
    s.mesh()
}

/// Water over steps: a film on each tread, drawn thin over its nose, thrown clear of the riser, white where it lands and for a hand's
/// breadth after. It does not cover all: threads run where a tread lies low, and stone stands out between them.
fn down(d: &Down, level: u8) -> Mesh {
    let [_, ly, lz] = d.size.map(|x| x as f32);
    let n = d.n.max(1) as usize;
    let (rise, run) = (lz / n as f32, ly / n as f32);
    let less = 1.8f32.powi(level.min(4) as i32);
    let (wide, mid, low) = (d.wide as f32, d.at as f32, d.low as f32);
    let across = ((wide / 0.035 / less) as usize).clamp(9, 260);
    let seed = d.seed as u32 ^ 0xd0;
    let wave = |x: f32, y: f32, k: u32| noise::smooth([x, y, 0.4], seed ^ k, [0; 3]);
    // Its sides stand where each lip lets them: no two steps are wetted equally wide.
    let aside = |y: f32, e: f32| wide * e.abs() * (0.07 * wave(y * 1.3, e.signum() * 7., 1) + 0.06 * wave(y * 4.7, e.signum() * 7., 11)) - 0.10 * wide * e * smoothstep(-0.1, 0.7, wave(y * 2.9, e.signum() * 3., 12));
    // Much of it goes over a lip in some breadths and little in others, elsewhere on the next step.
    let broad = |x: f32, y: f32| smoothstep(-0.38, 0.30, wave(x * 1.9 + y * 0.6, y * 3.7, 13) + 0.35 * wave(x * 5.1, y * 3.7, 14));
    // Thrown as far as it goes while it falls so far.
    let clear = (0.75 * (2. * rise / 9.81).sqrt()).min(run * 0.45);
    let (flat, fall) = (((run / 0.05 / less) as usize).clamp(3, 24), ((rise / 0.03 / less) as usize).clamp(3, 14));
    let mut s = Sheet::default();
    s.small_here(1.);
    let mut rows = 0;
    let mut gone = 0f32;
    for i in (0..=n).rev() {
        // From the back of a tread, or where the water lands on it, to its nose; the last stretch is the ground before the steps.
        let top = if i == 0 { -low } else { rise * i as f32 };
        // Down a wall under its foot it falls as far as that goes.
        let drop = if i == 1 { rise + low } else { rise };
        let fall = if i == 1 { ((fall as f32 * drop / rise) as usize).min(80) } else { fall };
        let (from, to) = (if i == n { ly } else { run * i as f32 - 0.018 - clear }, if i == 0 { -clear - 0.9f32.max(run) } else { run * (i - 1) as f32 - 0.018 });
        for r in 0..=flat {
            let u = r as f32 / flat as f32;
            let y = from + (to - from) * u;
            let since = (from - y).max(0.);
            for j in 0..across {
                let e = 2. * j as f32 / (across - 1) as f32 - 1.;
                let x = mid + e * wide / 2. + aside(y, e);
                // Its threads keep their way from step to step, and wander a little.
                let thread = wave(x * 5.5 + 0.25 * wave(y * 2.1, x, 2), y * 0.9, 3) + 0.5 * wave(x * 15., y * 2.2, 4);
                // One sheet from side to side: thinner here and there, nowhere dry.
                let thick = 0.020 + 0.012 * thread.max(-0.9) - 0.045 * smoothstep(0.80, 1., e.abs()) - if i == 0 { 0.05 * smoothstep(0.35, 1., u) } else { 0. };
                let foam = if i == n { 0. } else { (-since / 0.10).exp() * (0.75 + 0.5 * wave(x * 24., y * 24., 5)) * (0.25 + 0.75 * broad(x, from + clear)) };
                let nose = if i == 0 { 0. } else { smoothstep(0.82, 1., u) };
                let z = top + thick + 0.012 * foam * (0.6 + wave(x * 31., y * 31., 6)) - 0.006 * nose;
                s.put([x, y, z], [x, gone + since], (foam * 0.95).max(0.06 * nose), 0.34 + 0.26 * nose + 0.20 * foam);
            }
            rows += 1;
        }
        gone += from - to;
        if i == 0 { break }
        for r in 1..fall {
            let u = r as f32 / fall as f32;
            for j in 0..across {
                let e = 2. * j as f32 / (across - 1) as f32 - 1.;
                let lip = mid + e * wide / 2. + aside(to, e);
                let thread = wave(lip * 5.5 + 0.25 * wave(to * 2.1, lip, 2), to * 0.9, 3) + 0.5 * wave(lip * 15., to * 2.2, 4);
                // Where there is little it clings to the stone; where there is much it is thrown.
                let much = smoothstep(-0.55, 0.35, thread) * (0.15 + 0.85 * broad(lip, to));
                let y = to - clear * u.sqrt() * (0.25 + 0.75 * much + 0.25 * much * (u - u * u));
                let y = y + (to - clear - y) * smoothstep(0.7, 1., u);
                // Its sides close into the stone: nobody looks behind it.
                let y = y + (to + 0.035 - y) * smoothstep(0.84, 1., e.abs());
                let streak = 0.5 + 0.5 * wave(lip * 38., gone + u * drop * 3., 7);
                s.put([lip, y, top - drop * u + 0.010 * (1. - u)], [lip, gone + drop * u], (0.06 + 0.68 * u * streak) * (0.12 + 0.88 * much), 0.6 + 0.4 * u);
            }
            rows += 1;
        }
        gone += drop;
    }
    s.rows(0, rows, across);
    if let Some(z) = d.pool {
        s.small_here(0.5);
        // Where it goes into still water that is white all along, and what is white drifts off, thins and is gone.
        let (rows, cols) = (((26. / less) as usize).max(6), ((wide / 0.06 / less) as usize).clamp(9, 120));
        let far = (0.5 + 0.55 * wide).min(2.6 + rise * 2.);
        // The front of the riser at that height: the water stands before the step it comes up to.
        let from = ((z as f32 / rise).floor().max(0.) * run - clear * 0.7).min(ly);
        let first = s.p.len() as u32;
        for r in 0..rows {
            let u = r as f32 / (rows - 1) as f32;
            for j in 0..cols {
                let e = 2. * j as f32 / (cols - 1) as f32 - 1.;
                let x = mid + e * (wide / 2. + 0.05 + far * 0.42 * u.powf(0.8));
                let y = from - far * u * (1. - 0.30 * e * e);
                let lump = wave(x * 7., y * 7., 8) * 0.6 + wave(x * 19., y * 19., 9) * 0.4;
                let side = 1. - smoothstep(0.62, 1., e.abs());
                let white = ((-u * 2.1).exp() * (1.30 + 0.45 * lump) + 0.35 * wave(x * 2.3, y * 2.3, 10) * (1. - u)).max(0.) * side * (1. - smoothstep(0.7, 1., u));
                s.put([x, y, z as f32 + 0.012 + 0.035 * white * (0.5 + 0.5 * lump).max(0.)], [x, gone - y], white, 0.35 * (1. - u));
            }
        }
        s.rows(first, rows, cols);
    }
    s.mesh()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn water_over_steps_is_one_sheet_that_leaves_no_tread_dry() {
        let d = Down { size: [3.4, 3.6, 1.5], n: 7, wide: 2.2, at: 1.7, low: 0., pool: None, seed: 1 };
        let m = down(&d, 0);
        let rise = 1.5 / 7.;
        // On each tread but at its sides, which wander by a fifth of a metre, the water stands over the stone.
        for i in 1..=7 {
            let (top, back) = (rise * i as f32, 3.6 / 7. * i as f32);
            let on: Vec<f32> = m.positions.iter().filter(|p| (p[0] - 1.7).abs() < 0.55 && p[1] < back - 0.2 && p[1] > back - 0.42 && (p[2] - top).abs() < 0.06).map(|p| p[2] - top).collect();
            assert!(on.len() > 20 && on.iter().all(|z| *z > 0.), "step {i}: {:?} of {}", on.iter().copied().fold(1., f32::min), on.len());
        }
    }
}
