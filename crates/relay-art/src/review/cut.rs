//! A reference picture, and the subject found in it: by its own alpha, by what the agent says (a
//! box, an outline, a mask), or by how its colours differ from what is round the edges.

use crate::render::material::{to_linear, Picture};
use rayon::prelude::*;
use serde_json::Value;

/// Lightness, green to red, blue to yellow (Oklab): as far apart as they look.
pub type Lab = [f32; 3];

pub fn lab(c: [u8; 3]) -> Lab {
    static T: std::sync::OnceLock<[f32; 256]> = std::sync::OnceLock::new();
    let t = T.get_or_init(|| std::array::from_fn(|i| to_linear(i as f32 / 255.)));
    let [r, g, b] = c.map(|x| t[x as usize]);
    let l = (0.412_221_47 * r + 0.536_332_55 * g + 0.051_445_995 * b).cbrt();
    let m = (0.211_903_5 * r + 0.680_699_5 * g + 0.107_396_96 * b).cbrt();
    let s = (0.088_302_46 * r + 0.281_718_85 * g + 0.629_978_7 * b).cbrt();
    [0.210_454_26 * l + 0.793_617_8 * m - 0.004_072_047 * s, 1.977_998_5 * l - 2.428_592_2 * m + 0.450_593_7 * s, 0.025_904_037 * l + 0.782_771_77 * m - 0.808_675_77 * s]
}

/// A picture read, no larger than it has to be.
pub struct Plate {
    pub w: usize,
    pub h: usize,
    pub rgba: Vec<[u8; 4]>,
    /// How many of its pixels make one here.
    pub by: f32,
}

/// Averaged down, or as it is; never larger.
pub fn shrink(w: usize, h: usize, px: &[[u8; 4]], to: [usize; 2]) -> Vec<[u8; 4]> {
    let [tw, th] = to;
    if (tw, th) == (w, h) {
        return px.to_vec();
    }
    (0..tw * th).into_par_iter().with_min_len(512).map(|i| {
        let (x, y) = (i % tw, i / tw);
        let (x0, x1) = (x * w / tw, ((x + 1) * w).div_ceil(tw).min(w));
        let (y0, y1) = (y * h / th, ((y + 1) * h).div_ceil(th).min(h));
        let (mut s, mut a) = ([0u64; 3], 0u64);
        for yy in y0..y1 {
            for p in &px[yy * w + x0..yy * w + x1] {
                (0..3).for_each(|k| s[k] += p[k] as u64 * p[3] as u64);
                a += p[3] as u64;
            }
        }
        let n = ((x1 - x0) * (y1 - y0)).max(1) as u64;
        if a == 0 { return [0; 4] }
        [(s[0] / a) as u8, (s[1] / a) as u8, (s[2] / a) as u8, (a / n) as u8]
    }).collect()
}

impl Plate {
    pub fn read(bytes: &[u8], side: usize) -> Result<Plate, String> {
        let p = Picture::read(bytes)?;
        let (w, h, rgba) = p.whole();
        if w < 16 || h < 16 {
            return Err(format!("the picture is {w} x {h} pixels: too small to compare"));
        }
        let px: Vec<[u8; 4]> = rgba.as_chunks::<4>().0.to_vec();
        let k = (w.max(h) as f32 / side as f32).max(1.);
        let to = [((w as f32 / k).round() as usize).max(1), ((h as f32 / k).round() as usize).max(1)];
        Ok(Plate { rgba: shrink(w, h, &px, to), w: to[0], h: to[1], by: w as f32 / to[0] as f32 })
    }

    /// A place said in the file's pixels, or in shares of it, in this one's pixels.
    pub fn place(&self, p: [f32; 2], shares: bool) -> [f32; 2] {
        if shares { [p[0] * self.w as f32, p[1] * self.h as f32] } else { [p[0] / self.by, p[1] / self.by] }
    }
}

/// How the subject was found, and how well.
#[derive(Debug, Clone)]
pub struct Cut {
    pub w: usize,
    pub h: usize,
    pub mask: Vec<bool>,
    pub how: &'static str,
    /// 0 a guess, 1 clear.
    pub sure: f32,
    pub notes: Vec<String>,
    /// The subject runs out of the picture: left, top, right, bottom.
    pub runs: [bool; 4],
}

fn spots(v: &Value) -> Option<Vec<[f32; 2]>> {
    v.as_array()?.iter().map(|p| { let a = p.as_array()?; Some([a.first()?.as_f64()? as f32, a.get(1)?.as_f64()? as f32]) }).collect()
}

/// Whether places are shares of the picture: none is over 1.
pub fn shares(all: &[[f32; 2]]) -> bool {
    !all.is_empty() && all.iter().flatten().all(|x| (0. ..=1.).contains(x))
}

