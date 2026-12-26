//! What a hand does as it closes that its bones alone do not: fingers side by side press flat on one another until no air is left
//! between them, what bones would put into the palm or the thumb lies on it, and a knuckle keeps its thickness over a sharp bend.
//! One shape a hand, made for the most closed it is in the figure's clips, which every engine plays ([`super::mend`]).

use super::hand::{slots, Hand};
use super::math::{inv, invert, qmul, slerp, turn, Trs, Q};
use super::{blend, globals, Figure, Morph};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// How far a finger is bent in all, degrees from rest: where it begins to be a fist's, and where it is one.
const BENT: [f32; 2] = [165., 235.];
/// Air between two fingers that they close, all of it up to the first and none from the second, metres on a grown man.
const AIR: [f32; 2] = [0.0055, 0.0095];
/// The same within one finger, whose end lies along its first bone: the flesh of both fills what its bones leave there.
const COIL: [f32; 2] = [0.0120, 0.0170];
/// Deeper than this under another's skin it is not one that crossed it, but the far side of what lies on it.
const DEEP: f32 = 0.0035;
/// The most a place of the skin goes.
const MOST: f32 = 0.0065;
const TIMES: usize = 24;

fn ease(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

/// How much of a fist a hand is: as much as the finger that is bent least.
fn much(f: &Figure, h: &Hand, pose: &[Trs]) -> f32 {
    let bent = |d: usize| -> f32 {
        h.digits[d].iter().flat_map(|x| &x.joints).map(|j| { let q: Q = qmul(inv(f.joints[*j].rest.r), pose[*j].r); 2. * q[3].abs().min(1.).acos().to_degrees() }).sum()
    };
    let least = (1..5).filter(|d| h.digits[*d].is_some()).map(bent).fold(f32::MAX, f32::min);
    ease((least - BENT[0]) / (BENT[1] - BENT[0]))
}

/// Whose a point is: a digit's 0 to 4, or 5 of the palm.
fn whose(by: &[f32; 16]) -> usize { (0..5).find(|d| by[1 + d * 3..4 + d * 3].iter().sum::<f32>() > 0.5).unwrap_or(5) }

/// Skin that is open where the rest of the hand begins: past its rim there is no inside to it.
struct Wall { tree: Bvh, rim: Vec<bool> }

impl Wall {
    /// Which of its faces lie at a rim.
    fn rim(tris: &[[u32; 3]]) -> Vec<bool> {
        let mut n: std::collections::HashMap<[u32; 2], u8> = Default::default();
        let edge = |t: &[u32; 3], i: usize| { let (a, b) = (t[i], t[(i + 1) % 3]); [a.min(b), a.max(b)] };
        for t in tris { for i in 0..3 { *n.entry(edge(t, i)).or_default() += 1 } }
        tris.iter().map(|t| (0..3).any(|i| n[&edge(t, i)] < 2)).collect()
    }

    fn new(tris: &[[u32; 3]], at: &[V3], rim: &[bool]) -> Wall { Wall { tree: Bvh::new(tris.iter().map(|t| t.map(|v| at[v as usize])).collect()), rim: rim.to_vec() } }

    /// The nearest place of it and the way out there, unless that is its rim or looks where the skin at `p` does.
    fn near(&self, p: V3, n: V3, most: f32) -> Option<(f32, V3, V3)> {
        let (far, q, t) = self.tree.nearest(p, most)?;
        if self.rim[t as usize] { return None }
        let [a, b, c] = self.tree.triangles()[t as usize];
        let out = unit(cross(sub(b, a), sub(c, a)));
        (dot(out, n) < -0.25 && far > 1e-7).then_some((far, sub(q, p), out))
    }
}

/// The shape of one hand in the pose it is closed in.
fn shape(f: &Figure, h: &Hand, pose: &[Trs]) -> Vec<(u32, V3)> {
    let k = h.k;
    let slot = slots(f, h.joint, &h.digits);
    let on: Vec<(u32, [f32; 16])> = f.skin.iter().enumerate().filter_map(|(v, s)| {
        let mut by = [0f32; 16];
        s.iter().for_each(|(j, w)| if let Some(s) = slot[*j as usize] { by[s as usize] += w });
        (by.iter().sum::<f32>() > 0.6).then_some((v as u32, by))
    }).collect();
    let mut mine = vec![u32::MAX; f.mesh.vertices()];
    on.iter().enumerate().for_each(|(i, x)| mine[x.0 as usize] = i as u32);
    let worn = f.mesh.u32s("worn");
    let tris: Vec<[u32; 3]> = f.mesh.tris().enumerate().filter(|(t, _)| worn.is_none_or(|w| w[*t] == 0)).map(|(_, t)| t.map(|v| mine[v as usize])).filter(|t| t.iter().all(|v| *v != u32::MAX)).collect();
    let mut bare = vec![false; on.len()];
    tris.iter().flatten().for_each(|v| bare[*v as usize] = true);
    // In a glove it is the glove that shows.
    if bare.iter().filter(|b| **b).count() * 2 < on.len() { return Vec::new() }
    let own: Vec<usize> = on.iter().map(|x| whose(&x.1)).collect();
    let by = f.moves(pose);
    let was: Vec<V3> = on.iter().map(|(v, _)| blend(&by, &f.skin[*v as usize]).point(f.mesh.positions[*v as usize])).collect();
    let mut at = was.clone();
    // ---- a knuckle's back goes round the joint, where skin that is shared out goes straight across it
    let (rest, now) = (globals(&f.joints, &f.rest()), globals(&f.joints, pose));
    let turned = |j: usize| qmul(now[j].r, inv(rest[j].r));
    let halves = f.driven.iter().any(|d| { let j = d.follows().0; h.digits[1..].iter().flatten().any(|x| x.joints.contains(&j)) });
    if !halves {
        let back = mul(h.palm, -1.);
        for (i, (v, s)) in on.iter().enumerate() {
            let d = own[i];
            for (dd, x) in h.digits.iter().enumerate().skip(1).filter_map(|(d, x)| Some((d, x.as_ref()?))) {
                if d != dd && d != 5 { continue }
                for (n, j) in x.joints.iter().enumerate() {
                    let (a, b) = (if n == 0 { 0 } else { dd * 3 + n }, 1 + dd * 3 + n);
                    let (wa, wb) = (s[a], s[b]);
                    if wa < 0.02 || wb < 0.02 || wa + wb < 0.9 { continue }
                    let from = sub(f.mesh.positions[*v as usize], rest[*j].t);
                    let much = ease(dot(from, back) / (0.5 * x.thick)) * 4. * wa * wb / (wa + wb).powi(2);
                    let Some(up) = f.joints[*j].parent.filter(|_| much > 0.) else { continue };
                    let q = slerp(turned(up), turned(*j), wb / (wa + wb));
                    let to = add(now[*j].t, turn(q, from));
                    at[i] = add(at[i], mul(sub(to, at[i]), much.min(1.) * 0.85));
                }
            }
        }
    }
    // ---- what lies side by side is pressed together, and what crosses is parted
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); on.len()];
    for t in &tris { for i in 0..3 { let (a, b) = (t[i], t[(i + 1) % 3]); near[a as usize].push(b); near[b as usize].push(a) } }
    let of = |d: usize| -> Vec<[u32; 3]> { tris.iter().filter(|t| t.iter().all(|v| own[*v as usize] == d)).copied().collect() };
    let parts: Vec<Vec<[u32; 3]>> = (0..6).map(of).collect();
    // Which bone of its finger a point is on, 0 to 2.
    let bone: Vec<usize> = on.iter().zip(&own).map(|(x, d)| if *d == 5 { 3 } else { (0..3).max_by(|a, b| x.1[1 + d * 3 + a].total_cmp(&x.1[1 + d * 3 + b])).unwrap_or(0) }).collect();
    let coil: Vec<[Vec<[u32; 3]>; 2]> = (0..5).map(|d| [0, 2].map(|b| if d == 0 { Vec::new() } else { parts[d].iter().filter(|t| t.iter().all(|v| bone[*v as usize] == b)).copied().collect() })).collect();
    let rims: Vec<Vec<bool>> = parts.iter().map(|p| Wall::rim(p)).collect();
    let coil_rims: Vec<[Vec<bool>; 2]> = coil.iter().map(|c| [Wall::rim(&c[0]), Wall::rim(&c[1])]).collect();
    let start = at.clone();
    for time in 0..TIMES {
        let mut up = vec![[0f32; 3]; at.len()];
        for t in &tris { let [a, b, c] = t.map(|v| at[v as usize]); let n = cross(sub(b, a), sub(c, a)); t.iter().for_each(|v| up[*v as usize] = add(up[*v as usize], n)) }
        let walls: Vec<Wall> = parts.iter().zip(&rims).map(|(p, r)| Wall::new(p, &at, r)).collect();
        let coils: Vec<[Wall; 2]> = coil.iter().zip(&coil_rims).map(|(c, r)| [0, 1].map(|i| Wall::new(&c[i], &at, &r[i]))).collect();
        let mut by: Vec<V3> = (0..at.len()).into_par_iter().map(|i| {
            let d = own[i];
            // The palm lies still.
            if !bare[i] || d == 5 { return [0.; 3] }
            let (p, n) = (at[i], unit(up[i]));
            let mut go = [0f32; 3];
            // Into what it has crossed no more; and over air as far as that is to be closed, if it looks that way.
            let mut meet = |wall: &Wall, air: [f32; 2], share: f32, closes: bool| {
                let Some((far, to, out)) = wall.near(p, n, air[1] * k) else { return };
                let much = if dot(to, out) > 0. { if far < DEEP * k { 1. } else { 0. } } else if closes { ease((dot(to, n) / far - 0.35) / 0.35) * (1. - ease((far / k - air[0]) / (air[1] - air[0]))) } else { 0. };
                go = add(go, mul(to, share * much));
            };
            for (o, wall) in walls.iter().enumerate().filter(|(o, _)| *o != d) {
                // Neighbours alone close the air between them.
                meet(wall, AIR, if o == 5 { 0.9 } else { 0.5 }, d > 0 && o > 0 && o < 5 && d.abs_diff(o) == 1);
            }
            // A finger's end and its first bone, on each other.
            if d > 0 && bone[i] != 1 { meet(&coils[d][usize::from(bone[i] == 0)], COIL, 0.4, true) }
            go
        }).collect();
        // The skin round it goes along: less and less, so that the last of it lies as it was put.
        for _ in 0..if time + 6 < TIMES { 4 } else { 1 } {
            by = (0..by.len()).into_par_iter().map(|i| {
                let (s, n) = near[i].iter().fold(([0f32; 3], 0f32), |(s, n), j| (add(s, by[*j as usize]), n + 1.));
                if n == 0. { by[i] } else { add(mul(by[i], 0.6), mul(s, 0.4 / n)) }
            }).collect();
        }
        for i in 0..at.len() {
            let d = sub(add(at[i], by[i]), start[i]);
            let l = len(d);
            at[i] = add(start[i], if l > MOST * k { mul(d, MOST * k / l) } else { d });
        }
    }
    (0..at.len()).filter(|i| bare[*i]).filter_map(|i| {
        let v = on[i].0;
        let back = invert(&blend(&by, &f.skin[v as usize]));
        let (d, far) = (sub(back.point(at[i]), back.point(was[i])), 1.5 * len(sub(at[i], was[i])));
        let d = if len(d) > far { mul(d, far / len(d)) } else { d };
        (len(d) > 5e-5 * k).then_some((v, d))
    }).collect()
}

