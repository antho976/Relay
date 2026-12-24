//! Finding the camera a reference was seen from: many small silhouettes of the model tried against
//! the reference's own, coarse to fine, and the few that fit about as well told apart by what is
//! inside them (a body seen from behind has the outline it has from the front, mirrored).

use super::body::{Body, Stand};
use super::cut::{far, lab, shrink, Cut, Lab};
use super::see::{self, Light};
use crate::render::eye::{Eye, View};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, V3};
use std::collections::HashMap;

/// A camera on a picture: which way it looks, how strong its perspective is, and where it stands.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Aim {
    pub turn: f32,
    pub tilt: f32,
    pub roll: f32,
    /// The body's reach over how far off the camera is: 0.02 is flat, 0.5 a phone held close.
    pub deep: f32,
    /// Pixels a metre is at the body's middle, on a picture one unit high.
    pub size: f32,
    /// The picture's middle, from the body's, in metres across and up.
    pub at: [f32; 2],
}

/// What a camera may be, as the agent says it: a way it looks and how sure that is.
#[derive(Debug, Clone, Copy, Default)]
pub struct Hint {
    pub turn: Option<f32>,
    pub tilt: Option<f32>,
    pub lens: Option<f32>,
}

/// A place of the body, in metres, and where the agent saw it, in shares of the picture's height.
#[derive(Debug, Clone)]
pub struct Pin {
    pub name: String,
    pub at: V3,
    pub seen: [f32; 2],
    /// How much it says of the camera, 0 to 1: a hand is somewhere else in another pose.
    pub holds: f32,
}

/// The model made light: few triangles, for hundreds of silhouettes.
pub struct Shape {
    pub mid: V3,
    pub reach: f32,
    at: Vec<V3>,
    tris: Vec<[u32; 3]>,
    /// Of the arms, which a reference seldom holds as the model does.
    loose: Vec<bool>,
}

impl Shape {
    pub fn new(b: &Body, s: &Stand) -> Shape {
        let arm: Vec<bool> = b.regions.iter().map(|r| b.figure.is_some() && ["upperarm", "forearm", "hand"].iter().any(|a| r.starts_with(a))).collect();
        let ok = |p: &V3| p.iter().all(|x| x.is_finite());
        let (lo, hi) = s.mesh.positions.iter().filter(|p| ok(p)).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
        let (mid, reach) = if lo[0] > hi[0] { ([0.; 3], 1.) } else { (mul(add(lo, hi), 0.5), (len(sub(hi, lo)) / 2.).max(1e-6)) };
        // Points nearer than half a hundredth of it are one.
        let cell = reach * 0.012;
        let mut seen: HashMap<[i32; 3], u32> = HashMap::new();
        let mut at: Vec<V3> = Vec::new();
        let of: Vec<u32> = s.mesh.positions.iter().map(|p| {
            let k = sub(*p, mid).map(|x| (x / cell).round() as i32);
            *seen.entry(k).or_insert_with(|| { at.push(*p); at.len() as u32 - 1 })
        }).collect();
        let mut used = std::collections::HashSet::new();
        let (tris, loose) = s.mesh.corner_verts.as_chunks::<3>().0.iter().enumerate().map(|(i, t)| (t.map(|v| of[v as usize]), b.region.get(i).is_some_and(|r| arm[*r as usize]))).filter(|(t, _)| t[0] != t[1] && t[1] != t[2] && t[0] != t[2] && t.iter().all(|v| ok(&at[*v as usize]))).filter(|(t, _)| { let mut k = *t; k.sort_unstable(); used.insert(k) }).unzip();
        Shape { mid, reach, at, tris, loose }
    }
}

impl Aim {
    fn ways(&self) -> [V3; 3] {
        View { turn: self.turn, tilt: self.tilt, roll: self.roll, ..View::default() }.ways([0.; 3])
    }

