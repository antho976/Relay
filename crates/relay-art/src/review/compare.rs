//! Two pictures of one thing on one ground, told apart in numbers and words: where the outline is
//! not the reference's and by how many centimetres, what is there in only one, and region by region
//! the colours, how fine the detail is, and where the light comes from.

use super::cut::{far, lab, pieces, Lab};
use rayon::prelude::*;
use relay_mesh::math::V3;

/// One side: its pixels, and where its subject is.
pub struct Side {
    pub px: Vec<[u8; 4]>,
    pub on: Vec<bool>,
    pub lab: Vec<Lab>,
}

impl Side {
    pub fn new(px: Vec<[u8; 4]>, on: Vec<bool>) -> Side {
        let lab = px.par_iter().map(|c| lab([c[0], c[1], c[2]])).collect();
        Side { px, on, lab }
    }
}

/// What is known of the model at each pixel.
pub struct Known {
    /// The part and the region of each pixel, `u32::MAX` where nothing is.
    pub part: Vec<u32>,
    pub region: Vec<u32>,
    /// Metres a pixel is there.
    pub metre: Vec<f32>,
}

pub struct Ground {
    pub w: usize,
    pub h: usize,
    /// The reference.
    pub want: Side,
    pub mine: Side,
}

/// A side of a thing on the picture.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub enum Way {
    Left,
    Right,
    Up,
    Down,
}

/// A stretch of a part's outline that is off by about as much all along.
#[derive(Debug, Clone)]
pub struct Off {
    pub part: u32,
    pub region: u32,
    pub way: Way,
    /// Metres the reference goes further out here; below nothing it goes less far.
    pub by: f32,
    /// The part is not in the reference's outline at all here.
    pub none: bool,
    /// How many pixels of outline, and where in the picture.
    pub long: usize,
    pub at: [f32; 2],
}

/// One pixel of an outline: how far off, whether nothing of the reference is there, where, and its size in metres.
type Step = (f32, bool, [f32; 2], f32);

/// Something only one of the two has.
#[derive(Debug, Clone)]
pub struct Only {
    /// Of the reference; else of mine.
    pub want: bool,
    pub size: [f32; 2],
    /// Its pixels, over the reference's.
    pub share: f32,
    pub at: [f32; 2],
    pub b: [usize; 4],
    /// The nearest region and part of mine.
    pub region: u32,
    pub part: u32,
    pub colour: String,
}

impl Ground {
    pub fn high(&self) -> f32 {
        let rows: Vec<usize> = (0..self.h).filter(|y| self.want.on[y * self.w..(y + 1) * self.w].contains(&true)).collect();
        rows.last().zip(rows.first()).map_or(1., |(a, b)| (a - b + 1) as f32)
    }

    /// How much of both outlines is shared.
    pub fn meets(&self) -> f32 {
        let (b, a) = self.want.on.iter().zip(&self.mine.on).fold((0, 0), |s, (a, b)| (s.0 + usize::from(*a && *b), s.1 + usize::from(*a || *b)));
        b as f32 / a.max(1) as f32
    }