/// The shapes of its hands, and how much of each every frame of every clip has.
pub fn clenched(f: &Figure) -> (Vec<Morph>, Vec<Vec<Vec<f32>>>) {
    let mut amounts: Vec<Vec<Vec<f32>>> = f.clips.iter().map(|c| vec![Vec::new(); c.frames.len()]).collect();
    let mut shapes = Vec::new();
    for s in ["l", "r"] {
        let Ok(h) = Hand::of(f, s, &[]) else { continue };
        if h.together || h.digits[1..].iter().any(Option::is_none) || h.skin.len() < 400 { continue }
        let all: Vec<Vec<f32>> = f.clips.iter().map(|c| c.frames.iter().map(|p| much(f, &h, p)).collect()).collect();
        // The first frame of those most closed.
        let Some((c, i, most)) = all.iter().enumerate().flat_map(|(c, x)| x.iter().enumerate().map(move |(i, m)| (c, i, *m))).fold(None, |a: Option<(usize, usize, f32)>, b| if a.is_none_or(|a| b.2 > a.2 + 1e-3) { Some(b) } else { a }) else { continue };
        if most < 0.05 { continue }
        let moves = shape(f, &h, &f.clips[c].frames[i]);
        if moves.is_empty() { continue }
        shapes.push(Morph { name: format!("{}fist_{s}", super::mend::NAME), moves });
        amounts.iter_mut().zip(&all).for_each(|(c, x)| c.iter_mut().zip(x).for_each(|(a, m)| a.push(((m / most).min(1.) * 1e3).round() / 1e3)));
    }
    (shapes, amounts)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_fists_fingers_lie_on_one_another() {
        let e = crate::engine::Engine::default();
        let r = e.recipe("t.star", "f = Figure('A')\nf.human(masc=1)\nf.done()\nc = f.clip('Fist', .2)\nc.hand('hand_l', 'fist', fade=.02)\n").unwrap();
        let made = e.figures(None, &r, &[]).unwrap();
        let f = &made[0].figure;
        let c = f.clip("Fist").unwrap();
        let m = f.morphs.iter().position(|m| m.name == "fold_fist_l").expect("a shape for the hand that closes");
        assert!(!f.morphs.iter().any(|m| m.name == "fold_fist_r"), "none for the one that does not");
        let last = c.frames.len() / 2;
        assert!(c.morphs[last][m] > 0.95);
        let h = Hand::of(f, "l", &[]).unwrap();
        let slot = slots(f, h.joint, &h.digits);
        let most = |v: usize| f.skin[v].iter().max_by(|a, b| a.1.total_cmp(&b.1)).and_then(|x| slot[x.0 as usize]).unwrap_or(0);
        // How much of the middle bone of the middle finger lies on the ring finger: within a millimetre of its skin.
        let meets = |amounts: &[f32]| {
            let at = f.posed(&c.frames[last], amounts);
            let ring = Bvh::new(f.mesh.tris().filter(|t| t.iter().all(|v| (10..13).contains(&most(*v as usize)))).map(|t| t.map(|v| at[v as usize])).collect());
            let own: Vec<usize> = (0..at.len()).filter(|v| most(*v) == 8).collect();
            own.iter().filter(|v| ring.nearest(at[**v], 0.001).is_some()).count() as f32 / own.len() as f32
        };
        let (with, without) = (meets(&c.morphs[last]), meets(&vec![0.; f.morphs.len()]));
        assert!(with > 0.15 && with > without + 0.04, "{with} of it with the shape, {without} without");
    }
}
