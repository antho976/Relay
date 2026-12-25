//! Hands kept out of the body: where an arm's way would take a hand into the trunk, a thigh or the
//! head, the hand goes round it, eased in and out, so one that means to rest there rests on the skin.

use super::super::act::{bend, limb, turned_to};
use super::super::math::{between, norm, qmul, Trs};
use super::super::moved::plain;
use super::super::{globals, motion, Clip, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// A point of a face: its corners, and how much of each.
type Dot = ([u32; 3], [f32; 3]);

/// Shoulder, elbow and hand; points of the hand's skin and of what it holds; the line of that; which side.
type Armed = ([usize; 3], Vec<Dot>, Vec<V3>, usize);

/// How far out an arm goes as it is asked, of its length, and how far it goes at most to be out of the way of something.
const SOFT: f32 = 0.88;
const MOST: f32 = 0.965;

fn put(at: &[V3], d: &Dot) -> V3 { (0..3).fold([0.; 3], |s, k| add(s, mul(at[d.0[k] as usize], d.1[k]))) }

/// Points spread over what hangs at a hand and is not of it: a box has corners only, and goes in by its sides too.
fn spread(f: &Figure, owner: &[usize], mine: impl Fn(usize) -> bool) -> Vec<Dot> {
    let faces: Vec<[u32; 3]> = f.mesh.tris().filter(|t| t.iter().all(|v| owner.get(*v as usize).is_some_and(|o| mine(*o)))).collect();
    let at = |v: u32| f.mesh.positions[v as usize];
    let area = |t: &[u32; 3]| len(cross(sub(at(t[1]), at(t[0])), sub(at(t[2]), at(t[0])))) / 2.;
    let step = (faces.iter().map(area).sum::<f32>() / 90.).sqrt().max(1e-5);
    let mut out: Vec<Dot> = Vec::new();
    for t in &faces {
        let n = ((0..3).map(|k| len(sub(at(t[(k + 1) % 3]), at(t[k])))).fold(0., f32::max) / step).ceil().clamp(1., 24.) as usize;
        for i in 0..=n { for k in 0..=n - i { let (a, b) = (i as f32 / n as f32, k as f32 / n as f32); out.push((*t, [a, b, 1. - a - b])) } }
    }
    let every = out.len().div_ceil(160).max(1);
    out.into_iter().step_by(every).collect()
}

/// Which of some points is deepest in a skin: how far, the nearest way out, itself, and by which face.
fn deepest(tree: &Bvh, of: impl Iterator<Item = V3>, scale: f32) -> Option<(f32, V3, V3, u32)> {
    let mut deep: Vec<(f32, V3, V3, u32)> = of.filter_map(|p| {
        let (d, q, k) = tree.nearest(p, 0.2 * scale)?;
        // By its nearest face first: only what may be inside is asked the slow way.
        let [a, b, c] = tree.triangles()[k as usize];
        (d > 0.006 * scale && dot(sub(q, p), cross(sub(b, a), sub(c, a))) > 0.).then_some((d, q, p, k))
    }).collect();
    deep.sort_by(|a, b| b.0.total_cmp(&a.0));
    deep.into_iter().find(|d| motion::around(tree.triangles(), d.2) > 0.5)
}

/// The bone of a trunk or a leg that a point is nearest to: at a groin or an armpit the skin about it is as much another's.
fn within(f: &Figure, pose: &[Trs], p: V3) -> Option<usize> {
    let g = globals(&f.joints, pose);
    let kind = |j: usize| { let n = plain(&f.joints[j].name); ["pelvis", "spine", "neck", "head", "thigh", "calf", "foot"].iter().position(|k| n.starts_with(k)).filter(|_| !n.contains("twist")) };
    (0..g.len()).filter_map(|j| {
        let k = kind(j)?;
        // Down to the next of its line: the hips end where a thigh begins.
        let end = (0..g.len()).find(|c| f.joints[*c].parent == Some(j) && kind(*c).is_some_and(|n| n >= k && !(k == 0 && n == 4))).map_or(g[j].t, |c| g[c].t);
        let line = sub(end, g[j].t);
        let along = (dot(sub(p, g[j].t), line) / dot(line, line).max(1e-9)).clamp(0., 1.);
        Some((len(sub(p, add(g[j].t, mul(line, along)))), j))
    }).min_by(|a, b| a.0.total_cmp(&b.0)).map(|x| x.1)
}

/// What hangs at a hand, looked at against all of the body but that arm: how deep it goes at most, when, and into which bone.
pub fn sunk(f: &Figure, frames: &[Vec<Trs>], hand: usize) -> Option<(f32, usize, usize)> {
    let owner: Vec<usize> = f.skin.iter().map(|h| h[0].0 as usize).collect();
    let (up, _) = limb(f, hand)?;
    let digit = |j: usize| j == hand || { let n = plain(&f.joints[j].name); ["thumb", "index", "middle", "ring", "pinky"].iter().any(|k| n.starts_with(k)) };
    // What swings from it on a chain is kept off the body as it swings.
    let swings = crate::rig::swing::added(f);
    let hangs = |j: usize| motion::under(f, j, hand) && !digit(j) && !swings[j];
    let body = |j: usize| !motion::under(f, j, up) && !digit(j) && !plain(&f.joints[j].name).starts_with("hand");
    let faces: Vec<[u32; 3]> = f.mesh.tris().filter(|t| t.iter().all(|v| owner.get(*v as usize).is_some_and(|o| body(*o)))).collect();
    let pts = spread(f, &owner, hangs);
    if faces.len() < 50 || pts.is_empty() { return None }
    let scale = motion::scale_of(&globals(&f.joints, &f.rest()));
    let step = frames.len().div_ceil(16).max(1);
    let all: Vec<Option<(f32, usize, usize)>> = (0..frames.len()).into_par_iter().step_by(step).map(|i| {
        let at = f.posed(&frames[i], &[]);
        let tree = Bvh::new(faces.iter().map(|t| t.map(|v| at[v as usize])).collect());
        deepest(&tree, pts.iter().map(|d| put(&at, d)), scale).map(|(d, _, p, k)| (d, i, within(f, &frames[i], p).unwrap_or(owner[faces[k as usize][0] as usize])))
    }).collect();
    all.into_iter().flatten().max_by(|a, b| a.0.total_cmp(&b.0)).filter(|x| x.0 > 0.01 * scale)
}

/// Of `frames`; `busy` hands are left as they are, the others moved by `much` of a side at a frame. What a hand holds, a blade or a staff, is kept out too.
pub fn hands(f: &Figure, frames: &mut [Vec<Trs>], fps: f32, looped: bool, busy: [bool; 2], much: impl Fn(usize, usize) -> f32 + Sync) { off(f, frames, fps, looped, busy, false, much) }

/// The same for arms that swing as it walks: all of the arm goes out to its side from the shoulder, as folded as it was, so that a
/// hand by a thigh is never sent round it by whichever way is the nearest just then.
pub fn swinging(f: &Figure, frames: &mut [Vec<Trs>], fps: f32, looped: bool, busy: [bool; 2], much: impl Fn(usize, usize) -> f32 + Sync) { off(f, frames, fps, looped, busy, true, much) }

fn off(f: &Figure, frames: &mut [Vec<Trs>], fps: f32, looped: bool, busy: [bool; 2], swings: bool, much: impl Fn(usize, usize) -> f32 + Sync) {
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name).to_string()).collect();
    let trunk: Vec<bool> = names.iter().map(|n| ["pelvis", "spine", "neck", "head", "thigh", "calf"].iter().any(|k| n.starts_with(k))).collect();
    let owner: Vec<usize> = f.skin.iter().map(|h| h[0].0 as usize).collect();
    // Of what is worn its outer side: what is between that and its lining would be out of both.
    let (worn, swing) = (f.mesh.u32s("worn"), f.mesh.u32s("swing"));
    let side = |k: usize| worn.map_or(0, |w| w[k]);
    let mine = crate::rig::swing::added(f);
    // What hangs free is by itself, whether it has bones to swing by yet or not.
    let loose = |k: usize, t: &[u32; 3]| swing.is_some_and(|s| s[k] > 0) || t.iter().any(|v| owner.get(*v as usize).is_some_and(|o| mine[*o]));
    let on = |t: &[u32; 3]| t.iter().all(|v| owner.get(*v as usize).is_some_and(|o| trunk[*o] || mine[*o]));
    let faces: Vec<[u32; 3]> = f.mesh.tris().enumerate().filter(|(k, t)| side(*k) % 2 == 0 && on(t) && !loose(*k, t)).map(|x| x.1).collect();
    if frames.len() < 2 { return }
    let scale = motion::scale_of(&globals(&f.joints, &f.rest()));
    let rest = globals(&f.joints, &f.rest());
    // A skirt hangs about the legs while those hang down: its outer side, and all of it when one sits.
    let hung: Vec<(usize, [u32; 3])> = f.mesh.tris().enumerate().filter(|(k, t)| on(t) && loose(*k, t)).collect();
    if faces.len() + hung.len() < 50 { return }
    let skirt: Vec<[u32; 3]> = names.iter().position(|n| n == "pelvis").map_or(Vec::new(), |hips| {
        let at = |v: u32| f.mesh.positions[v as usize];
        // What is no garment does not say which side of it is out: the one that looks away from the middle.
        hung.iter().filter(|(k, t)| match side(*k) {
            0 => { let (p, n) = (at(t[0]), cross(sub(at(t[1]), at(t[0])), sub(at(t[2]), at(t[0])))); n[0] * (p[0] - rest[hips].t[0]) + n[1] * (p[1] - rest[hips].t[1]) > 0. }
            w => w % 2 == 0,
        }).map(|x| x.1).collect()
    });
    let legs: Vec<[usize; 2]> = ["l", "r"].iter().filter_map(|s| Some([names.iter().position(|n| *n == format!("thigh_{s}"))?, names.iter().position(|n| *n == format!("calf_{s}"))?])).collect();
    let arms: Vec<Armed> = [("hand_l", busy[0], 0), ("hand_r", busy[1], 1)].iter().filter(|h| !h.1).filter_map(|h| {
        let j = names.iter().position(|n| n == h.0)?;
        let (up, mid) = limb(f, j)?;
        let held = f.holds.iter().find(|h| h.hand.joint == j).and_then(|h| h.on.as_ref());
        // All down its middle, from past the hand.
        let long = held.map_or(Vec::new(), |o| {
            let s = &o.grip.shape;
            (1..=28).flat_map(|i| { let x = i as f32 / 28.; [s.ends[0] * x, -s.ends[1] * x] }).filter(|x| x.abs() > 0.05 * scale).map(|x| Trs::HERE.from(&rest[j]).point(add(s.at, mul(s.ways[0], x)))).collect()
        });
        // Its own skin, and what it holds.
        let digit = |o: usize| o == j || ["thumb", "index", "middle", "ring", "pinky"].iter().any(|k| names[o].starts_with(k));
        let own: Vec<u32> = (0..owner.len()).filter(|v| motion::under(f, owner[*v], j) && digit(owner[*v])).map(|v| v as u32).collect();
        let step = own.len().div_ceil(160).max(1);
        let mut pts: Vec<Dot> = own.into_iter().step_by(step).map(|v| ([v; 3], [1., 0., 0.])).collect();
        pts.extend(spread(f, &owner, |o| motion::under(f, o, j) && !digit(o)));
        Some(([up, mid, j], pts, long, h.2))
    }).collect();
    if arms.is_empty() { return }
    let find = |n: &str| names.iter().position(|x| x == n);
    let shoulders = find("upperarm_l").zip(find("upperarm_r")).map(|(l, r)| [l, r]);
    let n = frames.len();
    let r = ((0.16 * scale.sqrt() * fps).round() as i64).max(1);
    let mut look: Vec<bool> = (0..n).map(|i| i % 2 == 0 || i + 1 == n).collect();
    for _ in 0..12 {
        // How far each is in, and the nearest way out.
        let need: Vec<Vec<V3>> = frames.par_iter().zip(&look).enumerate().map(|(i, (p, look))| {
            if !look { return vec![[0.; 3]; arms.len()] }
            let at = f.posed(p, &[]);
            let stands = !skirt.is_empty() && { let g = globals(&f.joints, p); legs.iter().all(|l| unit(sub(g[l[1]].t, g[l[0]].t))[2] < -0.8) };
            let tree = Bvh::new(faces.iter().chain(skirt.iter().filter(|_| stands)).chain(hung.iter().map(|x| &x.1).filter(|_| !stands)).map(|t| t.map(|v| at[v as usize])).collect());
            let g = if swings || arms.iter().any(|a| !a.2.is_empty()) { globals(&f.joints, p) } else { Vec::new() };
            arms.iter().map(|(line, pts, long, k)| {
                if much(*k, i) <= 0. { return [0.; 3] }
                let all = pts.iter().map(|d| put(&at, d)).chain(long.iter().map(|p| g[line[2]].point(*p)));
                deepest(&tree, all, scale).map_or([0.; 3], |(d, q, p, _)| {
                    let out = unit(sub(q, p));
                    let (Some([l, r]), true) = (shoulders, swings) else { return mul(out, d) };
                    let side = mul(unit(sub(g[l].t, g[r].t)), if *k == 0 { 1. } else { -1. });
                    let more = ((dot(out, side) + 0.2) / 0.5).clamp(0., 1.);
                    let way = unit(add(out, mul(side, 1.5 * more * more * (3. - 2. * more))));
                    mul(way, d / dot(out, way).max(0.35))
                })
            }).collect()
        }).collect();
        if need.iter().flatten().all(|v| len(*v) == 0.) { break }
        let index = |i: i64| if looped { i.rem_euclid(n as i64 - 1) as usize } else { i.clamp(0, n as i64 - 1) as usize };
        let mut next = vec![false; n];
        for (a, (line, _, long, side)) in arms.iter().enumerate() {
            // As much as it needs at the most near a time, eased, along the ways out about it.
            let most: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|j| len(need[index(i + j)][a])).fold(0., f32::max)).collect();
            let ways: Vec<V3> = (0..n as i64).map(|i| {
                let way = (-2 * r..=2 * r).fold([0f32; 3], |way, j| add(way, mul(need[index(i + j)][a], (2 * r + 1 - j.abs()) as f32)));
                if len(way) < 1e-7 { [0.; 3] } else { unit(way) }
            }).collect();
            // Where its own way out is another, a little more of it, and of what is beside it: every other frame is looked at.
            let more: Vec<f32> = need.iter().zip(&ways).map(|(o, way)| if len(o[a]) > 0. && len(*way) > 0. { 1. / dot(*way, unit(o[a])).clamp(0.6, 1.) } else { 1. }).collect();
            let near = |v: &[f32], i: i64, k: i64| (-k..=k).map(|j| v[index(i + j)]).fold(0., f32::max);
            let more: Vec<f32> = (0..n as i64).map(|i| near(&more, i, 2)).collect();
            let by: Vec<V3> = (0..n as i64).map(|i| {
                let (mut far, mut all) = (0f32, 0f32);
                for j in -r..=r { let (w, k) = ((r + 1 - j.abs()) as f32, index(i + j)); far += most[k] * more[k] * w; all += w }
                mul(ways[i as usize], far / all)
            }).collect();
            // Where the way out goes over from one side of a hand to the other, by a hip now and in the skirt behind it then, it is as far off on
            // both: the hand goes across from the one to the other, and is not there in a frame. Only for one
            // who stands and hardly moves it: in a blow it is elsewhere by then, and what lies on a lap or a floor is held there by more than the way out.
            let (at, up): (Vec<V3>, Vec<bool>) = frames.par_iter().map(|p| { let g = globals(&f.joints, p); (g[line[2]].t, legs.iter().all(|l| unit(sub(g[l[1]].t, g[l[0]].t))[2] < -0.8)) }).unzip();
            let fast: Vec<f32> = (0..n as i64).map(|i| { let (a, b) = (index(i), index(i + 1)); if b == a || looped && b < a { 0. } else { len(sub(at[b], at[a])) * fps / scale } }).collect();
            let by: Vec<V3> = (0..n as i64).map(|i| {
                let (mut to, mut all) = ([0f32; 3], 0f32);
                for j in -r..=r { let w = (r + 1 - j.abs()) as f32; to = add(to, mul(by[index(i + j)], w)); all += w }
                let turns = (-r..r).map(|j| (ways[index(i + j)], ways[index(i + j + 1)])).filter(|(a, b)| len(*a) > 0. && len(*b) > 0.).map(|(a, b)| dot(a, b)).fold(1f32, f32::min);
                let still = if up[i as usize] { (1. - (near(&fast, i, r) - 1.).clamp(0., 1.)) * ((0.95 - turns) / 0.25).clamp(0., 1.) } else { 0. };
                mul(add(mul(to, still / all), mul(by[i as usize], 1. - still)), much(*side, i as usize))
            }).collect();
            for (i, p) in frames.iter_mut().enumerate().filter(|(i, _)| len(by[*i]) > 2e-4) {
                let j = line[2];
                let g = globals(&f.joints, p);
                if swings {
                    let from = g[line[0]].t;
                    turned_to(f, p, line[0], norm(qmul(between(sub(g[j].t, from), sub(add(g[j].t, by[i]), from)), g[line[0]].r)), 1.);
                    // A blade hangs on as it hung; a bare hand goes with its arm.
                    if !long.is_empty() { turned_to(f, p, j, g[j].r, 1.) }
                } else {
                    // No further than an arm goes that is still bent: one sent out past its length is pulled straight, and its elbow snaps as
                    // it is let go of again.
                    let from = g[line[0]].t;
                    let (to, long) = (sub(add(g[j].t, by[i]), from), len(sub(g[line[1]].t, from)) + len(sub(g[j].t, g[line[1]].t)));
                    let far = len(to);
                    let most = if far > SOFT * long { long * (SOFT + (MOST - SOFT) * (1. - (-(far / long - SOFT) / (MOST - SOFT)).exp())) } else { far }.max(far.min(len(sub(g[j].t, from))));
                    bend(f, p, *line, add(from, mul(to, most / far.max(1e-6))), None, 1., 0.);
                    turned_to(f, p, j, g[j].r, 1.);
                }
                next[i] = true;
            }
        }
        look = next.iter().enumerate().map(|(i, n)| *n && look[i]).collect();
    }
}

