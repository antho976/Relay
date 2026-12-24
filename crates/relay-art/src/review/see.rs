//! Seeing a body fast: which triangle is at each pixel, how far off, and a plain studio picture of
//! it with its materials, a shadow and its creases darkened. Tens of milliseconds, the same bytes on
//! any number of threads; `render/` makes the fine pictures.

use super::body::{Body, Stand};
use crate::render::eye::{Eye, View};
use crate::render::material::{to_srgb, Holes, Material};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

pub const NONE: u32 = u32::MAX;
/// Rows drawn by one thread at a time.
const BAND: usize = 32;

/// What is at each pixel.
pub struct Seen {
    pub w: usize,
    pub h: usize,
    /// The nearest triangle, or [`NONE`].
    pub tri: Vec<u32>,
    /// How far off it is, along where the camera looks.
    pub z: Vec<f32>,
}

/// The place, 0 to 1 across the picture, and how far off.
#[derive(Clone, Copy)]
struct At {
    x: f32,
    y: f32,
    /// Larger is nearer, and even across a triangle on the picture.
    near: f32,
}

/// A camera, or a part of what one sees.
#[derive(Debug, Clone)]
pub struct Cam {
    pub eye: Eye,
    /// How far the middle of this picture is from the lens's own, in halves of it.
    off: [f32; 2],
}

impl From<Eye> for Cam {
    fn from(eye: Eye) -> Cam {
        Cam { eye, off: [0.; 2] }
    }
}

impl Cam {
    /// The part of its picture in a box said in shares: left, top, right, bottom.
    pub fn crop(&self, b: [f32; 4]) -> Cam {
        let (mx, my) = (b[0] + b[2] - 1., 1. - b[1] - b[3]);
        let (hx, hy) = ((b[2] - b[0]).max(1e-6), (b[3] - b[1]).max(1e-6));
        let half = [self.eye.half[0] * hx, self.eye.half[1] * hy];
        Cam { off: [(self.off[0] + mx) / hx, (self.off[1] + my) / hy], eye: Eye { half, ..self.eye.clone() } }
    }

    /// Where a point is in the picture, 0 to 1 across and down.
    pub fn see(&self, p: V3) -> [f32; 2] {
        let q = self.eye.see(p);
        [q[0] - self.off[0] / 2., q[1] + self.off[1] / 2.]
    }

    pub fn ray(&self, x: f32, y: f32) -> (V3, V3) {
        self.eye.ray(x + self.off[0] / 2., y - self.off[1] / 2., || [0.; 2])
    }

    /// How far off a point is, along where the camera looks.
    pub fn far(&self, p: V3) -> f32 {
        -dot(sub(p, self.eye.at), self.eye.back)
    }

    /// Metres a pixel is wide at a distance.
    pub fn pixel(&self, w: usize, z: f32) -> f32 {
        2. * self.eye.half[0] * if self.eye.flat { 1. } else { z } / w as f32
    }
}

type Lets<'a> = Option<&'a (dyn Fn(u32, V3, usize, usize) -> bool + Sync)>;

