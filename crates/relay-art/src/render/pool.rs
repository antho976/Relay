//! Light kept and shared between pixels: how much falls on each small patch of what is matte, found
//! once with a few paths a pixel and then read by all that come there second hand, instead of each
//! following it on from paper to paper for a dozen turns (a hashed radiance cache; Binder and others
//! 2018, Gautron 2020).
//!
//! What the eye sees itself is never read from here, nor what is nearer than a patch is wide: a
//! picture's own shading, its shadows and its corners are its own paths'. Patches are filled in rounds,
//! each reading only what the rounds before it left, and are summed in whole numbers, so any number of
//! threads in any order gives the same light to the last bit.

use super::eye::Eye;
use super::sample::{hash, Sampler};
use super::scene::Scene;
use super::shoot::Shot;
use rayon::prelude::*;
use relay_mesh::math::{add, mul, sub, V3};
use std::collections::HashMap;
use std::sync::Mutex;
use std::time::Instant;

/// How wide a patch is near the subject, of the subject's own reach.
const PATCH: f32 = 0.06;
/// A patch met by fewer paths than this says nothing yet.
const ENOUGH: u32 = 12;
/// Steps a unit of light is counted in.
const STEPS: f64 = 1048576.;

#[derive(Debug, Clone, Copy, Default)]
struct Patch {
    key: u64,
    light: V3,
}

/// The patches as they are read: a table with room, each where its key sends it or just after.
#[derive(Debug, Default)]
pub struct Pool {
    mid: V3,
    reach: f32,
    mask: usize,
    table: Vec<Patch>,
    pub patches: usize,
}

type Sums = HashMap<u64, ([i64; 3], u32)>;

fn mix(k: u64) -> usize {
    ((k ^ (k >> 31)).wrapping_mul(0x9e37_79b9_7f4a_7c15) >> 20) as usize
}

impl Pool {
    /// How wide a patch at `p` is: wider far from the subject, where paper goes on for ever.
    pub fn wide(&self, p: V3) -> f32 {
        let d = sub(p, self.mid);
        let far = d[0].abs().max(d[1].abs()).max(d[2].abs()) / (self.reach * 2.5);
        self.reach * PATCH * if far > 1. { f32::powi(2., far.log2().floor() as i32 + 1) } else { 1. }
    }

    fn key(&self, p: V3, n: V3) -> u64 {
        let wide = self.wide(p);
        let level = (wide / (self.reach * PATCH)).log2().round() as u64;
        let at = sub(p, self.mid).map(|x| ((x / wide).floor() as i64 + (1 << 16)) as u64 & 0x1ffff);
        let way = n.map(|x| (x * 1.49).round() as i64 as u64 & 3);
        1 << 63 | level.min(63) << 57 | way[0] << 55 | way[1] << 53 | way[2] << 51 | at[0] << 34 | at[1] << 17 | at[2]
    }

    /// The light that falls on what is matte at `p`, as bright as a white thing there looks.
    pub fn at(&self, p: V3, n: V3, across: &[V3; 2], u: [f32; 2]) -> Option<V3> {
        if self.table.is_empty() {
            return None;
        }
        // Read from a little to the side, by luck: patches run into each other and show no edges.
        let wide = self.wide(p);
        let q = add(p, add(mul(across[0], (u[0] - 0.5) * wide), mul(across[1], (u[1] - 0.5) * wide)));
        let key = self.key(q, n);
        let mut i = mix(key) & self.mask;
        loop {
            let t = &self.table[i];
            if t.key == key {
                return Some(t.light);
            }
            if t.key == 0 {
                return None;
            }
            i = (i + 1) & self.mask;
        }
    }

    fn set(&mut self, sums: &[Mutex<Sums>]) {
        let mut all: Vec<Patch> = sums.iter().flat_map(|s| {
            let s = s.lock().unwrap_or_else(|e| e.into_inner());
            s.iter().filter(|(_, (_, n))| *n >= ENOUGH).map(|(k, (l, n))| Patch { key: *k, light: l.map(|l| (l as f64 / STEPS / *n as f64) as f32) }).collect::<Vec<_>>()
        }).collect();
        all.sort_unstable_by_key(|p| p.key);
        self.patches = all.len();
        let room = (all.len() * 2 + 1).next_power_of_two();
        self.mask = room - 1;
        self.table = vec![Patch::default(); room];
        for p in all {
            let mut i = mix(p.key) & self.mask;
            while self.table[i].key != 0 {
                i = (i + 1) & self.mask;
            }
            self.table[i] = p;
        }
    }

    pub fn bytes(&self) -> usize {
        self.table.len() * std::mem::size_of::<Patch>()
    }
}

/// Four by four pixels, in an order that is spread out however soon it is left off.
const ORDER: [[u32; 2]; 16] = [[0, 0], [2, 2], [2, 0], [0, 2], [1, 1], [3, 3], [3, 1], [1, 3], [1, 0], [3, 2], [3, 0], [1, 2], [0, 1], [2, 3], [2, 1], [0, 3]];

/// Fills the scene's pool with what the eye's paths come by; `mid` and `reach` are the subject's.
pub fn fill(scene: &mut Scene, eye: &Eye, shot: &Shot, mid: V3, reach: f32) {
    scene.pool = Some(Pool { mid, reach, ..Default::default() });
    let sums: Vec<Mutex<Sums>> = (0..64).map(|_| Default::default()).collect();
    let [w, h] = shot.size;
    let mut done = 0;
    for round in [1usize, 1, 2, 4, 8] {
        let of = &*scene;
        (0..h.div_ceil(4)).into_par_iter().with_max_len(1).for_each(|by| {
            let mut found: Vec<(u64, V3)> = Vec::new();
            let mut places = Vec::new();
            let pool = of.pool.as_ref().expect("set above");
            for bx in 0..w.div_ceil(4) {
                for (k, [dx, dy]) in ORDER.iter().enumerate().skip(done).take(round) {
                    let (x, y) = (bx * 4 + dx, by * 4 + dy);
                    let mut r = Sampler::new(bx, by, hash(shot.seed ^ 0x706f_6f6c), k as u32);
                    if of.moves() || eye.goes.is_some() {
                        r = r.timed();
                    }
                    let [a, b] = r.two();
                    let (o, d) = eye.ray_at((x as f32 + a) / w as f32, (y as f32 + b) / h as f32, r.when, || r.two());
                    places.clear();
                    of.scout(o, d, &shot.rules, &mut r, &mut places);
                    for p in &places {
                        let light = of.falls(p, &shot.rules, &mut r);
                        if light.iter().all(|x| x.is_finite()) {
                            found.push((pool.key(p.at, p.n), light));
                        }
                    }
                }
            }
            for (key, l) in found {
                let mut s = sums[mix(key) >> 8 & 63].lock().unwrap_or_else(|e| e.into_inner());
                let e = s.entry(key).or_default();
                (0..3).for_each(|k| e.0[k] += (l[k].min(1e6) as f64 * STEPS) as i64);
                e.1 += 1;
            }
        });
        done += round;
        if let Some(p) = &mut scene.pool {
            p.set(&sums);
        }
        if shot.until.is_some_and(|u| Instant::now() >= u) {
            break;
        }
    }
}