    /// Along each part's outline, how far the reference's is from it. `whole` says which parts are
    /// one along their length, and not told apart by region; `apart` what of the reference is another thing.
    pub fn outline(&self, k: &Known, apart: &[bool], whole: &(dyn Fn(u32, Way) -> bool + Sync)) -> Vec<Off> {
        let (w, h) = (self.w as i32, self.h as i32);
        let on = |m: &[bool], x: i32, y: i32| x >= 0 && y >= 0 && x < w && y < h && m[(y * w + x) as usize];
        let high = self.high();
        let reach = (high * 0.16).max(6.) as i32;
        let mine = &self.mine.on;
        let theirs: Vec<bool> = self.want.on.iter().zip(apart).map(|(a, b)| *a && !b).collect();
        let r = (high / 120.).round().clamp(2., 5.) as i32;
        // The parts of the outline: how far off along its own way out, in pixels.
        let hits: Vec<((u32, u32, Way), Step)> = (0..w * h).into_par_iter().filter_map(|i| {
            let (x, y) = (i % w, i / w);
            if !mine[i as usize] || x == 0 || y == 0 || x == w - 1 || y == h - 1 { return None }
            if [(1, 0), (-1, 0), (0, 1), (0, -1)].iter().all(|(dx, dy)| on(mine, x + dx, y + dy)) { return None }
            let (mut gx, mut gy) = (0f32, 0f32);
            for dy in -r..=r { for dx in -r..=r {
                if on(mine, x + dx, y + dy) { gx -= dx as f32; gy -= dy as f32 }
            } }
            let l = gx.hypot(gy);
            if l < 1. { return None }
            let n = [gx / l, gy / l];
            let to = |t: f32| ((x as f32 + n[0] * t).round() as i32, (y as f32 + n[1] * t).round() as i32);
            let (mut d, mut none) = (None, false);
            if on(&theirs, x, y) {
                for t in 1..=reach {
                    let (u, v) = to(t as f32);
                    // Another part of mine is reached first: nothing is said of the gap between.
                    if t > 2 && on(mine, u, v) { return None }
                    if u <= 0 || v <= 0 || u >= w - 1 || v >= h - 1 { return None }
                    if !on(&theirs, u, v) { d = Some(t as f32 - 1.); break }
                }
                d = d.or(Some(reach as f32));
            } else {
                for t in 1..=reach {
                    let (u, v) = to(-t as f32);
                    if on(&theirs, u, v) { d = Some(-(t as f32) + 0.5); break }
                    if !on(mine, u, v) { (d, none) = (Some(-(t as f32)), true); break }
                }
                if d.is_none() { (d, none) = (Some(-reach as f32), true) }
            }
            let way = if n[0].abs() > n[1].abs() { if n[0] > 0. { Way::Right } else { Way::Left } } else if n[1] > 0. { Way::Down } else { Way::Up };
            let part = k.part[i as usize];
            (part != u32::MAX).then(|| ((part, if whole(part, way) { u32::MAX } else { k.region[i as usize] }, way), (d.unwrap_or(0.), none, [x as f32, y as f32], k.metre[i as usize])))
        }).collect();
        let mut by: std::collections::BTreeMap<(u32, u32, Way), Vec<Step>> = Default::default();
        hits.into_iter().for_each(|(k, s)| by.entry(k).or_default().push(s));
        let least = (high * 0.018).max(6.) as usize;
        let mut out: Vec<Off> = by.into_iter().filter(|(_, v)| v.len() >= least).filter_map(|((part, region, way), mut v)| {
            v.sort_by(|a, b| a.0.total_cmp(&b.0));
            let mid = v[v.len() / 2];
            let (q1, q3) = (v[v.len() / 4].0, v[v.len() * 3 / 4].0);
            // As much off all along, or it is a wobble and no size.
            if mid.0.abs() < (high * 0.006).max(1.6) || q1 * q3 <= 0. { return None }
            let n = v.len() as f32;
            let at = [v.iter().map(|x| x.2[0]).sum::<f32>() / n, v.iter().map(|x| x.2[1]).sum::<f32>() / n];
            Some(Off { part, region, way, by: mid.0 * mid.3, none: v.iter().filter(|x| x.1).count() * 2 > v.len(), long: v.len(), at })
        }).collect();
        out.sort_by(|a, b| (b.by.abs() * b.long as f32).total_cmp(&(a.by.abs() * a.long as f32)));
        out
    }

