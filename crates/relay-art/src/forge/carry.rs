//! What else hangs from a belt: a pouch, a flask, a quiver of arrows. As a scabbard does, each has the belt behind the
//! origin, hangs below it and looks to -Y, and its straps go over the belt.

use super::join::{buckle, rivet, stitches, strap, Strap};
use super::loft::{curve, Edge, Skin};
use relay_mesh::math::{add, cross, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

pub const CLOSES: &[&str] = &["buckle", "button", "none"];

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Carry {
    Pouch { wide: f64, tall: f64, deep: f64, shut: String, belt: f64 },
    Flask { r: f64, tall: f64, belt: f64 },
    Quiver { long: f64, r: f64, arrows: u32, tilt: f64, belt: f64, seed: u32 },
}

fn ease(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

/// A sheet of leather along a path of (out, up), `wide` across it: `cut` says how far along the path it goes at each place from -1 to 1 across.
struct Flap<'a> { path: &'a [V3], wide: f32, thick: f32, cut: &'a dyn Fn(f32) -> f32, /** 1 when its outer side is on the left of the way it goes, seen from its right; -1 for the other. */ side: f32 }

impl Flap<'_> {
    /// Where on it, its place across and along, `h` up from its under side, and the way out there.
    fn at(&self, u: f32, v: f32, h: f32) -> (V3, V3) {
        let n = self.path.len() - 1;
        let x = (v * (self.cut)(u)).clamp(0., 1.) * n as f32;
        let k = (x as usize).min(n - 1);
        let (a, b) = (self.path[k], self.path[k + 1]);
        let way = |k: usize| unit(sub(self.path[(k + 1).min(n)], self.path[k.saturating_sub(1)]));
        let t = x - k as f32;
        let w = unit(add(mul(way(k), 1. - t), mul(way(k + 1), t)));
        let out = cross([self.side, 0., 0.], w);
        (add(add(mul(a, 1. - t), mul(b, t)), add([u * self.side * self.wide / 2., 0., 0.], mul(out, h))), out)
    }

    fn draw(&self, m: &mut Skin) {
        const N: usize = 28;
        let rows = 40;
        let us: Vec<f32> = (0..=N).map(|i| { let t = i as f32 / N as f32 * 2. - 1.; t.signum() * (1. - (1. - t.abs()).powf(1.25)) }).collect();
        let t = self.thick;
        let ring = |v: f32, k: f32| -> Vec<V3> {
            let e = t * 0.32;
            let mut r: Vec<V3> = us.iter().map(|u| self.at(u * k, v, t).0).collect();
            // Round the edge and back along the under side.
            r.push(add(self.at(k, v, t * 0.5).0, [e * self.side, 0., 0.]));
            r.extend(us.iter().rev().map(|u| self.at(u * k, v, 0.).0));
            r.push(add(self.at(-k, v, t * 0.5).0, [-e * self.side, 0., 0.]));
            r
        };
        let rings: Vec<Vec<V3>> = (0..=rows).map(|j| ring(j as f32 / rows as f32, 1.)).collect();
        m.rings(&rings, true, false, Edge::Plain);
        // Its two cut ends: from the outer line to the inner, by its own thickness.
        for (j, turn) in [(0usize, true), (rows, false)] {
            let r = &rings[j];
            let (a, b): (Vec<V3>, Vec<V3>) = ((0..=N).map(|i| r[i]).collect(), (0..=N).map(|i| r[2 * N + 2 - i]).collect());
            m.rings(&if turn { [b, a] } else { [a, b] }, false, false, Edge::Plain);
        }
    }

    /// A line of it a little in from its edge, round from one side to the other, and the ways out.
    fn hem(&self, inset: f32, from: f32) -> (Vec<V3>, Vec<V3>) {
        let k = 1. - inset / (self.wide / 2.);
        let long: f32 = self.path.windows(2).map(|w| relay_mesh::math::len(sub(w[1], w[0]))).sum();
        let mut l = Vec::new();
        for i in 0..=30 { l.push(self.at(k, from + (1. - inset / long - from) * i as f32 / 30., self.thick)) }
        for i in 1..60 { l.push(self.at(k * (1. - i as f32 / 30.), 1. - inset / long, self.thick)) }
        for i in (0..=30).rev() { l.push(self.at(-k, from + (1. - inset / long - from) * i as f32 / 30., self.thick)) }
        l.into_iter().unzip()
    }
}

/// A loop from a thing's back up before the belt, over it and down behind.
#[allow(clippy::too_many_arguments)]
fn over(hide: &mut Skin, metal: &mut Skin, thread: &mut Skin, x: f32, low: f32, belt: f32, wide: f32, y: f32) {
    let t = 0.0026f32;
    let path = curve(&[[x, y, low], [x, y - 0.0005, low * 0.4 - belt * 0.3], [x, -0.0012, 0.], [x, -0.0010, belt / 2. - 0.001], [x, 0.0028, belt / 2. + 0.0036], [x, 0.0072, belt / 2. - 0.001], [x, 0.0074, 0.], [x, 0.0074, -belt / 2. - 0.012]], 8);
    let f = Flap { path: &path, wide, thick: t, cut: &|_| 1., side: 1. };
    f.draw(hide);
    for s in [-1f32, 1.] {
        let (l, up): (Vec<V3>, Vec<V3>) = (2..30).map(|i| f.at(s * (1. - 0.0028 / (wide / 2.)), i as f32 / 60., t)).unzip();
        stitches(thread, &l, &up, 0.0042, 0.00045);
    }
    let (p, n) = f.at(0., 0.06, t);
    rivet(metal, p, n, wide * 0.13, true);
}

impl Carry {
    pub fn mats(&self) -> &'static [&'static str] {
        match self { Carry::Pouch { .. } => &["Leather", "Brass", "Thread"], Carry::Flask { .. } => &["Leather", "Brass", "Thread", "Wood"], Carry::Quiver { .. } => &["Leather", "Brass", "Thread", "Wood", "Feather"] }
    }

    pub fn hangs(&self) -> &'static str { match self { Carry::Pouch { .. } => "pouch", Carry::Flask { .. } => "flask", Carry::Quiver { .. } => "quiver" } }

    pub fn parts(&self) -> Vec<Skin> {
        match self {
            Carry::Pouch { wide, tall, deep, shut, belt } => pouch(*wide as f32, *tall as f32, *deep as f32, shut, *belt as f32),
            Carry::Flask { r, tall, belt } => flask(*r as f32, *tall as f32, *belt as f32),
            Carry::Quiver { long, r, arrows, tilt, belt, seed } => quiver(*long as f32, *r as f32, *arrows as usize, (*tilt as f32).to_radians(), *belt as f32, *seed),
        }
    }
}