/// Draws which of `s`'s triangles is nearest at each pixel. `only` leaves the others out; `lets`
/// is asked for each place of a triangle whether it is there (holes, cloth that is seen through).
pub fn seen(s: &Stand, cam: &Cam, [w, h]: [usize; 2], only: Option<&(dyn Fn(u32) -> bool + Sync)>, lets: Lets) -> Seen {
    let near = 1e-4;
    let (eye, off) = (&cam.eye, cam.off);
    let cam: Vec<V3> = s.mesh.positions.par_iter().map(|p| {
        let q = sub(*p, eye.at);
        [dot(q, eye.right), dot(q, eye.up), -dot(q, eye.back)]
    }).collect();
    let put = |c: V3| {
        let z = if eye.flat { 1. } else { c[2] };
        At { x: (c[0] / z / eye.half[0] + 1. - off[0]) / 2. * w as f32, y: (1. - c[1] / z / eye.half[1] + off[1]) / 2. * h as f32, near: if eye.flat { -c[2] } else { 1. / c[2] } }
    };
    let n = s.mesh.corners() / 3;
    // Each triangle on the picture; one the camera stands in is cut where it stands.
    let made: Vec<(u32, [At; 3])> = (0..n as u32).into_par_iter().with_min_len(1024).flat_map_iter(|t| {
        let mut out: [Option<(u32, [At; 3])>; 2] = [None, None];
        if only.is_none_or(|f| f(t)) {
            let c: [V3; 3] = std::array::from_fn(|k| cam[s.mesh.corner_verts[t as usize * 3 + k] as usize]);
            if c.iter().flatten().all(|x| x.is_finite()) {
                if c.iter().all(|p| p[2] > near) {
                    out[0] = Some((t, c.map(put)));
                } else if c.iter().any(|p| p[2] > near) {
                    let mut poly: Vec<V3> = Vec::with_capacity(4);
                    for k in 0..3 {
                        let (a, b) = (c[k], c[(k + 1) % 3]);
                        if a[2] > near { poly.push(a) }
                        if (a[2] > near) != (b[2] > near) {
                            let f = (near - a[2]) / (b[2] - a[2]);
                            poly.push(std::array::from_fn(|i| if i == 2 { near * 1.001 } else { a[i] + (b[i] - a[i]) * f }));
                        }
                    }
                    for i in 1..poly.len().saturating_sub(1).min(3) {
                        out[i - 1] = Some((t, [put(poly[0]), put(poly[i]), put(poly[i + 1])]));
                    }
                }
            }
        }
        out.into_iter().flatten()
    }).collect();
    let bands = h.div_ceil(BAND).max(1);
    let mut bins: Vec<Vec<u32>> = vec![Vec::new(); bands];
    for (i, (_, p)) in made.iter().enumerate() {
        let (lo, hi) = p.iter().fold((f32::MAX, f32::MIN), |a, q| (a.0.min(q.y), a.1.max(q.y)));
        let (x0, x1) = p.iter().fold((f32::MAX, f32::MIN), |a, q| (a.0.min(q.x), a.1.max(q.x)));
        if hi < 0. || lo > h as f32 || x1 < 0. || x0 > w as f32 {
            continue;
        }
        let (a, b) = ((lo.max(0.) as usize) / BAND, (hi.min(h as f32 - 1.).max(0.) as usize) / BAND);
        (a..=b.min(bands - 1)).for_each(|k| bins[k].push(i as u32));
    }
    let mut tri = vec![NONE; w * h];
    let mut depth = vec![f32::MIN; w * h];
    tri.par_chunks_mut((w * BAND).max(1)).zip(depth.par_chunks_mut((w * BAND).max(1))).zip(&bins).enumerate().for_each(|(k, ((tri, depth), bin))| {
        let top = k * BAND;
        let rows = tri.len() / w.max(1);
        for &i in bin {
            let (t, [a, b, c]) = &made[i as usize];
            let area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if area == 0. || !area.is_finite() {
                continue;
            }
            let (x0, x1) = (a.x.min(b.x).min(c.x), a.x.max(b.x).max(c.x));
            let (y0, y1) = (a.y.min(b.y).min(c.y), a.y.max(b.y).max(c.y));
            let (fx, tx) = (((x0 - 0.5).ceil().max(0.)) as usize, (x1 - 0.5).floor().min(w as f32 - 1.));
            let (fy, ty) = (((y0 - 0.5).ceil().max(top as f32)) as usize, (y1 - 0.5).floor().min((top + rows) as f32 - 1.));
            if tx < 0. || ty < 0. {
                continue;
            }
            let by = 1. / area;
            for y in fy..=ty as usize {
                let py = y as f32 + 0.5;
                for x in fx..=tx as usize {
                    let px = x as f32 + 0.5;
                    let u = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) * by;
                    let v = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) * by;
                    let q = 1. - u - v;
                    if u < 0. || v < 0. || q < 0. {
                        continue;
                    }
                    let near = u * a.near + v * b.near + q * c.near;
                    let at = (y - top) * w + x;
                    if near > depth[at] && lets.is_none_or(|f| f(*t, [u, v, q], x, y)) {
                        depth[at] = near;
                        tri[at] = *t;
                    }
                }
            }
        }
    });
    let z = depth.into_par_iter().map(|d| if d == f32::MIN { f32::INFINITY } else if eye.flat { -d } else { 1. / d }).collect();
    Seen { w, h, tri, z }
}