    /// Things in one picture where the other has nothing near, and the pixels of those of the
    /// reference. What there has the colours of what it grows from, with no ground between the two,
    /// is that thing being larger.
    pub fn only(&self, k: &Known, metre: f32) -> (Vec<Only>, Vec<bool>) {
        let (w, h) = (self.w, self.h);
        let high = self.high();
        let all = self.want.on.iter().filter(|x| **x).count().max(1) as f32;
        let (to_mine, near_mine) = far(&self.mine.on, w, h);
        let (to_want, _) = far(&self.want.on, w, h);
        let mut out = Vec::new();
        let mut apart_px = vec![false; w * h];
        for (want, side, away) in [(true, &self.want, &to_mine), (false, &self.mine, &to_want)] {
            // What is a little wide of the outline is that part's, and said there.
            let off: Vec<bool> = side.on.iter().zip(away).map(|(on, d)| *on && *d > high * 0.012).collect();
            let (of, lumps) = pieces(&off, w, h, true);
            for (i, l) in lumps.iter().enumerate().filter(|(_, l)| l.n as f32 > all * 0.006) {
                let px: Vec<usize> = (0..w * h).filter(|p| of[*p] == i as u32).collect();
                let deep = px.iter().map(|p| away[*p]).fold(0f32, f32::max);
                if deep < high * 0.055 { continue }
                let mid = px.iter().min_by(|a, b| { let d = |i: usize| ((i % w) as f32 - l.mid[0]).hypot((i / w) as f32 - l.mid[1]); d(**a).total_cmp(&d(**b)) }).copied().unwrap_or(px[0]);
                // What of mine it is by: what most of it is nearest to.
                let near = |v: &[u32]| {
                    let mut n: std::collections::BTreeMap<u32, usize> = Default::default();
                    px.iter().step_by((px.len() / 400).max(1)).for_each(|p| { let q = if want { near_mine[*p] as usize } else { *p }; if q < v.len() && v[q] != u32::MAX { *n.entry(v[q]).or_default() += 1 } });
                    n.into_iter().max_by_key(|x| x.1).map_or(u32::MAX, |x| x.0)
                };
                let c = blend(px.iter().map(|p| side.lab[*p]));
                if want {
                    let by = (high * 0.05) as usize + 2;
                    let mut round = Vec::new();
                    for y in l.b[1].saturating_sub(by)..(l.b[3] + by).min(h) { for x in l.b[0].saturating_sub(by)..(l.b[2] + by).min(w) {
                        let q = y * w + x;
                        if side.on[q] && self.mine.on[q] && to_mine[q] == 0. && (x + by >= l.b[0]) { round.push(side.lab[q]) }
                    } }
                    // A pale gold ring round a head may be as near to skin as skin is, and shows the ground inside it.
                    let gap = |p: usize| {
                        let (q, at) = (near_mine[p] as usize, |i: usize| [(i % w) as f32, (i / w) as f32]);
                        q < w * h && (1..10).any(|k| { let (a, b, t) = (at(p), at(q), k as f32 / 10.); !side.on[(a[1] + (b[1] - a[1]) * t).round() as usize * w + (a[0] + (b[0] - a[0]) * t).round() as usize] })
                    };
                    let grown = || px.iter().filter(|p| gap(**p)).count() * 10 < px.len() * 3;
                    if deep < high * 0.15 && grown() && !round.is_empty() && share_of(&round, &c) > 0.5 && apart(&main_colours(&round, 3)[0].0, &c) < 0.09 { continue }
                    px.iter().for_each(|p| apart_px[*p] = true);
                }
                out.push(Only { want, size: [(l.b[2] - l.b[0]) as f32 * metre, (l.b[3] - l.b[1]) as f32 * metre], share: l.n as f32 / all, at: [(mid % w) as f32, (mid / w) as f32], b: l.b, region: near(&k.region), part: near(&k.part), colour: called(c).into() });
            }
        }
        out.sort_by(|a, b| b.share.total_cmp(&a.share));
        // And the thin edge of them that was left as somebody's outline.
        if apart_px.contains(&true) {
            let (d, _) = far(&apart_px, w, h);
            (0..w * h).for_each(|i| apart_px[i] |= self.want.on[i] && !self.mine.on[i] && d[i] < high * 0.02);
        }
        (out, apart_px)
    }