fn pouch(w: f32, h: f32, d: f32, shut: &str, belt: f32) -> Vec<Skin> {
    let (mut hide, mut brass, mut thread): (Skin, Skin, Skin) = Default::default();
    let top = -belt / 2. - 0.006;
    // Its body: flat at its back, full in front and lower down, its corners round.
    let body = |v: f32, more: f32| -> Vec<V3> {
        // From its foot, 0, to its mouth, 1.
        let foot = (1. - (1. - (v / 0.16).min(1.)).powi(2)).sqrt();
        let full = 0.80 + 0.20 * (PI * (v * 0.86 + 0.06)).sin();
        let a = w / 2. * (0.90 + 0.10 * foot) * (1. - 0.05 * v) + more;
        let b = d * full * (0.30 + 0.70 * foot) * (1. - 0.22 * v * v);
        (0..56).map(|i| {
            let (s, c) = (i as f32 / 56. * TAU).sin_cos();
            // -1 in front to 1 at its back.
            let y = if s < 0. { -b * s.abs().powf(0.62) } else { 0.0015 * s };
            [a * c.signum() * c.abs().powf(if s < 0. { 0.50 } else { 0.34 }), y - 0.002, top - h * (1. - v)]
        }).map(|p| add(p, [0., -more, 0.])).collect()
    };
    let rows: Vec<f32> = vec![0., 0.012, 0.03, 0.06, 0.10, 0.16, 0.24, 0.34, 0.45, 0.56, 0.67, 0.78, 0.88, 0.95, 1.];
    let rings: Vec<Vec<V3>> = rows.iter().map(|v| body(*v, 0.)).collect();
    hide.rings(&rings, true, false, Edge::Smooth);
    hide.cap(&rings[0], [0., 0., -1.], Edge::Smooth);
    hide.cap(&rings[rows.len() - 1], [0., 0., 1.], Edge::Plain);
    // The piping where its front is sewn to its side, and the stitches beside it.
    for s in [-1f32, 1.] {
        let at = |v: f32| -> V3 { let r = body(v, 0.); r[if s > 0. { 52 } else { 32 }] };
        let line: Vec<V3> = (2..=26).map(|i| at(i as f32 / 27.)).collect();
        hide.bar(&line, |_| 0.0013, 8);
        let up = vec![unit([s * 0.45, -1., 0.]); line.len()];
        let beside: Vec<V3> = line.iter().map(|p| add(*p, [-s * 0.0042, -0.0012, 0.])).collect();
        stitches(&mut thread, &beside, &up, 0.0042, 0.0005);
    }
    // The flap: from its back over its mouth and down before it, its lower corners round.
    let front = |z: f32| -> f32 { let v = 1. - (top - z) / h; body(v.clamp(0., 1.), 0.).iter().map(|p| p[1]).fold(f32::MAX, f32::min) };
    let reach = h * 0.62;
    let mut path: Vec<V3> = vec![[0., 0.0002, top - h * 0.10], [0., 0.0006, top - 0.001]];
    path.push([0., -0.003, top + 0.0035]);
    path.push([0., front(top) * 0.5, top + 0.0045]);
    path.push([0., front(top) - 0.0004, top + 0.0016]);
    for i in 1..=6 { let z = top - reach * i as f32 / 6.; path.push([0., front(z) - 0.0012, z]) }
    let path = curve(&path, 6);
    let cut = |u: f32| 1. - 0.26 * (1. - (1. - u.abs().min(1.).powi(4)).sqrt());
    let f = Flap { path: &path, wide: w + 0.005, thick: 0.0028, cut: &cut, side: -1. };
    hide.touched(0.35);
    f.draw(&mut hide);
    hide.touched(0.);
    let (l, up) = f.hem(0.0045, 0.30);
    stitches(&mut thread, &l, &up, 0.0044, 0.0005);
    // What shuts it.
    let (at, out) = f.at(0., 0.90, 0.0028);
    match shut {
        "buckle" => {
            let low = top - h * 0.93;
            let line: Vec<V3> = curve(&[f.at(0., 0.52, 0.0028).0, f.at(0., 0.70, 0.0030).0, f.at(0., 0.86, 0.0032).0, add(f.at(0., 1., 0.0032).0, [0., -0.0004, -0.002]), [0., front(top - h * 0.80) - 0.0022, top - h * 0.80], [0., front(low) - 0.0014, low]], 8);
            let up: Vec<V3> = (0..line.len()).map(|i| { let w = unit(sub(line[(i + 1).min(line.len() - 1)], line[i.saturating_sub(1)])); cross([-1., 0., 0.], w) }).collect();
            hide.touched(0.5);
            strap(&Strap { line: &line, up: &up, wide: (w * 0.15).clamp(0.010, 0.024), thick: 0.0022, buckle: Some(0.62), rivets: true, sewn: false, on: [&[]; 2] }, &mut hide, &mut brass, &mut thread);
            hide.touched(0.);
        }
        "button" => { brass.touched(0.6); rivet(&mut brass, at, out, (w * 0.055).clamp(0.004, 0.009), true); brass.touched(0.) }
        _ => {}
    }
    for s in [-1f32, 1.] { over(&mut hide, &mut brass, &mut thread, s * w * 0.27, top - h * 0.16, belt, (w * 0.17).clamp(0.014, 0.032), 0.0012) }
    vec![hide, brass, thread]
}

