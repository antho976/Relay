//! Weights fitted to where points should be: for each point the shares of a few bones, none below
//! zero and one in all, that bring it nearest to its places over many poses.

/// Most bones one point is fitted to at once.
pub const MOST: usize = 10;

/// What a point wants of its shares `w`: the least of `w' m w + hold |w - own|^2`, and of `alone` times how far off each
/// bone would leave it by itself, by its share: bones that are each far off and only together right are then not taken.
#[derive(Clone)]
pub struct Wish {
    pub m: [[f64; MOST]; MOST],
    pub n: usize,
    pub alone: f64,
}

impl Wish {
    pub fn new(n: usize) -> Wish {
        Wish { m: [[0.; MOST]; MOST], n: n.min(MOST), alone: 0. }
    }

    /// One place: how far each bone alone would leave the point from it, and how much it counts.
    pub fn place(&mut self, off: &[[f32; 3]], counts: f64) {
        for ((i, row), a) in self.m.iter_mut().enumerate().take(self.n).zip(off) {
            for (x, b) in row.iter_mut().zip(off).take(i + 1) {
                *x += a.iter().zip(b).map(|(a, b)| *a as f64 * *b as f64).sum::<f64>() * counts;
            }
        }
    }

    /// The same wish with only some of the bones.
    pub fn of(&self, some: &[usize]) -> Wish {
        let mut out = Wish { alone: self.alone, ..Wish::new(some.len()) };
        for (row, i) in out.m.iter_mut().zip(some) {
            for (x, j) in row.iter_mut().zip(some) {
                *x = self.m[*i.max(j)][*i.min(j)];
            }
        }
        out
    }

    /// The best shares, from `own`, held to it by `hold` (square metres).
    pub fn best(&self, own: &[f64; MOST], hold: f64) -> [f64; MOST] {
        let n = self.n;
        let at = |i: usize, j: usize| if i >= j { self.m[i][j] } else { self.m[j][i] };
        // Steps down the slope, each brought back to shares that add up to one.
        let steep = (0..n).map(|i| (0..n).map(|j| at(i, j).abs()).sum::<f64>()).fold(0., f64::max) + hold;
        if steep <= 0. {
            return *own;
        }
        let (mut w, mut y, mut t) = (*own, *own, 1f64);
        for _ in 0..80 {
            let mut next = [0f64; MOST];
            for (i, x) in next.iter_mut().enumerate().take(n) {
                let slope = (0..n).map(|j| at(i, j) * y[j]).sum::<f64>() + self.alone / 2. * self.m[i][i] + hold * (y[i] - own[i]);
                *x = y[i] - slope / steep;
            }
            shares(&mut next[..n]);
            let u = (1. + (1. + 4. * t * t).sqrt()) / 2.;
            let most = (0..n).map(|i| (next[i] - w[i]).abs()).fold(0., f64::max);
            for ((y, next), w) in y.iter_mut().zip(next).zip(w).take(n) {
                *y = next + (t - 1.) / u * (next - w);
            }
            (w, t) = (next, u);
            if most < 1e-5 {
                break;
            }
        }
        w
    }
}

/// The nearest shares to `w`: none below zero, one in all (Duchi 2008).
fn shares(w: &mut [f64]) {
    let mut s = [0f64; MOST];
    let s = &mut s[..w.len()];
    s.copy_from_slice(w);
    s.sort_unstable_by(|a, b| b.total_cmp(a));
    let (mut sum, mut by) = (0., 0.);
    for (i, x) in s.iter().enumerate() {
        sum += x;
        let t = (sum - 1.) / (i + 1) as f64;
        if x - t > 0. { by = t }
    }
    w.iter_mut().for_each(|x| *x = (*x - by).max(0.));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn shares_that_were_mixed_are_found_again() {
        // Three bones that take a point to other places in each of five poses; the point went to a mix of them.
        let want = [0.6, 0.1, 0.3];
        let mut wish = Wish::new(3);
        for p in 0..5 {
            let to: Vec<[f32; 3]> = (0..3).map(|b| std::array::from_fn(|k| ((p * 7 + b * 5 + k * 3) as f32 * 1.7).sin() * 0.1)).collect();
            let goal: [f32; 3] = std::array::from_fn(|k| (0..3).map(|b| to[b][k] * want[b] as f32).sum());
            wish.place(&to.iter().map(|t| std::array::from_fn(|k| t[k] - goal[k])).collect::<Vec<_>>(), 1.);
        }
        let mut own = [0.; MOST];
        own[1] = 1.;
        let got = wish.best(&own, 1e-9);
        assert!((0..3).all(|i| (got[i] - want[i]).abs() < 0.01), "{got:?}");
        assert!((got.iter().sum::<f64>() - 1.).abs() < 1e-9 && got.iter().all(|x| *x >= 0.));
    }
}
