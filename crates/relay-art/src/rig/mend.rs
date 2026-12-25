//! Clothes in deep poses, put right where no share of any bone does it: a buttock that comes through
//! its trousers as it sits, a knee through the cloth stretched over it. What each frame of a clip
//! still needs is a push of the cloth out from the body; a few of those pushes, each a shape
//! (morph target) with an amount a frame, are kept with the figure, and every engine plays them.

use super::poke::{outers, seen, through, Outer};
use super::{Clip, Figure, Morph};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::collections::HashMap;

/// Most shapes a figure is given for this.
const MOST: usize = 12;
/// A push is at least this wide round what comes through, and lets the cloth clear it by so much.
const WIDE: f32 = 0.035;
const CLEAR: f32 = 0.004;
/// Cloth that is further behind than this is not pushed out through the limb: it would come out in spikes.
const FAR: f32 = 0.05;
/// What is beside a point that is pushed out goes out less by at most this much of the way to it: more would draw the cloth apart.
const SLOPE: f32 = 0.6;
/// Less than this left does not show.
const LEFT: f32 = 0.0025;
/// What the shapes are named, a number after it.
pub const NAME: &str = "fold_";

/// The pushes of one frame, in the space of the figure at rest.
type Push = HashMap<u32, V3>;

/// The shapes, of the figure and of each sparser version, and how much of each every frame of every clip has.
#[derive(Default, serde::Serialize, serde::Deserialize)]
pub struct Mended {
    shapes: Vec<Morph>,
    lods: Vec<Vec<Morph>>,
    amounts: Vec<Vec<Vec<f32>>>,
    /// The faces of the figure and of each sparser version that are never seen ([`super::hide`]): they go first.
    gone: Vec<Vec<usize>>,
}

impl Mended {
    /// Whether faces go.
    pub fn takes(&self) -> bool { self.gone.iter().any(|g| !g.is_empty()) }

    /// Puts them on the figure they were made for.
    pub fn onto(&self, f: &mut Figure, lods: &mut [Figure]) {
        for (f, gone) in std::iter::once(&mut *f).chain(&mut *lods).zip(&self.gone).filter(|x| !x.1.is_empty()) { *f = f.with_faces(|t| gone.binary_search(&t).is_err()) }
        if self.shapes.is_empty() { return }
        for (c, a) in f.clips.iter_mut().zip(&self.amounts) {
            if c.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; c.frames.len()] }
            c.morphs.iter_mut().zip(a).for_each(|(m, a)| m.extend(a));
        }
        f.morphs.extend(self.shapes.iter().cloned());
        lods.iter_mut().zip(&self.lods).for_each(|(l, m)| l.morphs.extend(m.iter().cloned()));
    }
}

/// The faces of its clothes and under them that go, and the shapes the rest needs in its clips.
pub fn mend(f: &Figure, lods: &[Figure]) -> Mended {
    if f.clips.is_empty() || f.mesh.u32s("worn").is_none_or(|w| w.iter().all(|w| *w == 0)) { return Mended::default() }
    let gone: Vec<Vec<usize>> = std::iter::once(f).chain(lods).map(|l| super::hide::never(l, &f.clips)).collect();
    let less = |f: &Figure, gone: &[usize]| if gone.is_empty() { f.clone() } else { f.with_faces(|t| gone.binary_search(&t).is_err()) };
    let (f, lods): (Figure, Vec<Figure>) = (less(f, &gone[0]), lods.iter().zip(&gone[1..]).map(|(l, g)| less(l, g)).collect());
    Mended { gone, ..shaped(&f, &lods) }
}