fn flask(r: f32, h: f32, belt: f32) -> Vec<Skin> {
    let (mut hide, mut brass, mut thread, mut wood): (Skin, Skin, Skin, Skin) = Default::default();
    let drop = belt / 2. + r * 0.55;
    let neck = -drop;
    let foot = neck - h;
    let c = |z: f32| -> V3 { [0., -r * 0.74, z] };
    // Boiled leather, a pear pressed flat, sewn up both sides.
    let shape: Vec<[f32; 2]> = curve(&[[0., 0., 0.], [r * 0.42, 0.001, 0.], [r * 0.78, h * 0.05, 0.], [r, h * 0.27, 0.], [r * 0.92, h * 0.48, 0.], [r * 0.60, h * 0.70, 0.], [r * 0.34, h * 0.82, 0.], [r * 0.27, h * 0.93, 0.], [r * 0.29, h, 0.]], 6).iter().map(|p| [p[0].max(0.), p[1]]).collect();
    hide.turned(c(foot), [0., 0., 1.], [1., 0., 0.], &shape, 56, 0.70, Edge::Smooth);
    for s in [-1f32, 1.] {
        let line: Vec<V3> = shape.iter().skip(5).take(shape.len() - 9).map(|p| add(c(foot + p[1]), [s * (p[0] + 0.0006), 0., 0.])).collect();
        hide.bar(&line, |k| 0.0024 * (0.5 + 0.5 * (PI * k).sin().max(0.).sqrt()), 8);
        let up = vec![[0., -1., 0.]; line.len()];
        let on: Vec<V3> = line.iter().map(|p| add(*p, [-s * 0.0040, -r * 0.055, 0.])).collect();
        stitches(&mut thread, &on, &up, 0.0052, 0.0006);
    }
    // A brass mouth, and a stopper on a cord.
    brass.touched(0.4);
    let q = r * 0.29;
    brass.turned(c(neck - 0.012), [0., 0., 1.], [1., 0., 0.], &[[q * 0.98, 0.], [q * 1.16, 0.001], [q * 1.16, 0.004], [q * 1.05, 0.006], [q * 1.05, 0.014], [q * 1.20, 0.016], [q * 1.24, 0.018], [q * 1.18, 0.0205], [q * 0.8, 0.0205]], 40, 0.86, Edge::Plain);
    wood.touched(0.7);
    let knob: Vec<[f32; 2]> = [[q * 0.80, 0.], [q * 0.92, 0.010]].into_iter().chain(curve(&[[q * 0.62, 0.012, 0.], [q * 0.56, 0.016, 0.], [q * 0.90, 0.0205, 0.], [q * 1.10, 0.027, 0.], [q * 0.92, 0.0335, 0.], [q * 0.46, 0.0372, 0.], [0., 0.038, 0.]], 5).iter().map(|p| [p[0].max(0.), p[1]])).collect();
    wood.turned(c(neck + 0.004), [0., 0., 1.], [1., 0., 0.], &knob, 40, 1., Edge::Plain);
    // A strap round its shoulders that goes up to the belt.
    let z = foot + h * 0.60;
    let at = |a: f32, z: f32, k: f32| -> V3 { let rr = { let y = z - foot; let i = shape.partition_point(|p| p[1] < y).clamp(1, shape.len() - 1); let t = ((y - shape[i - 1][1]) / (shape[i][1] - shape[i - 1][1]).max(1e-6)).clamp(0., 1.); shape[i - 1][0] + (shape[i][0] - shape[i - 1][0]) * t }; let (s, cc) = a.sin_cos(); add(c(z), [cc * (rr + k), s * (rr + k) * 0.70, 0.]) };
    let ring: Vec<V3> = (0..64).map(|i| at(i as f32 / 64. * TAU, z, 0.0003)).collect();
    hide.hoop(&ring, [0., 0., 1.], &[[0., -0.007], [0.0022, -0.0066], [0.0026, -0.005], [0.0026, 0.005], [0.0022, 0.0066], [0., 0.007]], Edge::Plain);
    for a in [-PI / 2. - 0.6, -PI / 2. + 0.6] { let p = at(a, z, 0.0026); rivet(&mut brass, p, unit([a.cos(), a.sin() * 1.4, 0.]), 0.0028, false) }
    over(&mut hide, &mut brass, &mut thread, 0., z, belt, 0.022, -0.0016);
    vec![hide, brass, thread, wood]
}