impl Cut {
    /// Finds the subject. `says` may hold `box` [x0, y0, x1, y1], `polygon` [[x, y], ...], and
    /// `mask` a picture that is light or there where the subject is.
    pub fn of(p: &Plate, says: &Value, mask: Option<&[u8]>) -> Result<Cut, String> {
        let (w, h) = (p.w, p.h);
        let done = |mask: Vec<bool>, how, sure, notes| {
            let mut c = Cut { w, h, mask, how, sure, notes, runs: [false; 4] };
            c.edges();
            c
        };
        let some = |m: &[bool]| m.iter().filter(|x| **x).count() as f32 / (w * h) as f32;
        if let Some(bytes) = mask {
            let m = Plate::read(bytes, p.w.max(p.h)).map_err(|e| format!("mask: {e}"))?;
            if (m.w as f32 / m.h as f32 - w as f32 / h as f32).abs() > 0.02 {
                return Err(format!("the mask is {} x {} and the picture {w} x {h}: they should be of one shape", m.w, m.h));
            }
            let clear = m.rgba.iter().any(|c| c[3] < 128);
            let on = |x: usize, y: usize| { let c = m.rgba[(y * m.h / h).min(m.h - 1) * m.w + (x * m.w / w).min(m.w - 1)]; if clear { c[3] >= 128 } else { c[0] as u32 + c[1] as u32 + c[2] as u32 >= 384 } };
            let m: Vec<bool> = (0..w * h).map(|i| on(i % w, i / w)).collect();
            if !(0.002..0.995).contains(&some(&m)) {
                return Err("the mask holds nothing, or all: it should be white where the subject is, or clear where it is not".into());
            }
            return Ok(done(m, "mask", 1., Vec::new()));
        }
        if let Some(v) = says.get("polygon").filter(|v| !v.is_null()) {
            let raw = spots(v).filter(|p| p.len() >= 3).ok_or("polygon is [[x, y], [x, y], [x, y], ...] round the subject")?;
            let sh = shares(&raw);
            let pts: Vec<[f32; 2]> = raw.iter().map(|q| p.place(*q, sh)).collect();
            let m = inside(&pts, w, h);
            if some(&m) < 0.002 {
                return Err("the polygon holds nothing of the picture: its places are pixels of the file, or shares of it from 0 to 1".into());
            }
            return Ok(done(m, "polygon", 0.9, Vec::new()));
        }
        let clear = p.rgba.iter().filter(|c| c[3] < 128).count() as f32 / (w * h) as f32;
        if (0.02..0.998).contains(&clear) {
            return Ok(done(p.rgba.iter().map(|c| c[3] >= 128).collect(), "alpha", 1., Vec::new()));
        }
        let within = match says.get("box").filter(|v| !v.is_null()) {
            None => None,
            Some(v) => {
                let a: Vec<f32> = v.as_array().into_iter().flatten().filter_map(|x| x.as_f64().map(|x| x as f32)).collect();
                let [x0, y0, x1, y1] = a[..] else { return Err("box is [left, top, right, bottom]".into()) };
                let sh = shares(&[[x0, y0], [x1, y1]]);
                let (a, b) = (p.place([x0, y0], sh), p.place([x1, y1], sh));
                if b[0] - a[0] < 4. || b[1] - a[1] < 4. || a[0] > w as f32 || a[1] > h as f32 {
                    return Err("box is [left, top, right, bottom] in the file's pixels, or in shares of it from 0 to 1".into());
                }
                Some([a[0], a[1], b[0], b[1]])
            }
        };
        let bones = skeleton(p, says);
        let first = by_colour(p, within);
        // A plain ground says all by itself; a painted scene does not, and then the body's lines do.
        if first.as_ref().is_ok_and(|f| f.1 >= 0.5) || (bones.is_empty() && within.is_none()) {
            return first.map(|(m, sure, notes)| done(m, if within.is_some() { "box and colour" } else { "colour" }, sure, notes));
        }
        let (bones, how) = match within {
            Some(b) if bones.is_empty() => {
                // What a box is drawn round stands in the middle of it.
                let (x, y) = ((b[0] + b[2]) / 2., b[3] - b[1]);
                (vec![([x, b[1] + y * 0.12], [x, b[1] + y * 0.8], (b[2] - b[0]) * 0.13, (b[2] - b[0]) * 0.2)], "box and colour")
            }
            _ => (bones, "landmarks and colour"),
        };
        let (m, sure, mut notes) = by_bones(p, within, &bones);
        if some(&m) < 0.004 {
            return first.map(|(m, sure, notes)| done(m, how, sure, notes));
        }
        if how == "box and colour" {
            notes.push("the subject was guessed from the middle of the box, before a ground as rich as it is: landmarks (head_top, chin, shoulder_l, shoulder_r, pelvis, wrist_l, ..) find it better".into());
        }
        Ok(done(m, how, sure.min(0.7), notes))
    }

    fn edges(&mut self) {
        let (w, h) = (self.w, self.h);
        let run = |n: usize, f: &dyn Fn(usize) -> usize| (0..n).filter(|i| self.mask[f(*i)]).count() as f32 / n as f32;
        self.runs = [run(h, &|y| y * w) > 0.02, run(w, &|x| x) > 0.02, run(h, &|y| y * w + w - 1) > 0.02, run(w, &|x| (h - 1) * w + x) > 0.02];
    }

    /// The box round the subject: left, top, right, bottom.
    pub fn bounds(&self) -> [usize; 4] {
        let mut b = [self.w, self.h, 0, 0];
        for (i, _) in self.mask.iter().enumerate().filter(|m| *m.1) {
            let (x, y) = (i % self.w, i / self.w);
            b = [b[0].min(x), b[1].min(y), b[2].max(x + 1), b[3].max(y + 1)];
        }
        b
    }
}

/// The pixels whose middles are in an outline.
fn inside(p: &[[f32; 2]], w: usize, h: usize) -> Vec<bool> {
    let mut out = vec![false; w * h];
    for y in 0..h {
        let at = y as f32 + 0.5;
        let mut x: Vec<f32> = (0..p.len()).filter_map(|i| {
            let (a, b) = (p[i], p[(i + 1) % p.len()]);
            ((a[1] > at) != (b[1] > at)).then(|| a[0] + (at - a[1]) / (b[1] - a[1]) * (b[0] - a[0]))
        }).collect();
        x.sort_by(f32::total_cmp);
        for s in x.as_chunks::<2>().0 {
            let (a, b) = ((s[0] - 0.5).ceil().max(0.) as usize, (s[1] - 0.5).floor().min(w as f32 - 1.));
            if b >= 0. { (a..=b as usize).for_each(|i| out[y * w + i] = true) }
        }
    }
    out
}

/// Colours in a few heaps: a middle, a spread and a share each.
struct Heaps(Vec<(Lab, Lab, f32)>);

impl Heaps {
    fn of(px: &[Lab], weight: &[f32], n: usize) -> Heaps {
        let whole: f32 = weight.iter().sum::<f32>().max(1e-6);
        let far = |a: &Lab, b: &Lab| (0..3).map(|k| (a[k] - b[k]).powi(2)).sum::<f32>();
        let mean: Lab = std::array::from_fn(|k| px.iter().zip(weight).map(|(p, w)| p[k] * w).sum::<f32>() / whole);
        // Spread out from the mean, each next the furthest from those there are; the same every time.
        let mut mid = vec![mean];
        let mut near: Vec<f32> = px.iter().map(|p| far(p, &mean)).collect();
        while mid.len() < n {
            let next = (0..px.len()).max_by(|a, b| (near[*a] * weight[*a]).total_cmp(&(near[*b] * weight[*b]))).unwrap_or(0);
            if px.is_empty() || near[next] * weight[next] < 1e-6 { break }
            mid.push(px[next]);
            near.iter_mut().zip(px).for_each(|(d, p)| *d = d.min(far(p, &px[next])));
        }
        let mut out = Vec::new();
        for _ in 0..6 {
            let mut sum = vec![([0f32; 3], [0f32; 3], 0f32); mid.len()];
            for (p, w) in px.iter().zip(weight).filter(|x| *x.1 > 0.01) {
                let i = (0..mid.len()).min_by(|a, b| far(p, &mid[*a]).total_cmp(&far(p, &mid[*b]))).unwrap_or(0);
                (0..3).for_each(|k| { sum[i].0[k] += p[k] * w; sum[i].1[k] += p[k] * p[k] * w });
                sum[i].2 += w;
            }
            out = sum.iter().filter(|s| s.2 > 0.).map(|s| {
                let m: Lab = s.0.map(|x| x / s.2);
                // Never so narrow that a heap knows only one colour.
                let v: Lab = std::array::from_fn(|k| (s.1[k] / s.2 - m[k] * m[k]).max(if k == 0 { 4e-4 } else { 1.2e-4 }));
                (m, v, s.2 / whole)
            }).collect();
            mid = out.iter().map(|o: &(Lab, Lab, f32)| o.0).collect();
        }
        Heaps(out)
    }

