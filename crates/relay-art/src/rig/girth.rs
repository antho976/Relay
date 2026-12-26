//! Arms beside a body that is wide: in every clip they hang as far out as its flesh needs, and no
//! farther. A clip says how arms swing; how far from a belly that must be is the body's to know.

use super::math::{axis, inv, norm, qmul, turn, Trs};
use super::{globals, moved, Clip, Figure};
use relay_mesh::math::{add, len, lerp, sub, V3};

const ROUND: usize = 24;

/// How far out a trunk stands all round, at heights a step apart, at rest and seen from a bone of it.
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
struct Barrel {
    bone: usize,
    low: f32,
    step: f32,
    /// The middle, front to back.
    y: f32,
    out: Vec<[f32; ROUND]>,
}

/// The trunk's two halves, that of the hips and that of the chest.
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Girth {
    halves: Vec<Barrel>,
    size: f32,
}

fn sector(x: f32, y: f32) -> f32 {
    (y.atan2(x) / std::f32::consts::TAU).rem_euclid(1.) * ROUND as f32
}

impl Girth {
    /// Of a body that is wide, or of one whose skirt is: none where arms hang free as they are.
    pub fn needed(f: &Figure, wide: bool) -> Option<Girth> {
        let all = Girth::of(f, true)?;
        if wide { return Some(all) }
        let (skin, hips) = (Girth::of(f, false)?, &all.halves[0]);
        let beside = |a: usize| [0, 1, ROUND / 2 - 1, ROUND / 2, ROUND / 2 + 1, ROUND - 1].contains(&a);
        // Below the hips' joint, where hands hang.
        let low = (0.9 * all.size / hips.step) as usize;
        let out = hips.out.iter().zip(&skin.halves[0].out).take(low).any(|(o, s)| (0..ROUND).any(|a| beside(a) && o[a] > s[a] + 0.08 * all.size));
        out.then_some(all)
    }

    fn of(f: &Figure, worn: bool) -> Option<Girth> {
        let at = |n: &str| f.joints.iter().position(|j| moved::plain(&j.name) == n);
        let g = globals(&f.joints, &f.rest());
        let (hips, chest, neck) = (at("pelvis")?, at("spine_03")?, at("neck_01")?);
        let mut trunk: Vec<bool> = f.joints.iter().map(|j| { let n = moved::plain(&j.name); n == "pelvis" || n.starts_with("spine") || n.starts_with("thigh") }).collect();
        // And what hangs from it: a skirt's own bones.
        for j in 0..trunk.len() { trunk[j] |= f.joints[j].parent.is_some_and(|p| trunk[p]) && !["clavicle", "neck", "calf"].iter().any(|n| moved::plain(&f.joints[j].name).starts_with(n)) }
        let cloth = f.mesh.u32s("worn");
        let of_cloth = |v: usize| cloth.is_some_and(|w| w[v] > 0);
        let size = g[neck].t[2] - g[hips].t[2];
        let split = 0.5 * (g[hips].t[2] + g[chest].t[2]);
        let halves = [(hips, g[hips].t[2] - 0.9 * size, split), (chest, split, g[neck].t[2])].map(|(bone, low, high)| {
            let step = 0.08 * size;
            let n = ((high - low) / step).ceil() as usize + 1;
            let y = g[bone].t[1];
            let mut out = vec![[0f32; ROUND]; n];
            let mut on = |p: V3| {
                if p[2] < low || p[2] > high { return }
                let (z, a) = (((p[2] - low) / step) as usize, sector(p[0], p[1] - y));
                // What a point covers of the round is as wide as the skin's triangles are.
                for z in [z, z + 1] { for a in [a as usize, a as usize + 1] { let o = &mut out[z.min(n - 1)][a % ROUND]; *o = o.max(p[0].hypot(p[1] - y)) } }
            };
            let own = |v: usize| (worn || !of_cloth(v)) && trunk[f.skin[v][0].0 as usize];
            (0..f.skin.len()).filter(|v| own(*v)).for_each(|v| on(f.mesh.positions[v]));
            // And along its edges: a plate of few triangles is as wide as the same one of many.
            for t in f.mesh.tris() {
                for [v, w] in [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]] {
                    let (p, q) = (f.mesh.positions[v as usize], f.mesh.positions[w as usize]);
                    let parts = (len(sub(q, p)) / (0.5 * step)) as usize;
                    if parts == 0 || !own(v as usize) || !own(w as usize) { continue }
                    (1..=parts).for_each(|k| on(lerp(p, q, k as f32 / (parts + 1) as f32)));
                }
            }
            Barrel { bone, low, step, y, out }
        });
        Some(Girth { halves: halves.to_vec(), size })
    }

    /// Whether a ball at a place, seen as it would be at rest, is in the flesh.
    fn holds(&self, rest: &[Trs], g: &[Trs], p: V3, r: f32) -> bool {
        self.halves.iter().any(|b| {
            let q = rest[b.bone].point(turn(inv(g[b.bone].r), sub(p, g[b.bone].t)));
            let z = (q[2] - b.low) / b.step;
            if z < 0. || z >= b.out.len() as f32 { return false }
            q[0].hypot(q[1] - b.y) < b.out[z as usize][sector(q[0], q[1] - b.y) as usize % ROUND] + r
        })
    }
}

