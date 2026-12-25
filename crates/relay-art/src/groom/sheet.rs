//! The picture hair cards share: hairs drawn as lines on it, each pixel with its colour, how much is there, how much
//! light gets to it, whose hair it is, which way it leans and which way it goes.

use super::mix;
use crate::tex::Kind;
use relay_mesh::math::{unit, V3};
use std::sync::Arc;

/// What a hair is drawn with.
pub struct Ink {
    pub color: V3,
    pub glow: V3,
    pub light: f32,
    pub id: f32,
    pub rough: f32,
    /// Which way its lock is round there, -1 to 1 across.
    pub lean: f32,
}

/// How light a colour is.
pub fn bright(c: V3) -> f32 { 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2] }

pub struct Sheet {
    pub size: (usize, usize),
    color: Vec<V3>,
    there: Vec<f32>,
    /// Light, hair, roughness, the way out to the side, and how far across the picture it goes on its way down.
    more: Vec<[f32; 5]>,
    /// How long a pixel is over how wide, on the strip it is laid on.
    pub long: f32,
    /// The light it gives itself; empty where none does.
    glow: Vec<V3>,
}

/// Where one picture lies in the whole.
#[derive(Debug, Clone, Copy)]
pub struct Spot {
    at: (usize, usize),
    size: (usize, usize),
    side: usize,
}

impl Spot {
    /// A place on it as a mesh says it: `x` across, `v` down from its top.
    pub fn uv(&self, x: f32, v: f32) -> [f32; 2] {
        let of = |a: usize, n: usize, t: f32| (a as f32 + 1. + t.clamp(0., 1.) * (n as f32 - 2.)) / self.side as f32;
        [of(self.at.0, self.size.0, x), 1. - of(self.at.1, self.size.1, v)]
    }
}

pub struct Room;

impl Room {
    /// The smallest square that holds all of them, and where each lies.
    pub fn fit(sizes: &[(usize, usize)]) -> (usize, Vec<Spot>) {
        let mut order: Vec<usize> = (0..sizes.len()).collect();
        order.sort_by(|a, b| (sizes[*b].1, sizes[*b].0).cmp(&(sizes[*a].1, sizes[*a].0)).then(a.cmp(b)));
        let mut side = 256;
        loop {
            // The tallest first, each in the highest corner that has room; what is left beside it and under it is room again.
            let (mut free, mut spots) = (vec![(0, 0, side, side)], vec![(0, 0); sizes.len()]);
            let fits = order.iter().all(|i| {
                let (w, h) = sizes[*i];
                let Some(k) = (0..free.len()).filter(|k| free[*k].2 >= w && free[*k].3 >= h).min_by_key(|k| (free[*k].3, free[*k].1, free[*k].0)) else { return false };
                let (x, y, wide, high) = free.swap_remove(k);
                spots[*i] = (x, y);
                free.extend([(x + w, y, wide - w, h), (x, y + h, wide, high - h)].into_iter().filter(|r| r.2 > 0 && r.3 > 0));
                true
            });
            if fits { return (side, spots.into_iter().zip(sizes).map(|(at, size)| Spot { at, size: *size, side }).collect()) }
            side *= 2;
        }
    }
}

impl Sheet {
    pub fn new(size: (usize, usize)) -> Sheet {
        let n = size.0 * size.1;
        Sheet { size, color: vec![[0.; 3]; n], there: vec![0.; n], more: vec![[1., 0.5, 0.5, 0., 0.]; n], long: 1., glow: Vec::new() }
    }

    /// Full of one colour before any hair is drawn.
    pub fn ground(&mut self, color: V3, light: f32) {
        self.color.fill(color);
        self.there.fill(1.);
        self.more.fill([light, 0.5, 0.6, 0., 0.]);
    }