/// The shapes a figure's clothes need in its clips.
fn shaped(f: &Figure, lods: &[Figure]) -> Mended {
    let k = super::poke::size(f);
    let cloth = outers(f);
    if cloth.is_empty() { return Mended::default() }
    // Which of a garment's points stand for one place: its lining goes out with its outer side.
    let worn = f.mesh.u32s("worn").unwrap_or(&[]);
    let own: Vec<Vec<u32>> = (1..=worn.iter().map(|w| w / 2).max().unwrap_or(0)).map(|g| {
        let mut v: Vec<u32> = (0..f.mesh.faces()).filter(|t| worn[*t] / 2 == g).flat_map(|t| f.mesh.face_verts(t).to_vec()).collect();
        v.sort_unstable();
        v.dedup();
        v
    }).collect();
    let mut riders: Vec<(u32, u32)> = Vec::new();
    let far = |a: u32, b: u32| len(sub(f.mesh.positions[a as usize], f.mesh.positions[b as usize]));
    let mut near: Vec<Vec<(u32, f32)>> = vec![Vec::new(); f.mesh.vertices()];
    for (_, t) in f.mesh.tris().enumerate().filter(|(t, _)| worn[*t] > 0) { for k in 0..3 { near[t[k] as usize].extend([t[(k + 1) % 3], t[(k + 2) % 3]].map(|o| (o, far(t[k], o)))) } }
    near.par_iter_mut().for_each(|n| { n.sort_unstable_by_key(|n| n.0); n.dedup_by_key(|n| n.0) });
    // What is sewn on a garment, buckled round it or lines it goes along with the cloth it lies on.
    for (g, own) in own.iter().enumerate() {
        let mut of: HashMap<u32, u32> = HashMap::new();
        let mut size: Vec<(usize, u32)> = Vec::new();
        for v in own {
            if of.contains_key(v) { continue }
            let (mut all, n) = (vec![*v], size.len() as u32);
            of.insert(*v, n);
            let mut i = 0;
            while i < all.len() { for (o, _) in &near[all[i] as usize] { if own.binary_search(o).is_ok() && !of.contains_key(o) { of.insert(*o, n); all.push(*o) } } i += 1 }
            size.push((all.len(), n));
        }
        let Some((_, most)) = size.iter().max_by_key(|s| (s.0, std::cmp::Reverse(s.1))).copied() else { continue };
        if size.len() < 2 { continue }
        let sheet: Vec<[u32; 3]> = f.mesh.tris().enumerate().filter(|(t, v)| worn[*t] / 2 == g as u32 + 1 && of.get(&v[0]) == Some(&most)).map(|x| x.1).collect();
        let at = &f.mesh.positions;
        let tree = Bvh::new(sheet.iter().map(|t| t.map(|v| at[v as usize])).collect());
        let to: Vec<(u32, u32)> = own.par_iter().filter(|v| of[v] != most).filter_map(|v| {
            let (_, q, t) = tree.nearest(at[*v as usize], 0.03 * k)?;
            sheet[t as usize].into_iter().min_by(|a, b| len(sub(q, at[*a as usize])).total_cmp(&len(sub(q, at[*b as usize])))).map(|n| (*v, n))
        }).collect();
        for (v, n) in to { near[n as usize].push((v, 0.)); riders.push((v, n)) }
    }
    riders.sort_unstable();
    riders.dedup_by_key(|r| r.0);
    // First what the bones draw apart is drawn together; then nothing may come through it as it lies then.
    let (eased, given) = super::ease::eased(f, super::ease::MOST);
    let eased = super::ease::along(eased, &riders);
    let (bare, full) = (f, super::ease::with(f, &eased, &given));
    let f = &full;
    // Two frames in three are looked at; those between are as those beside them.
    let step = 2usize;
    let all: Vec<(usize, usize)> = f.clips.iter().enumerate().flat_map(|(c, clip)| (0..clip.frames.len()).step_by(step).map(move |i| (c, i))).collect();
    let need: Vec<Push> = all.par_iter().map(|(c, i)| needed(f, &f.clips[*c], *i, &cloth, (&own, &near), k)).collect();
    let mut left = need;
    let mut shapes: Vec<Morph> = Vec::new();
    let mut amounts: Vec<Vec<Vec<f32>>> = f.clips.iter().map(|c| vec![Vec::new(); c.frames.len()]).collect();
    // In whole numbers: a map gives its points in another order each time, and a sum of fractions goes by that.
    let weigh = |p: &Push| p.values().map(|d| ((len(*d) / k - LEFT).max(0.).powi(2) as f64 * 1e14) as u64).sum::<u64>() as f32 / 1e14;
    while shapes.len() < MOST {
        let Some((at, worst)) = left.iter().map(weigh).enumerate().max_by(|a, b| a.1.total_cmp(&b.1)) else { break };
        // While there are not many, a spot of a finger's breadth is worth one too.
        if worst < if shapes.len() < 8 { 1.5 } else { 40. } * LEFT * LEFT { break }
        // The worst frame's push, and those of the frames by it, as one: each point as far as any wants it.
        let (c, i) = all[at];
        let near = (f.clips[c].fps * 0.12) as usize;
        let mut shape: Push = HashMap::new();
        for (p, (d, j)) in left.iter().zip(&all) {
            if *d != c || j.abs_diff(i) > near { continue }
            for (v, x) in p {
                let o = shape.entry(*v).or_insert([0.; 3]);
                if len(*x) > len(*o) { *o = *x }
            }
        }
        let peak = shape.values().map(|d| len(*d)).fold(0f32, f32::max);
        // How much of it each frame wants: all that it wants where the shape has something to give.
        let raw: Vec<f32> = left.par_iter().map(|p| p.iter().filter_map(|(v, x)| { let m = shape.get(v)?; let l = dot(*m, *m); (l > (peak * 0.25).powi(2) && len(*x) > LEFT * k * 0.5).then(|| (dot(*x, *m) / l).clamp(0., 1.)) }).fold(0f32, f32::max)).collect();
        for (c, clip) in f.clips.iter().enumerate() {
            let n = clip.frames.len();
            let mut a = vec![0f32; n];
            for ((_, j), x) in all.iter().zip(&raw).filter(|x| x.0.0 == c) {
                (j.saturating_sub(step - 1)..(j + step).min(n)).for_each(|i| a[i] = a[i].max(*x));
            }
            // In before it is needed and out after, never at once.
            let w = ((clip.fps * 0.1).round() as usize).max(1);
            let get = |v: &[f32], i: i64| v[if clip.looped { i.rem_euclid((n as i64 - 1).max(1)) } else { i.clamp(0, n as i64 - 1) } as usize];
            let most: Vec<f32> = (0..n as i64).map(|i| (-(w as i64)..=w as i64).map(|k| get(&a, i + k)).fold(0., f32::max)).collect();
            for (i, o) in amounts[c].iter_mut().enumerate() {
                o.push(((-(w as i64)..=w as i64).map(|k| get(&most, i as i64 + k)).sum::<f32>() / (2 * w + 1) as f32 * 1e3).round() / 1e3);
            }
        }
        let nth = shapes.len();
        left.par_iter_mut().zip(&all).for_each(|(p, (c, i))| {
            let a = amounts[*c][*i][nth];
            if a <= 0. { return }
            p.retain(|v, x| {
                let Some(m) = shape.get(v) else { return true };
                let l = len(*m);
                if l < 1e-6 { return true }
                // What it goes out by along the way the shape goes is no longer wanted.
                let had = dot(*x, *m) / l;
                *x = sub(*x, mul(*m, had.min(a * l).max(0.) / l));
                len(*x) > LEFT * k * 0.3
            });
        });
        let mut moves: Vec<(u32, V3)> = shape.into_iter().filter(|(_, d)| len(*d) > 1e-4 * k).collect();
        moves.sort_by_key(|m| m.0);
        shapes.push(Morph { name: format!("{NAME}{:02}", nth + 1), moves });
    }
    for (o, g) in amounts.iter_mut().zip(given) { o.iter_mut().zip(g).for_each(|(o, g)| o.extend(g)) }
    // What goes out in one frame one way and in the next another tears the cloth between: drawn together once more, as it lies now.
    let mut eased = eased;
    if !shapes.is_empty() {
        let all: Vec<Vec<(u32, V3)>> = shapes.iter().map(|m| m.moves.clone()).chain(eased.iter().cloned()).collect();
        let (more, given) = super::ease::eased(&super::ease::with(bare, &all, &amounts), super::ease::MOST);
        eased.extend(super::ease::along(more, &riders));
        for (o, g) in amounts.iter_mut().zip(given) { o.iter_mut().zip(g).for_each(|(o, g)| o.extend(g)) }
    }
    for moves in eased { shapes.push(Morph { name: format!("{NAME}{:02}", shapes.len() + 1), moves }) }
    // A sparser version keeps points of the whole one where they were.
    let at: HashMap<[u32; 3], u32> = f.mesh.positions.iter().enumerate().map(|(i, p)| (p.map(f32::to_bits), i as u32)).collect();
    let lods = lods.iter().map(|l| {
        let of: Vec<Option<u32>> = l.mesh.positions.iter().map(|p| at.get(&p.map(f32::to_bits)).copied()).collect();
        shapes.iter().map(|m| {
            let d: HashMap<u32, V3> = m.moves.iter().copied().collect();
            Morph { name: m.name.clone(), moves: of.iter().enumerate().filter_map(|(i, o)| Some((i as u32, *d.get(&(*o)?)?))).collect() }
        }).collect()
    }).collect();
    Mended { shapes, lods, amounts, gone: Vec::new() }
}

