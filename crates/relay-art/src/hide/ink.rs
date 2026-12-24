//! Drawings on a skin by place (`f.ink(...)`): a tattoo, paint, a brand. The skin about a place is
//! laid flat from it, each point where its own steps over the skin take it, or unrolled round a
//! limb; the drawing is laid on that and goes with the skin in every clip. It is painted, so it
//! costs no triangle and makes no body again.

use super::ground::{Foot, Ground};
use super::marks::{ease, flat, Is, Marks};
use super::motifs::{self, Art};
use super::HideRecipe;
use crate::model::text::{regions, svg, P};
use crate::recipe::Span;
use crate::rig::human::build::HumanRecipe;
use crate::rig::{Figure, Hang};
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::{Layer, Paint, Texture};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::cmp::Reverse;
use std::collections::BinaryHeap;
use std::sync::Arc;

pub const KINDS: [&str; 3] = ["tattoo", "paint", "brand"];

/// What is drawn.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum What {
    Named(String),
    Path(String),
    Text { text: String, font: String },
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct InkRecipe {
    pub what: What,
    pub at: String,
    pub kind: String,
    /// Metres along its longer side; how tall a band is.
    pub size: Option<f64>,
    /// Degrees, as a clock's hand goes.
    pub turn: f64,
    /// All round the limb.
    pub round: bool,
    pub color: Option<[f64; 3]>,
    pub much: f64,
    /// 0 fresh, 1 old: blurred and pale; of paint, rubbed off.
    pub worn: f64,
    /// It shines by itself, this much.
    pub glow: f64,
    pub both: bool,
    pub seed: u32,
    pub on: Vec<String>,
    #[serde(skip)]
    pub span: Span,
}

/// A drawing as how far each place of it is within its lines, in metres; outside, less than 0.
#[derive(Debug, Clone, Default)]
struct Sheet {
    from: [f32; 2],
    step: f32,
    size: [usize; 2],
    far: Vec<f32>,
}

/// A drawing laid on a mesh: where each of its points is on the sheet, not a number where it is not.
#[derive(Debug, Clone)]
pub struct Chart {
    uv: Vec<[f32; 2]>,
    /// How far on it is the same again: once round the limb, and one of a band.
    round: f32,
    every: f32,
    /// Metres over which its edge goes.
    soft: f32,
    sheet: Sheet,
}

impl Sheet {
    fn of(loops: &[Vec<P>], every: Option<f64>, pad: f64) -> Sheet {
        let mut b = motifs::bounds(loops);
        for k in 0..2 { b[0][k] -= pad; b[1][k] += pad }
        if let Some(e) = every { (b[0][0], b[1][0]) = (0., e) }
        let wide = [b[1][0] - b[0][0], b[1][1] - b[0][1]];
        let step = (wide[0].max(wide[1]) / 700.).max((wide[0] * wide[1] / 360_000.).sqrt()).max(1e-6);
        let size = [0, 1].map(|k| (wide[k] / step).ceil() as usize + 2);
        let edges: Vec<[P; 2]> = loops.iter().flat_map(|l| (0..l.len()).map(move |i| [l[i], l[(i + 1) % l.len()]])).collect();
        // Rows of edges, so that each place asks those near its own height first.
        let far = (0..size[1]).into_par_iter().flat_map_iter(|y| {
            let y = b[0][1] + y as f64 * step;
            let mut near: Vec<(f64, usize)> = edges.iter().enumerate().map(|(i, e)| { let (lo, hi) = (e[0][1].min(e[1][1]), e[0][1].max(e[1][1])); ((lo - y).max(y - hi).max(0.), i) }).collect();
            near.sort_by(|a, b| a.0.total_cmp(&b.0));
            let mut hits: Vec<(f64, i32)> = edges.iter().filter(|e| (e[0][1] <= y) != (e[1][1] <= y)).map(|e| (e[0][0] + (e[1][0] - e[0][0]) * (y - e[0][1]) / (e[1][1] - e[0][1]), if e[1][1] > e[0][1] { 1 } else { -1 })).collect();
            hits.sort_by(|a, b| a.0.total_cmp(&b.0));
            let edges = &edges;
            (0..size[0]).map(move |x| {
                let x = b[0][0] + x as f64 * step;
                let mut most = f64::MAX;
                for (d, i) in &near {
                    if d * d >= most { break }
                    let [p, q] = edges[*i];
                    let (e, v) = ([q[0] - p[0], q[1] - p[1]], [x - p[0], y - p[1]]);
                    let t = ((v[0] * e[0] + v[1] * e[1]) / (e[0] * e[0] + e[1] * e[1]).max(1e-18)).clamp(0., 1.);
                    most = most.min((v[0] - e[0] * t).powi(2) + (v[1] - e[1] * t).powi(2));
                }
                let wound: i32 = hits.iter().take_while(|h| h.0 <= x).map(|h| h.1).sum();
                let d = most.sqrt().min(1.) as f32;
                if wound != 0 { d } else { -d }
            })
        }).collect();
        Sheet { from: b[0].map(|x| x as f32), step: step as f32, size, far }
    }