    /// How well a colour is known, as a log.
    fn known(&self, p: &Lab) -> f32 {
        self.0.iter().map(|(m, v, s)| {
            let d: f32 = (0..3).map(|k| (p[k] - m[k]).powi(2) / v[k] + v[k].ln()).sum();
            s.max(1e-4).ln() - d / 2.
        }).fold(-60., f32::max)
    }
}

/// Smoothed over what looks alike, never across an edge: forth and back along rows, then columns.
fn soften(v: &mut [f32], px: &[Lab], w: usize, h: usize, wide: f32, keen: f32) {
    let step = |a: &Lab, b: &Lab| (-(1. + keen * (0..3).map(|k| (a[k] - b[k]).abs() * if k == 0 { 1. } else { 2. }).sum::<f32>()) / wide).exp();
    v.par_chunks_mut(w).zip(px.par_chunks(w)).for_each(|(v, p)| {
        for x in 1..w { let a = step(&p[x], &p[x - 1]); v[x] += a * (v[x - 1] - v[x]) }
        for x in (1..w).rev() { let a = step(&p[x], &p[x - 1]); v[x - 1] += a * (v[x] - v[x - 1]) }
    });
    for y in 1..h {
        for x in 0..w { let a = step(&px[y * w + x], &px[(y - 1) * w + x]); v[y * w + x] += a * (v[(y - 1) * w + x] - v[y * w + x]) }
    }
    for y in (1..h).rev() {
        for x in 0..w { let a = step(&px[y * w + x], &px[(y - 1) * w + x]); v[(y - 1) * w + x] += a * (v[y * w + x] - v[(y - 1) * w + x]) }
    }
}

/// What the picture is behind the subject, by its edges: a colour that changes slowly over it, and
/// how far each pixel is from it, in the spreads the edges themselves have.
fn behind(px: &[Lab], w: usize, h: usize, edge: &[bool]) -> Vec<f32> {
    let term = |i: usize| { let (x, y) = ((i % w) as f32 / w as f32 * 2. - 1., (i / w) as f32 / h as f32 * 2. - 1.); [1., x, y, x * x, y * y, x * y] };
    let at: Vec<usize> = (0..px.len()).filter(|i| edge[*i]).collect();
    let mut keep = vec![1f32; at.len()];
    let mut fit = [[0f64; 6]; 3];
    let mut spread = 0.05;
    for _ in 0..5 {
        let mut a = [[0f64; 9]; 6];
        for (i, k) in at.iter().zip(&keep) {
            let t = term(*i);
            for r in 0..6 {
                for c in 0..6 { a[r][c] += (t[r] * t[c] * k) as f64 }
                for c in 0..3 { a[r][6 + c] += (t[r] * px[*i][c] * k) as f64 }
            }
        }
        (0..6).for_each(|r| a[r][r] += 1e-3 * at.len() as f64 * if r > 2 { 5. } else { 0.1 });
        for r in 0..6 {
            let d = a[r][r];
            (0..9).for_each(|c| a[r][c] /= d);
            for o in 0..6 {
                if o != r {
                    let f = a[o][r];
                    (0..9).for_each(|c| a[o][c] -= f * a[r][c]);
                }
            }
        }
        (0..3).for_each(|c| (0..6).for_each(|r| fit[c][r] = a[r][6 + c]));
        let off: Vec<f32> = at.iter().map(|i| far(&px[*i], &term(*i), &fit)).collect();
        let mut s = off.clone();
        s.sort_by(f32::total_cmp);
        spread = s.get(s.len() * 6 / 10).copied().unwrap_or(0.05).max(0.012);
        // What at the edges is not the ground (the subject's own feet) counts for little.
        keep = off.iter().map(|o| 1. / (1. + (o / spread / 2.).powi(4))).collect();
    }
    fn far(p: &Lab, t: &[f32; 6], fit: &[[f64; 6]; 3]) -> f32 {
        (0..3).map(|c| { let e: f64 = (0..6).map(|r| fit[c][r] * t[r] as f64).sum(); ((p[c] - e as f32) * if c == 0 { 1. } else { 1.8 }).powi(2) }).sum::<f32>().sqrt()
    }
    (0..px.len()).map(|i| far(&px[i], &term(i), &fit) / spread).collect()
}

/// The largest step in colour that has to be crossed on the way in from the edges, by the easiest
/// way, in the steps the ground itself has: a light spot behind the subject is ground, however
/// unlike the edges it is, for nothing parts it from them.
fn walled(px: &[Lab], w: usize, h: usize, edge: &[bool]) -> Vec<f32> {
    // Brush strokes smoothed over, edges left.
    let near = |i: usize| { let (x, y) = (i % w, i / w); [(x > 0).then(|| i - 1), (x + 1 < w).then(|| i + 1), (y > 0).then(|| i - w), (y + 1 < h).then(|| i + w)] };
    let mut soft = px.to_vec();
    for _ in 0..2 {
        soft = (0..w * h).into_par_iter().map(|i| {
            let (mut s, mut n) = (soft[i], 1.);
            near(i).into_iter().flatten().for_each(|j| { (0..3).for_each(|k| s[k] += soft[j][k]); n += 1. });
            s.map(|x| x / n)
        }).collect();
    }
    let step = |a: usize, b: usize| (0..3).map(|c| ((soft[a][c] - soft[b][c]) * if c == 0 { 1. } else { 1.8 }).powi(2)).sum::<f32>().sqrt();
    let mut own: Vec<f32> = (0..w * h).filter(|i| edge[*i]).flat_map(|i| near(i).into_iter().flatten().filter(|j| edge[*j]).map(move |j| (i, j))).map(|(i, j)| step(i, j)).collect();
    own.sort_by(f32::total_cmp);
    let usual = own.get(own.len() * 9 / 10).copied().unwrap_or(0.).max(0.004);
    let mut cost = vec![f32::MAX; w * h];
    let mut open = std::collections::BinaryHeap::new();
    // Steps as whole numbers, so that they can be put in order.
    let whole = |x: f32| std::cmp::Reverse((x * 1e6) as u32);
    (0..w * h).filter(|i| edge[*i]).for_each(|i| { cost[i] = 0.; open.push((whole(0.), i)) });
    while let Some((c, i)) = open.pop() {
        if c.0 > whole(cost[i]).0 { continue }
        for j in near(i).into_iter().flatten() {
            let to = cost[i].max(step(i, j));
            if to < cost[j] { cost[j] = to; open.push((whole(to), j)) }
        }
    }
    cost.iter_mut().for_each(|c| *c /= usual);
    cost
}

type Found = (Vec<bool>, f32, Vec<String>);