    /// The camera, for a picture of this shape (wide over high).
    pub fn eye(&self, s: &Shape, wide: f32) -> Eye {
        let [right, up, back] = self.ways();
        let off = s.reach / self.deep.max(1e-3);
        let at = add(s.mid, add(mul(back, off), add(mul(right, self.at[0]), mul(up, self.at[1]))));
        // `size` pixels a metre at the middle, `off` metres away, the picture one high.
        let half = 0.5 / (self.size * off);
        Eye { at, right, up, back, half: [half * wide, half], off: [0.; 2], flat: false, lens: 0., focus: off, goes: None }
    }

    /// Millimetres on a 36 mm picture, as `render` says it.
    pub fn lens(&self, s: &Shape, wide: f32) -> f32 {
        let half = 0.5 / (self.size * s.reach / self.deep.max(1e-3));
        18. / (half * wide.max(1.))
    }
}

/// The silhouette of a shape, on a small picture. Pixels are 1 where it is, 2 where only its arms are.
fn shadow(s: &Shape, e: &Eye, [w, h]: [usize; 2], pts: &mut Vec<[f32; 2]>, out: &mut Vec<u8>) {
    pts.clear();
    pts.extend(s.at.iter().map(|p| {
        let c = e.see(*p);
        // A place behind the camera is on no picture.
        if dot(sub(*p, e.at), e.back) >= -1e-6 { [f32::NAN; 2] } else { [c[0] * w as f32 - 0.5, c[1] * h as f32 - 0.5] }
    }));
    out.clear();
    out.resize(w * h, 0);
    let (mw, mh) = (w as f32 - 1., h as f32 - 1.);
    for (t, loose) in s.tris.iter().zip(&s.loose) {
        let [a, b, c] = t.map(|v| pts[v as usize]);
        let (y0, y1) = (a[1].min(b[1]).min(c[1]), a[1].max(b[1]).max(c[1]));
        let (x0, x1) = (a[0].min(b[0]).min(c[0]), a[0].max(b[0]).max(c[0]));
        if !(y1 >= 0. && y0 <= mh && x1 >= 0. && x0 <= mw) || (y0 + y1 + x0 + x1).is_nan() { continue }
        // A hair wide, so that thin things do not fall between the pixels.
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        let sg = if area < 0. { -1. } else { 1. };
        let edge = |p: [f32; 2], q: [f32; 2]| { let (dx, dy) = ((q[0] - p[0]) * sg, (q[1] - p[1]) * sg); (dx, dy, -(dx * -p[1] - dy * -p[0]) - 0.25 * (dx.abs() + dy.abs())) };
        let e = [edge(a, b), edge(b, c), edge(c, a)];
        let (fx, tx) = ((x0 - 0.25).ceil().max(0.) as usize, (x1 + 0.25).floor().min(mw));
        let (fy, ty) = ((y0 - 0.25).ceil().max(0.) as usize, (y1 + 0.25).floor().min(mh));
        if tx < 0. || ty < 0. { continue }
        for y in fy..=ty as usize {
            for x in fx..=tx as usize {
                let (px, py) = (x as f32, y as f32);
                // Inside each edge: cross(q - p, x - p) >= 0, less the hair.
                if e.iter().all(|(dx, dy, k)| dx * py - dy * px >= *k) { let o = &mut out[y * w + x]; if !loose { *o = 1 } else if *o == 0 { *o = 2 } }
            }
        }
    }
}

/// The reference on a small picture: where its subject is, and how far everything else is from it.
struct Goal {
    w: usize,
    h: usize,
    mask: Vec<u8>,
    /// Shares of the picture's height.
    off: Vec<f32>,
    deep: Vec<f32>,
}

impl Goal {
    fn new(c: &Cut, high: usize) -> Goal {
        let h = high.min(c.h).max(8);
        let w = ((c.w as f32 * h as f32 / c.h as f32).round() as usize).max(4);
        let px: Vec<[u8; 4]> = c.mask.iter().map(|m| if *m { [255; 4] } else { [0, 0, 0, 255] }).collect();
        let on: Vec<bool> = shrink(c.w, c.h, &px, [w, h]).iter().map(|p| p[0] >= 128).collect();
        let not: Vec<bool> = on.iter().map(|m| !m).collect();
        let (off, _) = far(&on, w, h);
        let (deep, _) = far(&not, w, h);
        let by = |v: Vec<f32>| v.into_iter().map(|x| x.min(h as f32) / h as f32).collect();
        Goal { w, h, mask: on.into_iter().map(u8::from).collect(), off: by(off), deep: by(deep) }
    }