    fn at(&self, p: [f32; 2]) -> f32 {
        let q = [0, 1].map(|k| (p[k] - self.from[k]) / self.step);
        if q[0] < 0. || q[1] < 0. || q[0] >= (self.size[0] - 1) as f32 || q[1] >= (self.size[1] - 1) as f32 { return -1. }
        let (x, y) = (q[0] as usize, q[1] as usize);
        let (s, t) = (q[0].fract(), q[1].fract());
        let g = |x: usize, y: usize| self.far[y * self.size[0] + x];
        (g(x, y) * (1. - s) + g(x + 1, y) * s) * (1. - t) + (g(x, y + 1) * (1. - s) + g(x + 1, y + 1) * s) * t
    }
}

impl Chart {
    /// How far within its lines a place of the mesh is: a face's corners, how much of each.
    pub fn within(&self, v: &[u32; 3], w: &[f32; 3]) -> f32 {
        let mut c = [[0f32; 2]; 3];
        for k in 0..3 { match self.uv.get(v[k] as usize) { Some(p) if p[0].is_finite() => c[k] = *p, _ => return -1. } }
        if self.round > 0. { for k in 1..3 { c[k][0] += ((c[0][0] - c[k][0]) / self.round).round() * self.round } }
        let mut p = [0, 1].map(|i| (0..3).map(|k| c[k][i] * w[k]).sum::<f32>());
        if self.every > 0. { p[0] = p[0].rem_euclid(self.every) }
        self.sheet.at(p)
    }

    /// How much of its colour is there, with an edge no sharper than a pixel.
    pub fn cover(&self, far: f32, px: f32) -> f32 {
        let soft = self.soft.max(0.75 * px);
        ease(0.5 + far / soft / 2.)
    }
}

/// How a flat drawing lies about a place: its middle, the way that is up on it, the way that is right.
struct Laid {
    foot: Foot,
    right: V3,
}

const MIDDLE: [&str; 6] = ["spine", "pelvis", "neck", "head", "clavicle", "jaw"];

/// The skin laid flat from a place: each point where the steps over the skin from it lead, averaged
/// over those before it. None farther than `r`.
fn spread(g: &Ground, near: &[Vec<u32>], n: &[V3], at: &Laid, r: f32) -> Vec<[f32; 2]> {
    let pos = &g.mesh.positions;
    let mut uv = vec![[f32::NAN; 2]; pos.len()];
    let mut way = vec![[0f32; 3]; pos.len()];
    let mut far = vec![f32::MAX; pos.len()];
    let mut heap: BinaryHeap<Reverse<(u32, u32)>> = BinaryHeap::new();
    let key = |d: f32| (d * 1e7) as u32;
    // A way in the plane of one place, brought to that of another.
    let brought = |x: V3, a: V3, b: V3| { let s = add(a, b); flat(sub(x, mul(s, dot(x, b) * 2. / dot(s, s).max(1e-9))), b) };
    let step = |x: V3, n: V3, d: V3| { let f = sub(d, mul(n, dot(d, n))); let l = len(f).max(1e-9); let k = len(d) / l; let y = cross(n, x); [dot(f, x) * k, dot(f, y) * k] };
    for v in 0..3 {
        let v = g.mesh.corner_verts[at.foot.face as usize * 3 + v] as usize;
        let d = sub(pos[v], at.foot.at);
        uv[v] = step(at.right, at.foot.up, d);
        way[v] = brought(at.right, at.foot.up, n[v]);
        far[v] = len(d);
        heap.push(Reverse((key(far[v]), v as u32)));
    }
    let mut done = vec![false; pos.len()];
    while let Some(Reverse((_, v))) = heap.pop() {
        let v = v as usize;
        if done[v] { continue }
        // Out of all that came before it.
        let first = near[v].iter().any(|q| done[*q as usize]);
        if first {
            let (mut p, mut x, mut all) = ([0f32; 2], [0f32; 3], 0f32);
            for q in near[v].iter().map(|q| *q as usize).filter(|q| done[*q]) {
                let d = sub(pos[v], pos[q]);
                let w = 1. / len(d).max(1e-6);
                let mid = unit(add(n[q], n[v]));
                let s = step(brought(way[q], n[q], mid), mid, d);
                p = [p[0] + (uv[q][0] + s[0]) * w, p[1] + (uv[q][1] + s[1]) * w];
                x = add(x, mul(brought(way[q], n[q], n[v]), w));
                all += w;
            }
            uv[v] = p.map(|p| p / all);
            way[v] = flat(x, n[v]);
        }
        done[v] = true;
        // Round the far side of a limb the ways about it meet, and say nothing there.
        let own = uv[v][0].hypot(uv[v][1]);
        if own > r || far[v] > r * 1.2 || own < 0.6 * far[v] - 0.004 { if own < 0.6 * far[v] - 0.004 { uv[v] = [f32::NAN; 2]; done[v] = false; } continue }
        for q in &near[v] {
            let q = *q as usize;
            let d = far[v] + len(sub(pos[q], pos[v]));
            if !done[q] && d < far[q] { far[q] = d; heap.push(Reverse((key(d), q as u32))) }
        }
    }
    uv.iter_mut().zip(&done).for_each(|(p, d)| if !d { *p = [f32::NAN; 2] });
    uv
}

