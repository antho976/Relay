//! Hats, crowns and circlets, made to the head that wears them: a ring is measured round the brow and the rest is drawn from
//! that, an outline turned about it, a brim, a band, a cord along each edge, strings of beads hung round it.

use super::horned::Blade;
use super::loft::{Edge, Skin};
use super::helm::Skull;
use crate::recipe::Shape;
use relay_mesh::math::{add, cross, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::f32::consts::{PI, TAU};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Hat {
    pub kind: String,
    /// Who wears it.
    pub on: Shape,
    /// Metres on a head of the usual size; none: as its kind has it.
    pub tall: Option<f64>,
    pub brim: Option<f64>,
    pub band: Option<f64>,
    /// Degrees it sits back, and to its wearer's left.
    pub tilt: Option<f64>,
    pub lean: f64,
    /// Points of a crown, strings of beads round a hat.
    pub points: u32,
    pub swags: u32,
    pub gems: bool,
    /// What stands on its front or hangs at its sides, and which: 0, 1 its left, 2 its right.
    pub with: Option<(Shape, u8)>,
    pub fine: f64,
    /// Which of its stuffs this is.
    pub part: u8,
}

/// What it is of: itself, its band and cords, beads, stones.
pub const PARTS: [&str; 4] = ["hat", "trim", "beads", "gem"];
pub const KINDS: &[&str] = &["toque", "fez", "top", "brimmed", "witch", "beret", "beanie", "cap", "boater", "crown", "circlet", "kerchief"];

struct Form {
    /// Its outline from the brow up: how broad against the ring, and how high against how tall it is.
    line: &'static [[f32; 2]],
    tall: f32,
    brim: f32,
    /// How much the brim turns up at its sides and down in front, shares of its breadth.
    curl: [f32; 2],
    band: f32,
    /// How far above the eyes it sits, a share of half a head; how far back it leans, degrees.
    sits: f32,
    tilt: f32,
    /// Cords round it, at shares of its height.
    cords: &'static [f32],
    /// Its middle moves so far to the side and back as it goes up, shares of how tall it is.
    drift: [f32; 2],
    creases: f32,
    /// The brim is only in front.
    peak: bool,
}

const PLAIN: Form = Form { line: &[], tall: 0.1, brim: 0., curl: [0.; 2], band: 0., sits: 0.3, tilt: 9., cords: &[], drift: [0.; 2], creases: 0., peak: false };

fn form(kind: &str) -> Form {
    match kind {
        "toque" => Form { line: &[[1., 0.], [1., 0.12], [1.012, 0.45], [1.04, 0.86], [1.05, 0.95], [1.03, 0.995], [0.95, 1.015], [0.6, 1.03], [0., 1.035]], tall: 0.19, band: 0.034, cords: &[0.2, 0.955], sits: 0.36, tilt: 6., ..PLAIN },
        "fez" => Form { line: &[[1., 0.], [0.955, 0.4], [0.88, 0.93], [0.855, 0.99], [0.8, 1.005], [0.4, 1.01], [0., 1.01]], tall: 0.135, tilt: 10., cords: &[0.02], sits: 0.4, ..PLAIN },
        "top" => Form { line: &[[1., 0.], [0.985, 0.2], [0.965, 0.55], [1.01, 0.94], [1.005, 0.985], [0.96, 1.], [0.5, 1.004], [0., 1.]], tall: 0.17, brim: 0.05, curl: [0.42, 0.12], band: 0.032, ..PLAIN },
        "brimmed" => Form { line: &[[1., 0.], [0.975, 0.36], [0.92, 0.72], [0.84, 0.93], [0.7, 1.], [0.48, 0.985], [0.24, 0.92], [0., 0.9]], tall: 0.125, brim: 0.078, curl: [0.3, 0.2], band: 0.028, creases: 0.3, ..PLAIN },
        "witch" => Form { line: &[[1., 0.], [0.93, 0.07], [0.74, 0.27], [0.5, 0.52], [0.27, 0.76], [0.1, 0.94], [0.035, 0.99], [0., 1.]], tall: 0.36, brim: 0.13, curl: [0.12, 0.16], band: 0.034, drift: [0.06, 0.2], creases: 1., ..PLAIN },
        "beret" => Form { line: &[[1., 0.], [1.02, 0.1], [1.24, 0.34], [1.3, 0.58], [1.16, 0.84], [0.74, 1.02], [0.3, 1.06], [0., 1.06]], tall: 0.085, band: 0.018, drift: [0.34, 0.12], sits: 0.36, creases: 0.5, ..PLAIN },
        "beanie" => Form { line: &[[1., 0.], [1.015, 0.3], [0.96, 0.58], [0.78, 0.83], [0.46, 0.97], [0., 1.01]], tall: 0.09, band: 0.05, sits: 0.2, creases: 0.35, tilt: 14., ..PLAIN },
        "kerchief" => Form { line: &[[1., 0.], [1.03, 0.3], [1.00, 0.60], [0.84, 0.85], [0.50, 0.975], [0., 1.]], tall: 0.094, sits: 0.26, creases: 0.5, tilt: 13., ..PLAIN },
        "cap" => Form { line: &[[1., 0.], [1.01, 0.34], [0.95, 0.62], [0.76, 0.86], [0.42, 0.985], [0., 1.01]], tall: 0.09, brim: 0.07, curl: [0., 0.34], peak: true, cords: &[], ..PLAIN },
        "boater" => Form { line: &[[1., 0.], [0.995, 0.5], [0.99, 0.95], [0.97, 1.], [0.5, 1.01], [0., 1.01]], tall: 0.095, brim: 0.065, band: 0.04, ..PLAIN },
        "circlet" => Form { sits: 0.4, tilt: 5., ..PLAIN },
        _ => Form { sits: 0.4, ..PLAIN },
    }
}

/// Whether it has a band, a cord or a bound edge.
pub fn trimmed(h: &Hat) -> bool { let f = form(&h.kind); h.band.unwrap_or(f.band as f64) > 0. || !f.cords.is_empty() || h.brim.unwrap_or(f.brim as f64) > 0. }

/// Whether a kind is of metal round the brow, open above.
pub fn open(kind: &str) -> bool { matches!(kind, "crown" | "circlet") }

/// The words that say something of a kind.
pub fn takes(kind: &str, word: &str) -> bool {
    match word { "points" => kind == "crown", "brim" => form(kind).brim > 0., "swags" | "band" => !open(kind), "tall" => kind != "circlet", _ => true }
}

/// `ring`: how far the head goes in front, behind and to a side where it sits.
struct Made { skull: Skull, ring: [f32; 3], k: f32, base: f32, slope: f32, lean: f32, close: Vec<f32> }

impl Made {
    /// A place round the head, degrees in radians from the front to its left, so broad against the ring, so far out and so high over the brow.
    fn at(&self, a: f32, broad: f32, out: f32, up: f32) -> V3 {
        let (s, c) = a.sin_cos();
        let h = &self.skull;
        let pad = 0.0045 * self.k;
        let deep = if c > 0. { self.ring[0] } else { self.ring[1] } + pad;
        let flat = [s * (self.ring[2] + pad), -c * deep];
        let l = flat[0].hypot(flat[1]).max(1e-6);
        let (x, y) = (flat[0] * broad + flat[0] / l * out, flat[1] * broad + flat[1] / l * out);
        // Down behind and up in front, and to a side.
        [h.at[0] + x, h.at[1] + y, h.at[2] + self.base + up - y * self.slope - x * self.lean]
    }
    /// How much nearer or farther than its ring the head is all round, at the brow: what lies on the skin goes by that.
    fn closed(mut self, pts: &[V3]) -> Made {
        const N: usize = 90;
        let mut far = vec![0f32; N];
        for p in pts {
            let d = sub(*p, self.skull.at);
            let up = d[2] - self.base + d[1] * self.slope;
            if !(-0.012 * self.k..0.014 * self.k).contains(&up) { continue }
            let i = (d[0].atan2(-d[1]) / TAU).rem_euclid(1.) * N as f32;
            let r = d[0].hypot(d[1]);
            for j in -2i32..=2 { let c = &mut far[(i as i32 + j).rem_euclid(N as i32) as usize]; *c = c.max(r) }
        }
        if far.iter().any(|r| *r <= 0.) { return self }
        for _ in 0..3 { far = (0..N).map(|i| (far[(i + N - 1) % N] + 2. * far[i] + far[(i + 1) % N]) / 4.).collect() }
        self.close = (0..N).map(|i| { let q = sub(self.at(i as f32 / N as f32 * TAU, 1., 0., 0.), self.skull.at); far[i] + 0.0012 * self.k - q[0].hypot(q[1]) }).collect();
        self
    }
    fn near(&self, a: f32) -> f32 {
        let n = self.close.len();
        if n == 0 { return 0. }
        let x = (a / TAU).rem_euclid(1.) * n as f32;
        let i = x as usize % n;
        self.close[i] + (self.close[(i + 1) % n] - self.close[i]) * (x - i as f32)
    }
    fn round(&self) -> f32 { let [f, b, s] = self.ring; PI * (s + (f + b) / 2.) }
}

/// The head that wears it and its skin's points.
fn skull(files: &crate::solid::Files, on: &Shape) -> Result<(Skull, Vec<V3>), String> {
    let Shape::Solid(s) = on else { return Err("a hat is made to a figure's head".into()) };
    let crate::recipe::Solid::Body(r) = &**s else { return Err("a hat is made to a figure's head".into()) };
    let f = crate::rig::make::stood(r, files).map_err(|e| e.message)?;
    let g = crate::rig::globals(&f.joints, &f.rest());
    let head = f.joints.iter().position(|j| crate::rig::moved::plain(&j.name) == "head").ok_or("a hat needs a bone named head")?;
    let on: Vec<bool> = (0..f.joints.len()).map(|j| { let mut at = Some(j); while let Some(k) = at { if k == head { return true } at = f.joints[k].parent } false }).collect();
    let worn = f.mesh.u32s("worn");
    let mut own = vec![worn.is_none(); f.mesh.vertices()];
    if let Some(w) = worn { f.mesh.tris().zip(w).filter(|x| *x.1 == 0).for_each(|(t, _)| t.iter().for_each(|v| own[*v as usize] = true)) }
    let pts: Vec<V3> = f.skin.iter().zip(f.mesh.positions.iter()).zip(&own).filter(|((h, _), own)| **own && on[h[0].0 as usize] && h[0].1 > 0.5).map(|x| *x.0.1).collect();
    let s = Skull::of(&pts, g[head].t).map_err(|_| "a hat needs a head: skin that hangs on the bone `head`")?;
    Ok((s, pts))
}

/// A small ball, for a bead.
fn bead(to: &mut Skin, at: V3, up: V3, r: f32, n: usize) {
    let prof: Vec<[f32; 2]> = (0..=n / 2).map(|i| { let (s, c) = (i as f32 / (n / 2) as f32 * PI).sin_cos(); [s * r, -c * r] }).collect();
    let side = if up[0].abs() < 0.8 { [1., 0., 0.] } else { [0., 1., 0.] };
    to.turned(at, up, side, &prof, n, 1., Edge::Smooth);
}

/// A cord round a closed line.
fn cord(to: &mut Skin, line: &[V3], r: f32) {
    let shape: Vec<[f32; 2]> = (0..8).map(|i| { let (s, c) = (i as f32 / 8. * TAU).sin_cos(); [c * r, s * r] }).collect();
    to.hoop(line, [0., 0., 1.], &shape, Edge::Smooth);
}

pub fn make(h: &Hat, files: &crate::solid::Files) -> Result<Mesh, String> {
    let (s, pts) = skull(files, &h.on)?;
    if let Some((of, side)) = &h.with {
        let f = parts(h, s, &pts).1[*side as usize];
        let mut m = crate::shapes::shape_mesh(of, files)?;
        let back = if *side == 0 { 0. } else { m.positions.iter().fold(0f32, |a, p| a.max(p[1])) };
        // A kit for a side is made with its face to -y, hanging; one for the front with its face to z.
        let on = |p: V3| if *side == 0 { p } else { [p[0], p[2], back - p[1]] };
        let flip = if *side == 2 { -1. } else { 1. };
        let to = |p: V3| { let q = on([p[0] * flip, p[1], p[2]]); add(f[3], add(mul(f[0], q[0]), add(mul(f[1], q[1]), mul(f[2], q[2])))) };
        m.positions = std::sync::Arc::new(m.positions.iter().map(|p| to(*p)).collect());
        if flip < 0. { m.flip() }
        return Ok(m);
    }
    let m = parts(h, s, &pts).0.into_iter().nth(h.part as usize).ok_or("no such part")?;
    if m.is_empty() { return Err(format!("a {} like this has no {}", h.kind, PARTS[h.part as usize])) }
    Ok(m.mesh())
}

/// Its skins, and its front and its two sides: right, up and out there, and where.
fn parts(h: &Hat, mut s: Skull, pts: &[V3]) -> ([Skin; 4], [[V3; 4]; 3]) {
    let mut out: [Skin; 4] = Default::default();
    let form = form(&h.kind);
    let k = (s.fore + s.back) / 0.195;
    let tilt = h.tilt.map_or(form.tilt, |t| t as f32).to_radians().tan();
    // Round the head where it sits, not round its ears.
    let base = s.up * form.sits;
    let ring = pts.iter().map(|p| sub(*p, s.at)).filter(|p| p[2] > base - p[1] * tilt - 0.01 * k).fold([0f32; 3], |a, p| [a[0].max(-p[1]), a[1].max(p[1]), a[2].max(p[0].abs())]);
    let ring = if ring[0].min(ring[1]) < 0.03 * k { [s.fore, s.back, s.side] } else { ring };
    let ring = [ring[0], ring[1], ring[2].min((ring[0] + ring[1]) * 0.42)];
    s.side = s.side.min(ring[2] * 1.06);
    let on = Made { base, ring, slope: tilt, lean: (h.lean as f32).to_radians().tan(), skull: s, k, close: Vec::new() };
    let n = (((64. * h.fine as f32) as usize) / 4 * 4).max(24);
    let place = |p: V3, above: V3, out: V3| -> [V3; 4] { let up = unit(sub(above, p)); let x = unit(cross(up, out)); [x, up, cross(x, up), p] };
    let side = |p: V3| place(p, add(p, [0., 0., 1.]), [(p[0] - s.at[0]).signum(), 0., 0.]);
    if open(&h.kind) {
        let on = if h.kind == "circlet" { on.closed(pts) } else { on };
        let up = metal(h, &on, n, &mut out);
        let at = |a: f32, z: f32| on.at(a, 1., 0.0024 * k + on.near(a), z);
        return (out, [place(at(0., up), at(0., up + 0.01), [0., -1., 0.]), side(at(PI / 2., up)), side(at(-PI / 2., up))]);
    }
    let angle = |i: usize| i as f32 / n as f32 * TAU;
    // High enough for the head in it.
    let top = s.up - on.base + 0.007 * k;
    let peak = form.line.iter().map(|p| p[1]).fold(0f32, f32::max).max(1.);
    let tall = (h.tall.map_or(form.tall * k, |t| t as f32)).max(top / form.line[form.line.len() - 1][1].min(peak));
    let line = super::loft::even(&super::loft::curve(&form.line.iter().map(|p| [p[0], p[1], 0.]).collect::<Vec<_>>(), 8), ((26. * h.fine as f32) as usize).max(12));
    // One place of its outside: `p` its breadth and height, `out` metres off it.
    let body = |a: f32, p: V3, out: f32| -> V3 {
        let z = p[1] * tall;
        let x = p[1].max(0.);
        // Soft stuff creases a little where it leans and sags.
        let c = form.creases * k * 0.006 * ((x * 9. + (a * 2.).sin() * 0.7).sin() * (1. - (2. * x - 1.).powi(2)).max(0.) + 0.35 * (a * 3. + x * 5.).sin() * x);
        let mut q = on.at(a, p[0], out + if p[0] > 0.06 { c } else { 0. }, z);
        q[0] += form.drift[0] * tall * x * x;
        q[1] += form.drift[1] * tall * x * x;
        // Never into the head.
        let d = sub(q, s.at);
        let deep = if d[1] < 0. { s.fore } else { s.back };
        let e = (d[0] / (s.side + 0.004 * k)).abs().powf(2.3) + (d[1] / (deep + 0.004 * k)).abs().powf(2.3) + (d[2].max(0.) / (s.up + 0.005 * k)).powf(2.3);
        if e < 1. && d[2] > 0. { add(s.at, mul(d, e.max(1e-3).powf(-1. / 2.3))) } else { q }
    };
    let brim = h.brim.map_or(form.brim * k, |b| b as f32);
    let thick = 0.0028 * k;
    // Out along the brim: 0 at the head, 1 its edge.
    let far = |a: f32| if form.peak { let x = (a.sin().atan2(a.cos()).abs() / 1.12).min(1.); (1. - x.powi(4)).max(0.).sqrt() } else { 1. };
    let edge = |a: f32, x: f32, up: f32| -> V3 {
        let (s2, c) = (a.sin().powi(2), a.cos());
        let w = brim * far(a);
        let curl = form.curl[0] * s2 * x.powf(1.6) - form.curl[1] * c * x.powf(1.4) * if c > 0. { 1. } else { 0.55 } * if form.peak { a.cos().max(0.) } else { 1. };
        on.at(a, 1., w * x, curl * brim + up)
    };
    let ring = |f: &dyn Fn(f32) -> V3| -> Vec<V3> { (0..n).map(|i| f(angle(i))).collect() };
    let mut rings: Vec<Vec<V3>> = Vec::new();
    // Up inside, down its sweatband, out under the brim, round its edge, back over it and up.
    for (b, z) in [(0.955f32, 0.034f32), (0.965, 0.016), (0.968, 0.001)] { rings.push(ring(&|a| on.at(a, b, 0., z * k))) }
    if brim > 0. {
        let steps = 7;
        for i in 0..=steps { let x = i as f32 / steps as f32; rings.push(ring(&|a| edge(a, x, -thick * 0.5 * far(a)))) }
        rings.push(ring(&|a| edge(a, 1. + thick * 0.45 / brim, 0.)));
        for i in (0..=steps).rev() { let x = i as f32 / steps as f32; rings.push(ring(&|a| edge(a, x, thick * 0.5 * far(a)))) }
    } else {
        rings.push(ring(&|a| on.at(a, 0.985, 0., -0.0012 * k)));
    }
    let foot = if brim > 0. { thick } else { 0. };
    rings.extend(line.iter().filter(|p| p[1] * tall >= foot).map(|p| ring(&|a| body(a, *p, 0.))));
    out[0].rings(&rings, true, true, Edge::Plain);
    if h.kind == "kerchief" {
        // Tied behind: a knot, and two ends that hang down the nape.
        let at = add(body(PI, line[1], 0.), [0., 0.006 * k, 0.]);
        let flat = |c: V3, wide: f32, thick: f32, lean: f32| -> Vec<V3> { (0..12).map(|i| { let (s, x) = (i as f32 / 12. * TAU).sin_cos(); add(c, [x * wide, s * thick + x * wide * lean, x * wide * lean * 0.4]) }).collect() };
        out[0].rings(&(0..=6).map(|i| { let v = i as f32 / 3. - 1.; let r = (1. - v * v * 0.86).sqrt(); flat(add(at, [0., 0.004 * k, 0.012 * k * v]), 0.015 * k * r, 0.010 * k * r, 0.) }).collect::<Vec<_>>(), true, true, Edge::Plain);
        for (side, long) in [(1f32, 0.135f32), (-1., 0.110)] {
            out[0].rings(&(0..=10).map(|i| { let v = i as f32 / 10.; let wide = k * (0.007 + 0.019 * (v * 1.7).min(1.) - 0.0245 * ((v - 0.6).max(0.) / 0.4)); flat(add(at, [side * k * (0.006 + 0.030 * v), k * (0.006 + 0.014 * (v * 3.).min(1.) + 0.005 * (v * 7. + side).sin()), -long * k * v]), wide, 0.0016 * k, side * 0.35 * (v * 5.).sin()) }).collect::<Vec<_>>(), true, true, Edge::Plain);
        }
    }
    // ---- its band, and a cord along its edges
    let band = h.band.map_or(form.band * k, |b| b as f32).min(tall * 0.8);
    let on_line = |z: f32| -> V3 { let i = line.partition_point(|p| p[1] * tall < z).clamp(1, line.len() - 1); let (a, b) = (line[i - 1], line[i]); let t = ((z / tall - a[1]) / (b[1] - a[1]).max(1e-6)).clamp(0., 1.); add(a, mul(sub(b, a), t)) };
    let t = 0.0016 * k;
    if band > 0. {
        let from = foot + if brim > 0. { 0.0005 } else { -0.0004 };
        let round = |z: f32, out: f32| ring(&|a| body(a, on_line(z), out));
        let mut b = vec![round(from, 0.0002), round(from + 0.0004, t)];
        for i in 1..5 { b.push(round(from + band * i as f32 / 5., t * 1.25)) }
        b.extend([round(from + band - 0.0006, t), round(from + band, 0.0002)]);
        out[1].rings(&b, true, true, Edge::Plain);
    }
    for c in form.cords { cord(&mut out[1], &ring(&|a| body(a, on_line(c * tall.max(1e-3)), 0.0004 * k)), 0.0021 * k) }
    if brim > 0. && !form.peak { cord(&mut out[1], &ring(&|a| edge(a, 1., 0.)), thick * 0.72) }
    if form.peak {
        // Its button, and the seams of its six pieces.
        bead(&mut out[1], add(body(0., line[line.len() - 1], 0.), [0., 0., 0.001]), [0., 0., 1.], 0.006 * k, 10);
        for i in 0..6 { let a = i as f32 / 6. * TAU + 0.0; let l: Vec<V3> = line.iter().map(|p| body(a, *p, 0.0003 * k)).collect(); out[1].bar(&l, |_| 0.0009 * k, 6) }
    }
    let front = if brim == 0. && tall > band * 2.5 { foot + band + (tall - band) * 0.3 } else { foot + band * 0.5 };
    let at = |a: f32, z: f32| body(a, on_line(z), t * 1.3);
    let low = foot + band.max(0.01 * k) * 0.5;
    let ways = [place(at(0., front), at(0., front + 0.012 * k), [0., -1., 0.]), side(at(PI / 2., low)), side(at(-PI / 2., low))];
    // ---- beads hung round it
    if h.swags > 0 {
        let r = 0.0032 * k;
        let from = (band + foot + 0.036 * k).min(tall * 0.8).max(0.03 * k);
        let one = on.round() / h.swags as f32;
        let sag = (one * 0.3).min(from - foot - r).max(r * 2.);
        for i in 0..h.swags {
            let l: Vec<V3> = (0..=24).map(|j| { let x = j as f32 / 24.; let a = (i as f32 + x) / h.swags as f32 * TAU + PI / h.swags as f32; body(a, on_line(from - sag * 4. * x * (1. - x)), r * 0.8 + 0.0008 * k) }).collect();
            let long: f32 = l.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
            let count = (long / (r * 2.05)) as usize;
            for (j, p) in super::loft::even(&l, count + 1).into_iter().enumerate().skip(1) {
                let big = if j == count { 1.7 } else { 1. };
                let d = sub(p, s.at);
                bead(&mut out[2], p, unit([d[0], d[1], 0.]), r * big, if big > 1. { 12 } else { 8 });
            }
        }
    }
    (out, ways)
}

/// A crown or a circlet: a band round the brow with blades that stand on it, or lines that part and meet, and stones.
/// How high its front is to have something on it.
fn metal(h: &Hat, on: &Made, n: usize, out: &mut [Skin; 4]) -> f32 {
    let k = on.k;
    let r = on.round() / TAU;
    // What is drawn flat, x round to the left and y up and z out, brought onto the head.
    let bend = |a: f32| move |p: V3| on.at(a + p[0] / r, 1., p[2] + on.near(a + p[0] / r), p[1]);
    let ring = |f: &dyn Fn(f32) -> [f32; 2]| -> Vec<V3> { (0..n * 2).map(|i| { let a = i as f32 / (n * 2) as f32 * TAU; let [o, u] = f(a); on.at(a, 1., o, u) }).collect() };
    let stone = |out: &mut [Skin; 4], a: f32, up: f32, size: f32, kind: &str| {
        let (mut m, mut g) = (Skin::default(), Skin::default());
        super::horned::gem(kind, size, [0., up, 0.0008 * k], &mut m, &mut g, 0.8);
        out[0].add(&m, bend(a));
        out[3].add(&g, bend(a));
    };
    let blade = |out: &mut [Skin; 4], a: f32, b: Blade| { let mut s = Skin::default(); b.onto(&mut s); out[0].add(&s, bend(a)) };
    if h.kind == "crown" {
        let points = if h.points > 0 { h.points } else { 8 };
        let tall = h.tall.map_or(0.085 * k, |t| t as f32);
        let band = (tall * 0.3).clamp(0.012 * k, 0.05 * k);
        let t = 0.0022 * k;
        let rim = 0.0034 * k;
        let one = |z: f32, o: f32| ring(&|_| [o, z]);
        // The band, a rolled edge above and below it.
        out[0].rings(&[one(0., -0.0012 * k), one(-rim * 0.5, t), one(-rim * 0.2, t + rim * 0.6), one(rim * 0.6, t + rim * 0.6), one(rim, t), one(band - rim, t), one(band - rim * 0.6, t + rim * 0.6), one(band + rim * 0.2, t + rim * 0.6), one(band + rim * 0.5, t), one(band, -0.0012 * k), one(band * 0.5, -0.0014 * k), one(0., -0.0012 * k)], true, true, Edge::Plain);
        let across = on.round() / points as f32;
        for i in 0..points {
            let a = i as f32 / points as f32 * TAU;
            let main = i % 2 == 0;
            let long = (tall - band) * if main { 1. } else { 0.66 };
            let at = [0., (band - rim) as f64, (t * 0.3) as f64];
            let b = Blade { wide: (across * if main { 0.62 } else { 0.4 }).min(long * 0.6) as f64, high: 0.006 * k as f64, lift: [2., 9.], bend: 0., at, fine: h.fine, ..Blade::new(if main { "leaf" } else { "spike" }, long as f64) };
            blade(out, a, b);
            if main { for side in [-1., 1.] { blade(out, a, Blade { turn: 58. * side, bend: -50. * side, wide: across as f64 * 0.16, high: 0.0045 * k as f64, lift: [2., 6.], at: [0., at[1], at[2] * 0.6], fine: h.fine * 0.8, ..Blade::new("sickle", across as f64 * 0.42) }) } }
            if h.gems { stone(out, a, band * 0.5, band * if main { 0.27 } else { 0.17 }, if main { "oval" } else { "round" }) }
        }
        return band * 0.5;
    }
    // A circlet: two fine lines that cross and part again, lowest over the brow, and stars where they meet.
    let wave = |a: f32, sign: f32| -> f32 {
        let x = a.sin().atan2(a.cos()).abs() / PI;
        let v = 0.02 * k * (1. - x * 3.4).max(0.).powi(2);
        let part = 0.0095 * k * (1. - (x * 1.35).powi(2)).max(0.08);
        -v * if sign < 0. { 1. } else { 0.15 } + sign * part * (a * 5.).cos().abs().powf(0.8) + 0.006 * k
    };
    for sign in [-1f32, 1.] { let l = ring(&|a| [0.0014 * k + 0.0006 * k * sign + on.near(a), wave(a, sign)]); cord(&mut out[0], &l, 0.0014 * k) }
    for i in 0..5i32 {
        // Where they meet: one place in ten round, those in front.
        let a = (i as f32 - 2.) * PI / 5.;
        let size = [0.011f64, 0.016, 0.026, 0.016, 0.011][i as usize] * k as f64;
        let up = if i == 2 { wave(0., -1.) } else { wave(a + PI / 10. * (a.signum()), 0.) };
        let a = if i == 2 { 0. } else { a + PI / 10. * a.signum() };
        for j in 0..4 {
            let long = size * if j % 2 == 0 { 1.2 } else { 0.7 };
            blade(out, a, Blade { turn: 90. * j as f64, wide: size * 0.36, high: 0.0032 * k as f64, lift: [3., 3.], at: [0., up as f64, 0.0014 * k as f64], fine: 0.6, ..Blade::new("spike", long) });
        }
        if h.gems && i == 2 { stone(out, a, up, 0.0042 * k, "round") }
    }
    wave(0., -1.)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_hat_goes_round_the_head_and_over_it() {
        let s = Skull { at: [0., 0., 1.7], up: 0.115, down: 0.115, fore: 0.095, back: 0.1, side: 0.078 };
        for kind in KINDS {
            let h = Hat { kind: kind.to_string(), on: Shape::Box { size: [1.; 3], bev: 0., seg: 1 }, tall: None, brim: None, band: None, tilt: None, lean: 0., points: 0, swags: if open(kind) { 0 } else { 5 }, gems: true, with: None, fine: 1., part: 0 };
            let [m, trim, beads, _] = parts(&h, s, &[]).0;
            let m = m.mesh();
            let top = m.positions.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
            assert!(open(kind) || top > 1.7 + 0.115 + 0.003, "{kind} ends at {top}, in the head");
            for p in m.positions.iter().filter(|p| p[2] > 1.76) {
                let e = (p[0] / 0.078).powi(2) + ((p[1]) / if p[1] < 0. { 0.095 } else { 0.1 }).powi(2) + ((p[2] - 1.7) / 0.115).powi(2);
                assert!(e > 0.93, "{kind} goes through the head at {p:?}");
            }
            assert!(open(kind) || !beads.is_empty(), "{kind} has no beads");
            let _ = trim;
        }
    }
}