fn by_colour(p: &Plate, within: Option<[f32; 4]>) -> Result<Found, String> {
    // Small first: what is subject is a matter of heaps of pixels, not of each.
    let k = (p.w.max(p.h) as f32 / 288.).max(1.);
    let (w, h) = (((p.w as f32 / k) as usize).max(8), ((p.h as f32 / k) as usize).max(8));
    let small: Vec<Lab> = shrink(p.w, p.h, &p.rgba, [w, h]).iter().map(|c| lab([c[0], c[1], c[2]])).collect();
    let ring = (w.min(h) / 24).max(2);
    let out = |i: usize| within.is_some_and(|b| { let (x, y) = ((i % w) as f32 * k, (i / w) as f32 * k); x < b[0] - 1. || y < b[1] - 1. || x > b[2] || y > b[3] });
    // The ground is what is at the edges; under a standing figure the lowest edge is often its own.
    let edge: Vec<bool> = (0..w * h).map(|i| {
        let (x, y) = (i % w, i / w);
        out(i) || (within.is_none() && (y < ring || ((x < ring || x >= w - ring) && y < h * 9 / 10)))
    }).collect();
    let edge = if edge.iter().filter(|e| **e).count() < ring * 8 { (0..w * h).map(|i| { let (x, y) = (i % w, i / w); y < ring || x < ring || x >= w - ring }).collect() } else { edge };
    let away = behind(&small, w, h, &edge);
    // 0 where nothing parts it from the edges, 1 where something does.
    let shut: Vec<f32> = walled(&small, w, h, &edge).into_iter().map(|c| ((c - 1.4) / 1.6).clamp(0., 1.)).collect();
    let start = |i: usize| {
        let (x, y) = ((i % w) as f32 / w as f32 - 0.5, (i / w) as f32 / h as f32 - 0.5);
        let mid = if within.is_some() { 1. } else { (1.25 - 1.6 * x.abs().powf(1.5) - 0.5 * y.abs()).clamp(0.2, 1.) };
        ((away[i] - 2.5) / 2.5).clamp(0., 1.) * mid * (0.35 + 0.65 * shut[i])
    };
    let mut is: Vec<f32> = (0..w * h).map(|i| if edge[i] || out(i) { 0. } else { start(i) }).collect();
    let mut one = vec![0f32; w * h];
    for round in 0..5 {
        let fore = Heaps::of(&small, &is.iter().map(|x| if *x > 0.5 { *x } else { 0. }).collect::<Vec<_>>(), 6);
        // The edges are the ground for sure; what is held to be ground inside counts less at first.
        let back = Heaps::of(&small, &is.iter().zip(&edge).map(|(x, e)| if *e { 1. } else if *x < 0.5 { (1. - x) * (0.3 + 0.15 * round as f32) } else { 0. }).collect::<Vec<_>>(), 8);
        if fore.0.is_empty() {
            return Err("no subject stands out from the picture's edges: say landmarks={\"head_top\": [x, y], \"chin\":.., \"shoulder_l\":.., \"shoulder_r\":.., \"pelvis\":.., \"wrist_l\":..}, which it is then grown from, or box, polygon or mask".into());
        }
        one.par_iter_mut().enumerate().for_each(|(i, o)| {
            let by = (fore.known(&small[i]) - back.known(&small[i])).clamp(-7., 7.) * 0.7 + ((away[i] - 3.) * 0.6).clamp(-1.5, 1.5) - 3. * (1. - shut[i]);
            *o = if out(i) { -9. } else if edge[i] { by.min(0.) - 2.5 } else { by };
        });
        let mut q: Vec<f32> = one.iter().map(|u| (u / 2.).tanh()).collect();
        for _ in 0..5 {
            soften(&mut q, &small, w, h, 9., 22.);
            q.iter_mut().zip(&one).for_each(|(q, u)| *q = ((u + *q * 7.) / 2.).tanh());
        }
        is = q.iter().map(|q| q * 0.5 + 0.5).collect();
    }
    let mut mask: Vec<bool> = is.iter().map(|x| *x > 0.5).collect();
    keep_main(&mut mask, w, h);
    see_through(&mut mask, &small, w, h);
    let whole = mask.iter().filter(|m| **m).count();
    let share = whole as f32 / (w * h) as f32;
    if share < 0.004 {
        return Err("no subject stands out from the picture's edges: say landmarks={\"head_top\": [x, y], \"chin\":.., \"shoulder_l\":.., \"shoulder_r\":.., \"pelvis\":.., \"wrist_l\":..}, which it is then grown from, or box, polygon or mask".into());
    }
    Ok(refined(p, &mask, [w, h], k))
}

/// The edge of a subject found small at the picture's own size: moved to where the colours change.
fn refined(p: &Plate, mask: &[bool], [w, h]: [usize; 2], k: f32) -> Found {
    let share = mask.iter().filter(|m| **m).count() as f32 / (w * h) as f32;
    let (bw, bh) = (p.w, p.h);
    let big: Vec<Lab> = p.rgba.par_iter().map(|c| lab([c[0], c[1], c[2]])).collect();
    let hard: Vec<f32> = mask.iter().map(|m| if *m { 1. } else { -1. }).collect();
    let mut q: Vec<f32> = (0..bw * bh).into_par_iter().map(|i| {
        let (x, y) = (((i % bw) as f32 + 0.5) / k - 0.5, ((i / bw) as f32 + 0.5) / k - 0.5);
        let (x0, y0) = (x.floor().max(0.) as usize, y.floor().max(0.) as usize);
        let (x1, y1) = ((x0 + 1).min(w - 1), (y0 + 1).min(h - 1));
        let (x0, y0) = (x0.min(w - 1), y0.min(h - 1));
        let (fx, fy) = ((x - x0 as f32).clamp(0., 1.), (y - y0 as f32).clamp(0., 1.));
        (hard[y0 * w + x0] * (1. - fx) + hard[y0 * w + x1] * fx) * (1. - fy) + (hard[y1 * w + x0] * (1. - fx) + hard[y1 * w + x1] * fx) * fy
    }).collect();
    let prior = q.clone();
    for _ in 0..2 {
        soften(&mut q, &big, bw, bh, 2.5 * k, 18.);
        q.iter_mut().zip(&prior).for_each(|(q, p)| *q = (*q * 1.5 + p * 0.8).clamp(-1., 1.));
    }
    let mut mask: Vec<bool> = q.iter().map(|q| *q > 0.).collect();
    keep_main(&mut mask, bw, bh);
    // ---- how clear it was: the step in colour across its edge against how the ground varies.
    let mut steps: Vec<f32> = Vec::new();
    let off = (bw.max(bh) / 160).max(2);
    for y in (off..bh - off).step_by(2) {
        for x in off..bw - off {
            let i = y * bw + x;
            if mask[i] && !mask[i + 1] {
                let (a, b) = (big[i + 1 - off], big[i + off]);
                steps.push((0..3).map(|c| ((a[c] - b[c]) * if c == 0 { 1. } else { 1.8 }).powi(2)).sum::<f32>().sqrt());
            }
        }
    }
    steps.sort_by(f32::total_cmp);
    let weak = steps.get(steps.len() / 4).copied().unwrap_or(0.);
    let mut sure = (weak / 0.09).clamp(0.15, 1.);
    let mut notes = Vec::new();
    if share > 0.8 {
        sure = sure.min(0.3);
        notes.push("the subject was taken to be most of the picture: a polygon or a mask would say".into());
    }
    if sure < 0.5 {
        notes.push("the subject is much of the colour of what is behind it, so its outline is a guess: check it in the picture, and give polygon or mask if it is wrong".into());
    }
    (mask, sure, notes)
}