    /// Puts right the reference's cut, patch by patch between the two outlines, and only where the
    /// reference's own colours say it: ground that was taken for subject, subject taken for ground.
    /// What truly stands out of mine, or is short of it, has other colours than that and stays.
    pub fn mend(&mut self) {
        let (w, h) = (self.w, self.h);
        let odd: Vec<bool> = self.want.on.iter().zip(&self.mine.on).map(|(a, b)| a != b).collect();
        // Too much and too little apart: they may touch, and are two things.
        let half = |want: bool| pieces(&odd.iter().zip(&self.want.on).map(|(o, a)| *o && *a == want).collect::<Vec<_>>(), w, h, false);
        let ((mut of, mut lumps), (of2, l2)) = (half(true), half(false));
        let first = lumps.len();
        (0..w * h).filter(|i| odd[*i] && !self.want.on[*i]).for_each(|i| of[i] = of2[i] + first as u32);
        lumps.extend(l2);
        if lumps.is_empty() { return }
        let (dist, near) = far(&odd, w, h);
        let r = self.high() / 40. + 3.;
        // Of each patch: its own colour in the reference, mine there, and what is round it in neither and in both.
        #[derive(Clone, Default)]
        struct Patch { own: Vec<Lab>, mine: Vec<Lab>, out: Vec<Lab>, within: Vec<Lab> }
        let mut all = vec![Patch::default(); lumps.len()];
        for i in 0..w * h {
            if odd[i] {
                let p = &mut all[of[i] as usize];
                p.own.push(self.want.lab[i]);
                p.mine.push(self.mine.lab[i]);
            } else if dist[i] > 1.5 && dist[i] < r && near[i] != u32::MAX {
                let p = &mut all[of[near[i] as usize] as usize];
                if self.want.on[i] { p.within.push(self.want.lab[i]) } else { p.out.push(self.want.lab[i]) }
            }
        }
        let gap = |a: &Lab, b: &Lab| ((a[0] - b[0]).powi(2) + (1.8 * (a[1] - b[1])).powi(2) + (1.8 * (a[2] - b[2])).powi(2)).sqrt();
        let flip: Vec<bool> = all.iter().enumerate().map(|(i, p)| {
            if p.out.len() < 6 || p.own.len() < 4 { return false }
            let (own, out) = (blend(p.own.iter().copied()), blend(p.out.iter().copied()));
            let rough = p.out.iter().map(|c| gap(c, &out)).sum::<f32>() / p.out.len() as f32;
            let (to_out, to_in) = (gap(&own, &out), if p.within.is_empty() { 1. } else { gap(&own, &blend(p.within.iter().copied())) });
            if i < first {
                to_out < 0.03 + rough && to_in > 2. * to_out
            } else {
                let as_mine = gap(&own, &blend(p.mine.iter().copied()));
                to_out > 0.06 + 1.5 * rough && to_in < to_out || to_out > 0.03 + 0.8 * rough && as_mine < 0.8 * to_out
            }
        }).collect();
        (0..w * h).filter(|i| odd[*i] && flip[of[*i] as usize]).for_each(|i| self.want.on[i] = self.mine.on[i]);
    }

    /// How wide each is, in pixels, at even steps down the reference.
    pub fn widths(&self, rows: usize) -> Vec<(f32, f32, f32)> {
        let w = self.w;
        let ys: Vec<usize> = (0..self.h).filter(|y| self.want.on[y * w..(y + 1) * w].contains(&true)).collect();
        let (Some(a), Some(b)) = (ys.first(), ys.last()) else { return Vec::new() };
        let span = |m: &[bool], y: usize| { let r = &m[y * w..(y + 1) * w]; r.iter().position(|x| *x).zip(r.iter().rposition(|x| *x)).map_or(0., |(a, b)| (b - a + 1) as f32) };
        (0..rows).map(|i| {
            let at = (i as f32 + 0.5) / rows as f32;
            let y = a + ((b - a) as f32 * at) as usize;
            // Over a few rows, so that one stray pixel is no width.
            let mid = |m: &[bool]| { let mut v: Vec<f32> = (y.saturating_sub(2)..=(y + 2).min(self.h - 1)).map(|y| span(m, y)).collect(); v.sort_by(f32::total_cmp); v[v.len() / 2] };
            (at, mid(&self.want.on), mid(&self.mine.on))
        }).collect()
    }

    /// The region each pixel is in: mine's own, and the nearest of mine's where only the reference is.
    pub fn spread(&self, region: &[u32]) -> Vec<u32> {
        let (_, near) = far(&region.iter().map(|r| *r != u32::MAX).collect::<Vec<_>>(), self.w, self.h);
        (0..region.len()).map(|i| if near[i] == u32::MAX { u32::MAX } else { region[near[i] as usize] }).collect()
    }
}