/// A camera on a whole body from a side: `turn` 0 is its front, 90 its left, 180 its back.
pub fn eye(s: &Stand, turn: f32, tilt: f32, size: [usize; 2], fill: f32) -> Cam {
    around(s.mesh.positions.iter().copied(), &View { turn, tilt, fill, lens: 100., ..View::default() }, size)
}

pub fn around(points: impl Iterator<Item = V3> + Clone, v: &View, size: [usize; 2]) -> Cam {
    let (lo, hi) = points.clone().filter(|p| p.iter().all(|x| x.is_finite())).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
    let (mid, reach) = if lo[0] > hi[0] { ([0.; 3], 1.) } else { (mul(add(lo, hi), 0.5), len(sub(hi, lo)) / 2.) };
    v.fit(size.map(|x| x as u32), points.filter(|p| p.iter().all(|x| x.is_finite())), mid, reach.max(1e-3)).into()
}

/// How a picture is lit.
#[derive(Debug, Clone, Copy)]
pub struct Light {
    /// Where the main light stands, from the camera: degrees to its right and up.
    pub turn: f32,
    pub tilt: f32,
    pub key: f32,
}

impl Default for Light {
    fn default() -> Light {
        Light { turn: -38., tilt: 42., key: 1. }
    }
}

/// A picture with what is behind it left clear: straight colours, eight bits.
pub struct Photo {
    pub w: usize,
    pub h: usize,
    pub rgba: Vec<[u8; 4]>,
}

/// The studio round a thing, as a mirror of a roughness sees it.
fn room(d: V3, rough: f32, key: V3, rim: V3, power: f32) -> f32 {
    let soft = 0.12 + rough * 0.9;
    let up = ((d[2] + 0.12) / soft).clamp(-1., 1.) * 0.5 + 0.5;
    let base = 0.16 + (0.62 + 0.25 * d[2].max(0.)) * up;
    // Two large lamps, wider the rougher.
    let lamp = |to: V3, wide: f32| {
        let k = 1. + 60. * (1. - rough).powi(3);
        ((dot(d, to) - 1.) * k / wide).exp()
    };
    base + power * (2.6 - 1.7 * rough) * lamp(key, 5.) + 1.1 * (1. - 0.6 * rough) * lamp(rim, 3.)
}

