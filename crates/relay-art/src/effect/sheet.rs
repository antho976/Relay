//! The frames of an effect: each a look straight through the smoke, lit from six sides at once, so
//! that a game can light it as it likes, and once by a lamp of our own for one that does not.

use super::Ask;
use crate::fluid::plume::Moved;
use crate::fluid::Cloud;
use crate::render::material::to_srgb;
use rayon::prelude::*;
use relay_mesh::math::V3;
use serde_json::{json, Value};

pub struct Made {
    /// The end of each picture's name, and its bytes.
    pub pictures: Vec<(&'static str, Vec<u8>)>,
    pub told: Value,
    pub preview: Vec<u8>,
    /// It moving, over a dark ground, when that was asked for.
    pub film: Option<(Vec<Vec<u8>>, [usize; 2])>,
}

/// One pixel of a frame, times how much of it is there.
#[derive(Clone, Copy, Default)]
struct Px {
    there: f32,
    /// What light from the right, the top, behind, the left, below and the front makes of it.
    six: [f32; 6],
    /// Its own light, by how hot it is: the hot colour's share and the cool one's.
    fire: [f32; 2],
}

impl Px {
    fn mix(self, b: Px, t: f32) -> Px {
        let m = |a: f32, b: f32| a + (b - a) * t;
        Px { there: m(self.there, b.there), six: std::array::from_fn(|k| m(self.six[k], b.six[k])), fire: std::array::from_fn(|k| m(self.fire[k], b.fire[k])) }
    }
}

struct Frame {
    px: Vec<Px>,
    /// How far what is seen moves until the next frame, in widths and heights of a frame, and how much of it there is.
    way: Vec<[f32; 3]>,
}

/// The part of the smoke's own space a frame shows: from left and bottom, how wide and high.
#[derive(Clone, Copy)]
struct Window {
    lo: [f32; 2],
    size: [f32; 2],
}

pub fn draw(ask: &Ask) -> Result<Made, String> {
    // A frame's shape goes by the kind; how large it is by how many the sheet holds. A sheet is full:
    // rows and columns are powers of two, as its sides are, so a frame is a whole number of pixels.
    let (window, [kw, kh]) = window(ask);
    let n = (ask.frames as usize).next_power_of_two();
    let cols = ask.cols.map_or_else(|| { let c = ((n * kh) as f32 / kw as f32).sqrt().ceil() as usize; c.next_power_of_two().min(n) }, |c| c as usize).min(n);
    let rows = n / cols;
    let one = ask.size as usize / (cols * kw).max(rows * kh);
    let size = [one * kw, one * kh];
    if size[0] < 16 || size[1] < 16 {
        return Err(format!("{n} frames on a sheet of {} are {} by {} pixels each: fewer frames, or a larger size", ask.size, size[0], size[1]));
    }
    let sheet = [cols * size[0], rows * size[1]];
    let plume = ask.plume(size[1].max(size[0]));
    // One that goes round begins when it has settled, and its last frames give way to those before its first.
    let over = if ask.looped { (n * 3 / 8).clamp(1, n) } else { 0 };
    let first = if ask.looped { plume.full } else { 1 };
    let steps: Vec<usize> = (0..n + over).map(|i| first + (i as f32 * ask.pace).round() as usize).collect();
    if n > 1 && steps.windows(2).any(|w| w[0] == w[1]) {
        return Err("effect `speed` is so low that frames repeat: 0.6 or more, or fewer frames".into());
    }
    let mut frames: Vec<Frame> = Vec::with_capacity(n + over);
    plume.blow(&steps, &[], |i, cloud, moved| {
        // One that is over is gone by its last frame.
        let on = if ask.looped || n < 8 { 1. } else { let t = (1. - i as f32 / (n - 1) as f32) / 0.4; if t < 1. { t * t * (3. - 2. * t) } else { 1. } };
        let px = look(&cloud, ask, on, window, size);
        let way = if ask.vectors { ways(moved, window, size, ask.pace) } else { Vec::new() };
        frames.push(Frame { px, way });
    });
    for i in 0..over {
        // Even in light all the way: the one goes as the other comes.
        let t = (i as f32 + 1.) / (over as f32 + 1.);
        let late = std::mem::replace(&mut frames[n + i], Frame { px: Vec::new(), way: Vec::new() });
        let f = &mut frames[i];
        f.px.par_iter_mut().zip(late.px).for_each(|(a, b)| *a = b.mix(*a, t));
        f.way.iter_mut().zip(late.way).for_each(|(a, b)| *a = std::array::from_fn(|k| b[k] * (1. - t) + a[k] * t));
    }
    frames.truncate(n);

    let at = |i: usize| -> (usize, usize, usize) { let (x, y) = (i % sheet[0], i / sheet[0]); (y / size[1] * cols + x / size[0], x % size[0], y % size[1]) };
    let each = |f: &(dyn Fn(usize, usize) -> [f32; 4] + Sync)| -> Vec<u8> {
        let empty = f(usize::MAX, 0);
        let data: Vec<u8> = (0..sheet[0] * sheet[1]).into_par_iter().flat_map_iter(|i| { let (k, x, y) = at(i); (if k < n { f(k, y * size[0] + x) } else { empty }).map(|x| (x.clamp(0., 1.) * 255. + 0.5) as u8) }).collect();
        png(&data, sheet)
    };
    let lit = |p: &Px| -> [f32; 4] { shown(p, ask) };
    // Colours run on past the edge of what is there, or a game's filter would draw a dark rim round it.
    let color = each(&|k, i| if k == usize::MAX { [0.; 4] } else {
        let c = lit(&frames[k].px[i]);
        [to_srgb(c[0].min(1.)), to_srgb(c[1].min(1.)), to_srgb(c[2].min(1.)), c[3]]
    });
    let mut pictures = vec![("", color)];
    if ask.sixway {
        let six = |a: usize, last: &(dyn Fn(&Px) -> f32 + Sync)| each(&|k, i| if k == usize::MAX { [0.; 4] } else {
            let p = &frames[k].px[i];
            let t = 1. / p.there.max(1e-3);
            [p.six[a] * t, p.six[a + 1] * t, p.six[a + 2] * t, last(p)]
        });
        pictures.push(("_6P", six(0, &|p| p.there)));
        pictures.push(("_6N", six(3, &|p| (p.fire[0] + p.fire[1]).min(1.))));
    }
    let most = frames.iter().flat_map(|f| &f.way).filter(|w| w[2] > 0.02).map(|w| w[0].abs().max(w[1].abs())).fold(1e-5, f32::max);
    if ask.vectors {
        pictures.push(("_MV", each(&|k, i| if k == usize::MAX { [0.5, 0.5, 0., 1.] } else {
            let w = frames[k].way[i];
            [0.5 + w[0] / most * 0.5, 0.5 + w[1] / most * 0.5, 0., 1.]
        })));
    }
    if ask.normal {
        // The way its light comes from most: what a flat shaded card can be lit by.
        pictures.push(("_N", each(&|k, i| if k == usize::MAX { [0.5, 0.5, 1., 1.] } else {
            let p = &frames[k].px[i];
            let t = 1. / p.there.max(1e-3);
            let v = [(p.six[0] - p.six[3]) * t * 1.6, (p.six[1] - p.six[4]) * t * 1.6];
            let z = (1. - v[0] * v[0] - v[1] * v[1]).max(0.05).sqrt();
            let l = (v[0] * v[0] + v[1] * v[1] + z * z).sqrt();
            [v[0] / l * 0.5 + 0.5, v[1] / l * 0.5 + 0.5, z / l * 0.5 + 0.5, 1.]
        })));
    }

    let mut find: Vec<String> = Vec::new();
    if n != ask.frames as usize {
        find.push(format!("{n} frames, not {}: the sheet is full, {cols} by {rows}", ask.frames));
    }
    // Where it starts to go: much of it there would be seen to end.
    let near = (size[0] as f32 * BORDER * 1.2) as usize;
    let edge = frames.iter().map(|f| (0..size[1]).flat_map(|y| [y * size[0] + near, (y + 1) * size[0] - 1 - near]).map(|i| f.px[i].there).fold(0., f32::max)).fold(0., f32::max);
    if edge > 0.75 {
        find.push(format!("it goes out at the side of its frame ({:.0}% there): less wind, or another seed", edge * 100.));
    }
    let covers = frames.iter().flat_map(|f| &f.px).map(|p| p.there).sum::<f32>() / (n * size[0] * size[1]) as f32;
    let there = frames.iter().map(|f| f.px.iter().map(|p| p.there).fold(0., f32::max)).fold(0., f32::max);
    if there < 0.25 {
        find.push(format!("it is hardly there (at most {:.0}%): thick={:.1}", there * 100., ask.thick * 2.5));
    }
    let r = |x: f32, by: f32| (x as f64 * by as f64).round() / by as f64;
    let mut told = json!({
        "cols": cols, "rows": rows, "frames": n, "fps": ask.fps, "loop": ask.looped, "size": sheet, "cell": size, "seconds": r(n as f32 / ask.fps, 100.), "covers": r(covers * 100., 10.),
        // Where a card's middle goes for the source to stand at a place.
        "source": [r(-window.lo[0] / window.size[0], 1e3), r(1. + window.lo[1] / window.size[1], 1e3)], "findings": find,
    });
    if ask.vectors {
        told["motion_scale"] = json!(r(most, 1e5));
    }
    told["unreal"] = json!({"SubImages": [cols, rows], "Lighting": if ask.glow > 0. { "translucent; add the colour as emissive" } else { "translucent" }, "sRGB": {"color": true, "others": false}});
    if ask.vectors {
        told["unreal"]["MotionVectorScale"] = json!(r(most, 1e5));
    }
    told["godot"] = json!({"particles_anim_h_frames": cols, "particles_anim_v_frames": rows, "particles_anim_loop": ask.looped, "anim_speed": 1, "lifetime": r(n as f32 / ask.fps, 1e3)});

    // Over a dark ground a little lighter above, a loop three times round.
    let film = ask.video.then(|| {
        let (w, h) = (size[0] / 2 * 2, size[1] / 2 * 2);
        let one: Vec<Vec<u8>> = frames.par_iter().map(|f| (0..w * h).flat_map(|i| {
            let c = lit(&f.px[i / w * size[0] + i % w]);
            let back = 0.012 + 0.03 * (1. - (i / w) as f32 / h as f32);
            [0, 1, 2].map(|j| (to_srgb((c[j].min(1.) * c[3] + back * (1. - c[3])).clamp(0., 1.)) * 255. + 0.5) as u8)
        }).collect()).collect();
        let times = if ask.looped { 3 } else { 1 };
        ((0..times).flat_map(|_| one.iter().cloned()).collect(), [w, h])
    });

    // Eight of them on a dark and a light ground, to be looked at.
    let some = 8.min(n);
    let per = (768 / 4).min(size[0].max(size[1]));
    let (pw, ph) = (per * size[0] / size[0].max(size[1]), per * size[1] / size[0].max(size[1]));
    let across = if some > 4 { 4 } else { some };
    let down = some.div_ceil(across);
    let wide = [across * pw, down * ph];
    let data: Vec<u8> = (0..wide[0] * wide[1]).into_par_iter().flat_map_iter(|i| {
        let (x, y) = (i % wide[0], i / wide[0]);
        let k = (y / ph * across + x / pw).min(some - 1) * n / some;
        let (sx, sy) = (x % pw * size[0] / pw, y % ph * size[1] / ph);
        let (nx, ny) = (size[0] / pw, size[1] / ph);
        let mut c = [0f32; 4];
        for (dx, dy) in (0..nx * ny).map(|j| (j % nx, j / nx)) {
            let q = lit(&frames[k].px[(sy + dy) * size[0] + sx + dx]);
            (0..3).for_each(|j| c[j] += q[j].min(1.) * q[3]);
            c[3] += q[3];
        }
        let g = 1. / (nx * ny) as f32;
        let back = 0.012 + 0.09 * (1. - y as f32 / wide[1] as f32);
        [0, 1, 2].map(|j| (to_srgb((c[j] * g + back * (1. - c[3] * g)).clamp(0., 1.)) * 255. + 0.5) as u8).into_iter().chain([255])
    }).collect();
    Ok(Made { pictures, told, preview: png(&data, wide), film })
}

/// For a game's own shader, square pictures `one` wide at those steps of the air, `cols` beside each other: how much light
/// from the eye gets to it, its own light hot and warm (the root of twice each), and how much of it is there; and the same
/// half as large: how much light gets to it from the right, from above, from the left and from behind, so that it has a
/// shaded side wherever the game's sun stands. And a quarter as large: how far what is seen goes until the next picture, to
/// the right and up, `goes` of a picture at the most, how bright it burns round there, and how much of it there is. `on`: how
/// much of it is left in a picture.
pub(crate) fn numbers(ask: &Ask, steps: &[usize], cols: usize, one: usize, goes: f32, on: impl Fn(usize) -> f32) -> [Vec<u8>; 3] {
    let (win, _) = window(ask);
    let side = cols * one;
    let mut out = vec![0u8; side * steps.len().div_ceil(cols) * one * 4];
    let mut sides = vec![0u8; out.len() / 4];
    let mut to = vec![0u8; out.len() / 16];
    let byte = |x: f32| (x.clamp(0., 1.) * 255. + 0.5) as u8;
    // A game shows it larger than it is: places finer than two of its pixels are not seen.
    ask.plume((one * 2).div_ceil(3)).blow(steps, &[], |i, cloud, moved| {
        let px = look(&cloud, ask, on(i), win, [one; 2]);
        for (j, p) in px.iter().enumerate() {
            let light = if p.there < 1e-3 { 0.6 } else { p.six[5] / p.there };
            let at = ((i / cols * one + j / one) * side + i % cols * one + j % one) * 4;
            out[at..at + 4].copy_from_slice(&[light, (p.fire[0] * 2.).sqrt(), (p.fire[1] * 2.).sqrt(), p.there].map(byte));
        }
        let half = one / 2;
        for j in 0..half * half {
            let four = [0, 1, one, one + 1].map(|k| &px[j / half * 2 * one + j % half * 2 + k]);
            let there: f32 = four.iter().map(|p| p.there).sum();
            let at = ((i / cols * half + j / half) * side / 2 + i % cols * half + j % half) * 4;
            sides[at..at + 4].copy_from_slice(&[0, 1, 3, 2].map(|k| byte(if there < 1e-3 { 0.5 } else { four.iter().map(|p| p.six[k]).sum::<f32>() / there })));
        }
        let low = one / 4;
        let way = ways(moved, win, [one / 2; 2], (steps.get(i + 1).map_or(1, |n| n - steps[i])) as f32);
        for j in 0..low * low {
            let (x, y) = (j % low, j / low);
            // In its first moment a few points of it go far ahead of what is seen, and would draw it out into a ghost.
            let w = way[y * 2 * half + x * 2];
            let slows = (0.9 * goes / w[0].hypot(w[1]).max(1e-6)).min(1.);
            let w = [w[0] * slows, w[1] * slows];
            let (mut fire, mut there) = (0., 0.);
            for k in 0..16 { let p = &px[(y * 4 + k / 4) * one + x * 4 + k % 4]; fire += (p.fire[0] + p.fire[1]) / 16.; there += p.there / 16. }
            let at = ((i / cols * low + y) * side / 4 + i % cols * low + x) * 4;
            to[at..at + 4].copy_from_slice(&[0.5 + 0.5 * w[0] / goes, 0.5 - 0.5 * w[1] / goes, (fire * 2.).sqrt(), there].map(byte));
        }
    });
    [out, sides, to]
}

/// How wide a square picture of a kind is, how high, and how far it goes under its source, in the air's own measure.
pub(crate) fn card(ask: &Ask) -> [f32; 3] {
    let (win, _) = window(ask);
    [win.size[0], win.size[1], -win.lo[1]]
}

/// All that a kind is seen in, and the shape of its frames: one wide to so many high, or the other way.
fn window(ask: &Ask) -> (Window, [usize; 2]) {
    let [side, up, down] = super::usual(&ask.kind).fills;
    // Wind leans it one way: the frame is as much wider, and its source as much to the other side.
    let lean = ask.wind.abs() * up * 0.45;
    let (w, h) = (side * 2. + lean, up + down);
    let shape = if h > w * 1.45 { [1, 2] } else if w > h * 1.45 { [2, 1] } else { [1, 1] };
    let k = shape[0] as f32 / shape[1] as f32;
    let (w, h) = (w.max(h * k), h.max(w / k));
    (Window { lo: [-w / 2. + lean / 2. * ask.wind.signum(), -down], size: [w, h] }, shape)
}

/// A pixel as it looks by our own lamp: from above and the left, with some light all round.
fn shown(p: &Px, ask: &Ask) -> [f32; 4] {
    if p.there < 1e-4 && p.fire[0] + p.fire[1] < 1e-4 {
        return [ask.color[0] * 0.5, ask.color[1] * 0.5, ask.color[2] * 0.5, 0.];
    }
    let t = 1. / p.there.max(1e-3);
    let [r, up, back, l, down, front] = p.six.map(|s| s * t);
    let light = l * 0.55 + up * 0.75 + front * 0.22 + r * 0.12 + down * 0.08 + back * 0.12;
    let fire: V3 = std::array::from_fn(|k| (p.fire[0] * ask.fire[0][k] + p.fire[1] * ask.fire[1][k]) * ask.glow);
    let glow = fire[0].max(fire[1]).max(fire[2]);
    // What gives light covers as much as it is bright.
    let there = p.there.max(1. - (-glow * 1.2).exp()).clamp(0., 1.);
    let c: V3 = std::array::from_fn(|k| (ask.color[k] * light * p.there + fire[k]) / there.max(1e-3));
    // Very bright goes to white by way of yellow, and is not cut.
    let c = if glow > 1e-3 { c.map(|x| 1. - (-x * 1.15).exp()) } else { c };
    [c[0], c[1], c[2], there]
}

/// The share of a frame, at its sides and its top, over which what is in it goes.
const BORDER: f32 = 0.09;

/// Straight through the smoke from the front, light worked out on the smoke's own places.
fn look(c: &Cloud, ask: &Ask, on: f32, win: Window, size: [usize; 2]) -> Vec<Px> {
    let n = c.n;
    let slab = n[0] * n[1];
    // How much of the light a place stops, when all of a source's width stops most of it.
    let much = ask.thick * on * 26. * c.step;
    let own: Vec<f32> = c.thick.par_iter().map(|t| t * much).collect();
    // How much stands between each place and each of the six sides.
    let sum = |axis: usize, back: bool| -> Vec<f32> {
        let step = [1, n[0], slab][axis];
        let mut o = vec![0f32; own.len()];
        let line = |o: &mut [f32], start: usize| {
            let mut s = 0.;
            for i in 0..n[axis] {
                let k = start + if back { n[axis] - 1 - i } else { i } * step;
                o[k] = s + own[k] * 0.5;
                s += own[k];
            }
        };
        if axis < 2 {
            o.par_chunks_mut(slab).enumerate().for_each(|(z, layer)| {
                let own = &own[z * slab..(z + 1) * slab];
                let others = if axis == 0 { n[1] } else { n[0] };
                for j in 0..others {
                    let start = if axis == 0 { j * n[0] } else { j };
                    let mut s = 0.;
                    for i in 0..n[axis] {
                        let k = start + if back { n[axis] - 1 - i } else { i } * step;
                        layer[k] = s + own[k] * 0.5;
                        s += own[k];
                    }
                }
            });
        } else {
            for start in 0..slab {
                line(&mut o, start);
            }
        }
        o
    };
    let sides: Vec<Vec<f32>> = [(0, true), (2, true), (1, true), (0, false), (2, false), (1, false)].into_par_iter().map(|(a, b)| sum(a, b)).collect();
    // Light that was thrown about gets further than light that was not: a few goes at it, each softer.
    let gets = |t: f32| 0.55 * (-t).exp() + 0.27 * (-t * 0.42).exp() + 0.18 * (-t * 0.15).exp();
    // All a place gives, times how much is there, so that what lies between places is right at its edge too:
    // how much, its heat's two colours, and its light from the six sides.
    let burns = !c.heat.is_empty();
    let place: Vec<[f32; 9]> = own.par_iter().enumerate().with_min_len(4096).map(|(i, d)| {
        if *d < 1e-5 {
            return [0.; 9];
        }
        let mut o = [*d, 0., 0., 0., 0., 0., 0., 0., 0.];
        if burns {
            // Fire is thin: it gives by how much of it there is, and hides little.
            let h = c.heat[i];
            let hot = ((h - 0.45) / 0.5).clamp(0., 1.);
            let warm = ((h - 0.10) / 0.4).clamp(0., 1.);
            (o[1], o[2]) = (d * hot * hot * 1.6, d * warm * warm * (1. - hot * 0.5));
        }
        o[3..].iter_mut().zip(&sides).for_each(|(o, s)| *o = d * gets(s[i]));
        o
    }).collect();
    let scale = [win.size[0] / size[0] as f32, win.size[1] / size[1] as f32];
    // It is gone before the sides and the top of its frame: what a side cuts is a straight edge in the game.
    let gone = |t: f32| { let t = (t / BORDER).clamp(0., 1.); t * t * (3. - 2. * t) };
    // A pixel that is as wide as a place or so is looked through once.
    let fine = if scale[1] < c.step * 1.4 { 1 } else { 2usize };
    (0..size[0] * size[1]).into_par_iter().with_min_len(256).map(|i| {
        let (x, y) = (i % size[0], i / size[0]);
        let mut out = Px::default();
        let part = {
            let (u, v) = ((x as f32 + 0.5) / size[0] as f32, (y as f32 + 0.5) / size[1] as f32);
            gone(u.min(1. - u)) * gone(v) / (fine * fine) as f32
        };
        for k in 0..fine * fine {
            let f = [(k % fine) as f32 + 0.5, (k / fine) as f32 + 0.5].map(|f| f / fine as f32);
            let p = [win.lo[0] + (x as f32 + f[0]) * scale[0], win.lo[1] + (size[1] as f32 - y as f32 - f[1]) * scale[1]];
            let q = [(p[0] - c.lo[0]) / c.step - 0.5, (p[1] - c.lo[2]) / c.step - 0.5];
            if q[0] < 0. || q[1] < 0. || q[0] >= n[0] as f32 - 1. || q[1] >= n[2] as f32 - 1. {
                continue;
            }
            let (a, b) = (q[0] as usize, q[1] as usize);
            let (fx, fz) = (q[0] - a as f32, q[1] - b as f32);
            let w = [(1. - fx) * (1. - fz), fx * (1. - fz), (1. - fx) * fz, fx * fz];
            let mut left = 1f32;
            for y in 0..n[1] {
                let at = a + n[0] * y + slab * b;
                let four = [&place[at], &place[at + 1], &place[at + slab], &place[at + slab + 1]];
                let d = (0..4).map(|j| four[j][0] * w[j]).sum::<f32>();
                if d < 1e-5 {
                    continue;
                }
                let read: [f32; 9] = std::array::from_fn(|k| four[0][k] * w[0] + four[1][k] * w[1] + four[2][k] * w[2] + four[3][k] * w[3]);
                let go = (-d).exp();
                let some = left * (1. - go) * part;
                out.there += some;
                (0..6).for_each(|k| out.six[k] += some / d * read[3 + k]);
                let give = left * 0.35 * part;
                out.fire[0] += give * read[1];
                out.fire[1] += give * read[2];
                left *= go;
                if left < 1e-3 {
                    break;
                }
            }
        }
        out
    }).collect()
}

/// How far the smoke at each pixel goes until the next frame.
fn ways(m: &Moved, win: Window, size: [usize; 2], pace: f32) -> Vec<[f32; 3]> {
    // On half the pixels each way, then read between them: it is a smooth thing.
    let [w, h] = size.map(|s| (s / 2).max(1));
    const ONE: f32 = 65536.;
    let sums = m.sums(w * h, |p, went, much| {
        let q = [(p[0] - win.lo[0]) / win.size[0] * w as f32, (1. - (p[2] - win.lo[1]) / win.size[1]) * h as f32];
        if q[0] < 0. || q[1] < 0. || q[0] >= w as f32 || q[1] >= h as f32 {
            return None;
        }
        let v = [went[0] * pace / win.size[0], -went[2] * pace / win.size[1]];
        Some((q[1] as usize * w + q[0] as usize, [(v[0] * much * ONE) as i64, (v[1] * much * ONE) as i64, (much * 256.) as i64]))
    });
    let mut v: Vec<[f32; 3]> = sums.into_iter().map(|s| [s[0] as f32 / ONE, s[1] as f32 / ONE, s[2] as f32 / 256.]).collect();
    // Spread a little, and on past the edge, where a game looks up the frame before.
    for r in [1usize, 1, 2, 4] {
        let old = v.clone();
        v.par_iter_mut().enumerate().for_each(|(i, o)| {
            let (x, y) = (i % w, i / w);
            let keep = if r > 1 { 0.04 } else { 1. };
            let mut s = [0f32; 3];
            for (dx, dy) in (0..9).map(|k| (k % 3, k / 3)) {
                let (qx, qy) = ((x + dx * r).wrapping_sub(r), (y + dy * r).wrapping_sub(r));
                if qx < w && qy < h {
                    let c = old[qy * w + qx];
                    let k = if dx == 1 && dy == 1 { 1. } else { 0.5 * keep };
                    (0..3).for_each(|j| s[j] += c[j] * k);
                }
            }
            *o = s;
        });
    }
    let all = v.iter().map(|s| s[2]).fold(0., f32::max);
    (0..size[0] * size[1]).map(|i| {
        let s = v[(i / size[0] / 2).min(h - 1) * w + (i % size[0] / 2).min(w - 1)];
        if s[2] <= 1e-4 { [0.; 3] } else { [s[0] / s[2], s[1] / s[2], s[2] / all.max(1e-6)] }
    }).collect()
}

fn png(data: &[u8], size: [usize; 2]) -> Vec<u8> {
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, size[0] as u32, size[1] as u32);
    e.set_color(png::ColorType::Rgba);
    e.set_depth(png::BitDepth::Eight);
    e.set_compression(png::Compression::Balanced);
    e.write_header().and_then(|mut w| w.write_image_data(data)).expect("a picture written to memory");
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_game_is_told_how_smoke_is_lit_from_each_side() {
        let ask = Ask::read(&serde_json::json!({"kind": "smoke"})).unwrap();
        let [film, sides, _] = numbers(&ask, &[20, 90], 2, 48, 0.16, |_| 1.);
        assert_eq!((film.len(), sides.len()), (96 * 48 * 4, 48 * 24 * 4));
        // Of the second picture, where there is smoke: how much light gets there from a side, by its left and its right half.
        let half = |k: usize, right: bool| {
            let some: Vec<f32> = (0..24 * 24).filter(|i| (i % 24 >= 12) == right).filter_map(|i| {
                let there = film[((i / 24 * 2) * 96 + 48 + i % 24 * 2) * 4 + 3];
                (there > 40).then(|| sides[((i / 24) * 48 + 24 + i % 24) * 4 + k] as f32)
            }).collect();
            some.iter().sum::<f32>() / some.len().max(1) as f32
        };
        assert!(half(0, true) > half(0, false) + 10. && half(2, false) > half(2, true) + 10., "{:?}", [0, 1, 2, 3].map(|k| [half(k, false), half(k, true)]));
    }
}