    /// How badly a silhouette fits: the share not in both, and how far off what is wrong is. Arms
    /// that are held otherwise count little, unless `strict`.
    fn miss(&self, s: &[u8], strict: bool) -> f32 {
        let light = if strict { 1. } else { 0.2 };
        let (mut both, mut any, mut away, mut n) = (0f32, 0f32, 0f32, 0f32);
        for i in 0..s.len() {
            let w = if s[i] == 2 { light } else { 1. };
            match (s[i] != 0, self.mask[i] == 1) {
                (true, true) => { both += 1.; any += 1. }
                (true, false) => { any += w; n += w; away += w * self.off[i].min(0.2) }
                (false, true) => { any += 1.; n += 1.; away += self.deep[i].min(0.2) }
                _ => {}
            }
        }
        if both == 0. { return 2. }
        1. - both / any + 3. * away / n.max(1.)
    }
}

/// The best cameras for a body and a picture, the best first, with how much of the outlines meet.
pub struct Aimed {
    pub aim: Aim,
    /// Shared over all, 0 to 1.
    pub meets: f32,
    /// How well what is inside fits, 0 to 1.
    pub inner: f32,
    /// The next that is another camera, and how much worse it is.
    pub other: Option<(Aim, f32)>,
}

struct Try<'a> {
    shape: &'a Shape,
    pins: &'a [Pin],
    hint: Hint,
    strict: bool,
}

impl Try<'_> {
    fn cost(&self, g: &Goal, a: &Aim, pts: &mut Vec<[f32; 2]>, buf: &mut Vec<u8>) -> f32 {
        if a.size <= 0. || !a.size.is_finite() { return 9. }
        let wide = g.w as f32 / g.h as f32;
        let e = a.eye(self.shape, wide);
        shadow(self.shape, &e, [g.w, g.h], pts, buf);
        let mut c = g.miss(buf, self.strict);
        // A head held straight and a common lens, all else equal.
        c += 0.0006 * a.roll.abs() + 0.012 * (a.deep.max(1e-3) / 0.18).ln().abs();
        // From far above or below only when it says so plainly.
        if self.hint.tilt.is_none() { c += 0.003 * (a.tilt.abs() - 20.).max(0.) }
        if let Some(t) = self.hint.turn { c += 0.01 * (wrap(a.turn - t).abs() - 3.).max(0.) }
        if let Some(t) = self.hint.tilt { c += 0.01 * ((a.tilt - t).abs() - 3.).max(0.) }
        if !self.pins.is_empty() {
            // Where a pose differs a pin is far off however the camera stands: one counts only so much.
            let off: f32 = self.pins.iter().map(|p| { let q = e.see(p.at); let d = ((q[0] * wide - p.seen[0]).powi(2) + (q[1] - p.seen[1]).powi(2)).sqrt(); d.min(0.12) * p.holds }).sum::<f32>() / self.pins.iter().map(|p| p.holds).sum::<f32>().max(1e-3);
            c += off * 6.;
        }
        c
    }

    /// Downhill from a camera: a simplex over its seven numbers (Nelder and Mead).
    fn refine(&self, g: &Goal, from: Aim, steps: usize, wide: f32) -> (f32, Aim) {
        let (mut pts, mut buf) = (Vec::new(), Vec::new());
        let r = self.shape.reach;
        let put = |x: &[f32; 7]| Aim { turn: x[0] * 40., tilt: (x[1] * 40.).clamp(-89., 89.), roll: (x[2] * 40.).clamp(-25., 25.), deep: self.hint.lens.map_or(x[3].clamp(0.02, 0.7), |_| from.deep), size: x[4].exp(), at: [x[5] * r, x[6] * r] };
        let start = [from.turn / 40., from.tilt / 40., from.roll / 40., from.deep, from.size.ln(), from.at[0] / r, from.at[1] / r];
        let mut run = |x: &[f32; 7]| self.cost(g, &put(x), &mut pts, &mut buf);
        let by = [0.22 * wide, 0.2 * wide, 0.06 * wide, 0.08 * wide, 0.06 * wide, 0.05 * wide, 0.05 * wide];
        let mut s: Vec<([f32; 7], f32)> = (0..8).map(|i| { let mut x = start; if i > 0 { x[i - 1] += by[i - 1] } let c = run(&x); (x, c) }).collect();
        for _ in 0..steps {
            s.sort_by(|a, b| a.1.total_cmp(&b.1));
            if s[7].1 - s[0].1 < 2e-4 { break }
            let mid: [f32; 7] = std::array::from_fn(|k| s[..7].iter().map(|p| p.0[k]).sum::<f32>() / 7.);
            let to = |t: f32, w: &[f32; 7]| -> [f32; 7] { std::array::from_fn(|k| mid[k] + (mid[k] - w[k]) * t) };
            let worst = s[7].0;
            let r = to(1., &worst);
            let cr = run(&r);
            if cr < s[0].1 {
                let e = to(2., &worst);
                let ce = run(&e);
                s[7] = if ce < cr { (e, ce) } else { (r, cr) };
            } else if cr < s[6].1 {
                s[7] = (r, cr);
            } else {
                let c = to(if cr < s[7].1 { 0.5 } else { -0.5 }, &worst);
                let cc = run(&c);
                if cc < s[7].1.min(cr) { s[7] = (c, cc) } else {
                    let best = s[0].0;
                    for p in &mut s[1..] {
                        p.0 = std::array::from_fn(|k| best[k] + (p.0[k] - best[k]) * 0.5);
                        p.1 = run(&p.0);
                    }
                }
            }
        }
        s.sort_by(|a, b| a.1.total_cmp(&b.1));
        (s[0].1, put(&s[0].0))
    }
}