/// A hand that comes to a thing or leaves it goes over what that stands on, not through it. `on`: how much it may be moved, a frame.
pub fn over(f: &Figure, c: &mut Clip, line: [usize; 3], but: Option<usize>, on: impl Fn(usize) -> f32) {
    let n = c.frames.len();
    let size = motion::scale_of(&globals(&f.joints, &f.rest()));
    let bones: Vec<usize> = (0..f.joints.len()).filter(|j| motion::under(f, *j, line[2])).collect();
    let round = 0.011 * size;
    let up: Vec<V3> = (0..n).map(|i| {
        if on(i) <= 0. { return [0.; 3] }
        let g = globals(&f.joints, &c.frames[i]);
        let mut most = [0f32; 3];
        for j in &bones {
            // The bone and the tip past it.
            let q = f.joints[*j].parent.map_or(g[*j].t, |k| g[k].t);
            for p in [g[*j].t, add(g[*j].t, mul(sub(g[*j].t, q), if bones.iter().any(|k| f.joints[*k].parent == Some(*j)) { 0. } else { 0.7 }))] {
                for of in (0..=c.stage.things.len()).filter(|k| but.is_none_or(|b| b + 1 != *k)) {
                    if let Some(o) = c.stage.from(of, p, round) {
                        // Out of a table by its top, however thin that is.
                        if let Some(z) = c.stage.under(of, add(p, [0., 0., 0.12 * size])).filter(|z| *z + round > p[2]) { if z + round - p[2] > len(most) { most = [0., 0., z + round - p[2]] } continue }
                        let d = round - o.far; if d > len(most) { most = mul(o.out, d.min(0.12 * size)) } }
                }
            }
        }
        most
    }).collect();
    if up.iter().all(|v| len(*v) == 0.) { return }
    let r = ((0.1 * size.sqrt() * c.fps).round() as i64).max(1);
    let at = |i: i64| i.clamp(0, n as i64 - 1) as usize;
    let most: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|j| len(up[at(i + j)])).fold(0., f32::max)).collect();
    for i in 0..n {
        let (mut way, mut far, mut all) = ([0f32; 3], 0f32, 0f32);
        for j in -r..=r { let (w, k) = ((r + 1 - j.abs()) as f32, at(i as i64 + j)); way = add(way, mul(up[k], w)); far += most[k] * w; all += w }
        let much = on(i);
        if len(way) < 1e-7 || much <= 0. { continue }
        let p = &mut c.frames[i];
        let g = globals(&f.joints, p)[line[2]];
        bend(f, p, line, add(g.t, mul(unit(way), far / all * much)), None, 1., 0.);
        turned_to(f, p, line[2], g.r, 1.);
    }
}
