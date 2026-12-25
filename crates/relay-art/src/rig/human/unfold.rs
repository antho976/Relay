//! Skin that a face shape would turn over. A jaw that comes down on a short thick neck has nowhere to put the skin
//! between them: rows of it lie the wrong way up and shine through. There it gives way together with what is round it.

use relay_mesh::math::{add, cross, dot, len, mul, sub, V3};

/// How far a face may turn before it counts as turned over, as a cosine, and how often it is evened out at most.
const OVER: f32 = 0.10;
const TIMES: usize = 90;

/// `by`, the movement of each point, evened out with its neighbours' round every face of `on` that it turns over, until none is.
pub fn unfold(at: &[V3], tris: &[[u32; 3]], on: impl Fn(usize) -> bool, by: &mut [V3]) {
    let near: Vec<usize> = (0..tris.len()).filter(|t| on(*t) && tris[*t].iter().any(|v| by[*v as usize] != [0.; 3])).collect();
    let face = |t: usize, by: Option<&[V3]>| {
        let [a, b, c] = tris[t].map(|v| by.map_or(at[v as usize], |d| add(at[v as usize], d[v as usize])));
        cross(sub(b, a), sub(c, a))
    };
    let over = |by: &[V3]| -> Vec<usize> {
        near.iter().copied().filter(|t| { let (a, b) = (face(*t, None), face(*t, Some(by))); dot(a, b) < OVER * len(a) * len(b) }).collect()
    };
    let mut bad = over(by);
    if bad.is_empty() { return }
    // Who is beside whom, among the faces it may touch.
    let mut beside: Vec<Vec<u32>> = vec![Vec::new(); at.len()];
    for t in (0..tris.len()).filter(|t| on(*t)) { for k in 0..3 { let (a, b) = (tris[t][k], tris[t][(k + 1) % 3]); beside[a as usize].push(b); beside[b as usize].push(a) } }
    beside.iter_mut().for_each(|b| { b.sort_unstable(); b.dedup() });
    let mut held = vec![false; at.len()];
    for i in 0..TIMES {
        // All that ever was turned over, and two rows round it; more of them where that does not do.
        bad.iter().for_each(|t| tris[*t].iter().for_each(|v| held[*v as usize] = true));
        let mut give = held.clone();
        for _ in 0..2 + i / 15 { give = (0..at.len()).map(|v| give[v] || beside[v].iter().any(|b| give[*b as usize])).collect() }
        let give: Vec<usize> = (0..at.len()).filter(|v| give[*v] && !beside[*v].is_empty()).collect();
        // A deep fold, under an ogre's chin, takes many times what a man's neck does.
        for _ in 0..1 + i / 6 {
            let was = by.to_vec();
            for &v in &give {
                let mean = mul(beside[v].iter().fold([0.; 3], |s, b| add(s, was[*b as usize])), 1. / beside[v].len() as f32);
                by[v] = add(mul(was[v], 0.4), mul(mean, 0.6));
            }
        }
        bad = over(by);
        if bad.is_empty() { return }
    }
}