/// A line the subject lies about, in the picture's pixels: how far it reaches from it at least, and how
/// much further it is likely to.
type Bone = ([f32; 2], [f32; 2], f32, f32);

/// The lines of a body by the places the agent named on it: enough to know what is it and what is not.
fn skeleton(p: &Plate, says: &Value) -> Vec<Bone> {
    let named: Vec<(&str, [f32; 2])> = says.get("landmarks").and_then(Value::as_object).into_iter().flatten().filter_map(|(k, v)| Some((k.as_str(), *spots(&serde_json::json!([v]))?.first()?))).collect();
    let sh = shares(&named.iter().map(|n| n.1).collect::<Vec<_>>());
    let at = |n: &str| named.iter().find(|x| x.0 == n).map(|x| p.place(x.1, sh));
    let mid = |a: &str, b: &str| match (at(a), at(b)) { (Some(a), Some(b)) => Some([(a[0] + b[0]) / 2., (a[1] + b[1]) / 2.]), (a, b) => a.or(b) };
    let gap = |a: [f32; 2], b: [f32; 2]| (a[0] - b[0]).hypot(a[1] - b[1]);
    let chest = at("neck").or_else(|| mid("shoulder_l", "shoulder_r")).or_else(|| at("chin"));
    let hips = at("pelvis").or_else(|| mid("hip_l", "hip_r"));
    // How long a head is, by itself or by what else there is.
    let Some(head) = at("head_top").zip(at("chin")).map(|(a, b)| gap(a, b)).or_else(|| at("shoulder_l").zip(at("shoulder_r")).map(|(a, b)| gap(a, b) / 1.6)).or_else(|| chest.zip(hips).map(|(a, b)| gap(a, b) / 2.3)).filter(|h| *h > 4.) else { return Vec::new() };
    let mut out: Vec<Bone> = Vec::new();
    let mut put = |a: Option<[f32; 2]>, b: Option<[f32; 2]>, r: f32, soft: f32| if let Some((a, b)) = a.zip(b) {
        // Drawn in from its ends, which are on the outline.
        let k = (r * head / gap(a, b).max(1e-3)).min(0.45);
        let on = |t: f32| std::array::from_fn(|c| a[c] + (b[c] - a[c]) * t);
        out.push((on(k), on(1. - k), r * head, soft * head));
    };
    put(at("head_top"), at("chin").or(chest), 0.3, 0.1);
    put(chest, hips, 0.34, 0.13);
    put(at("shoulder_l"), at("shoulder_r"), 0.1, 0.12);
    for side in ["l", "r"] {
        let n = |s: &str| at(&format!("{s}_{side}"));
        let arm: Vec<_> = [n("shoulder"), n("elbow"), n("wrist")].into_iter().flatten().collect();
        arm.windows(2).for_each(|w| put(Some(w[0]), Some(w[1]), 0.09, 0.07));
        let leg: Vec<_> = [n("hip").or(hips), n("knee"), n("ankle").or(n("sole"))].into_iter().flatten().collect();
        leg.windows(2).for_each(|w| put(Some(w[0]), Some(w[1]), 0.13, 0.25));
    }
    // Legs nobody named go down from the hips, as far as legs go or the picture does.
    if let (Some(q), true) = (hips, ["knee_l", "knee_r", "ankle_l", "ankle_r", "sole_l", "sole_r"].iter().all(|n| at(n).is_none())) {
        put(Some(q), Some([q[0], (q[1] + head * 3.6).min(p.h as f32 + head * 0.3)]), 0.24, 0.35);
    }
    out
}

/// The outline that costs least: `lean` is how much each pixel wants to be subject (or, below 0, not),
/// `part` what it costs to part it from the next one across and the next one down. Found as a height
/// between 0 and 1 over the picture, whose best answer is the same as that of a cut (Chan and Esedoglu).
fn cheapest(lean: &[f32], part: &[[f32; 2]], w: usize, h: usize) -> Vec<f32> {
    let mut u: Vec<f32> = lean.iter().map(|x| if *x > 0. { 1. } else { 0. }).collect();
    let (mut on, mut pull) = (u.clone(), vec![[0f32; 2]; w * h]);
    const STEP: f32 = 0.35;
    for _ in 0..500 {
        pull.par_iter_mut().enumerate().with_min_len(4096).for_each(|(i, p)| {
            let (x, y) = (i % w, i / w);
            if x + 1 < w { p[0] = (p[0] + STEP * (on[i + 1] - on[i])).clamp(-part[i][0], part[i][0]) }
            if y + 1 < h { p[1] = (p[1] + STEP * (on[i + w] - on[i])).clamp(-part[i][1], part[i][1]) }
        });
        let next: Vec<f32> = (0..w * h).into_par_iter().with_min_len(4096).map(|i| {
            let (x, y) = (i % w, i / w);
            let from = if x > 0 { pull[i - 1][0] } else { 0. } + if y > 0 { pull[i - w][1] } else { 0. };
            (u[i] + STEP * (pull[i][0] + pull[i][1] - from + lean[i])).clamp(0., 1.)
        }).collect();
        on.iter_mut().zip(&next).zip(&u).for_each(|((o, n), u)| *o = 2. * n - u);
        u = next;
    }
    u
}