/// Draws a body with its materials, each pixel `fine` by `fine` times.
pub fn photo(b: &Body, s: &Stand, cam: &Cam, [w, h]: [usize; 2], fine: usize, light: Light) -> Photo {
    let fine = fine.clamp(1, 4);
    let eye = &cam.eye;
    let (bw, bh) = (w * fine, h * fine);
    let mats = b.materials();
    let slot = s.mesh.u32s("mat").unwrap_or(&[]);
    let uv = s.mesh.v2s("uv");
    let of = |t: u32| slot.get(t as usize).copied().unwrap_or(0) as usize;
    let gone = |m: &Material| m.holes != Holes::None || m.glass > 0.;
    let asks = mats.iter().any(gone);
    const DITHER: [f32; 16] = [0.03, 0.53, 0.16, 0.66, 0.78, 0.28, 0.91, 0.41, 0.22, 0.72, 0.09, 0.59, 0.97, 0.47, 0.84, 0.34];
    let lets = |t: u32, c: V3, x: usize, y: usize| {
        let Some(m) = mats.get(of(t)).filter(|m| gone(m)) else { return true };
        let at = uv.map_or([0.; 2], |u| { let i = t as usize * 3; std::array::from_fn(|k| u[i][k] * c[0] + u[i + 1][k] * c[1] + u[i + 2][k] * c[2]) });
        let there = m.there(at) * (1. - 0.65 * m.glass);
        there > DITHER[(y % 4) * 4 + x % 4]
    };
    let g = seen(s, cam, [bw, bh], None, asks.then_some(&lets));
    // The main light's own view, for shadows.
    let from = |turn: f32, tilt: f32| {
        let ((st, ct), (sp, cp)) = (turn.to_radians().sin_cos(), tilt.to_radians().sin_cos());
        unit(add(add(mul(eye.right, st * cp), mul(eye.back, ct * cp)), mul(eye.up, sp)))
    };
    let (key, rim) = (from(light.turn, light.tilt), from(150., 30.));
    let lamp = {
        let turn = key[0].atan2(-key[1]).to_degrees();
        around(s.mesh.positions.iter().copied(), &View { turn, tilt: key[2].clamp(-1., 1.).asin().to_degrees(), flat: true, fill: 0.98, ..View::default() }, [512, 512])
    };
    let shade = seen(s, &lamp, [512, 512], None, None);
    let normal = s.mesh.v3s("normal");
    let color = s.mesh.rgba8s("color");
    let reach = s.mesh.bounds().map_or(1., |(a, b)| len(sub(b, a)));
    // Creases: how much of what is just round a pixel stands nearer than it.
    let ring: Vec<(f32, f32)> = (0..12).map(|i| { let (a, r) = (i as f32 * 2.399_963, ((i as f32 + 0.5) / 12.).sqrt()); (r * a.cos(), r * a.sin()) }).collect();
    let linear: Vec<[f32; 4]> = (0..bw * bh).into_par_iter().with_min_len(2048).map(|i| {
        let t = g.tri[i];
        if t == NONE {
            return [0.; 4];
        }
        let (x, y) = (i % bw, i / bw);
        let (o, d) = cam.ray((x as f32 + 0.5) / bw as f32, (y as f32 + 0.5) / bh as f32);
        let p = add(o, mul(d, if eye.flat { g.z[i] } else { g.z[i] / (-dot(d, eye.back)).max(1e-6) }));
        let [a, b2, c] = s.tri(t as usize);
        let c = weights(p, a, b2, c);
        let k = t as usize * 3;
        let mix = |v: &[V3]| std::array::from_fn::<f32, 3, _>(|j| v[k][j] * c[0] + v[k + 1][j] * c[1] + v[k + 2][j] * c[2]);
        let [ta, tb, tc] = s.tri(t as usize);
        let flat = unit(cross(sub(tb, ta), sub(tc, ta)));
        let mut n = normal.map_or(flat, |v| unit(mix(v)));
        if dot(n, flat) < 0. && dot(n, flat) < -0.2 {
            n = flat;
        }
        let at = uv.map_or([0.; 2], |u| std::array::from_fn(|j| u[k][j] * c[0] + u[k + 1][j] * c[1] + u[k + 2][j] * c[2]));
        let tint = color.map_or([1., 0., 0.], |v| std::array::from_fn(|j| (v[k][j] as f32 * c[0] + v[k + 1][j] as f32 * c[1] + v[k + 2][j] as f32 * c[2]) / 255.));
        let Some(m) = mats.get(of(t)) else { return [0.5, 0.5, 0.5, 1.] };
        // What a figure was given no paint for is neither worn nor dirty.
        // A painted one's own layer says wear and dirt, which its pictures already show.
        let tint = if m.tint && b.painted() { [1.; 3] } else if m.tint || m.wear.is_some() || m.dirt.is_some() { tint } else { [0.; 3] };
        let r = m.read(at, tint, m.ior, 0.02, f32::MAX);
        if let (Some(bump), Some(u)) = (r.bump, uv) {
            let (e1, e2) = (sub(tb, ta), sub(tc, ta));
            let (d1, d2) = ([u[k + 1][0] - u[k][0], u[k + 1][1] - u[k][1]], [u[k + 2][0] - u[k][0], u[k + 2][1] - u[k][1]]);
            let det = d1[0] * d2[1] - d1[1] * d2[0];
            if det.abs() > 1e-12 {
                let tan = mul(sub(mul(e1, d2[1]), mul(e2, d1[1])), 1. / det);
                let tan = unit(sub(tan, mul(n, dot(tan, n))));
                let bit = mul(cross(n, tan), det.signum());
                n = unit(add(add(mul(tan, bump[0]), mul(bit, bump[1])), mul(n, bump[2])));
            }
        }
        let v = mul(d, -1.);
        // The far side of a thin thing is lit as what is seen.
        if dot(flat, v) < 0. {
            n = mul(n, -1.);
        }
        let nv = dot(n, v).max(0.02);
        // ---- shadow and creases
        let lit = {
            let q = add(p, mul(flat, (reach * 0.002) * if dot(flat, v) < 0. { -1. } else { 1. }));
            let l = lamp.see(q);
            let zl = lamp.far(q);
            let mut open = 0.;
            for (jx, jy) in [(-0.7, -0.7), (0.7, -0.7), (-0.7, 0.7), (0.7, 0.7)] {
                let (sx, sy) = ((l[0] * 512. + jx) as isize, (l[1] * 512. + jy) as isize);
                let hid = (0..512).contains(&sx) && (0..512).contains(&sy) && shade.z[sy as usize * 512 + sx as usize] < zl - reach * 0.004;
                open += if hid { 0. } else { 0.25 };
            }
            open
        };
        let crease = {
            let z = g.z[i];
            let near = cam.pixel(bw, z).max(1e-9);
            let rad = (reach * 0.03 / near).clamp(2., bh as f32 * 0.08);
            let turn = DITHER[(y % 4) * 4 + x % 4] * std::f32::consts::TAU;
            let (ts, tc) = turn.sin_cos();
            let slope = rad * near;
            let hid: f32 = ring.iter().map(|(rx, ry)| {
                let (ox, oy) = ((rx * tc - ry * ts) * rad, (rx * ts + ry * tc) * rad);
                let (sx, sy) = (x as f32 + ox, y as f32 + oy);
                if sx < 0. || sy < 0. || sx >= bw as f32 || sy >= bh as f32 { return 0. }
                let z2 = g.z[sy as usize * bw + sx as usize];
                if !z2.is_finite() { return 0. }
                // Where the surface itself would be there, by how it faces.
                let nf = [dot(n, eye.right), dot(n, eye.up), dot(n, eye.back).max(0.15)];
                let own = z + (ox * near * nf[0] - oy * near * nf[1]) / nf[2];
                let by = own - z2;
                if by > slope * 0.06 { (1. - (by / (slope * 3.)).min(1.)).max(0.) } else { 0. }
            }).sum::<f32>() / ring.len() as f32;
            1. - (hid * 1.5).min(0.85)
        };
        let sf = &r.surface;
        let rough = sf.alpha.sqrt();
        let dif = crease * (0.34 + 0.30 * (n[2] * 0.5 + 0.5)) + light.key * 0.85 * dot(n, key).max(0.) * lit + 0.22 * dot(n, rim).max(0.) * crease;
        let back = sub(mul(n, 2. * dot(n, v)), v);
        let env = room(back, rough, key, rim, light.key * (0.35 + 0.65 * lit)) * (0.35 + 0.65 * crease);
        let half = unit(add(key, v));
        let (nh, nl, a2) = (dot(n, half).max(0.), dot(n, key).max(0.), (sf.alpha * sf.alpha).max(1e-4));
        let glint = (a2 / (std::f32::consts::PI * (nh * nh * (a2 - 1.) + 1.).powi(2)) * 0.25 / (nv.max(nl).max(0.1))).min(6.) * nl * lit * light.key;
        let f = (1. - nv).powi(5);
        let out: V3 = std::array::from_fn(|j| {
            let f0 = sf.shine * (1. - sf.metal) + sf.color[j] * sf.metal;
            let fr = f0 + (1. - rough).max(f0).max(0.) * f - f0 * f;
            sf.color[j] * (1. - sf.metal) * dif + fr * (env * (1. - 0.6 * rough * (1. - sf.metal)) + glint) + r.emit[j] + sf.coat * (0.04 + 0.96 * f) * env * 0.6
        });
        [out[0], out[1], out[2], 1.]
    }).collect();
    let k = 1. / (fine * fine) as f32;
    let rgba = (0..w * h).into_par_iter().with_min_len(1024).map(|i| {
        let (x, y) = (i % w, i / w);
        let mut sum = [0f32; 4];
        for yy in y * fine..(y + 1) * fine {
            for p in &linear[yy * bw + x * fine..yy * bw + (x + 1) * fine] {
                // Each held to what a screen shows, so one spark is not a whole pixel.
                (0..3).for_each(|j| sum[j] += (p[j] / (1. + (p[j] - 0.75).max(0.) * 0.8)).min(1.) * p[3]);
                sum[3] += p[3];
            }
        }
        if sum[3] <= 0. {
            return [0; 4];
        }
        // The grey that every surface shines with is taken off again, as art_render's neutral tone does.
        let mean: V3 = std::array::from_fn(|j| sum[j] / sum[3]);
        let low = mean[0].min(mean[1]).min(mean[2]);
        let off = if low < 0.08 { low - 6.25 * low * low } else { 0.04 };
        let c: [u8; 3] = std::array::from_fn(|j| (to_srgb((mean[j] - off).clamp(0., 1.)) * 255.).round() as u8);
        [c[0], c[1], c[2], (sum[3] * k * 255.).round() as u8]
    }).collect();
    Photo { w, h, rgba }
}