pub fn blend(c: impl Iterator<Item = Lab>) -> Lab {
    let (s, n) = c.fold(([0f32; 3], 0f32), |(s, n), c| (std::array::from_fn(|k| s[k] + c[k]), n + 1.));
    s.map(|x| x / n.max(1.))
}

/// A colour in a word or two.
pub fn called(c: Lab) -> &'static str {
    let (l, chroma, hue) = (c[0], c[1].hypot(c[2]), c[2].atan2(c[1]).to_degrees().rem_euclid(360.));
    if l < 0.2 || (l < 0.3 && chroma < 0.03) { return "black" }
    if chroma < 0.028 {
        return if l < 0.45 { "dark grey" } else if l < 0.76 { "grey" } else if l < 0.92 { "light grey" } else { "white" };
    }
    match hue {
        x if !(15. ..345.).contains(&x) => if l > 0.68 { "pink" } else if l < 0.38 { "dark red" } else { "red" },
        x if x < 40. => if l < 0.38 { "dark red" } else if l > 0.72 && chroma < 0.13 { "pink" } else { "red" },
        x if x < 70. => if l < 0.52 { "brown" } else if chroma > 0.125 { "orange" } else { "tan" },
        x if x < 104. => if chroma < 0.05 { if l > 0.85 { "cream" } else if l > 0.5 { "beige" } else { "brown" } } else if l < 0.45 { "bronze" } else if l > 0.9 { "yellow" } else { "gold" },
        x if x < 128. => if l < 0.62 { "olive" } else { "yellow green" },
        x if x < 172. => if l < 0.38 { "dark green" } else { "green" },
        x if x < 225. => if l < 0.38 { "dark teal" } else { "teal" },
        x if x < 285. => if l < 0.38 { "dark blue" } else { "blue" },
        x if x < 320. => "purple",
        _ => "magenta",
    }
}

/// How far apart two colours are where light is counted for less than hue: a shade is not a paint.
fn apart(a: &Lab, b: &Lab) -> f32 {
    ((0.6 * (a[0] - b[0])).powi(2) + (1.6 * (a[1] - b[1])).powi(2) + (1.6 * (a[2] - b[2])).powi(2)).sqrt()
}

/// The same paint, lighter or deeper.
pub fn like(a: &Lab, b: &Lab) -> bool {
    let (ca, cb) = (a[1].hypot(a[2]), b[1].hypot(b[2]));
    if ca < 0.03 || cb < 0.03 { return ca < 0.045 && cb < 0.045 && (a[0] - b[0]).abs() < 0.2 }
    let turn = (a[2].atan2(a[1]) - b[2].atan2(b[1])).to_degrees();
    ((turn + 540.).rem_euclid(360.) - 180.).abs() < 16. && (a[0] - b[0]).abs() < 0.25
}

/// What `b` is beside `a`, when they are one paint: "darker and stronger". None when as good as the same.
pub fn shade(a: &Lab, b: &Lab) -> Option<String> {
    let mut say = Vec::new();
    let (ca, cb) = (a[1].hypot(a[2]), b[1].hypot(b[2]));
    if (b[0] - a[0]).abs() > 0.06 { say.push(if b[0] > a[0] { "lighter" } else { "darker" }) }
    if (cb - ca).abs() > 0.03 && (cb / ca.max(0.01) - 1.).abs() > 0.25 { say.push(if cb > ca { "stronger" } else { "duller" }) }
    if ca > 0.03 && cb > 0.03 && say.len() < 2 && (b[2] - a[2]).abs() > 0.03 { say.push(if b[2] > a[2] { "yellower" } else { "bluer" }) }
    (!say.is_empty()).then(|| say.join(" and "))
}

