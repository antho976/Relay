//! Smoke, fire and what drifts (docs/ART.md, "Atmosphere"): a small box of moving air ([`flow`])
//! carries a million points from what burns ([`plume`]), and how thick they lie is a [`Cloud`], which
//! `render/` draws in a picture and `effect/` on a sheet of frames for a game.

pub mod burn;
pub mod flow;
pub(crate) mod four;
pub mod plume;
pub mod walls;

/// How thick something hangs in the air, in a box of even places, and how hot it is.
#[derive(Debug, Clone, Default, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Cloud {
    pub n: [usize; 3],
    /// Where its box begins and how wide one place is, in heights of the whole plume: its source is at
    /// the origin and its top at about 1.
    pub lo: [f32; 3],
    pub step: f32,
    /// 1 is about as thick as it gets where it is thick.
    pub thick: Vec<f32>,
    /// 0 to 1, for what burns; empty for what does not.
    pub heat: Vec<f32>,
    /// The most in each block of [`BLOCK`] places a side, with those next to it: air that is empty is passed over.
    pub blocks: Vec<f32>,
    pub wide: [usize; 3],
    /// It started within something, so nothing stood in its way.
    pub lost: bool,
}

pub const BLOCK: usize = 8;

impl Cloud {
    pub fn hi(&self) -> [f32; 3] {
        std::array::from_fn(|k| self.lo[k] + self.n[k] as f32 * self.step)
    }

    pub fn bytes(&self) -> usize {
        (self.thick.len() + self.heat.len() + self.blocks.len()) * 4
    }

    /// Between the eight places round `p` (in places, a place's middle at a half); nothing outside.
    #[inline]
    pub fn at(&self, p: [f32; 3]) -> f32 {
        self.of(&self.thick, p)
    }

    #[inline]
    pub fn hot(&self, p: [f32; 3]) -> f32 {
        if self.heat.is_empty() { 0. } else { self.of(&self.heat, p) }
    }

    #[inline(always)]
    fn of(&self, v: &[f32], p: [f32; 3]) -> f32 {
        let n = self.n;
        let q: [f32; 3] = std::array::from_fn(|k| p[k] - 0.5);
        if (0..3).any(|k| !(q[k] >= 0. && q[k] < n[k] as f32 - 1.)) {
            return 0.;
        }
        let i = q.map(|x| x as usize);
        let f: [f32; 3] = std::array::from_fn(|k| q[k] - i[k] as f32);
        let a = i[0] + n[0] * (i[1] + n[1] * i[2]);
        let row = |o: usize| v[a + o] + (v[a + o + 1] - v[a + o]) * f[0];
        let face = |o: usize| { let (s, t) = (row(o), row(o + n[0])); s + (t - s) * f[1] };
        let (s, t) = (face(0), face(n[0] * n[1]));
        s + (t - s) * f[2]
    }

    /// Thinned out toward the sides of its box, and coming in over the first `comes` of its height above its source.
    pub fn softened(self: std::sync::Arc<Cloud>, comes: f32) -> std::sync::Arc<Cloud> {
        let [w, h, d] = self.n;
        let rim = (w.min(h) as f32 * 0.16).max(1.);
        let side = |i: usize, n: usize| { let t = ((i as f32 + 0.5).min(n as f32 - i as f32 - 0.5) / rim).min(1.); t * t * (3. - 2. * t) };
        let most = self.blocks.iter().fold(0f32, |a, b| a.max(*b));
        let met = (0..d).any(|z| (0..w.max(h)).any(|i| [(i, 1), (i, h.saturating_sub(2)), (1, i), (w.saturating_sub(2), i)].iter().any(|(x, y)| *x < w && *y < h && self.thick[x + w * (y + h * z)] > most * 0.01)));
        if !met && comes <= 0. { return self }
        let mut out = (*self).clone();
        for z in 0..d {
            let up = if comes > 0. { let t = ((self.lo[2] + (z as f32 + 0.5) * self.step) / comes).clamp(0., 1.); t * t * (3. - 2. * t) } else { 1. };
            for y in 0..h {
                let k = up * if met { side(y, h) } else { 1. };
                for (x, v) in out.thick[w * (y + h * z)..][..w].iter_mut().enumerate() {
                    // Out of a flame it goes up as wide as that was, and spreads from there: none rolls down beside it.
                    let own = if comes > 0. {
                        let [px, py, pz] = [(x, 0), (y, 1), (z, 2)].map(|(i, a)| self.lo[a] + (i as f32 + 0.5) * self.step);
                        let t = ((1.35 - px.hypot(py) / (0.35 * comes + 0.42 * pz.max(0.))) / 0.7).clamp(0., 1.);
                        t * t * (3. - 2. * t)
                    } else { 1. };
                    *v *= k * own * if met { side(x, w) } else { 1. }
                }
            }
        }
        std::sync::Arc::new(out.blocked())
    }

    /// Works out what is empty; after any change to `thick`.
    pub fn blocked(mut self) -> Cloud {
        self.wide = self.n.map(|n| n.div_ceil(BLOCK));
        let [w, h, d] = self.wide;
        self.blocks = vec![0.; w * h * d];
        for z in 0..self.n[2] {
            for y in 0..self.n[1] {
                let row = &self.thick[self.n[0] * (y + self.n[1] * z)..][..self.n[0]];
                for (x, part) in row.chunks(BLOCK).enumerate() {
                    let most = part.iter().fold(0f32, |a, b| a.max(*b));
                    let b = &mut self.blocks[x + w * (y / BLOCK + h * (z / BLOCK))];
                    *b = b.max(most);
                }
            }
        }
        // A place read by a block's edge is half the next block's.
        let own = self.blocks.clone();
        for z in 0..d {
            for y in 0..h {
                for x in 0..w {
                    let mut most = 0f32;
                    for (a, b, c) in (0..27).map(|i| (i % 3, i / 3 % 3, i / 9)) {
                        let q = [x + a, y + b, z + c];
                        if q.iter().zip([w, h, d]).all(|(q, n)| *q >= 1 && *q <= n) {
                            most = most.max(own[q[0] - 1 + w * (q[1] - 1 + h * (q[2] - 1))]);
                        }
                    }
                    self.blocks[x + w * (y + h * z)] = most;
                }
            }
        }
        self
    }
}