/// The marks of one call. `is` says which faces take it.
pub fn made(f: &Figure, mesh: &Mesh, hangs: &[Hang], human: Option<&HumanRecipe>, h: &InkRecipe, key: [u8; 32], is: impl Fn(usize) -> bool) -> Result<Marks, (Span, String)> {
    let wrong = |m: String| (h.span.clone(), m.replace("skin()", "ink()"));
    let face = match human { Some(h) => crate::rig::human::face(h).ok(), None => super::guessed(f) };
    let g = Ground::new(f, mesh, hangs, face, is);
    let mut out = Marks::new(key, &[], Vec::new());
    if g.is_empty() { return Ok(out) }
    let s = g.s;
    let name = match &h.what { What::Named(n) => n.as_str(), _ => "" };
    let on_face = motifs::FACES.contains(&name);
    let soft = match h.kind.as_str() { "tattoo" => 0.00035 + 0.0016 * h.worn as f32, "paint" => 0.0005, _ => 0.0008 };
    let mut n = vec![[0f32; 3]; mesh.positions.len()];
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); mesh.positions.len()];
    for t in g.tris() {
        let [a, b, c] = t.map(|v| mesh.positions[v as usize]);
        let up = cross(sub(b, a), sub(c, a));
        for k in 0..3 {
            n[t[k] as usize] = add(n[t[k] as usize], up);
            near[t[k] as usize].extend([t[(k + 1) % 3], t[(k + 2) % 3]]);
        }
    }
    near.par_iter_mut().for_each(|l| { l.sort_unstable(); l.dedup() });
    n.par_iter_mut().for_each(|n| *n = unit(*n));
    let here = |v: usize| !near[v].is_empty();
    if on_face {
        let Some(k) = g.face.as_ref() else { return Err(wrong(format!("ink({name:?}) is for a face, and this body has none"))) };
        let loops = motifs::face(name, k).unwrap_or_default();
        let cm = k.cm as f64 * h.size.map_or(1., |s| s / (0.24 * k.cm as f64 * 100.));
        let loops: Vec<Vec<P>> = loops.into_iter().map(|l| l.into_iter().map(|p| [p[0] * cm, p[1] * cm]).collect()).collect();
        let eye = k.cm_of(k.eye)[2];
        // Round the head from a line through its middle: across a cheek as far as a hand goes over it.
        let r = 7.6f32;
        let uv = (0..mesh.positions.len()).into_par_iter().map(|v| {
            if !here(v) { return [f32::NAN; 2] }
            let p = k.cm_of(mesh.positions[v]);
            let x = if h.both { p[0].abs() } else { p[0] };
            let back = p[1] + 1.0;
            if p[2] < k.cm_of(k.chin)[2] - 9. || p[0].abs() > 13. { return [f32::NAN; 2] }
            let u = x.atan2(-back) * r;
            [u * k.cm, (p[2] - eye) * k.cm]
        }).collect();
        out.charts.push(Chart { uv, round: 0., every: 0., soft, sheet: Sheet::of(&loops, None, 0.012) });
        return Ok(out);
    }
    let long = matches!(h.what, What::Text { .. }) && !h.round;
    let art = match &h.what {
        What::Named(n) if h.round => motifs::band(n).or_else(|| motifs::flat(n).map(|a| Art { every: 1.12, loops: a.loops.into_iter().map(|l| l.into_iter().map(|p| [p[0] + 0.56, p[1]]).collect()).collect() })),
        What::Named(n) => motifs::flat(n),
        What::Path(d) => {
            let l = regions(svg(d, None).map_err(|e| wrong(format!("ink(): {e}")))?);
            let l = motifs::whole(l.into_iter().flat_map(|(o, h)| std::iter::once(o).chain(h)).collect());
            if h.round { let b = motifs::bounds(&l); let (w, t) = (b[1][0] - b[0][0], b[1][1] - b[0][1]); Some(Art { every: w / t * 1.08, loops: l.into_iter().map(|l| l.into_iter().map(|p| [(p[0] - b[0][0]) / t + w / t * 0.04, p[1] / t]).collect()).collect() }) } else { Some(Art { loops: l, every: 0. }) }
        }
        What::Text { text, font } => { let a = motifs::written(text, font).map_err(|e| wrong(format!("ink(): {e}")))?; Some(if h.round { a } else { Art { loops: motifs::whole(a.loops), every: 0. } }) }
    }.filter(|a| !a.loops.is_empty()).ok_or_else(|| wrong("ink(): there is nothing in this drawing to fill: an SVG path is filled, so close it round what is to be dark".into()))?;
    let w = super::Work { g: &g, bones: super::said(f), strokes: Vec::new(), dots: Vec::new(), pores: Vec::new() };
    let asked = HideRecipe { both: h.both, ..HideRecipe::one("drawn", &h.at, 1., h.both, 1, h.span.clone()) };
    let found: Vec<Foot> = w.find(&asked).map_err(wrong)?.into_iter().filter_map(|f| f.mid).collect();
    if found.is_empty() { return Err(wrong(format!("ink(): there is no skin at {:?}", h.at))) }
    let most = found[0];
    for (i, foot) in found.iter().enumerate() {
        // Up on a trunk is up; on a limb it is toward the body, as on one that hangs.
        let hang = g.hang(foot);
        let Some(bone) = hang.iter().max_by(|a, b| a.1.total_cmp(&b.1)).map(|h| h.0.split("_twist").next().unwrap_or(h.0).to_string()) else { continue };
        let base = bone.trim_end_matches("_l").trim_end_matches("_r").trim_end_matches(|c: char| c.is_ascii_digit() || c == '_').to_string();
        let middle = MIDDLE.iter().any(|m| base.starts_with(m));
        let b = g.bone(&bone).or_else(|| g.bone(&format!("{bone}_l"))).copied();
        let axis = match b { Some(b) if !middle => mul(b.axis, -1.), _ => [0., 0., 1.] };
        let up = flat(axis, foot.up);
        let up = if len(up) > 0.2 { up } else { flat([0., -1., 0.], foot.up) };
        let right = cross(up, foot.up);
        // The other side's is this one's image, but for what is read.
        let mirror = i % 2 == 1 && h.both && !matches!(h.what, What::Text { .. }) && foot.at[0] * most.at[0] < 0.;
        let turn = h.turn.to_radians() as f32 * if h.both && foot.at[0] < 0. { -1. } else { 1. };
        if h.round {
            let Some(b) = b.filter(|_| !base.is_empty()) else { return Err(wrong(format!("ink(round=True) goes round a limb, and {:?} is on none", h.at))) };
            let axis = if middle { [0., 0., 1.] } else { b.axis };
            let height = dot(sub(foot.at, b.at), axis);
            // Whatever hangs on this limb and on no other.
            let side = if middle { "" } else if bone.ends_with("_r") { "_r" } else { "_l" };
            let limb: &[&str] = if middle { &MIDDLE } else if ["upperarm", "lowerarm", "hand"].iter().any(|n| base.starts_with(n)) { &["upperarm", "lowerarm", "hand"] } else if ["thigh", "calf", "foot"].iter().any(|n| base.starts_with(n)) { &["thigh", "calf", "foot"] } else { &[] };
            let own: Vec<bool> = f.joints.iter().map(|j| { let n = j.name.split("_twist").next().unwrap_or(&j.name); (if limb.is_empty() { n.starts_with(&base) } else { limb.iter().any(|l| n.starts_with(l)) }) && (side.is_empty() || j.name.ends_with(side)) }).collect();
            let size = h.size.unwrap_or(0.05 * s as f64) as f32;
            // The middle of the limb there, off the bone as that may be.
            let ring: Vec<V3> = (0..mesh.positions.len()).filter(|v| here(*v) && hangs.get(*v).is_some_and(|h| h.iter().filter(|(j, _)| own[*j as usize]).map(|h| h.1).sum::<f32>() > 0.5)).map(|v| mesh.positions[v]).filter(|p| (dot(sub(*p, b.at), axis) - height).abs() < size.max(0.03 * s)).collect();
            if ring.len() < 8 { return Err(wrong(format!("ink(round=True) at {:?} finds no limb to go round", h.at))) }
            let a = right;
            let c = cross(axis, a);
            let c = unit(c);
            let a = unit(cross(c, axis));
            let span = |d: V3| { let (lo, hi) = ring.iter().map(|p| dot(sub(*p, b.at), d)).fold((f32::MAX, f32::MIN), |m, x| (m.0.min(x), m.1.max(x))); (lo + hi) / 2. };
            let mid = add(b.at, add(mul(a, span(a)), mul(c, span(c))));
            let turned: Vec<f32> = ring.iter().map(|p| { let d = sub(*p, mid); dot(d, a).hypot(dot(d, c)) }).collect();
            let r = turned.iter().sum::<f32>() / turned.len() as f32;
            let round = std::f32::consts::TAU * r;
            let every = art.every as f32 * size;
            let times = (round / every).round().max(1.);
            let k = round / (times * every);
            let sign = if dot(cross(axis, right), foot.up) > 0. { 1. } else { -1. };
            let zero = { let d = sub(foot.at, mid); dot(d, c).atan2(dot(d, a)) };
            let uv: Vec<[f32; 2]> = (0..mesh.positions.len()).into_par_iter().map(|v| {
                let no = [f32::NAN; 2];
                if !here(v) || hangs.get(v).is_none_or(|h| h.iter().filter(|(j, _)| own[*j as usize]).map(|h| h.1).sum::<f32>() < 0.35) { return no }
                let d = sub(mesh.positions[v], mid);
                let y = dot(d, axis) - height;
                if y.abs() > size * 0.5 + 0.05 * s { return no }
                // It rises as it goes round when it is turned.
                let t = (dot(d, c).atan2(dot(d, a)) - zero) * sign;
                let t = (t + std::f32::consts::PI).rem_euclid(std::f32::consts::TAU) - std::f32::consts::PI;
                let up = if dot(axis, up) < 0. { -y } else { y };
                [(t * r + 0.5 * every * k) * if mirror { -1. } else { 1. }, up + turn.tan().clamp(-2., 2.) * r * t.sin()]
            }).collect();
            let loops: Vec<Vec<P>> = art.loops.iter().map(|l| l.iter().map(|p| [p[0] * (size * k) as f64, p[1] * size as f64]).collect()).collect();
            out.charts.push(Chart { uv, round, every: every * k, soft, sheet: Sheet::of(&loops, Some((every * k) as f64), 0.006) });
        } else {
            let size = h.size.unwrap_or(if long { 0.14 } else { 0.12 } * s as f64);
            let (si, co) = turn.sin_cos();
            // Turned as a clock's hand, its own right goes down.
            let right = add(mul(right, co), mul(up, -si));
            let bounds = motifs::bounds(&art.loops);
            let r = (bounds.iter().flatten().fold(0f64, |m, x| m.max(x.abs())) * 1.42 * size) as f32 + 0.02 * s;
            let mut uv = spread(&g, &near, &n, &Laid { foot: *foot, right }, r);
            if mirror { uv.iter_mut().for_each(|p| p[0] = -p[0]) }
            let loops: Vec<Vec<P>> = art.loops.iter().map(|l| l.iter().map(|p| p.map(|x| x * size)).collect()).collect();
            out.charts.push(Chart { uv, round: 0., every: 0., soft, sheet: Sheet::of(&loops, None, 0.008) });
        }
    }
    Ok(out)
}