/// Which way the surface looks at each pixel, by the camera's own right, up and back; smooth where it is drawn smooth.
pub fn facing(s: &Stand, cam: &Cam, g: &Seen) -> Vec<V3> {
    let normal = s.mesh.v3s("normal");
    let e = &cam.eye;
    (0..g.w * g.h).into_par_iter().with_min_len(2048).map(|i| {
        let t = g.tri[i];
        if t == NONE { return [0.; 3] }
        let [a, b, c] = s.tri(t as usize);
        let (o, d) = cam.ray(((i % g.w) as f32 + 0.5) / g.w as f32, ((i / g.w) as f32 + 0.5) / g.h as f32);
        let p = add(o, mul(d, if e.flat { g.z[i] } else { g.z[i] / (-dot(d, e.back)).max(1e-6) }));
        let k = t as usize * 3;
        let n = match normal {
            Some(v) => { let w = weights(p, a, b, c); unit(add(add(mul(v[k], w[0]), mul(v[k + 1], w[1])), mul(v[k + 2], w[2]))) }
            None => unit(cross(sub(b, a), sub(c, a))),
        };
        [dot(n, e.right), dot(n, e.up), dot(n, e.back)]
    }).collect()
}

/// How much of each corner a point on a triangle is.
pub fn weights(p: V3, a: V3, b: V3, c: V3) -> V3 {
    let (e0, e1, e2) = (sub(b, a), sub(c, a), sub(p, a));
    let (d00, d01, d11, d20, d21) = (dot(e0, e0), dot(e0, e1), dot(e1, e1), dot(e2, e0), dot(e2, e1));
    let den = d00 * d11 - d01 * d01;
    if den.abs() < 1e-24 {
        return [1., 0., 0.];
    }
    let v = ((d11 * d20 - d01 * d21) / den).clamp(0., 1.);
    let w = ((d00 * d21 - d01 * d20) / den).clamp(0., 1. - v);
    [1. - v - w, v, w]
}