/// The few colours a set of pixels is mostly of: each with its share.
pub fn main_colours(px: &[Lab], n: usize) -> Vec<(Lab, f32)> {
    if px.is_empty() { return Vec::new() }
    let step = (px.len() / 3000).max(1);
    let few: Vec<Lab> = px.iter().step_by(step).copied().collect();
    let mut mid = vec![blend(few.iter().copied())];
    let mut near: Vec<f32> = few.iter().map(|p| apart(p, &mid[0])).collect();
    while mid.len() < n {
        // Not the furthest of all: one odd pixel is no colour. The tenth from the top is.
        let mut o: Vec<usize> = (0..few.len()).collect();
        o.sort_by(|a, b| near[*b].total_cmp(&near[*a]));
        let i = o[(few.len() / 40).min(o.len() - 1)];
        if near[i] < 0.05 { break }
        mid.push(few[i]);
        near.iter_mut().zip(&few).for_each(|(d, p)| *d = d.min(apart(p, &few[i])));
    }
    let mut out = Vec::new();
    for _ in 0..8 {
        let mut sum = vec![([0f32; 3], 0f32); mid.len()];
        for p in &few {
            let i = (0..mid.len()).min_by(|a, b| apart(p, &mid[*a]).total_cmp(&apart(p, &mid[*b]))).unwrap_or(0);
            (0..3).for_each(|k| sum[i].0[k] += p[k]);
            sum[i].1 += 1.;
        }
        out = sum.iter().filter(|s| s.1 > 0.).map(|s| (s.0.map(|x| x / s.1), s.1 / few.len() as f32)).collect();
        mid = out.iter().map(|o: &(Lab, f32)| o.0).collect();
    }
    // Two shades of one paint are one colour here.
    let mut one: Vec<(Lab, f32)> = Vec::new();
    out.sort_by(|a, b| b.1.total_cmp(&a.1));
    for (c, s) in out {
        match one.iter_mut().find(|o| apart(&o.0, &c) < 0.055 || called(o.0) == called(c)) {
            Some(o) => { let t = o.1 + s; o.0 = std::array::from_fn(|k| (o.0[k] * o.1 + c[k] * s) / t); o.1 = t }
            None => one.push((c, s)),
        }
    }
    one
}

/// How much of `px` is about a colour.
pub fn share_of(px: &[Lab], c: &Lab) -> f32 {
    px.iter().filter(|p| apart(p, c) < 0.1).count() as f32 / px.len().max(1) as f32
}

/// How far one set of colours has to be moved to be the other: 0 the same, 0.1 plainly another.
pub fn moved(a: &[Lab], b: &[Lab]) -> f32 {
    if a.is_empty() || b.is_empty() { return 1. }
    const WAYS: [[f32; 3]; 7] = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.], [0.577, 0.577, 0.577], [0.577, -0.577, 0.577], [0.577, 0.577, -0.577], [-0.577, 0.577, 0.577]];
    WAYS.iter().map(|d| {
        let run = |v: &[Lab]| { let mut o: Vec<f32> = v.iter().step_by((v.len() / 2000).max(1)).map(|c| 0.6 * c[0] * d[0] + 1.6 * c[1] * d[1] + 1.6 * c[2] * d[2]).collect(); o.sort_by(f32::total_cmp); o };
        let (x, y) = (run(a), run(b));
        (0..64).map(|i| { let at = (i as f32 + 0.5) / 64.; (x[(at * x.len() as f32) as usize] - y[(at * y.len() as f32) as usize]).abs() }).sum::<f32>() / 64.
    }).sum::<f32>() / WAYS.len() as f32
}

/// Smoothed within a mask: nothing from outside it comes in.
pub fn blur(v: &[f32], on: &[bool], w: usize, h: usize, s: f32) -> Vec<f32> {
    let r = (s * 2.5).ceil() as i32;
    let k: Vec<f32> = (-r..=r).map(|i| (-(i * i) as f32 / (2. * s * s)).exp()).collect();
    let pass = |v: &[f32], m: &[f32], along: bool| -> (Vec<f32>, Vec<f32>) {
        (0..w * h).into_par_iter().with_min_len(1024).map(|i| {
            let (x, y) = ((i % w) as i32, (i / w) as i32);
            let (mut a, mut b) = (0f32, 0f32);
            for (j, k) in (-r..=r).zip(&k) {
                let (u, v2) = if along { (x + j, y) } else { (x, y + j) };
                if u < 0 || v2 < 0 || u >= w as i32 || v2 >= h as i32 { continue }
                let o = v2 as usize * w + u as usize;
                a += v[o] * k;
                b += m[o] * k;
            }
            (a, b)
        }).unzip()
    };
    let m: Vec<f32> = on.iter().map(|x| f32::from(u8::from(*x))).collect();
    let held: Vec<f32> = v.iter().zip(&m).map(|(v, m)| v * m).collect();
    let (a, b) = pass(&held, &m, true);
    let (a, b) = pass(&a, &b, false);
    a.iter().zip(&b).map(|(a, b)| if *b > 1e-4 { a / b } else { 0. }).collect()
}