fn coats(h: &InkRecipe, m: &Arc<Marks>) -> Vec<Layer> {
    let say = |is: Is| Field::Hide { of: Some(m.clone()), is };
    let n = |kind: Kind, size: f64, s: u32| Field::Noise(Pattern { seed: h.seed.wrapping_mul(173).wrapping_add(s), ..Pattern::new(kind, size) });
    let num = Field::Num;
    let (much, worn) = (h.much, h.worn);
    let mut v = match h.kind.as_str() {
        "paint" => {
            let c = h.color.unwrap_or([0.020, 0.030, 0.060]);
            // Laid by a hand: thin where it ran out, off the high places first, its edge not cut with a knife.
            let edge = || ((say(Is::Drawn) + (n(Kind::Fbm, 0.012, 1) - num(0.5)) * (0.004 + 0.006 * worn) + (n(Kind::Fbm, 0.0022, 2) - num(0.5)) * 0.0022).step(-0.0002, 0.0009)) * say(Is::Ink).step(0., 0.2);
            let thin = || (n(Kind::Fbm, 0.016, 3) * 0.75 + n(Kind::Fbm, 0.0016, 4) * 0.45 - num(0.10 + 0.55 * worn)).step(-0.04, 0.16);
            let cover = || edge() * thin() * much;
            vec![
                Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.02, 5), vec![c.map(|x| x * 0.78), c, c.map(|x| (x * 1.18 + 0.006).min(1.))])), rough: Some(num(0.52) + n(Kind::Fbm, 0.005, 6) * 0.25), metal: Some(num(0.)), height: Some(n(Kind::Fbm, 0.003, 7) * 7e-5), mask: Some(cover()), ..Default::default() },
                // A thin stain where it is rubbed away.
                Layer { color: Some(Paint::One(c.map(|x| 0.45 + 0.55 * x.min(1.)))), multiply: true, mask: Some(edge() * (0.55 * much)), ..Default::default() },
            ]
        }
        "brand" => {
            let up = || say(Is::Drawn).step(-0.0008, 0.0022) * say(Is::Ink);
            vec![
                Layer { height: Some(up() * (0.0008 + 0.0008 * much) + up() * (n(Kind::Fbm, 0.006, 11) - num(0.5)) * 9e-4), ..Default::default() },
                Layer { color: Some(Paint::One(h.color.unwrap_or(if worn > 0.5 { [1.20, 1.14, 1.12] } else { [1.02, 0.60, 0.56] }))), multiply: h.color.is_none(), mask: Some(up() * 0.8), ..Default::default() },
                Layer { rough: Some(num(0.34)), mask: Some(up() * 0.75), ..Default::default() },
            ]
        }
        _ => {
            let c = h.color.unwrap_or([0.018, 0.030, 0.034]);
            // Under the skin, so that this shows through it; years take it unevenly.
            let left = |d: f64| 1. - d * worn;
            let cover = || say(Is::Ink) * (num(1.) - n(Kind::Fbm, 0.010, 21).step(0.45, 0.85) * (0.10 + 0.40 * worn)) * much;
            let most = c.into_iter().fold(0.02, f64::max);
            vec![
                // Dark ink takes the light the skin would give back, a coloured one tints it.
                Layer { color: Some(Paint::One(c.map(|x| (x / most * (0.12 + 0.9 * most)).min(1.) * left(0.) + 0.16 * worn))), multiply: true, mask: Some(cover() * 0.94), ..Default::default() },
                Layer { color: Some(Paint::One(c.map(|x| x * (1. - 0.4 * worn) + [0.030, 0.052, 0.058][usize::from(most > 0.1)] * worn))), mask: Some(cover() * (0.62 * left(0.45))), ..Default::default() },
            ]
        }
    };
    if h.glow > 0. {
        let c = h.color.unwrap_or([0.35, 0.80, 1.0]);
        v.push(Layer { glow: Some(Paint::One(c.map(|x| x * h.glow * 6.))), mask: Some(say(Is::Ink)), ..Default::default() });
    }
    v
}

/// A texture with one call's drawing in the paint of what it lies on, under underwear.
pub fn filled(t: &Texture, h: &InkRecipe, m: Arc<Marks>, skins: &[String]) -> Texture {
    let mut t = t.clone();
    let coats = coats(h, &m);
    for (name, mat) in &mut t.mats {
        if !on_it(h, name, skins) { continue }
        let i = mat.layers.iter().position(|l| { let mut any = false; l.fields().for_each(|f| f.each(&mut |x| any |= matches!(x, Field::Under { .. }))); any }).unwrap_or(mat.layers.len());
        mat.layers.splice(i..i, coats.iter().cloned());
    }
    t
}

pub fn on_it(h: &InkRecipe, name: &str, skins: &[String]) -> bool {
    if h.on.is_empty() { skins.iter().any(|s| s == name) } else { h.on.iter().any(|o| o == name) }
}