// ------------------------------------------------------------------ on a sheet

/// A picture for the agent, put together of others.
pub struct Paper {
    pub w: usize,
    pub h: usize,
    pub rgba: Vec<[u8; 4]>,
}

impl Paper {
    pub fn new(w: usize, h: usize) -> Paper {
        Paper { w, h, rgba: vec![crate::view::GROUND; w * h] }
    }

    pub fn dot(&mut self, x: isize, y: isize, c: [u8; 4]) {
        if x < 0 || y < 0 || x >= self.w as isize || y >= self.h as isize {
            return;
        }
        let d = &mut self.rgba[y as usize * self.w + x as usize];
        let a = c[3] as u32;
        *d = [0, 1, 2, 3].map(|k| if k == 3 { 255 } else { ((c[k] as u32 * a + d[k] as u32 * (255 - a)) / 255) as u8 });
    }

    pub fn put(&mut self, p: &Photo, x: usize, y: usize) {
        for j in 0..p.h {
            for i in 0..p.w {
                self.dot((x + i) as isize, (y + j) as isize, p.rgba[j * p.w + i]);
            }
        }
    }

    pub fn fill(&mut self, x: usize, y: usize, w: usize, h: usize, c: [u8; 4]) {
        for j in y..(y + h).min(self.h) {
            for i in x..(x + w).min(self.w) {
                self.dot(i as isize, j as isize, c);
            }
        }
    }

    pub fn frame(&mut self, x: isize, y: isize, w: isize, h: isize, c: [u8; 4]) {
        for i in 0..w {
            self.dot(x + i, y, c);
            self.dot(x + i, y + h - 1, c);
        }
        for j in 0..h {
            self.dot(x, y + j, c);
            self.dot(x + w - 1, y + j, c);
        }
    }