fn quiver(long: f32, r: f32, arrows: usize, tilt: f32, belt: f32, seed: u32) -> Vec<Skin> {
    let (mut hide, mut brass, mut thread, mut wood, mut feather): (Skin, Skin, Skin, Skin, Skin) = Default::default();
    let (st, ct) = tilt.sin_cos();
    let drop = belt / 2. + 0.035;
    // Its own axis goes down from its mouth; worn, it leans back.
    let worn = |p: V3| -> V3 { let (x, z) = (p[0], p[2]); [x * ct + z * st, p[1] - r * 0.80 - 0.006, z * ct - x * st - drop] };
    let ring = |z: f32, k: f32| -> Vec<V3> { let t = (z / long).clamp(0., 1.); let q = r * (1. - 0.24 * t) + k; (0..48).map(|i| { let (s, c) = (i as f32 / 48. * TAU).sin_cos(); worn([c * q, s * q * 0.78, r * 0.5 - z]) }).collect() };
    let zs: Vec<f32> = (0..=20).map(|i| long * i as f32 / 20.).collect();
    // Down its outside, over its foot, up its inside a hand deep.
    let mut body: Vec<Vec<V3>> = vec![ring(long, -r * 0.60), ring(long, -r * 0.10), ring(long - 0.004, 0.)];
    body.extend(zs.iter().rev().skip(1).map(|z| ring(*z, 0.)));
    body.extend([ring(0.001, -0.0024), ring(0.03, -0.0026), ring(0.12, -0.0028)]);
    hide.rings(&body, true, false, Edge::Plain);
    hide.cap(&body[0], unit(sub(worn([0., 0., -1.]), worn([0.; 3]))), Edge::Plain);
    hide.cap(&body[body.len() - 1], unit(sub(worn([0., 0., 1.]), worn([0.; 3]))), Edge::Plain);
    let axis = unit(sub(worn([0., 0., 1.]), worn([0.; 3])));
    // Bands of metal at its mouth and foot, one of leather between.
    let band = |m: &mut Skin, z: f32, w: f32, t: f32| m.hoop(&ring(z, 0.), axis, &[[-0.0004, -w / 2.], [t * 0.8, -w / 2.], [t, -w / 2. + t * 0.5], [t, w / 2. - t * 0.5], [t * 0.8, w / 2.], [-0.0004, w / 2.]], Edge::Plain);
    brass.touched(0.45);
    band(&mut brass, 0.010, 0.020, 0.0013);
    band(&mut brass, long - 0.014, 0.024, 0.0013);
    band(&mut hide, long * 0.42, 0.024, 0.0022);
    let seam: Vec<V3> = zs[1..20].iter().map(|z| ring(*z, 0.0002)[36]).collect();
    let up = vec![[0., -1., 0.]; seam.len()];
    for s in [-0.0035f32, 0.0035] { stitches(&mut thread, &seam.iter().map(|p| add(*p, [s, 0., 0.])).collect::<Vec<_>>(), &up, 0.0055, 0.0006) }
    // The arrows, each its own way in it, their nocks up.
    let mut dice = crate::ornament::ink::Dice::new(seed.wrapping_add(17));
    for i in 0..arrows {
        // Spread as seeds are in a flower.
        let q = ((i as f32 + 0.5) / arrows as f32).sqrt() * r * 0.70;
        let a = i as f32 * 2.399_963;
        let (s, c) = a.sin_cos();
        let foot: V3 = [c * q * 0.62 + dice.from(-0.004, 0.004), s * q * 0.45, r * 0.5 - long * 0.96];
        let high = 0.155 + dice.from(-0.022, 0.022);
        let head: V3 = [c * q * 1.05 + dice.from(-0.006, 0.006), s * q * 0.80 + dice.from(-0.005, 0.005), r * 0.5 + high];
        let way = unit(sub(head, foot));
        let shaft = 0.0040f32;
        let e = |z: f32| -> V3 { sub(head, mul(way, z)) };
        let l = [worn(foot), worn(e(0.09)), worn(e(0.012)), worn(e(0.))];
        wood.bar(&l, |_| shaft, 12);
        // A nock cut across its end: two horns.
        let turn = dice.from(0., TAU);
        let side = unit(cross(way, [turn.cos(), turn.sin(), 0.31]));
        let third = cross(way, side);
        for k in [-1f32, 1.] { wood.bar(&[worn(add(e(0.001), mul(side, k * shaft * 0.62))), worn(add(e(-0.007), mul(side, k * shaft * 0.66)))], |_| shaft * 0.42, 8) }
        // Three vanes, bound on below.
        for v in 0..3 {
            let (s, c) = (v as f32 * TAU / 3. + PI / 6.).sin_cos();
            let o = add(mul(side, c), mul(third, s));
            let flat = cross(way, o);
            let edge: Vec<[f32; 2]> = vec![[0.100, 0.], [0.088, 0.0040], [0.066, 0.0085], [0.044, 0.0115], [0.028, 0.0125], [0.022, 0.0105], [0.020, 0.]];
            let bend = dice.from(-0.0012, 0.0012);
            for (t, way_out) in [(0.00025f32, false), (-0.00025, true)] {
                let rows: Vec<Vec<V3>> = edge.windows(2).flat_map(|w| (0..3).map(move |i| { let t = i as f32 / 3.; [w[0][0] + (w[1][0] - w[0][0]) * t, w[0][1] + (w[1][1] - w[0][1]) * t] })).chain([edge[6]]).map(|[z, h]| [0f32, 0.5, 1.].iter().map(|k| worn(add(e(z + 0.003 * k), add(mul(o, shaft * 0.9 + h * k), mul(flat, t + bend * ease(*k)))))).collect()).collect();
                let rows = if way_out { rows } else { rows.into_iter().rev().collect() };
                feather.rings(&rows, false, false, Edge::Smooth);
            }
        }
        for z in [0.0185f32, 0.1005] { thread.turned(worn(e(z)), mul(unit(sub(worn(way), worn([0.; 3]))), 1.), [1., 0., 0.], &[[shaft * 0.9, -0.0032], [shaft * 1.12, -0.0026], [shaft * 1.12, 0.0026], [shaft * 0.9, 0.0032]], 12, 1., Edge::Smooth) }
    }
    // Two straps of its own up to the belt.
    for (z, x) in [(0.045f32, 0.), (long * 0.42, -0.075)] {
        let p = ring(z, 0.0024)[36];
        let end: V3 = [p[0] * 0.6 + x * 0.6, -0.0014, belt / 2. - 0.001];
        let line = curve(&[p, add(mul(add(p, end), 0.5), [0., -0.004, 0.]), [end[0], -0.0022, 0.], end, [end[0], 0.0030, belt / 2. + 0.0040], [end[0], 0.0076, belt / 2. - 0.002], [end[0], 0.0076, -belt / 2. - 0.010]], 9);
        let up: Vec<V3> = (0..line.len()).map(|i| { let w = unit(sub(line[(i + 1).min(line.len() - 1)], line[i.saturating_sub(1)])); let s = unit(cross(w, [0., -1., 0.001])); let o = cross(s, w); if i * 2 < line.len() || o[1] < 0. { o } else { mul(o, 1.) } }).collect();
        strap(&Strap { line: &line, up: &up, wide: 0.017, thick: 0.0024, buckle: None, rivets: true, sewn: false, on: [&[]; 2] }, &mut hide, &mut brass, &mut thread);
        let k = line.len() / 4;
        buckle(&mut brass, add(line[k], mul(up[k], 0.0026)), unit(sub(line[k + 1], line[k])), up[k], 0.017);
    }
    vec![hide, brass, thread, wood, feather]
}