/// How much goes on at three sizes of detail (about 1, 2 and 4 pixels), at each pixel; left out near the outline.
pub fn detail(s: &Side, w: usize, h: usize) -> [Vec<f32>; 3] {
    let l: Vec<f32> = s.lab.iter().map(|c| c[0]).collect();
    let g: Vec<Vec<f32>> = [0.6f32, 1.2, 2.4, 4.8].iter().map(|r| blur(&l, &s.on, w, h, *r)).collect();
    let (deep, _) = far(&s.on.iter().map(|x| !x).collect::<Vec<_>>(), w, h);
    [0, 1, 2].map(|b| (0..w * h).map(|i| if deep[i] > [3., 4.5, 7.][b] { (g[b][i] - g[b + 1][i]).abs() } else { f32::NAN }).collect())
}

/// Where the light comes from, by how light a surface is for the way it faces: degrees to the
/// camera's right and up, and how much of the light and dark that explains (0 to 1).
pub fn lit_from(l: &[f32], n: &[V3], on: &[bool]) -> Option<(f32, f32, f32)> {
    let at: Vec<usize> = (0..l.len()).filter(|i| on[*i] && n[*i] != [0.; 3]).collect();
    if at.len() < 200 { return None }
    let mut a = [[0f64; 5]; 4];
    for i in &at {
        let t = [1., n[*i][0], n[*i][1], n[*i][2]];
        for r in 0..4 {
            for c in 0..4 { a[r][c] += (t[r] * t[c]) as f64 }
            a[r][4] += (t[r] * l[*i]) as f64;
        }
    }
    (0..4).for_each(|r| a[r][r] += 1e-3 * at.len() as f64);
    for r in 0..4 {
        let d = a[r][r];
        if d.abs() < 1e-12 { return None }
        (0..5).for_each(|c| a[r][c] /= d);
        for o in 0..4 { if o != r { let f = a[o][r]; (0..5).for_each(|c| a[o][c] -= f * a[r][c]) } }
    }
    let b: [f32; 4] = std::array::from_fn(|r| a[r][4] as f32);
    let mean = at.iter().map(|i| l[*i]).sum::<f32>() / at.len() as f32;
    let (mut left, mut all) = (0f32, 0f32);
    for i in &at {
        let e = b[0] + b[1] * n[*i][0] + b[2] * n[*i][1] + b[3] * n[*i][2];
        left += (l[*i] - e).powi(2);
        all += (l[*i] - mean).powi(2);
    }
    let long = (b[1] * b[1] + b[2] * b[2] + b[3] * b[3]).sqrt();
    if long < 1e-5 { return None }
    Some((b[1].atan2(b[3].max(0.02)).to_degrees(), (b[2] / long).clamp(-1., 1.).asin().to_degrees(), (1. - left / all.max(1e-9)).clamp(0., 1.)))
}