/// What each point of the clothes has under it: its own corners, and the points near it with their weight.
type Under<'a> = (&'a [Vec<u32>], &'a [Vec<(u32, f32)>]);

/// How far each point of the clothes must go out in one frame for nothing under them to come through.
fn needed(f: &Figure, c: &Clip, i: usize, cloth: &[Outer], (own, near): Under, k: f32) -> Push {
    let pose = &c.frames[i];
    let by = f.moves(pose);
    let was = f.posed(pose, c.morphs.get(i).map_or(&[], |m| m));
    let mut at = was.clone();
    let rest = &f.mesh.positions;
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let mut out: HashMap<u32, V3> = HashMap::new();
    let wide = WIDE * k;
    // The inner clothes first: what is over them then clears them where they went.
    for o in cloth {
        let Some(own) = own.get(o.worn as usize - 1) else { continue };
        for _ in 0..3 {
            let mut deep = through(o, rest, &at, k);
            if deep.iter().all(|d| *d <= 0.) { break }
            seen(o, &mut deep, &at, &Bvh::new(tris.iter().map(|t| t.map(|v| at[v as usize])).collect()), k);
            let hits: Vec<(V3, V3)> = o.covered.iter().zip(&deep).filter(|(_, d)| **d > 0. && **d < FAR * k).map(|(c, d)| {
                let [a, b, e] = c.v.map(|v| at[v as usize]);
                (mul(add(add(a, b), e), 1. / 3.), mul(unit(cross(sub(b, a), sub(e, a))), d + CLEAR * k))
            }).collect();
            if hits.is_empty() { break }
            // By cells as wide as a push goes.
            let cell = |p: V3| p.map(|x| (x / wide).floor() as i32);
            let mut held: HashMap<[i32; 3], Vec<usize>> = HashMap::new();
            hits.iter().enumerate().for_each(|(i, h)| held.entry(cell(h.0)).or_default().push(i));
            let mut go: Push = HashMap::new();
            for v in own {
                // The cloth that is to go out is behind what comes through it: by as much as it does.
                let p = at[*v as usize];
                let q = cell(p);
                let mut best = [0f32; 3];
                let mut most = 0f32;
                for x in -2..=2 { for y in -2..=2 { for z in -2..=2 {
                    for h in held.get(&[q[0] + x, q[1] + y, q[2] + z]).into_iter().flatten() {
                        let (at, push) = hits[*h];
                        let d = sub(p, at);
                        let n = unit(push);
                        let behind = -dot(d, n);
                        if behind > len(push) + 0.02 * k || behind < -0.03 * k { continue }
                        let aside = len(add(d, mul(n, behind)));
                        let w = (1. - ((aside / wide - 0.35) / 0.65).clamp(0., 1.).powi(2)).max(0.);
                        // Only as far as it is not out already.
                        let much = (len(push) * w).min((behind + CLEAR * k).max(0.) + CLEAR * k * w);
                        if much * w > most { (most, best) = (much * w, mul(n, much)) }
                    }
                } } }
                if most > 0. { go.insert(*v, best); }
            }
            // With all it went out before: that together is what must not draw it apart.
            for v in own { if let Some(d) = go.get(v) { let o = out.entry(*v).or_insert([0.; 3]); *o = add(*o, *d); } }
            spread(&mut out, own, near, k);
            for v in own { if let Some(d) = out.get(v) { at[*v as usize] = add(was[*v as usize], *d) } }
        }
    }
    // As the figure at rest would have it, for its bones to turn with them.
    out.into_iter().map(|(v, d)| {
        let m = super::blend(&by, &f.skin[v as usize]);
        (v, unturned(&m, d))
    }).collect()
}

