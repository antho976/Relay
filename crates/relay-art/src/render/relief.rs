//! What a flat picture's shape was, for a 2D game to light it by: the way each pixel's surface faces
//! the camera, and how near it is. Looked up at the first surface each ray meets, so neither has any
//! noise, with the edges the picture itself has.

use super::eye::Eye;
use super::sample::Sampler;
use super::scene::Scene;
use super::shoot::{tent, Print};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, mul, sub, unit, V3};

/// Rays a pixel.
const RAYS: u32 = 16;

/// The way a sprite's surface faces (right, up, at the camera) and how near it is (1 the nearest, 0
/// the farthest), times how much of the subject is there, and that.
#[derive(Debug, Clone)]
pub struct Relief {
    pub normal: Print,
    pub depth: Print,
}

impl Relief {
    /// Of what the picture is of; what it stands on has none. `span`: how far off along the view the
    /// nearest and the farthest of it are.
    pub fn of(scene: &Scene, eye: &Eye, size: [u32; 2], seed: u32, span: [f32; 2]) -> Relief {
        let [w, h] = size.map(|s| s as usize);
        let deep = (span[1] - span[0]).max(1e-9);
        let px: Vec<([f32; 4], f32)> = (0..w * h).into_par_iter().map(|i| {
            let (x, y) = (i % w, i / w);
            let (mut n, mut near, mut on) = ([0f32; 3], 0., 0.);
            for k in 0..RAYS {
                let mut r = Sampler::new(x as u32, y as u32, seed, k);
                if scene.moves() || eye.goes.is_some() {
                    r = r.timed();
                }
                let [a, b] = r.two();
                let (o, d) = eye.ray_at((x as f32 + 0.5 + tent(a)) / w as f32, (y as f32 + 0.5 + tent(b)) / h as f32, r.when, || r.two());
                let Some((way, far)) = scene.front(o, d, &mut r) else { continue };
                let off = dot(sub(eye.at, add(o, mul(d, far))), eye.back);
                n = add(n, [dot(way, eye.right), dot(way, eye.up), dot(way, eye.back)]);
                near += 1. - ((off - span[0]) / deep).clamp(0., 1.);
                on += 1.;
            }
            if on == 0. {
                return ([0.; 4], 0.);
            }
            let there = on / RAYS as f32;
            let n = if dot(n, n) > 1e-12 { unit(n) } else { [0., 0., 1.] };
            // As a picture holds it, 0 to 1, times how much of it there is.
            ([n[0], n[1], n[2], 1.].map(|x| (x * 0.5 + 0.5) * there), near / RAYS as f32)
        }).collect();
        let print = |px: Vec<[f32; 4]>| Print { size: [w, h], px };
        Relief { depth: print(px.iter().map(|(n, d)| [*d, *d, *d, n[3]]).collect()), normal: print(px.into_iter().map(|p| p.0).collect()) }
    }

    pub fn empty(size: [usize; 2]) -> Relief {
        Relief { normal: Print::empty(size), depth: Print::empty(size) }
    }

    pub fn put(&mut self, r: &Relief, x: usize, y: usize) {
        self.normal.put(&r.normal, x, y);
        self.depth.put(&r.depth, x, y);
    }

    pub fn smaller(&self, to: [usize; 2]) -> Relief {
        Relief { normal: self.normal.smaller(to), depth: self.depth.smaller(to) }
    }

    /// The two as files; `down`: green points down, as Unreal has it.
    pub fn files(&self, bits16: bool, down: bool) -> [Vec<u8>; 2] {
        let whole = |p: &[f32; 4]| -> V3 { [p[0], p[1], p[2]].map(|x| x / p[3]) };
        let normal = self.normal.px.iter().flat_map(|p| {
            if p[3] < 1e-4 {
                return [0.5, 0.5, 1., 0.];
            }
            let n = whole(p);
            // The mean of some ways is shorter than they are.
            let n = unit(n.map(|x| x * 2. - 1.)).map(|x| x * 0.5 + 0.5);
            [n[0], if down { 1. - n[1] } else { n[1] }, n[2], p[3]]
        });
        let depth = self.depth.px.iter().flat_map(|p| if p[3] < 1e-4 { [0.; 2] } else { [whole(p)[0], p[3]] });
        [file(normal.collect(), self.normal.size, png::ColorType::Rgba, bits16), file(depth.collect(), self.depth.size, png::ColorType::GrayscaleAlpha, bits16)]
    }
}

/// Numbers from 0 to 1 as a picture that says nothing of light: they are not to be taken for a colour.
fn file(v: Vec<f32>, size: [usize; 2], color: png::ColorType, bits16: bool) -> Vec<u8> {
    let data: Vec<u8> = if bits16 { v.iter().flat_map(|x| ((x.clamp(0., 1.) * 65535. + 0.5) as u16).to_be_bytes()).collect() } else { v.iter().map(|x| (x.clamp(0., 1.) * 255. + 0.5) as u8).collect() };
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, size[0] as u32, size[1] as u32);
    e.set_color(color);
    e.set_depth(if bits16 { png::BitDepth::Sixteen } else { png::BitDepth::Eight });
    e.set_compression(png::Compression::Balanced);
    e.write_header().and_then(|mut w| w.write_image_data(&data)).expect("a picture written to memory");
    out
}