/// How two maps of light run together, from -1 to 1.
pub fn together(a: &[f32], b: &[f32], on: &[bool]) -> f32 {
    let at: Vec<usize> = (0..a.len()).filter(|i| on[*i]).collect();
    let n = at.len().max(1) as f32;
    let (ma, mb) = (at.iter().map(|i| a[*i]).sum::<f32>() / n, at.iter().map(|i| b[*i]).sum::<f32>() / n);
    let (mut ab, mut aa, mut bb) = (0f32, 0f32, 0f32);
    for i in at {
        let (x, y) = (a[i] - ma, b[i] - mb);
        ab += x * y;
        aa += x * x;
        bb += y * y;
    }
    ab / (aa * bb).sqrt().max(1e-9)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::render::material::hex;

    fn word(h: &str) -> &'static str {
        called(lab(hex(h).unwrap().map(|x| (crate::render::material::to_srgb(x) * 255.).round() as u8)))
    }

    #[test]
    fn colours_have_the_names_people_give_them() {
        for (h, want) in [("#ffc65a", "gold"), ("#c8a040", "gold"), ("#7a1f24", "red"), ("#3a0f12", "dark red"), ("#101012", "black"), ("#808284", "grey"), ("#f4f4f4", "white"), ("#3f9a4a", "green"), ("#2a5fd0", "blue"), ("#7a45c8", "purple"), ("#5b3a26", "brown"), ("#d9a184", "tan"), ("#f1e6cc", "cream"), ("#1f9a94", "teal"), ("#f07a1e", "orange")] {
            assert_eq!(word(h), want, "{h} {:?}", lab([1, 2, 3]));
        }
    }

    #[test]
    fn light_is_found_by_what_it_falls_on() {
        // A ball lit from the upper left.
        let (w, h) = (80, 80);
        let to = relay_mesh::math::unit([-0.6, 0.5, 0.6]);
        let n: Vec<V3> = (0..w * h).map(|i| { let (x, y) = (((i % w) as f32 - 40.) / 38., -((i / w) as f32 - 40.) / 38.); let r = x * x + y * y; if r < 1. { [x, y, (1. - r).sqrt()] } else { [0.; 3] } }).collect();
        let on: Vec<bool> = n.iter().map(|n| *n != [0.; 3]).collect();
        let l: Vec<f32> = n.iter().map(|n| 0.3 + 0.6 * relay_mesh::math::dot(*n, to).max(0.)).collect();
        let (turn, tilt, sure) = lit_from(&l, &n, &on).unwrap();
        assert!((turn + 45.).abs() < 14. && (tilt - 30.5).abs() < 12. && sure > 0.8, "{turn} {tilt} {sure}");
        assert!(lit_from(&l[..10], &n[..10], &on[..10]).is_none());
    }

    #[test]
    fn a_wider_reference_is_measured_and_a_missing_thing_found() {
        let (w, h) = (200, 300);
        let boxed = |b: [usize; 4]| (0..w * h).map(|i| { let (x, y) = (i % w, i / w); x >= b[0] && y >= b[1] && x < b[2] && y < b[3] }).collect::<Vec<bool>>();
        let mine = boxed([70, 100, 130, 280]);
        let mut want = boxed([60, 100, 140, 280]);
        boxed([80, 20, 130, 60]).iter().zip(want.iter_mut()).for_each(|(a, b)| *b |= a);
        let side = |on: Vec<bool>| Side::new(on.iter().map(|x| if *x { [200, 160, 60, 255] } else { [0, 0, 0, 0] }).collect(), on);
        let g = Ground { w, h, want: side(want), mine: side(mine.clone()) };
        let on = |v: u32| mine.iter().map(|m| if *m { v } else { u32::MAX }).collect::<Vec<_>>();
        let k = Known { part: on(3), region: on(1), metre: vec![0.01; w * h] };
        let off = g.outline(&k, &vec![false; w * h], &|_, _| false);
        let by = |way| off.iter().find(|o| o.way == way).map(|o| o.by);
        assert!((by(Way::Left).unwrap() - 0.1).abs() < 0.011 && (by(Way::Right).unwrap() - 0.1).abs() < 0.011, "{off:?}");
        assert_eq!(by(Way::Down), None);
        let (only, apart) = g.only(&k, 0.01);
        assert_eq!(only.len(), 1, "{only:?}");
        assert!(apart[30 * w + 100] && !apart[150 * w + 100]);
        assert!(only[0].want && (only[0].size[0] - 0.5).abs() < 0.03 && only[0].colour == "gold" && only[0].part == 3);
        let wide = g.widths(8);
        assert!((wide[6].1 - 80.).abs() < 2. && (wide[6].2 - 60.).abs() < 2.);
    }
}