    /// A piece of hair from `a` to `b`, `half` as wide as it is, over what is there; `much`: how much of what is behind it hides.
    pub fn line(&mut self, a: [f32; 2], b: [f32; 2], half: f32, much: f32, ink: &Ink) {
        let d = [b[0] - a[0], b[1] - a[1]];
        let down = d[1].abs() >= d[0].abs();
        let (k, o) = if down { (1, 0) } else { (0, 1) };
        let (a, b) = if a[k] <= b[k] { (a, b) } else { (b, a) };
        let size = [self.size.0 as i32, self.size.1 as i32];
        let long = b[k] - a[k];
        let slope = if long > 1e-6 { (b[o] - a[o]) / long } else { 0. };
        // Wider along a row where it runs aslant.
        let half = half * (1. + slope * slope).sqrt();
        // Which way it goes, whichever end is the first: a rod has none.
        let run = { let (x, y) = (d[0], d[1] * self.long); let l = x.hypot(y).max(1e-9); if y < 0. || (y == 0. && x < 0.) { -x / l } else { x / l } };
        if self.glow.is_empty() && ink.glow != [0.; 3] { self.glow = vec![[0.; 3]; self.color.len()] }
        for i in (a[k].floor() as i32).max(0)..=(b[k].floor() as i32).min(size[k] - 1) {
            // The share of this row it is in: pieces that meet within one do not count twice.
            let part = (b[k].min(i as f32 + 1.) - a[k].max(i as f32)).clamp(0., 1.);
            if part <= 0. { continue }
            let mid = a[o] + slope * ((i as f32 + 0.5).clamp(a[k], b[k]) - a[k]);
            for j in ((mid - half - 0.5).floor() as i32).max(0)..=((mid + half + 0.5).floor() as i32).min(size[o] - 1) {
                let off = j as f32 + 0.5 - mid;
                let c = ((half + 0.5 - off.abs()).clamp(0., 1.).min(2. * half)) * part * much;
                if c <= 0. { continue }
                let at = if down { (i * size[0] + j) as usize } else { (j * size[0] + i) as usize };
                let had = self.there[at];
                self.there[at] = had + (1. - had) * c;
                let c = c / self.there[at].max(1e-6);
                (0..3).for_each(|x| self.color[at][x] = mix(self.color[at][x], ink.color[x], c));
                if !self.glow.is_empty() { (0..3).for_each(|x| self.glow[at][x] = mix(self.glow[at][x], ink.glow[x], c)) }
                let m = &mut self.more[at];
                // Each is round: from side to side it shines as a rod does, in a band across them all.
                let lean = if down { ink.lean + 0.8 * (off / half.max(0.5)).clamp(-1., 1.) } else { ink.lean };
                *m = [mix(m[0], ink.light, c), mix(m[1], ink.id, c), mix(m[2], ink.rough, c), mix(m[3], lean, c), mix(m[4], run, c)];
            }
        }
    }

    /// Made as light all over as is said, by what is drawn on it.
    pub fn lit(&mut self, want: f32) {
        let (sum, all) = self.color.iter().zip(&self.there).fold((0f32, 0f32), |a, (c, t)| (a.0 + bright(*c) * t, a.1 + t));
        if sum <= 0. || all <= 0. { return }
        let by = (want * all / sum).clamp(0.5, 3.);
        self.color.iter_mut().for_each(|c| *c = c.map(|x| (x * by).min(1.)));
    }

