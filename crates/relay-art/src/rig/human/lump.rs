//! What a recipe melts into a head made from the cage: a horn, a tusk, a snout. The head's own
//! triangles stay as they are; where the melted skin stands out of it, it is meshed on its own,
//! its rim just under the skin. Where something is taken out, the head's skin sinks into it.

use super::field::{Field, Part, Shape, What};
use super::skin::{Room, Skin};
use crate::rig::grow::Form;
use relay_mesh::math::{add, dot, len, mul, sub, V3};
use std::collections::HashSet;

/// The pieces a recipe added that reach a head whose skin is `head` metres off a place, as boxes.
fn near(f: &Field, head: &(dyn Fn(V3) -> f32 + Sync), join: bool, cm: f32) -> Vec<(V3, V3)> {
    f.pieces.iter().filter(|p| matches!(p.part, Part::Own(_)) && matches!(p.what, What::Join(_)) == join).filter_map(|p| {
        let Shape::Lump(l) = &p.shape else { return None };
        let k = match p.what { What::Join(k) | What::Take(k) => k, _ => 0. };
        let (a, b) = l.bounds();
        // Does any of its skin come near the head's?
        let n = 9;
        let hit = (0..n * n * n).any(|i| {
            let t = [i % n, i / n % n, i / n / n].map(|x| x as f32 / (n - 1) as f32);
            let q: V3 = std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t[k]);
            head(q).abs() < 0.6 * cm + k && l.far(q) < 0.3 * cm + k
        });
        hit.then(|| (a.map(|x| x - k), b.map(|x| x + k)))
    }).collect()
}

/// The pieces that stand out of a head: those that reach it, those that reach them, and those over the neck altogether.
fn standing<'a>(f: &'a Field, head: &(dyn Fn(V3) -> f32 + Sync), cut: &(dyn Fn(V3) -> f32 + Sync), cm: f32) -> Vec<(&'a Form, V3, V3)> {
    let mut rest: Vec<(&Form, V3, V3)> = f.pieces.iter().filter(|p| matches!(p.part, Part::Own(_))).filter_map(|p| match (&p.shape, &p.what) {
        (Shape::Lump(l), What::Join(k)) => { let (a, b) = l.bounds(); Some((l, a.map(|x| x - k), b.map(|x| x + k))) }
        _ => None,
    }).collect();
    let reach = near(f, head, true, cm);
    let over = |a: &V3, b: &V3| (0..8).all(|i| cut([if i & 1 == 0 { a[0] } else { b[0] }, if i & 2 == 0 { a[1] } else { b[1] }, if i & 4 == 0 { a[2] } else { b[2] }]) > 0.);
    let mut all: Vec<(&Form, V3, V3)> = Vec::new();
    loop {
        let (on, off): (Vec<_>, Vec<_>) = rest.into_iter().partition(|(_, a, b)| over(a, b) || reach.iter().any(|r| r.0 == *a && r.1 == *b) || all.iter().any(|(_, c, d)| (0..3).all(|k| a[k] < d[k] && b[k] > c[k])));
        rest = off;
        if on.is_empty() { return all }
        all.extend(on);
    }
}

/// How thick a piece is by a place.
fn thick(l: &Form, p: V3) -> f32 {
    match l {
        Form::Bar { a, b, ra, rb } => { let d = sub(*b, *a); ra + (rb - ra) * (dot(sub(p, *a), d) / dot(d, d).max(1e-9)).clamp(0., 1.) }
        Form::Egg { r, .. } => r.iter().copied().fold(f32::MAX, f32::min),
    }
}

/// The left half of what stands out of a head, above `cut`.
pub fn out(f: &Field, head: &(dyn Fn(V3) -> f32 + Sync), cut: &(dyn Fn(V3) -> f32 + Sync), cm: f32, size: &(dyn Fn(V3) -> f32 + Sync)) -> Skin {
    let forms = standing(f, head, cut, cm);
    if forms.is_empty() { return Skin::default() }
    let all: Vec<(V3, V3)> = forms.iter().map(|x| (x.1, x.2)).collect();
    let (lo, hi) = all.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), (l, h)| (std::array::from_fn(|k| a[k].min(l[k])), std::array::from_fn(|k| b[k].max(h[k]))));
    // Fine enough for the melt, and never so fine that a great horn asks for too much.
    let cell = (0.20 * cm).max((0..3).map(|k| hi[k] - lo[k]).fold(0., f32::max) / 160.);
    let hi = [hi[0].max(-lo[0]), hi[1], hi[2]];
    let r = Room { at: [-2. * cell, lo[1] - 2. * cell, lo[2] - 2. * cell], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], size: [hi[0] + 4. * cell, hi[1] - lo[1] + 4. * cell, hi[2] - lo[2] + 4. * cell], cell };
    let mut s = Skin::of(f, &r);
    s.keep(&|p| p[0], cell * 0.3);
    s.keep(&|p| cut(p) - 0.3 * cm, cell * 0.25);
    let rise = 0.06 * cm;
    s.keep(&|p| head(p) - rise, cell * 0.2);
    if s.tris.is_empty() { return s }
    // Fine where it grows out of the skin, and as fine as it is thin.
    let size = |p: V3| {
        let by = forms.iter().map(|(l, ..)| (l.far(p).abs(), thick(l, p))).min_by(|a, b| a.0.total_cmp(&b.0)).map_or(cm, |x| x.1);
        size(p).min((0.8 * by).max(1.2 * cell)).min(0.3 * cm + 0.3 * head(p).max(0.))
    };
    s.even(f, &size, 6, &HashSet::new(), false);
    // The rim goes under the skin it grows from.
    let rim: HashSet<u32> = s.rims().into_iter().filter(|(a, b)| s.at[*a as usize][0] > 1e-7 || s.at[*b as usize][0] > 1e-7).flat_map(|(a, b)| [a, b]).collect();
    let mut rim: Vec<u32> = rim.into_iter().collect();
    rim.sort_unstable();
    for v in rim {
        let p = s.at[v as usize];
        let d = head(p);
        if d > 0.8 * cm { continue }
        let e = 0.05 * cm;
        let g: V3 = std::array::from_fn(|k| { let (mut a, mut b) = (p, p); a[k] += e; b[k] -= e; (head(a) - head(b)) / (2. * e) });
        let l = dot(g, g);
        if l < 1e-3 { continue }
        let mut to = sub(p, mul(g, (d + 0.07 * cm) / l));
        if p[0] < 1e-7 { to[0] = 0. }
        s.at[v as usize] = to;
    }
    s
}

/// The head's skin sunk into what is taken out of it. `near`: which boxes to look in.
pub struct Taken { boxes: Vec<(V3, V3)>, cm: f32 }

impl Taken {
    pub fn of(f: &Field, head: &(dyn Fn(V3) -> f32 + Sync), cm: f32) -> Option<Taken> {
        let boxes = near(f, head, false, cm);
        (!boxes.is_empty()).then_some(Taken { boxes, cm })
    }

    pub fn on(&self, f: &Field, p: V3) -> V3 {
        let within = |q: V3| self.boxes.iter().any(|(a, b)| (0..3).all(|k| q[k] > a[k] && q[k] < b[k]));
        if !(within(p) || within([-p[0], p[1], p[2]])) || f.at(p) < 0.04 * self.cm { return p }
        let mut q = p;
        for _ in 0..12 {
            let next = f.onto(q, 0.05 * self.cm, 0.5 * self.cm);
            let step = len(sub(next, q));
            q = add(q, sub(next, q));
            if step < 0.005 * self.cm { break }
        }
        if p[0] == 0. { q[0] = 0. }
        q
    }
}
