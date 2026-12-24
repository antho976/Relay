//! What lies under clothes and is never seen, but for the moments it comes through them: cut away, as
//! a wardrobe artist does. Skin well inside a garment is left out as it is put on (`make`); this
//! looks at what was kept nearer its edges, and at one garment under another, in every clip and in the poses a
//! body takes. What shows of its own right in any of them stays with a hand's width round it, and `mend` holds
//! the cloth off that.

use super::look::{sides, Worn};
use super::{Clip, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, mul, sub, unit, V3};

/// Poses of a clip that are looked at.
const TIMES: usize = 24;
/// Of the 26 ways one looks out from a face at rest no more than this many may be free: near a cuff one looks in at the wrist.
const FREE: usize = 4;
/// What is further than this from all that ever shows of its layer goes, whether it came through or not.
const DEEP: f32 = 0.04;
/// What came through and showed besides by less than this in all poses from all sides, square metres, was not seen.
const GLIMPSE: f32 = 1.5e-4;

/// The faces to leave out, in order.
pub fn never(f: &Figure, clips: &[Clip]) -> Vec<usize> {
    let Some(w) = Worn::new(f) else { return Vec::new() };
    let (from, k) = (sides(), super::poke::size(f));
    let named: Vec<String> = f.joints.iter().map(|j| super::moved::plain(&j.name)).collect();
    let person = ["upperarm_l", "calf_l"].iter().all(|n| named.iter().any(|x| x == n));
    let mut poses: Vec<(Option<usize>, usize)> = clips.iter().enumerate().flat_map(|(c, clip)| (0..clip.frames.len()).step_by(clip.frames.len().div_ceil(TIMES).max(1)).map(move |i| (Some(c), i))).collect();
    // A body's own bends, for clips it is given later. What swings has no place of its own in them.
    let bends = if person && f.sways.is_empty() { super::range::poses(f, false) } else { Vec::new() };
    poses.extend((0..bends.len()).map(|i| (None, i)));
    let n = f.mesh.faces();
    let seen = |(c, i): &(Option<usize>, usize)| -> (Vec<f32>, Vec<f32>) {
        let at = match c { Some(c) => f.posed(&clips[*c].frames[*i], clips[*c].morphs.get(*i).map_or(&[], |m| m)), None => f.posed(&bends[*i], &[]) };
        let (mut came, mut shown) = (vec![0f32; n], vec![0f32; n]);
        for s in &from {
            let got = w.peeled(&at, s);
            got.behind.iter().for_each(|(t, a)| came[*t as usize] += a);
            got.through.iter().flat_map(|p| &p.faces).for_each(|(t, a)| came[*t as usize] += a);
            got.shown.iter().for_each(|(t, a)| shown[*t as usize] += a);
        }
        (came, shown)
    };
    let mut all = (vec![0f32; n], vec![0f32; n]);
    // In the order of the poses: sums do not depend on which of them was ready first.
    for (came, shown) in poses.chunks(32).flat_map(|p| p.par_iter().map(seen).collect::<Vec<_>>()) {
        for (o, a) in [(&mut all.0, came), (&mut all.1, shown)] { o.iter_mut().zip(a).for_each(|(o, a)| *o += a) }
    }
    // What came through far more than it ever showed of its own right goes too: the inside of a sleeve seen down a collar for a moment.
    let came: Vec<bool> = all.0.iter().map(|a| *a > 0.).collect();
    let shown: Vec<bool> = all.0.iter().zip(&all.1).map(|(came, shown)| *shown > came * 0.25 && (*came == 0. || *shown > GLIMPSE * k * k)).collect();
    // With those round them: between two of the poses that were looked at a little more comes through.
    let beside = w.beside();
    let mut all = came;
    for _ in 0..2 {
        let was = all.clone();
        all.iter_mut().enumerate().filter(|(_, a)| !**a).for_each(|(t, a)| *a = beside[t].iter().any(|b| was.get(*b as usize).is_some_and(|b| *b)));
    }
    let worn = f.mesh.u32s("worn").unwrap_or(&[]);
    let rest = &f.mesh.positions;
    let over = Bvh::new(f.mesh.tris().enumerate().filter(|(t, _)| worn[*t] > 0 && worn[*t].is_multiple_of(2)).map(|(_, v)| v.map(|v| rest[v as usize])).collect());
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let layers = worn.iter().map(|w| *w as usize / 2).max().unwrap_or(0) + 1;
    let bare: Vec<Option<Bvh>> = (0..layers).map(|l| {
        let own: Vec<[V3; 3]> = (0..n).filter(|t| shown[*t] && worn[*t] as usize / 2 == l).map(|t| tris[t].map(|v| rest[v as usize])).collect();
        (!own.is_empty()).then(|| Bvh::new(own))
    }).collect();
    // A hand that hangs under a coat's skirt is not dressed in it: it comes out in the next clip, or in a game's own pose.
    let mut hand = vec![false; f.joints.len()];
    for j in 0..hand.len() { hand[j] = named[j].starts_with("hand_") || f.joints[j].parent.is_some_and(|p| hand[p]) }
    let of_hand = |t: usize| tris[t].iter().all(|v| f.skin[*v as usize].iter().filter(|(b, _)| hand[*b as usize]).map(|x| x.1).sum::<f32>() > 0.5);
    // A glove is mostly on the hand; a long sleeve's cuff lies on it too, with a few of its faces.
    let mut much = vec![[0usize; 2]; layers];
    (0..n).filter(|t| worn[*t] > 1).for_each(|t| { let m = &mut much[worn[t] as usize / 2]; *m = [m[0] + 1, m[1] + usize::from(of_hand(t))] });
    let gloved: Vec<bool> = much.iter().map(|m| m[1] * 4 > m[0]).collect();
    (0..n).into_par_iter().with_min_len(256).filter(|t| {
        if shown[*t] || !w.covered(*t) || of_hand(*t) && !gloved[w.over(*t) as usize] || f.keeps.contains(&w.over(*t)) { return false }
        let [a, b, c]: [V3; 3] = tris[*t].map(|v| rest[v as usize]);
        let mid = mul(add(add(a, b), c), 1. / 3.);
        if !all[*t] && bare[worn[*t] as usize / 2].as_ref().is_some_and(|o| o.nearest(mid, DEEP * k).is_some()) { return false }
        super::make::free(&over, mid, unit(cross(sub(b, a), sub(c, a))), k).take(FREE + 1).count() <= FREE
    }).collect()
}