pub fn wrap(d: f32) -> f32 {
    (d + 180.).rem_euclid(360.) - 180.
}

/// Finds the camera. `px` is the reference in the size `cut` was made at; `before` a camera found
/// earlier, which is stayed with when nothing is much better, so that two looks can be compared.
#[allow(clippy::too_many_arguments)]
pub fn aim(b: &Body, s: &Stand, shape: &Shape, cut: &Cut, px: &[[u8; 4]], pins: &[Pin], hint: Hint, before: Option<Aim>) -> Aimed {
    let mut t = Try { shape, pins, hint, strict: false };
    let g = Goal::new(cut, 72);
    let wide = g.w as f32 / g.h as f32;
    let bounds = cut.bounds().map(|x| x as f32 / cut.h as f32);
    let goal = [bounds[2] - bounds[0], bounds[3] - bounds[1]];
    let deeps: Vec<f32> = match hint.lens {
        // How far off, by the lens and how large the subject is in the picture: put right below.
        Some(l) => vec![(goal[1].max(goal[0]) * 18. * 1.1 / l / wide.max(1.)).clamp(0.02, 0.7)],
        None => vec![0.08, 0.3],
    };
    let turns: Vec<f32> = match hint.turn { Some(t) => [-8., 0., 8.].map(|d| t + d).to_vec(), None => (0..24).map(|i| i as f32 * 15.).collect() };
    let tilts: Vec<f32> = match hint.tilt { Some(t) => vec![t - 5., t, t + 5.], None => vec![-18., 0., 14., 32., 58.] };
    // Seen whole, or cut off by the picture: then larger than it shows, by its top or its bottom.
    let cropped = cut.runs[1] || cut.runs[3] || cut.runs[0] && cut.runs[2];
    let mut ways: Vec<(f32, Aim)> = turns.iter().flat_map(|a| tilts.iter().map(move |b| (*a, *b))).flat_map(|(a, b)| deeps.iter().map(move |d| (a, b, *d)).collect::<Vec<_>>()).collect::<Vec<_>>().par_iter().flat_map_iter(|&(turn, tilt, deep)| {
        let (mut pts, mut buf) = (Vec::new(), Vec::new());
        let mut a = Aim { turn, tilt, roll: 0., deep, size: 0.2 / shape.reach, at: [0.; 2] };
        // Where it would be seen, then moved and sized to the reference's box.
        let place = |a: &mut Aim, k: f32, hold: Option<bool>| {
            for _ in 0..2 {
                let e = a.eye(shape, wide);
                let (lo, hi) = shape.at.iter().map(|p| e.see(*p)).fold(([f32::MAX; 2], [f32::MIN; 2]), |(l, h), q| ([l[0].min(q[0]), l[1].min(q[1])], [h[0].max(q[0]), h[1].max(q[1])]));
                let is = [(hi[0] - lo[0]) * wide, hi[1] - lo[1]];
                if !(is[0] > 0. && is[1] > 0.) { return }
                // By height and width both, whichever way arms are held.
                let s = ((goal[1] / is[1]).powf(1.6) * (goal[0] / is[0]).powf(0.4)).sqrt() * k;
                let cx = (bounds[0] + bounds[2]) / 2. - wide / 2.;
                let cy = match hold { None => (bounds[1] + bounds[3]) / 2., Some(true) => bounds[1] + is[1] * s / 2., Some(false) => bounds[3] - is[1] * s / 2. } - 0.5;
                let m = [((lo[0] + hi[0]) / 2. - 0.5) * wide, (lo[1] + hi[1]) / 2. - 0.5];
                let size = a.size * s;
                a.at = [a.at[0] + m[0] / a.size - cx / size, a.at[1] - m[1] / a.size + cy / size];
                a.size = size;
            }
        };
        // Or laid on the places the agent named, where there are enough of them: right at once, however
        // much of the subject the picture shows and whatever else it wears.
        let laid = (pins.iter().map(|p| p.holds).sum::<f32>() >= 2.5).then(|| {
            let mut a = a;
            for _ in 0..2 {
                let e = a.eye(shape, wide);
                let on: Vec<([f32; 2], [f32; 2], f32)> = pins.iter().map(|p| { let q = e.see(p.at); ([q[0] * wide, q[1]], p.seen, p.holds) }).collect();
                let all: f32 = on.iter().map(|x| x.2).sum();
                let mean = |of: fn([f32; 2], [f32; 2]) -> [f32; 2]| on.iter().fold([0f32; 2], |s, x| { let q = of(x.0, x.1); [s[0] + q[0] * x.2 / all, s[1] + q[1] * x.2 / all] });
                let (q, t) = (mean(|mine, _| mine), mean(|_, seen| seen));
                let (up, down) = on.iter().fold((0f32, 0f32), |s, x| { let (d, e) = ([x.0[0] - q[0], x.0[1] - q[1]], [x.1[0] - t[0], x.1[1] - t[1]]); (s.0 + x.2 * (d[0] * e[0] + d[1] * e[1]), s.1 + x.2 * (d[0] * d[0] + d[1] * d[1])) });
                if !(up > 0. && down > 0.) { return None }
                let size = a.size * up / down;
                a.at = [a.at[0] + (q[0] - wide / 2.) / a.size - (t[0] - wide / 2.) / size, a.at[1] - (q[1] - 0.5) / a.size + (t[1] - 0.5) / size];
                a.size = size;
            }
            Some(a)
        }).flatten();
        let mut out = Vec::new();
        place(&mut a, 1., None);
        let mut push = |a: Aim| { let c = t.cost(&g, &a, &mut pts, &mut buf); out.push((c, a)) };
        push(a);
        if let Some(a) = laid { push(a) }
        if cropped {
            for k in [1.4f32, 1.9, 2.7, 4.] {
                for top in [true, false] {
                    if top && cut.runs[1] || !top && cut.runs[3] && !cut.runs[1] { continue }
                    let mut c = a;
                    place(&mut c, k.sqrt(), Some(top));
                    push(c);
                }
            }
        }
        out
    }).collect();
    ways.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.turn.total_cmp(&b.1.turn)).then(a.1.tilt.total_cmp(&b.1.tilt)));
    // The best of each direction, so that the few looked at closer are not all one.
    let mut few: Vec<Aim> = Vec::new();
    for (_, a) in &ways {
        if few.iter().all(|f| wrap(f.turn - a.turn).abs() > 20. || (f.tilt - a.tilt).abs() > 15. || (f.size / a.size).ln().abs() > 0.25) { few.push(*a) }
        if few.len() == 14 { break }
    }
    let mut near: Vec<(f32, Aim)> = few.par_iter().map(|a| t.refine(&g, *a, 110, 1.)).collect();
    near.sort_by(|a, b| a.0.total_cmp(&b.0));
    let mut kept: Vec<(f32, Aim)> = Vec::new();
    for n in near {
        if kept.iter().all(|k| wrap(k.1.turn - n.1.turn).abs() > 12. || (k.1.tilt - n.1.tilt).abs() > 12.) { kept.push(n) }
    }
    kept.truncate(6);
    if let Some(b) = before { kept.insert(0, (0., b)) }
    let fine = Goal::new(cut, 150);
    let mut last: Vec<(f32, f32, Aim)> = kept.par_iter().map(|(_, a)| {
        let (c, a) = t.refine(&fine, *a, 70, 0.35);
        (c, inner(b, s, shape, &a, cut, px), a)
    }).collect();
    if before.is_some() { last[0].0 -= 0.012 }
    last.sort_by(|a, b| (a.0 - 0.5 * a.1).total_cmp(&(b.0 - 0.5 * b.1)));
    let (_, inner, a) = last[0];
    let other = last[1..].iter().find(|o| wrap(o.2.turn - a.turn).abs() > 12. || (o.2.tilt - a.tilt).abs() > 12.).map(|o| (o.2, (o.0 - 0.5 * o.1) - (last[0].0 - 0.5 * last[0].1)));
    // And once more, finer than a pixel of what is reported.
    let best = Goal::new(cut, 260);
    let wide = best.w as f32 / best.h as f32;
    let (mut pts, mut buf) = (Vec::new(), Vec::new());
    let mut shared = |a: &Aim| {
        shadow(shape, &a.eye(shape, wide), [best.w, best.h], &mut pts, &mut buf);
        let (both, any) = buf.iter().zip(&best.mask).fold((0, 0), |s, (a, b)| (s.0 + usize::from(*a != 0 && *b == 1), s.1 + usize::from(*a != 0 || *b == 1)));
        both as f32 / any.max(1) as f32
    };
    // Held as the reference is, its arms say where the camera is as well as the rest does.
    t.strict = shared(&a) > 0.86;
    // How steep it is looked at and from how near trade with each other while the outline hardly changes: one search ends
    // anywhere along that valley, as a grain of the picture has it. So from several places along it, and the best of them.
    let deeps: Vec<f32> = if hint.lens.is_some() { vec![a.deep] } else { [0.06, 0.12, 0.2, 0.32].iter().copied().chain([a.deep]).collect() };
    let along: Vec<Aim> = deeps.iter().flat_map(|deep| [-8., 0., 8.].map(|d| Aim { deep: *deep, tilt: (a.tilt + d).clamp(-89., 89.), ..a })).collect();
    let mut ends: Vec<(f32, Aim)> = along.par_iter().map(|a| t.refine(&fine, *a, 110, 0.35)).collect();
    ends.sort_by(|a, b| a.0.total_cmp(&b.0));
    let (mut pts2, mut buf2) = (Vec::new(), Vec::new());
    let stays = t.cost(&fine, &a, &mut pts2, &mut buf2);
    let a = if ends[0].0 < stays - 0.002 { ends[0].1 } else { a };
    let (_, a) = t.refine(&best, a, 90, 0.12);
    let meets = shared(&a);
    // Turned on a lathe it is the same from every side: then it is seen from the front.
    let mut a = a;
    let mut other = other;
    if hint.turn.is_none() && b.figure.is_none() {
        let of = |a: &Aim| { let (mut p, mut o) = (Vec::new(), Vec::new()); shadow(shape, &a.eye(shape, wide), [best.w, best.h], &mut p, &mut o); o };
        let own = of(&a);
        let round = [37., 90., 151.].iter().all(|d| { let o = of(&Aim { turn: a.turn + d, ..a }); let (i, u) = own.iter().zip(&o).fold((0, 0), |s, (a, b)| (s.0 + usize::from(*a != 0 && *b != 0), s.1 + usize::from(*a != 0 || *b != 0))); i as f32 > 0.985 * u as f32 });
        if round {
            // The middle it is turned about need not be the one the camera is aimed by.
            let to = Aim { turn: 0., ..a };
            if shared(&to) > meets - 0.01 { a = to }
            other = None;
        }
    }
    Aimed { aim: Aim { turn: wrap(a.turn), ..a }, meets, inner, other }
}

