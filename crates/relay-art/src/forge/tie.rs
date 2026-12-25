//! What a wire or a strap is fastened to: its ends come to the surface of a solid that is there already, and the joint is made with them. An
//! eye that is riveted on and the wire hooked through it, a collar it goes into, a drop of solder, a staple a strap is folded round and
//! sewn. A thing that ends beside what should hold it, or goes into it with nothing round it, was never made by anybody.

use super::join::{rivet, wire};
use super::lash::Lash;
use super::loft::{curve, even, Edge, Skin};
use crate::recipe::Shape;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::f32::consts::{PI, TAU};

pub const ENDS: &[&str] = &["eyes", "collars", "solder", "plain"];

/// How far an end may be from what it is fastened to.
const REACH: f32 = 0.10;

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Line {
    Wire { pts: Vec<[f64; 3]>, r: f64, ends: String },
    Strap(Box<Lash>),
}

/// A part of one, by its number in [`Tie::mats`].
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Tie {
    pub what: Line,
    pub on: Shape,
    pub part: u8,
}

impl Line {
    pub fn mats(&self) -> &'static [&'static str] { match self { Line::Wire { .. } => &["Iron"], Line::Strap(l) => l.mats() } }
}

/// Where an end is fastened, and the way out of the surface there.
#[derive(Clone, Copy)]
struct Foot { at: V3, out: V3 }

struct Ground { tree: Bvh }

impl Ground {
    fn new(on: &Mesh) -> Ground {
        Ground { tree: Bvh::new((0..on.faces()).flat_map(|f| { let v = on.face_verts(f); (1..v.len() - 1).map(|k| [v[0], v[k], v[k + 1]].map(|i| on.positions[i as usize])).collect::<Vec<_>>() }).collect()) }
    }