    /// Words in small capitals, on a dark ground so they read on anything; how wide they are.
    pub fn say(&mut self, text: &str, x: isize, y: isize, big: isize, c: [u8; 4]) -> isize {
        let wide = text.chars().count() as isize * 4 * big + big;
        for j in 0..7 * big {
            for i in 0..wide {
                self.dot(x + i, y + j, [18, 19, 22, 200]);
            }
        }
        for (k, ch) in text.chars().enumerate() {
            let bits = letter(ch);
            for r in 0..5 {
                for q in 0..3 {
                    if bits >> (14 - (r * 3 + q)) & 1 == 1 {
                        for j in 0..big {
                            for i in 0..big {
                                self.dot(x + big + (k as isize * 4 + q) * big + i, y + big + r * big + j, c);
                            }
                        }
                    }
                }
            }
        }
        wide
    }

    pub fn png(&self) -> Vec<u8> {
        let mut out = Vec::new();
        {
            let mut e = png::Encoder::new(&mut out, self.w as u32, self.h as u32);
            e.set_color(png::ColorType::Rgb);
            e.set_depth(png::BitDepth::Eight);
            e.set_compression(png::Compression::Fast);
            let mut w = e.write_header().expect("png header");
            w.write_image_data(&self.rgba.iter().flat_map(|c| [c[0], c[1], c[2]]).collect::<Vec<u8>>()).expect("png data");
        }
        out
    }

    /// With its clear ground kept clear.
    pub fn clear_png(p: &Photo) -> Vec<u8> {
        let mut out = Vec::new();
        {
            let mut e = png::Encoder::new(&mut out, p.w as u32, p.h as u32);
            e.set_color(png::ColorType::Rgba);
            e.set_depth(png::BitDepth::Eight);
            e.set_compression(png::Compression::Fast);
            let mut w = e.write_header().expect("png header");
            w.write_image_data(p.rgba.as_flattened()).expect("png data");
        }
        out
    }

    pub fn tokens(&self) -> usize {
        (self.w * self.h).div_ceil(750)
    }
}

/// Letters three wide and five high, row by row from the top.
fn letter(c: char) -> u16 {
    match c.to_ascii_uppercase() {
        '0' => 0b111_101_101_101_111, '1' => 0b010_110_010_010_111, '2' => 0b111_001_111_100_111, '3' => 0b111_001_011_001_111, '4' => 0b101_101_111_001_001,
        '5' => 0b111_100_111_001_111, '6' => 0b111_100_111_101_111, '7' => 0b111_001_010_010_010, '8' => 0b111_101_111_101_111, '9' => 0b111_101_111_001_111,
        'A' => 0b010_101_111_101_101, 'B' => 0b110_101_110_101_110, 'C' => 0b011_100_100_100_011, 'D' => 0b110_101_101_101_110, 'E' => 0b111_100_110_100_111,
        'F' => 0b111_100_110_100_100, 'G' => 0b011_100_101_101_011, 'H' => 0b101_101_111_101_101, 'I' => 0b111_010_010_010_111, 'J' => 0b001_001_001_101_010,
        'K' => 0b101_101_110_101_101, 'L' => 0b100_100_100_100_111, 'M' => 0b101_111_111_101_101, 'N' => 0b110_101_101_101_101, 'O' => 0b010_101_101_101_010,
        'P' => 0b110_101_110_100_100, 'Q' => 0b010_101_101_110_011, 'R' => 0b110_101_110_101_101, 'S' => 0b011_100_010_001_110, 'T' => 0b111_010_010_010_010,
        'U' => 0b101_101_101_101_111, 'V' => 0b101_101_101_101_010, 'W' => 0b101_101_111_111_101, 'X' => 0b101_101_010_101_101, 'Y' => 0b101_101_010_010_010,
        'Z' => 0b111_001_010_100_111, '.' => 0b000_000_000_000_010, ',' => 0b000_000_000_010_100, '-' => 0b000_000_111_000_000, '+' => 0b000_010_111_010_000,
        ':' => 0b000_010_000_010_000, '%' => 0b101_001_010_100_101, '/' => 0b001_001_010_100_100, '_' => 0b000_000_000_000_111, '#' => 0b101_111_101_111_101,
        '(' => 0b001_010_010_010_001, ')' => 0b100_010_010_010_100, '=' => 0b000_111_000_111_000, '\'' => 0b010_010_000_000_000,
        _ => 0,
    }
}