/// How alike the insides are: light and colour as laid out over both, each made even first.
fn inner(b: &Body, s: &Stand, shape: &Shape, a: &Aim, cut: &Cut, px: &[[u8; 4]]) -> f32 {
    let h = 112usize;
    let w = ((cut.w as f32 * h as f32 / cut.h as f32).round() as usize).max(4);
    let mine = see::photo(b, s, &a.eye(shape, w as f32 / h as f32).into(), [w, h], 1, Light { key: 0.6, ..Light::default() });
    let theirs = shrink(cut.w, cut.h, px, [w, h]);
    let mask = shrink(cut.w, cut.h, &cut.mask.iter().map(|m| if *m { [255; 4] } else { [0, 0, 0, 255] }).collect::<Vec<_>>(), [w, h]);
    let on: Vec<usize> = (0..w * h).filter(|i| mask[*i][0] >= 128 && mine.rgba[*i][3] >= 128).collect();
    if on.len() < 20 { return 0. }
    // Softened a little: a painting's detail is never where the model's is.
    let soft = |p: &dyn Fn(usize) -> Lab| -> Vec<Lab> {
        let set: std::collections::HashSet<usize> = on.iter().copied().collect();
        on.iter().map(|i| {
            let (x, y) = ((i % w) as i32, (i / w) as i32);
            let (mut s, mut n) = ([0f32; 3], 0f32);
            for dy in -2..=2 { for dx in -2..=2 {
                let (u, v) = (x + dx, y + dy);
                if u < 0 || v < 0 || u >= w as i32 || v >= h as i32 { continue }
                let j = v as usize * w + u as usize;
                if set.contains(&j) { let c = p(j); (0..3).for_each(|k| s[k] += c[k]); n += 1. }
            } }
            s.map(|x| x / n)
        }).collect()
    };
    let (m, r) = (soft(&|i| { let c = mine.rgba[i]; lab([c[0], c[1], c[2]]) }), soft(&|i| { let c = theirs[i]; lab([c[0], c[1], c[2]]) }));
    let even = |v: &[Lab], k: usize| { let mean = v.iter().map(|x| x[k]).sum::<f32>() / v.len() as f32; let dev = (v.iter().map(|x| (x[k] - mean).powi(2)).sum::<f32>() / v.len() as f32).sqrt(); (mean, dev) };
    let (mut sum, mut all) = (0f32, 0f32);
    for (k, heavy) in [(0, 1.), (1, 1.2), (2, 1.2)] {
        let ((ma, da), (mb, db)) = (even(&m, k), even(&r, k));
        let weight = heavy * (da * db).sqrt().max(1e-4);
        let c = m.iter().zip(&r).map(|(a, b)| (a[k] - ma) * (b[k] - mb)).sum::<f32>() / m.len() as f32 / (da * db).max(1e-6);
        sum += c.clamp(-1., 1.) * weight;
        all += weight;
    }
    (sum / all.max(1e-6)).max(0.)
}
