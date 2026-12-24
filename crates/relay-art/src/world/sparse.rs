//! A solid said by how far out of it a place is, worked out where its skin runs and nowhere else.
//!
//! Rock is a few dozen looks at noise a place, and of a block of it only one place in ten is near enough to its
//! skin to matter. Every fourth place is worked out first. From where those change sign the skin is followed from
//! one block to the next, so no part of it that hangs together is lost, however it winds between them.

use rayon::prelude::*;
use relay_mesh::math::V3;

/// Cells along a block, and from one of the first places to the next.
const W: usize = 4;
const ALL: usize = W * W * W;

/// So many places at least, that the first ones end where it ends.
pub fn whole(n: [usize; 3]) -> [usize; 3] {
    n.map(|n| (n.max(2) - 1).div_ceil(W) * W + 1)
}

/// `f` at every place of a grid of `n` ([`whole`]), `cell` apart from `lo`. Off its skin it is what the first places
/// say between them. `f` is given the place and which it is.
pub fn field(n: [usize; 3], lo: V3, cell: f32, f: impl Fn(V3, [usize; 3]) -> f32 + Sync) -> Vec<f32> {
    debug_assert_eq!(n, whole(n));
    let at = |i: [usize; 3]| f(std::array::from_fn(|k| lo[k] + i[k] as f32 * cell), i);
    let c = n.map(|n| (n - 1) / W + 1);
    let first: Vec<f32> = (0..c[0] * c[1] * c[2]).into_par_iter().with_min_len(64).map(|i| at([i % c[0] * W, i / c[0] % c[1] * W, i / (c[0] * c[1]) * W])).collect();
    // The last places of all are a block of their own, one thick.
    let block = |i: usize| [i % c[0], i / c[0] % c[1], i / (c[0] * c[1])];
    let corners = |b: [usize; 3]| -> [f32; 8] {
        std::array::from_fn(|k| {
            let q: [usize; 3] = std::array::from_fn(|a| (b[a] + (k >> a & 1)).min(c[a] - 1));
            first[(q[2] * c[1] + q[1]) * c[0] + q[0]]
        })
    };
    // Between the first places.
    let guess = |b: [usize; 3]| -> [f32; ALL] {
        let v = corners(b);
        std::array::from_fn(|i| {
            let t = [i % W, i / W % W, i / (W * W)].map(|x| x as f32 / W as f32);
            let x: [f32; 4] = std::array::from_fn(|k| v[k * 2] + (v[k * 2 + 1] - v[k * 2]) * t[0]);
            let y = [x[0] + (x[1] - x[0]) * t[1], x[2] + (x[3] - x[2]) * t[1]];
            y[0] + (y[1] - y[0]) * t[2]
        })
    };
    let there = |b: [usize; 3], i: usize| -> Option<[usize; 3]> { let q = [b[0] * W + i % W, b[1] * W + i / W % W, b[2] * W + i / (W * W)]; (0..3).all(|k| q[k] < n[k]).then_some(q) };
    // Where the skin may run: the first places differ, or one is so near it that a crack may come between.
    let near = W as f32 * cell;
    let count = first.len();
    let mut asked: Vec<bool> = (0..count).into_par_iter().with_min_len(256).map(|i| {
        let v = corners(block(i));
        let (lo, hi) = v.iter().fold((f32::MAX, f32::MIN), |a, x| (a.0.min(*x), a.1.max(*x)));
        lo < near && hi > -near
    }).collect();
    let mut next: Vec<u32> = (0..count as u32).filter(|i| asked[*i as usize]).collect();
    let mut known: Vec<Option<Box<[f32; ALL]>>> = vec![None; count];
    while !next.is_empty() {
        let made: Vec<Box<[f32; ALL]>> = next.par_iter().with_min_len(8).map(|i| {
            let b = block(*i as usize);
            Box::new(std::array::from_fn(|k| there(b, k).map_or(f32::MAX, at)))
        }).collect();
        next.iter().zip(made).for_each(|(i, v)| known[*i as usize] = Some(v));
        // Across which sides it goes on.
        let more: Vec<u32> = next.par_iter().with_min_len(32).flat_map_iter(|i| {
            let (b, v) = (block(*i as usize), known[*i as usize].as_ref().expect("just made"));
            let (asked, there, guess) = (&asked, &there, &guess);
            (0..6).filter_map(move |side| {
                let (axis, on) = (side / 2, side % 2 == 1);
                let mut to = b;
                if on { if b[axis] + 1 >= c[axis] { return None } to[axis] += 1 } else { if b[axis] == 0 { return None } to[axis] -= 1 }
                let j = (to[2] * c[1] + to[1]) * c[0] + to[0];
                if asked[j] { return None }
                let (own, other) = if on { (W - 1, 0) } else { (0, W - 1) };
                let theirs = guess(to);
                let step = [1, W, W * W];
                let (u, w) = (step[(axis + 1) % 3], step[(axis + 2) % 3]);
                let mut signs = [false; 2];
                for p in 0..W { for q in 0..W {
                    let k = p * u + q * w;
                    let mine = k + own * step[axis];
                    if there(b, mine).is_none() { continue }
                    signs[(v[mine] < 0.) as usize] = true;
                    signs[(theirs[k + other * step[axis]] < 0.) as usize] = true;
                } }
                (signs == [true; 2]).then_some(j as u32)
            }).collect::<Vec<_>>()
        }).collect();
        next.clear();
        for i in more { if !std::mem::replace(&mut asked[i as usize], true) { next.push(i) } }
    }
    let mut d = vec![0f32; n[0] * n[1] * n[2]];
    d.par_chunks_mut(n[0] * n[1] * W).enumerate().for_each(|(bz, slab)| {
        for by in 0..c[1] { for bx in 0..c[0] {
            let b = [bx, by, bz];
            let own;
            let v = match &known[(bz * c[1] + by) * c[0] + bx] { Some(v) => &**v, None => { own = guess(b); &own } };
            for (i, v) in v.iter().enumerate() {
                if let Some(q) = there(b, i) { slab[((q[2] - bz * W) * n[1] + q[1]) * n[0] + q[0]] = *v }
            }
        } }
    });
    d
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn all_of_a_winding_skin_is_found_and_little_else_is_worked_out() {
        // A thin wall that waves, a ball beside it, and a rod between the first places that hangs on the ball.
        let f = |p: V3| {
            let wall = (p[0] - 9. - 4. * (p[1] * 0.4).sin() - 3. * (p[2] * 0.7).cos()).abs() - 0.8;
            let ball = ((p[0] - 30.).powi(2) + (p[1] - 20.).powi(2) + (p[2] - 20.).powi(2)).sqrt() - 6.;
            let rod = ((p[1] - 21.7).powi(2) + (p[2] - 21.9).powi(2)).sqrt().max(30. - p[0]).max(p[0] - 50.) - 0.7;
            wall.min(ball).min(rod)
        };
        let n = whole([60, 44, 40]);
        let asked = std::sync::atomic::AtomicUsize::new(0);
        let got = field(n, [0.; 3], 1., |p, _| { asked.fetch_add(1, std::sync::atomic::Ordering::Relaxed); f(p) });
        for (i, v) in got.iter().enumerate() {
            let p = [i % n[0], i / n[0] % n[1], i / (n[0] * n[1])].map(|x| x as f32);
            assert!((*v < 0.) == (f(p) < 0.), "{p:?}: {v} for {}", f(p));
            if f(p).abs() < 0.9 { assert_eq!(*v, f(p)) }
        }
        let asked = asked.into_inner();
        assert!(asked < got.len() / 2, "{asked} of {}", got.len());
    }
}