/// Turns each upper arm out until its elbow, forearm and hand are clear, evenly over the frames about it.
pub fn clear(f: &Figure, c: &mut Clip) {
    let Some(girth) = &f.girth else { return };
    let rest = globals(&f.joints, &f.rest());
    let at = |n: &str| f.joints.iter().position(|j| moved::plain(&j.name) == n);
    let Some(chest) = at("spine_03") else { return };
    let n = c.frames.len();
    // What hangs is not where it was at rest: a leg set forward or a hip let down brings it out by some centimetres, under the hips' joints.
    let legs: Vec<usize> = if f.sways.is_empty() { Vec::new() } else { ["thigh_l", "thigh_r"].iter().filter_map(|n| at(n)).collect() };
    for (side, s) in [("l", 1f32), ("r", -1.)] {
        let bones = ["upperarm", "lowerarm", "hand", "middle_01", "middle_03"].map(|b| at(&format!("{b}_{side}")));
        let [Some(arm), Some(elbow), Some(hand), ..] = bones else { continue };
        let ends: Vec<(usize, f32)> = [(Some(elbow), 0.10), (Some(hand), 0.06), (bones[3], 0.05), (bones[4], 0.03)].into_iter().filter_map(|(b, r)| b.map(|b| (b, r * girth.size))).collect();
        // And its fingers to their ends, the first and the last of them too: a skirt stands widest where they are.
        let tips: Vec<[usize; 2]> = ["index", "middle", "ring", "pinky"].iter().filter_map(|d| Some([at(&format!("{d}_02_{side}"))?, at(&format!("{d}_03_{side}"))?])).collect();
        let want: Vec<f32> = c.frames.iter().map(|p| {
            let g = globals(&f.joints, p);
            let tips: Vec<V3> = tips.iter().map(|t| { let (a, b) = (g[t[0]].t, g[t[1]].t); add(b, sub(b, a)) }).collect();
            let hips = legs.iter().map(|j| g[*j].t[2]).fold(f32::MIN, f32::max);
            let ahead = turn(qmul(g[chest].r, inv(rest[chest].r)), [0., 1., 0.]);
            let o = g[arm].t;
            let clear = |deg: f32| {
                let q = axis(ahead, -deg.to_radians() * s);
                let mut last = o;
                ends.iter().all(|(b, r)| {
                    let p = add(o, turn(q, sub(g[*b].t, o)));
                    let mid = add(last, sub(p, last).map(|x| x * 0.5));
                    let first = last == o;
                    last = p;
                    !girth.holds(&rest, &g, p, *r) && (first || !girth.holds(&rest, &g, mid, *r))
                }) && tips.iter().all(|t| { let p = add(o, turn(q, sub(*t, o))); !girth.holds(&rest, &g, p, if t[2] < hips { 0.09 } else { 0.02 } * girth.size) })
            };
            (0..=35).map(|i| i as f32 * 2.).find(|d| clear(*d)).unwrap_or(0.)
        }).collect();
        if want.iter().all(|w| *w == 0.) { continue }
        // Over a few frames about each, so that it neither jumps nor dips back in.
        let k = (c.fps * 0.15).ceil().max(1.) as isize;
        let near = |v: &[f32], i: usize, d: isize| v[if c.looped { (i as isize + d).rem_euclid(n as isize - 1).max(0) } else { (i as isize + d).clamp(0, n as isize - 1) } as usize];
        let most: Vec<f32> = (0..n).map(|i| (-k..=k).map(|d| near(&want, i, d)).fold(0., f32::max)).collect();
        let by: Vec<f32> = (0..n).map(|i| (-k..=k).map(|d| near(&most, i, d)).sum::<f32>() / (2 * k + 1) as f32).collect();
        // One that lies on a thigh was put there by the flesh and the cloth as they are in that pose. How far out a trunk is as it stands, its
        // skirt hanging down, says nothing there: leaning over to rise, that skirt is where the knees are, and the hand was sent off its lap.
        let lies = |i: usize| c.lap.get(i).map_or(0., |l| l[usize::from(s < 0.)].clamp(0., 1.));
        let by: Vec<f32> = by.into_iter().enumerate().map(|(i, d)| d * (1. - lies(i))).collect();
        for (p, d) in c.frames.iter_mut().zip(by) {
            if d < 0.01 { continue }
            let g = globals(&f.joints, p);
            let ahead = turn(qmul(g[chest].r, inv(rest[chest].r)), [0., 1., 0.]);
            let up = f.joints[arm].parent.map_or([0., 0., 0., 1.], |u| g[u].r);
            p[arm].r = norm(qmul(inv(up), qmul(axis(ahead, -d.to_radians() * s), g[arm].r)));
        }
    }
}