    /// The way out about a place: of all that is near it, so that a sharp edge or a facet does not turn it.
    fn out(&self, at: V3, t: u32, near: f32) -> V3 {
        let normal = |t: u32| { let [a, b, c] = self.tree.triangles()[t as usize]; unit(cross(sub(b, a), sub(c, a))) };
        let n = normal(t);
        let x = unit(cross(n, if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
        let y = cross(n, x);
        let mut sum = n;
        for i in 0..8 {
            let (s, c) = (i as f32 / 8. * TAU).sin_cos();
            let from = add(add(at, mul(n, near)), add(mul(x, c * near), mul(y, s * near)));
            if let Some(h) = self.tree.ray(from, mul(n, -1.), near * 2.5) { let m = normal(h.tri); if dot(m, n) > 0.3 { sum = add(sum, m) } }
        }
        unit(sum)
    }

    /// Where a line that ends at `l[0]` meets it: where it comes out of it, else the nearest place to its end.
    fn foot(&self, l: &[V3], near: f32, which: &str) -> Result<Foot, String> {
        // Its last stretch: further back it goes past other things.
        let whole: f32 = l.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        let mut gone = 0f32;
        let from = (1..l.len()).take_while(|i| { gone += len(sub(l[*i], l[*i - 1])); gone < (whole * 0.25).min(0.05) }).last().unwrap_or(1);
        for i in (1..=from).rev() {
            let d = sub(l[i - 1], l[i]);
            let far = len(d);
            if far < 1e-7 { continue }
            if let Some(h) = self.tree.ray(l[i], mul(d, 1. / far), far) { let at = add(l[i], mul(d, h.t / far)); return Ok(Foot { at, out: self.out(at, h.tri, near) }) }
        }
        let (_, at, t) = self.tree.nearest(l[0], REACH).ok_or_else(|| {
            let far = self.tree.nearest(l[0], 1e3).map_or(String::new(), |n| format!(", it is {:.0} mm off", n.0 * 1000.));
            format!("its {which} end at ({:.3}, {:.3}, {:.3}) comes nowhere near what it is fastened to{far}: bring it within {:.0} mm", l[0][0], l[0][1], l[0][2], REACH * 1000.)
        })?;
        Ok(Foot { at, out: self.out(at, t, near) })
    }
}

/// What is left of a line that begins at `l[0]` past `off` from a place.
fn past(l: &[V3], from: V3, off: f32) -> Vec<V3> {
    let half = l.len() / 2;
    let k = (0..half).rev().find(|i| len(sub(l[*i], from)) < off).map_or(0, |i| i + 1);
    l[k..].to_vec()
}

/// Smoothed about one place, so that a line goes into its hook without a kink.
fn eased(l: &mut [V3], about: V3, near: f32) {
    for _ in 0..24 {
        let was = l.to_vec();
        for i in 1..l.len() - 1 {
            let k = (1. - len(sub(was[i], about)) / near).max(0.);
            l[i] = lerp(was[i], mul(add(was[i - 1], was[i + 1]), 0.5), k.min(0.9));
        }
    }
}

/// An eye on the surface, and the way a wire that comes along `l` (from that end) goes round through it: the points before `l`'s own.
fn eye(m: &mut Skin, f: Foot, l: &[V3], r: f32) -> Vec<V3> {
    let (n, big, bar, round) = (f.out, r * 2.7, r * 0.85, r * 2.5);
    let heart = add(f.at, mul(n, big + r * 0.35));
    // The hook hangs in the eye by its inner side.
    let hook = add(heart, mul(n, big - bar - r * 1.03 + round));
    let l = past(l, hook, r * 9.);
    let to = sub(l[0], hook);
    let along = { let flat = sub(to, mul(n, dot(to, n))); if len(flat) > r * 0.5 { unit(flat) } else { unit(cross(n, if n[0].abs() < 0.9 { [1., 0., 0.] } else { [0., 1., 0.] })) } };
    let side = cross(n, along);
    // The eye stands across the hook.
    let ring: Vec<V3> = (0..40).map(|i| { let (s, c) = (i as f32 / 40. * TAU).sin_cos(); add(heart, add(mul(side, c * big), mul(n, s * big))) }).collect();
    m.hoop(&ring, along, &wire(bar, 14), Edge::Smooth);
    m.turned(sub(f.at, mul(n, r * 0.5)), n, side, &[[r * 3.9, 0.], [r * 3.9, r * 1.05], [r * 3.6, r * 1.35], [r * 1.7, r * 1.45], [r * 1.35, r * 1.9], [0., r * 2.0]], 36, 1., Edge::Plain);
    // Straight to where it touches its own bow, once round and closed beside itself.
    let (x, y) = (dot(to, along), dot(to, n));
    let (far, at) = (x.hypot(y).max(round * 1.2), y.atan2(x));
    let lean = (round / far).acos();
    let way = if (at + lean).sin() >= (at - lean).sin() { 1. } else { -1. };
    let mut hook: Vec<V3> = (0..=44).map(|i| {
        let k = i as f32 / 44.;
        let (s, c) = (at + way * (lean + k * TAU * 0.95)).sin_cos();
        add(hook, add(add(mul(along, c * round), mul(n, s * round)), mul(side, r * 2.15 * (k * k * (3. - 2. * k) - 0.35))))
    }).collect();
    hook.reverse();
    hook
}

/// A turned collar the wire goes into, or what the solder left round it.
fn collar(m: &mut Skin, f: Foot, r: f32, solder: bool) {
    let side = unit(cross(f.out, if f.out[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
    let low = -r * 0.6;
    let prof: Vec<[f32; 2]> = if solder { vec![[3.0, low / r], [2.9, 0.12], [2.35, 0.32], [1.8, 0.62], [1.42, 1.1], [1.18, 1.75], [1.02, 2.5]] } else { vec![[3.1, low / r], [3.1, 0.55], [2.85, 0.8], [2.0, 0.9], [1.85, 1.15], [1.85, 2.5], [2.05, 2.7], [2.05, 3.25], [1.75, 3.5], [1.0, 3.5]] };
    m.turned(f.at, f.out, side, &prof.iter().map(|p| [p[0] * r, p[1] * r]).collect::<Vec<_>>(), 32, 1., if solder { Edge::Smooth } else { Edge::Plain });
}

fn wired(pts: &[[f64; 3]], r: f32, ends: &str, on: &Ground) -> Result<Vec<Skin>, String> {
    let mut m = Skin::default();
    let mut l: Vec<V3> = pts.iter().map(|p| p.map(|x| x as f32)).collect();
    let long: f32 = l.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
    l = even(&l, ((long / (r * 1.2)).ceil() as usize).clamp(24, 900));
    for which in ["first", "last"] {
        // Each end in its turn as the first.
        let f = on.foot(&l, r * 3., which)?;
        let (before, rest, at) = match ends {
            "eyes" => {
                let hook = eye(&mut m, f, &l, r);
                let q = add(f.at, mul(f.out, r * 6.));
                // The line is drawn over to where the hook leaves off, all of it a little and most near by, so that it goes on from there with no jog.
                let mut rest = past(&l, q, r * 7.);
                let (a, b) = (hook[hook.len() - 1], hook[hook.len() - 2]);
                let by = sub(add(a, mul(unit(sub(a, b)), len(sub(rest[0], a)).min(r * 5.))), rest[0]);
                let reach = (long * 0.38).max(r * 16.);
                let mut gone = 0.;
                for (i, p) in rest.iter_mut().enumerate() {
                    if i > 0 { gone += long / l.len() as f32 }
                    let k = (1. - gone / reach).max(0.);
                    *p = add(*p, mul(by, k * k * (3. - 2. * k)));
                }
                (hook, rest, q)
            }
            "collars" => {
                collar(&mut m, f, r, false);
                let p = |h: f32| add(f.at, mul(f.out, r * h));
                (vec![p(-1.2), p(0.5), p(2.), p(3.6), p(4.6)], past(&l, f.at, r * 12.), p(6.))
            }
            "solder" => { collar(&mut m, f, r, true); (vec![sub(f.at, mul(f.out, r * 1.2)), f.at, add(f.at, mul(f.out, r * 1.8))], past(&l, f.at, r * 7.), add(f.at, mul(f.out, r * 3.))) }
            _ => (vec![sub(f.at, mul(f.out, r)), f.at], past(&l, f.at, r * 3.), f.at),
        };
        if rest.len() < 4 { return Err(format!("the wire is {:.0} mm long and {:.1} thick: too short for its two ends", long * 1000., r * 2000.)) }
        // From what is made at its end to the line it was given, in one bow.
        // It leaves the one along its own way and comes into the other along that one's, so neither end of it is a kink.
        let gap: Vec<V3> = {
            let (a, b) = (before[before.len() - 1], rest[0]);
            let far = len(sub(b, a));
            let (u, v) = (mul(unit(sub(a, before[before.len() - 2])), far), mul(unit(sub(rest[2], b)), far));
            (0..14).map(|i| {
                let t = i as f32 / 14.;
                let (t2, t3) = (t * t, t * t * t);
                add(add(mul(a, 2. * t3 - 3. * t2 + 1.), mul(u, t3 - 2. * t2 + t)), add(mul(b, 3. * t2 - 2. * t3), mul(v, t3 - t2)))
            }).collect()
        };
        let before_ends = before.len() + 6;
        let mut all = before;
        all.extend(gap.into_iter().skip(1));
        all.extend(rest);
        if ends == "eyes" { let bend = all[before_ends]; eased(&mut all, bend, r * 11.) }
        eased(&mut all, if ends == "eyes" { add(at, mul(f.out, r * 6.)) } else { at }, r * if ends == "eyes" { 5. } else { 3. });
        all.reverse();
        l = all;
    }
    m.touched(0.7);
    m.bar(&l, |_| r, 16);
    Ok(vec![m])
}

fn strapped(s: &Lash, on: &Ground) -> Result<Vec<Skin>, String> {
    let (wide, thick, ring) = (s.wide as f32, s.thick as f32, s.ring as f32);
    let mut l: Vec<V3> = s.pts.iter().map(|p| p.map(|x| x as f32)).collect();
    let long: f32 = l.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
    l = even(&l, ((long / (wide * 0.2)).ceil() as usize).clamp(16, 400));
    let mut metal = Skin::default();
    let mut feet = Vec::new();
    for which in ["first", "last"] {
        let f = on.foot(&l, wide * 0.35, which)?;
        let bar = add(f.at, mul(f.out, ring + thick * 1.35 + 0.0012));
        let mut all = vec![bar];
        all.extend(past(&l, bar, wide * 0.55));
        if all.len() < 5 { return Err(format!("the strap is {:.0} mm long and {:.0} wide: too short for its two ends", long * 1000., wide * 1000.)) }
        all.reverse();
        l = all;
        feet.push((f, bar));
    }
    let lash = Lash { pts: l.iter().map(|p| p.map(f64::from)).collect(), ends: "loops".into(), ..s.clone() };
    let up = lash.ways(&l);
    for (k, (f, bar)) in feet.into_iter().enumerate() {
        // A staple over the surface, across the strap: two feet that are riveted down, and a bar between them.
        let (i, j) = if k == 0 { (0, 1) } else { (l.len() - 1, l.len() - 2) };
        let side = cross(up[i], unit(sub(l[j], l[i])));
        let side = unit(sub(side, mul(f.out, dot(side, f.out))));
        let (half, h) = (wide / 2. + ring * 1.6, dot(sub(bar, f.at), f.out));
        let at = |x: f32, z: f32| add(f.at, add(mul(side, x), mul(f.out, z)));
        let foot = |s: f32| -> Foot { on.tree.nearest(at(s * (half + ring * 3.2), 0.), 0.03).map_or(Foot { at: at(s * (half + ring * 3.2), 0.), out: f.out }, |(_, p, t)| Foot { at: p, out: on.out(p, t, ring * 2.) }) };
        let (a, b) = (foot(-1.), foot(1.));
        let low = |f: &Foot| add(f.at, mul(f.out, ring * 0.35));
        let line = curve(&[low(&a), at(-half - ring * 0.9, ring * 0.55), at(-half - ring * 0.1, h * 0.72), at(-half + ring * 0.9, h), at(0., h), at(half - ring * 0.9, h), at(half + ring * 0.1, h * 0.72), at(half + ring * 0.9, ring * 0.55), low(&b)], 7);
        metal.touched(0.5);
        metal.bar(&line, |_| ring, 14);
        for f in [&a, &b] {
            metal.turned(sub(f.at, mul(f.out, ring * 0.5)), f.out, side, &[[ring * 3.1, 0.], [ring * 3.1, ring * 1.0], [ring * 2.85, ring * 1.25], [0., ring * 1.25]], 28, 1., Edge::Plain);
            rivet(&mut metal, add(f.at, mul(f.out, ring * 0.75)), f.out, ring * 1.25, false);
        }
    }
    let mut parts = lash.parts();
    parts[1].add(&metal, |p| p);
    Ok(parts)
}

pub fn make(t: &Tie, on: &Mesh) -> Result<Mesh, String> {
    let g = Ground::new(on);
    if g.tree.triangles().is_empty() { return Err("there is nothing of what it is fastened to".into()) }
    let all = match &t.what { Line::Wire { pts, r, ends } => wired(pts, *r as f32, ends, &g)?, Line::Strap(s) => strapped(s, &g)? };
    let m = all.into_iter().nth(t.part as usize).ok_or("no such part")?;
    if m.is_empty() { return Err("there is nothing of it in that stuff".into()) }
    Ok(m.mesh())
}

/// A line that hangs between its ends: lower in its middle by `sag`.
pub fn hung(pts: &[[f64; 3]], sag: f64) -> Vec<[f64; 3]> {
    let p: Vec<V3> = pts.iter().map(|p| p.map(|x| x as f32)).collect();
    let l = even(&p, p.len().max(48));
    let n = l.len();
    l.iter().enumerate().map(|(i, p)| { let k = (PI * i as f32 / (n - 1) as f32).sin().powf(1.2); [f64::from(p[0]), f64::from(p[1]), f64::from(p[2]) - sag * f64::from(k)] }).collect()
}