    /// Within a triangle of it so much is left of what is there as its corners say.
    pub fn thin(&mut self, at: [[f32; 2]; 3], left: [f32; 3]) {
        let [a, b, c] = at;
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
        if area.abs() < 1e-9 { return }
        let span = |k: usize, n: usize| { let (l, h) = at.iter().fold((f32::MAX, f32::MIN), |x, p| (x.0.min(p[k]), x.1.max(p[k]))); (l.max(0.) as usize, (h.max(0.).ceil() as usize).min(n)) };
        let ((x0, x1), (y0, y1)) = (span(0, self.size.0), span(1, self.size.1));
        for y in y0..y1 {
            for x in x0..x1 {
                let p = [x as f32 + 0.5, y as f32 + 0.5];
                let v = ((p[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (p[1] - a[1])) / area;
                let w = ((b[0] - a[0]) * (p[1] - a[1]) - (p[0] - a[0]) * (b[1] - a[1])) / area;
                // A pixel on an edge is of one side alone.
                if v < 0. || w < 0. || v + w >= 1. { continue }
                self.there[y * self.size.0 + x] *= left[0] * (1. - v - w) + left[1] * v + left[2] * w;
            }
        }
    }

    /// The colour of hair beside each gap, in it: what a smaller copy of the picture mixes in is hair too.
    pub fn fill(&mut self) {
        let (w, h) = self.size;
        let mut all = ([0f32; 3], [0f32; 5], 0f32);
        let mut rows = Vec::with_capacity(h);
        for y in 0..h {
            let mut r = ([0f32; 3], [0f32; 5], 0f32);
            for i in y * w..(y + 1) * w {
                let t = self.there[i];
                (0..3).for_each(|k| r.0[k] += self.color[i][k] * t);
                (0..5).for_each(|k| r.1[k] += self.more[i][k] * t);
                r.2 += t;
            }
            (0..3).for_each(|k| all.0[k] += r.0[k]);
            (0..5).for_each(|k| all.1[k] += r.1[k]);
            all.2 += r.2;
            rows.push(r);
        }
        if all.2 <= 0. { return }
        for (y, r) in rows.iter().enumerate() {
            // A row with little on it goes by the whole.
            let t = (r.2 / (0.05 * w as f32)).min(1.);
            let of = |a: f32, b: f32| mix(b / all.2, if r.2 > 0. { a / r.2 } else { 0. }, t);
            let c: V3 = std::array::from_fn(|k| of(r.0[k], all.0[k]));
            let m: [f32; 5] = std::array::from_fn(|k| if k == 3 { 0. } else { of(r.1[k], all.1[k]) });
            for i in y * w..(y + 1) * w {
                let s = self.there[i].min(1.);
                (0..3).for_each(|k| self.color[i][k] = mix(c[k], self.color[i][k], s));
                (0..5).for_each(|k| self.more[i][k] = mix(m[k], self.more[i][k], s));
            }
        }
    }

    /// How strong the brightest of its own light is.
    pub fn power(&self) -> Option<f32> { self.glow.iter().flatten().copied().reduce(f32::max).filter(|p| *p > 0.) }

    pub fn put(&mut self, s: &Sheet, at: &Spot) {
        if !s.glow.is_empty() && self.glow.is_empty() { self.glow = vec![[0.; 3]; self.color.len()] }
        for y in 0..s.size.1 {
            let (to, from) = ((at.at.1 + y) * self.size.0 + at.at.0, y * s.size.0);
            self.color[to..to + s.size.0].copy_from_slice(&s.color[from..from + s.size.0]);
            self.there[to..to + s.size.0].copy_from_slice(&s.there[from..from + s.size.0]);
            self.more[to..to + s.size.0].copy_from_slice(&s.more[from..from + s.size.0]);
            if !s.glow.is_empty() { self.glow[to..to + s.size.0].copy_from_slice(&s.glow[from..from + s.size.0]) }
        }
    }

    /// How much of the picture is hidden there, by its place in it as a mesh says that.
    pub fn covers(&self, uv: [f32; 2]) -> f32 {
        let (w, h) = self.size;
        self.there[(((1. - uv[1]) * h as f32) as usize).min(h - 1) * w + ((uv[0] * w as f32) as usize).min(w - 1)]
    }

    /// Colour with its holes; the way out; and light, roughness, which is every hair's own, and which way it goes across.
    pub fn pictures(&self) -> Vec<(Kind, Arc<Vec<u8>>)> {
        use rayon::prelude::*;
        let side = self.size.0;
        let b = |x: f32| (x.clamp(0., 1.) * 255. + 0.5) as u8;
        let made = |k: usize| -> (Kind, Arc<Vec<u8>>) {
            let n = side * side;
            match k {
                0 => {
                    let px: Vec<u8> = (0..n).flat_map(|i| { let c = self.color[i].map(|x| b(crate::render::material::to_srgb(x))); [c[0], c[1], c[2], b(self.there[i])] }).collect();
                    (Kind::Color, Arc::new(crate::tex::paint::png(&px, side, png::ColorType::Rgba)))
                }
                1 => {
                    let px: Vec<u8> = (0..n).flat_map(|i| { let x = (self.more[i][3] * 0.8).clamp(-0.9, 0.9); unit([x, 0., (1. - x * x).sqrt()]).map(|x| b(x * 0.5 + 0.5)) }).collect();
                    (Kind::Normal, Arc::new(crate::tex::paint::png(&px, side, png::ColorType::Rgb)))
                }
                3 => {
                    let most = self.power().unwrap_or(1.);
                    let px: Vec<u8> = self.glow.iter().flat_map(|c| c.map(|x| b(crate::render::material::to_srgb(x / most)))).collect();
                    (Kind::Glow, Arc::new(crate::tex::paint::png(&px, side, png::ColorType::Rgb)))
                }
                _ => {
                    let px: Vec<u8> = (0..n).flat_map(|i| { let m = self.more[i]; [b(m[0]), b(m[2] * (0.8 + 0.4 * m[1])), b(m[4] * 0.5 + 0.5)] }).collect();
                    (Kind::Orm, Arc::new(crate::tex::paint::png(&px, side, png::ColorType::Rgb)))
                }
            }
        };
        (0..if self.glow.is_empty() { 3 } else { 4usize }).into_par_iter().map(made).collect()
    }
}