/// A subject before a scene of its own, rocks or a hall, whose edges say nothing of what is right behind
/// it: grown from the lines it lies about, by which colours are on them and which are far from them,
/// out to where the picture has an edge.
fn by_bones(p: &Plate, within: Option<[f32; 4]>, bones: &[Bone]) -> Found {
    let k = (p.w.max(p.h) as f32 / 256.).max(1.);
    let (w, h) = (((p.w as f32 / k) as usize).max(8), ((p.h as f32 / k) as usize).max(8));
    let small: Vec<Lab> = shrink(p.w, p.h, &p.rgba, [w, h]).iter().map(|c| lab([c[0], c[1], c[2]])).collect();
    // How far each pixel is outside of what the lines reach: 0 at the least, 1 where the outline is likely.
    let off: Vec<f32> = (0..w * h).into_par_iter().map(|i| {
        let q = [((i % w) as f32 + 0.5) * k, ((i / w) as f32 + 0.5) * k];
        bones.iter().map(|(a, b, r, soft)| {
            let (d, e) = ([b[0] - a[0], b[1] - a[1]], [q[0] - a[0], q[1] - a[1]]);
            let t = ((d[0] * e[0] + d[1] * e[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-6)).clamp(0., 1.);
            ((e[0] - d[0] * t).hypot(e[1] - d[1] * t) - r) / soft
        }).fold(f32::MAX, f32::min)
    }).collect();
    // What runs out of a picture runs out below, or where a line of it does: else its rim would be a free outline.
    let rim = |i: usize| { let (x, y) = (i % w, i / w); (y < 2 || x < 2 || x + 2 >= w) && off[i] > 0.3 };
    let out = |i: usize| off[i] > 9. || rim(i) || within.is_some_and(|b| { let (x, y) = ((i % w) as f32 * k, (i / w) as f32 * k); x < b[0] - 1. || y < b[1] - 1. || x > b[2] || y > b[3] });
    // Parting two that look alike costs much, and little where the colour steps.
    let step = |a: &Lab, b: &Lab| (0..3).map(|c| ((a[c] - b[c]) * if c == 0 { 1. } else { 2. }).powi(2)).sum::<f32>();
    let pairs = |i: usize| [(i % w + 1 < w).then(|| step(&small[i], &small[i + 1])), (i / w + 1 < h).then(|| step(&small[i], &small[i + w]))];
    let (sum, n) = (0..w * h).flat_map(pairs).flatten().fold((0f32, 0f32), |s, d| (s.0 + d, s.1 + 1.));
    let usual = (sum / n.max(1.)).max(1e-6);
    let part: Vec<[f32; 2]> = (0..w * h).map(|i| pairs(i).map(|d| d.map_or(0., |d| 0.12 + 3.5 * (-d / usual).exp()))).collect();
    let mut is: Vec<f32> = (0..w * h).map(|i| if out(i) || off[i] > 1. { 0. } else { 1. }).collect();
    for round in 0..5 {
        let fore = Heaps::of(&small, &is.iter().zip(&off).map(|(x, d)| if *d < 0. { 1. } else if *x > 0.5 { 0.5 } else { 0. }).collect::<Vec<_>>(), 7);
        // What is near and yet not it says most of what is behind it.
        let back = Heaps::of(&small, &is.iter().zip(&off).map(|(x, d)| if *x <= 0.5 { if *d < 6. { 1. } else { 0.4 } } else if *d > 1.8 { 0.5 } else { 0. }).collect::<Vec<_>>(), 9);
        let says: Vec<f32> = small.par_iter().map(|c| (fore.known(c) - back.known(c)).clamp(-5., 5.)).collect();
        // A white figure in white mist: its colour tells as much as it tells apart what is surely it from
        // what is likely not.
        let mean = |on: &dyn Fn(f32) -> bool| { let (s, n) = says.iter().zip(&off).filter(|x| on(*x.1)).fold((0f32, 0f32), |a, x| (a.0 + x.0, a.1 + 1.)); s / n.max(1.) };
        let tells = ((mean(&|d| d < 0.) - mean(&|d| (2. ..6.).contains(&d))) / 6.).clamp(0.1, 1.);
        let lean: Vec<f32> = (0..w * h).into_par_iter().map(|i| {
            if out(i) { return -20. }
            if off[i] < -0.15 { return 20. }
            let place = ((1. - off[i]) * if round < 2 { 1.6 } else { 1.1 }).clamp(-2.6, 1.6);
            says[i] * 0.6 * tells + place
        }).collect();
        is = cheapest(&lean, &part, w, h);
    }
    let mut mask: Vec<bool> = is.iter().map(|x| *x > 0.5).collect();
    keep_main(&mut mask, w, h);
    refined(p, &mask, [w, h], k)
}

/// Takes out of a subject what is seen through it, the inside of a halo or the crook of an arm: shut
/// in as it is, nothing but its colour says that it is the ground, and that of the ground right by it.
fn see_through(m: &mut [bool], px: &[Lab], w: usize, h: usize) {
    let (to, _) = far(m, w, h);
    // The ground's colour carried in over the subject, from no further than the way across a halo.
    let mut v: Vec<[f32; 4]> = (0..w * h).map(|i| if !m[i] && to[i] > 1.5 { [px[i][0], px[i][1], px[i][2], 1.] } else { [0.; 4] }).collect();
    let r = w.max(h) / 14;
    for _ in 0..2 {
        v = spread(&v, w, h, r);
    }
    let off = |i: usize| { let g = v[i]; (g[3] > 0.02).then(|| (0..3).map(|c| ((px[i][c] - g[c] / g[3]) * if c == 0 { 1. } else { 1.8 }).powi(2)).sum::<f32>().sqrt()) };
    let mut own: Vec<f32> = (0..w * h).filter(|i| !m[*i] && to[*i] > 1.5 && to[*i] < r as f32).filter_map(off).collect();
    if own.is_empty() { return }
    own.sort_by(f32::total_cmp);
    // One stroke of the brush may be further off than most of the ground is; a whole patch is not.
    let most = own[own.len() * 9 / 10].clamp(0.01, 0.035);
    let like: Vec<bool> = (0..w * h).map(|i| m[i] && off(i).is_some_and(|d| d < most * 2.)).collect();
    // Thin lines and specks are chance, a patch with a middle is not.
    let (deep, _) = far(&like.iter().map(|x| !x).collect::<Vec<_>>(), w, h);
    let (of, lumps) = pieces(&like, w, h, false);
    let all = m.iter().filter(|x| **x).count();
    let mut core = vec![(0usize, 0f32); lumps.len()];
    (0..w * h).filter(|i| like[*i]).for_each(|i| { let c = &mut core[of[i] as usize]; c.0 += usize::from(deep[i] > 2.5); c.1 += off(i).unwrap_or(0.) });
    (0..w * h).filter(|i| like[*i]).for_each(|i| { let l = of[i] as usize; let n = lumps[l].n; if core[l].0 * 3 > n && n * 250 > all && core[l].1 < most * 1.1 * n as f32 { m[i] = false } });
}

/// The mean over a square of 2r + 1 a side.
fn spread(v: &[[f32; 4]], w: usize, h: usize, r: usize) -> Vec<[f32; 4]> {
    let line = |v: &[[f32; 4]], n: usize| -> Vec<[f32; 4]> {
        v.par_chunks(n).flat_map_iter(|l| {
            let mut sum = vec![[0f64; 4]; n + 1];
            for x in 0..n { sum[x + 1] = std::array::from_fn(|c| sum[x][c] + l[x][c] as f64) }
            (0..n).map(move |x| { let (a, b) = (x.saturating_sub(r), (x + r + 1).min(n)); std::array::from_fn(|c| ((sum[b][c] - sum[a][c]) / (2 * r + 1) as f64) as f32) })
        }).collect()
    };
    let turn = |v: &[[f32; 4]], w: usize, h: usize| -> Vec<[f32; 4]> { (0..w * h).map(|i| v[(i % h) * w + i / h]).collect() };
    let across = turn(&line(v, w), w, h);
    turn(&line(&across, h), h, w)
}

/// Leaves the largest piece and those of a size with it or close by, and shuts pinholes; how many are left.
fn keep_main(m: &mut [bool], w: usize, h: usize) -> usize {
    let (of, sizes) = pieces(m, w, h, true);
    let Some((main, most)) = sizes.iter().enumerate().max_by_key(|s| (s.1.n, std::cmp::Reverse(s.0))).map(|(i, s)| (i, *s)) else { return 0 };
    let near = (most.b[2] - most.b[0]).max(most.b[3] - most.b[1]) / 12;
    let keep: Vec<bool> = sizes.iter().enumerate().map(|(i, s)| {
        let gap = (most.b[0].saturating_sub(s.b[2])).max(s.b[0].saturating_sub(most.b[2])).max(most.b[1].saturating_sub(s.b[3])).max(s.b[1].saturating_sub(most.b[3]));
        i == main || s.n * 12 > most.n && gap < near * 3 || s.n * 250 > most.n && gap <= near
    }).collect();
    m.iter_mut().zip(&of).for_each(|(m, o)| *m = *o != u32::MAX && keep[*o as usize]);
    let gone: Vec<bool> = m.iter().map(|x| !x).collect();
    let (of, holes) = pieces(&gone, w, h, false);
    m.iter_mut().zip(&of).for_each(|(m, o)| if *o != u32::MAX && holes[*o as usize].n * 1200 < most.n { *m = true });
    m.iter().filter(|x| **x).count()
}

/// A piece of a mask that hangs together: its pixels, its box, and where they are on average.
#[derive(Debug, Clone, Copy, Default)]
pub struct Lump {
    pub n: usize,
    pub b: [usize; 4],
    pub mid: [f32; 2],
}

/// The pieces of a mask, and which each pixel is of (`u32::MAX` none); `corners` joins across them.
pub fn pieces(m: &[bool], w: usize, h: usize, corners: bool) -> (Vec<u32>, Vec<Lump>) {
    let mut of = vec![u32::MAX; w * h];
    let mut out: Vec<Lump> = Vec::new();
    let mut open: Vec<usize> = Vec::new();
    for i in 0..w * h {
        if !m[i] || of[i] != u32::MAX { continue }
        let id = out.len() as u32;
        let mut l = Lump { n: 0, b: [w, h, 0, 0], mid: [0.; 2] };
        of[i] = id;
        open.push(i);
        while let Some(i) = open.pop() {
            let (x, y) = (i % w, i / w);
            l.n += 1;
            l.b = [l.b[0].min(x), l.b[1].min(y), l.b[2].max(x + 1), l.b[3].max(y + 1)];
            l.mid = [l.mid[0] + x as f32, l.mid[1] + y as f32];
            for (dx, dy) in [(1i32, 0i32), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, 1), (1, -1), (-1, -1)].into_iter().take(if corners { 8 } else { 4 }) {
                let (nx, ny) = (x as i32 + dx, y as i32 + dy);
                if nx < 0 || ny < 0 || nx >= w as i32 || ny >= h as i32 { continue }
                let j = ny as usize * w + nx as usize;
                if m[j] && of[j] == u32::MAX { of[j] = id; open.push(j) }
            }
        }
        l.mid = l.mid.map(|x| x / l.n as f32);
        out.push(l);
    }
    (of, out)
}