/// The cloth round what is pushed out goes along, less and less, and what lies on it as far as it does. `near`: what is beside each point and how far.
fn spread(go: &mut Push, own: &[u32], near: &[Vec<(u32, f32)>], k: f32) {
    // The farthest first, so that each is set once; a length in thousandths of a millimetre, to be put in order.
    let far = |d: &V3| (len(*d) * 1e6) as u32;
    let mut open: std::collections::BinaryHeap<(u32, std::cmp::Reverse<u32>)> = own.iter().filter_map(|v| go.get(v).map(|d| (far(d), std::cmp::Reverse(*v)))).collect();
    while let Some((l, std::cmp::Reverse(v))) = open.pop() {
        let d = go[&v];
        if far(&d) != l { continue }
        for (n, by) in &near[v as usize] {
            let want = len(d) - SLOPE * by;
            if want < 3e-4 * k || go.get(n).is_some_and(|o| len(*o) >= want) { continue }
            let d = mul(unit(d), want);
            open.push((far(&d), std::cmp::Reverse(*n)));
            go.insert(*n, d);
        }
    }
}

/// A way in a pose as it is before the pose's transform.
fn unturned(m: &relay_mesh::math::Xf, d: V3) -> V3 {
    let back = super::math::invert(m);
    let o = back.point([0.; 3]);
    sub(back.point(d), o)
}