/// How far each pixel is from the nearest that is on, in pixels, and which that is.
pub fn far(m: &[bool], w: usize, h: usize) -> (Vec<f32>, Vec<u32>) {
    const NO: f32 = 1e12;
    // Down the columns, then along the rows (Felzenszwalb and Huttenlocher).
    let mut d = vec![NO; w * h];
    let mut at = vec![u32::MAX; w * h];
    for x in 0..w {
        let mut last: Option<usize> = None;
        for y in 0..h {
            if m[y * w + x] { last = Some(y) }
            if let Some(l) = last { (d[y * w + x], at[y * w + x]) = (((y - l) as f32).powi(2), (l * w + x) as u32) }
        }
        last = None;
        for y in (0..h).rev() {
            if m[y * w + x] { last = Some(y) }
            if let Some(l) = last { let e = ((l - y) as f32).powi(2); if e < d[y * w + x] { (d[y * w + x], at[y * w + x]) = (e, (l * w + x) as u32) } }
        }
    }
    d.par_chunks_mut(w).zip(at.par_chunks_mut(w)).for_each(|(d, at)| {
        let (f, of) = (d.to_vec(), at.to_vec());
        let mut v = vec![0usize; w];
        let mut z = vec![0f32; w + 1];
        let mut k = 0;
        z[0] = f32::MIN;
        z[1] = f32::MAX;
        for q in 1..w {
            loop {
                let p = v[k];
                let s = ((f[q] + (q * q) as f32) - (f[p] + (p * p) as f32)) / (2. * (q as f32 - p as f32));
                if s <= z[k] && k > 0 { k -= 1; continue }
                if s <= z[k] { v[0] = q; z[0] = f32::MIN; z[1] = f32::MAX; break }
                k += 1;
                v[k] = q;
                z[k] = s;
                z[k + 1] = f32::MAX;
                break;
            }
        }
        k = 0;
        for q in 0..w {
            while z[k + 1] < q as f32 { k += 1 }
            let p = v[k];
            d[q] = (q as f32 - p as f32).powi(2) + f[p];
            at[q] = of[p];
        }
    });
    d.iter_mut().for_each(|x| *x = if *x >= NO { f32::INFINITY } else { x.sqrt() });
    (d, at)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn painted(w: usize, h: usize, ground: impl Fn(f32, f32) -> [f32; 3], subject: impl Fn(f32, f32) -> Option<[f32; 3]>) -> Plate {
        // Ground and subject both brushed over, as a painting is.
        let brush = |x: usize, y: usize, s: f32| ((x as f32 * 0.31 + y as f32 * 0.17).sin() * (x as f32 * 0.07 - y as f32 * 0.23).cos()) * s;
        let rgba = (0..w * h).map(|i| {
            let (x, y) = (i % w, i / w);
            let (u, v) = (x as f32 / w as f32, y as f32 / h as f32);
            let c = subject(u, v).map(|c| c.map(|k| k + brush(x, y, 0.03))).unwrap_or_else(|| ground(u, v).map(|k| k + brush(y, x, 0.025)));
            let c = c.map(|k| (k.clamp(0., 1.) * 255.) as u8);
            [c[0], c[1], c[2], 255]
        }).collect();
        Plate { w, h, rgba, by: 1. }
    }

    fn overlap(a: &[bool], b: &[bool]) -> f32 {
        let (i, u) = a.iter().zip(b).fold((0, 0), |s, (a, b)| (s.0 + usize::from(*a && *b), s.1 + usize::from(*a || *b)));
        i as f32 / u.max(1) as f32
    }

    #[test]
    fn a_subject_is_found_on_a_painted_ground() {
        let (w, h) = (360, 480);
        let is = |u: f32, v: f32| {
            let head = (u - 0.5).powi(2) * 2. + (v - 0.18).powi(2) < 0.004;
            let body = v > 0.25 && v < 0.9 && (u - 0.5).abs() < 0.08 + (v - 0.25) * 0.15;
            // A ring round the head: its hole is ground.
            let ring = { let r = ((u - 0.5) * 0.75).hypot(v - 0.18); (0.09..0.115).contains(&r) };
            head || body || ring
        };
        let coat = |u: f32, v: f32| is(u, v).then_some(if v < 0.25 { [0.8, 0.62, 0.3] } else if (v * 14.).fract() < 0.3 { [0.75, 0.6, 0.25] } else { [0.42, 0.1, 0.12] });
        // A sky that darkens to its corners, and one that goes from warm to cool.
        type Ground = Box<dyn Fn(f32, f32) -> [f32; 3]>;
        let grounds: [Ground; 3] = [Box::new(|u, v| { let d = (u - 0.5).hypot(v - 0.4); [0.62 - d * 0.5, 0.64 - d * 0.5, 0.66 - d * 0.45] }), Box::new(|_, v| [0.35 + v * 0.3, 0.42 + v * 0.1, 0.55 - v * 0.2]), Box::new(|_, _| [0.93, 0.92, 0.9])];
        for (n, g) in grounds.iter().enumerate() {
            let p = painted(w, h, g, coat);
            let c = Cut::of(&p, &Value::Null, None).unwrap();
            let truth: Vec<bool> = (0..w * h).map(|i| is((i % w) as f32 / w as f32, (i / w) as f32 / h as f32)).collect();
            let o = overlap(&c.mask, &truth);
            assert!(o > 0.97, "ground {n}: {o} {:?}", c.sure);
            assert!(!c.mask[(0.18 * h as f32) as usize * w + (0.41 * w as f32) as usize], "the ring's hole is ground");
        }
    }

    /// Before rocks and bright mist of its own colour: named places are enough, a box is a fair guess.
    #[test]
    fn a_subject_in_a_scene_is_grown_from_what_is_named_on_it() {
        let (w, h) = (300, 480);
        let is = |u: f32, v: f32| {
            let head = ((u - 0.5) * 0.625 / 0.075).powi(2) + ((v - 0.16) / 0.095).powi(2) < 1.;
            let body = v > 0.24 && (u - 0.5).abs() < 0.17 - 0.12 * (v - 0.3).max(0.) * (0.75 - v).max(0.) * 8.;
            let arms = v > 0.27 && v < 0.72 && ((u - 0.5).abs() - 0.2 - (v - 0.27) * 0.25).abs() < 0.045;
            head || body || arms
        };
        // A coat with folds and a dark line about it, as a painter leaves one.
        let coat = |u: f32, v: f32| is(u, v).then(|| {
            let rim = !(is(u + 0.012, v) && is(u - 0.012, v) && is(u, v - 0.008));
            let fold = ((u * 40.).sin() * (v * 23.).cos()) * 0.09;
            if rim { [0.3, 0.28, 0.24] } else { [0.8 + fold, 0.79 + fold, 0.74 + fold] }
        });
        let ground = |u: f32, v: f32| {
            let rock = (u * 9. + (v * 7.).sin()).sin() * (v * 11. + (u * 5.).cos()).cos();
            if (u - 0.5).abs() > 0.3 && rock > 0. { [0.24 + rock * 0.12, 0.2 + rock * 0.1, 0.15] } else { [0.62 + rock * 0.1, 0.65 + rock * 0.1, 0.58 + rock * 0.09] }
        };
        let p = painted(w, h, ground, coat);
        let truth: Vec<bool> = (0..w * h).map(|i| is((i % w) as f32 / w as f32, (i / w) as f32 / h as f32)).collect();
        let named = serde_json::json!({"landmarks": {"head_top": [0.5, 0.065], "chin": [0.5, 0.255], "shoulder_l": [0.7, 0.29], "shoulder_r": [0.3, 0.29], "pelvis": [0.5, 0.62], "wrist_l": [0.81, 0.7], "wrist_r": [0.19, 0.7]}});
        let c = Cut::of(&p, &named, None).unwrap();
        let o = overlap(&c.mask, &truth);
        assert!(o > 0.85 && c.how == "landmarks and colour", "{o} by {}", c.how);
        let c = Cut::of(&p, &serde_json::json!({"box": [0.12, 0.05, 0.88, 1.]}), None).unwrap();
        let o = overlap(&c.mask, &truth);
        assert!(o > 0.6, "{o} by {} {:?}", c.how, c.notes);
    }

    #[test]
    fn what_the_agent_says_is_taken_and_what_is_wrong_is_said() {
        let p = painted(200, 200, |_, _| [0.5; 3], |_, _| None);
        let c = Cut::of(&p, &serde_json::json!({"polygon": [[0.25, 0.25], [0.75, 0.25], [0.75, 0.75], [0.25, 0.75]]}), None).unwrap();
        assert_eq!(c.bounds(), [50, 50, 150, 150]);
        let c = Cut::of(&p, &serde_json::json!({"polygon": [[20, 20], [40, 20], [40, 40]]}), None).unwrap();
        assert!(c.bounds()[2] <= 41);
        assert!(Cut::of(&p, &serde_json::json!({"polygon": [[1, 2]]}), None).is_err());
        assert!(Cut::of(&p, &serde_json::json!({"box": [900, 900, 901, 901]}), None).is_err());
        assert!(Cut::of(&p, &serde_json::json!({"box": "all"}), None).is_err());
    }

    #[test]
    fn how_far_a_pixel_is_from_a_mask() {
        let (w, h) = (31, 17);
        let m: Vec<bool> = (0..w * h).map(|i| i % 97 == 5 || i == 300).collect();
        let (d, at) = far(&m, w, h);
        for i in 0..w * h {
            let slow = (0..w * h).filter(|j| m[*j]).map(|j| ((i % w) as f32 - (j % w) as f32).hypot((i / w) as f32 - (j / w) as f32)).fold(f32::MAX, f32::min);
            assert!((d[i] - slow).abs() < 1e-3, "{i}: {} {slow}", d[i]);
            assert!(m[at[i] as usize]);
        }
        let (d, at) = far(&[false; 12], 4, 3);
        assert!(d.iter().all(|x| x.is_infinite()) && at.iter().all(|a| *a == u32::MAX));
    }
}
