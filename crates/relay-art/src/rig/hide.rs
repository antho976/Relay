//! What lies under clothes and is never seen, but for the moments it comes through them: cut away, as
//! a wardrobe artist does. Skin well inside a garment is left out as it is put on (`make`); this
//! looks at what was kept nearer its edges, and at one garment under another, in every clip and in the poses a
//! body takes. What shows of its own right in any of them stays with a hand's width round it, and `mend` holds
//! the cloth off that.

use super::look::{sides, Worn};
use super::{Clip, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};

/// Of the 26 ways one looks out from a face at rest no more than this many may be free: near a cuff one looks in at the wrist.
const FREE: usize = 4;
/// What is further than this from all that ever shows of its layer goes, whether it came through or not.
const DEEP: f32 = 0.04;
/// What came through and showed besides by less than this in all poses from all sides, square metres, was not seen.
const GLIMPSE: f32 = 1.5e-4;
/// Further in than this from every end of what covers it a face is never to be seen, whatever the pictures say: it came through,
/// or the cloth over it was pushed aside. Not under what swings, which goes up.
const BURIED: f32 = 0.10;
/// Under a coat that swings, trousers show in one piece from where the coat ends. Less of it than this, square metres, with cloth all
/// round it did not show: it is a hip that came out through the skirt for a moment.
const SPOT: f32 = 0.0045;
const ASIDE: f32 = 0.07;
/// Skin that came out of a shirt by less than this is in it all the same.
const UNDER: f32 = 0.008;
/// So far round what would be a scrap in the cloth nothing goes.
const STAYS: f32 = 0.08;
/// What swings is held this far over the hips' joints, and hangs free below.
const HELD: f32 = 0.11;
/// A piece that stays with all round it gone, no larger than this, square metres, was seen by a chance of the pictures: it goes with the rest.
const ISLE: f32 = 6e-4;
/// The inside of a garment stays so far in from where one looks into it, and further where it swings.
const IN: [f32; 2] = [0.07, 0.12];

/// The faces to leave out, in order.
pub fn never(f: &Figure, clips: &[Clip]) -> Vec<usize> {
    let Some(w) = Worn::new(f) else { return Vec::new() };
    let (from, k) = (sides(), super::poke::size(f));
    let named: Vec<String> = f.joints.iter().map(|j| super::moved::plain(&j.name)).collect();
    let person = ["upperarm_l", "calf_l"].iter().all(|n| named.iter().any(|x| x == n));
    // The very ones that are asked for what comes through: what covers a crease in one of them alone stays.
    let mut poses: Vec<(Option<usize>, usize)> = clips.iter().enumerate().flat_map(|(c, clip)| super::poke::stops(clip.frames.len()).into_iter().map(move |i| (Some(c), i))).collect();
    // A body's own bends, for clips it is given later. What swings has no place of its own in them.
    let bends = if person && f.sways.is_empty() { super::range::poses(f, false) } else { Vec::new() };
    poses.extend((0..bends.len()).map(|i| (None, i)));
    let n = f.mesh.faces();
    let worn = f.mesh.u32s("worn").unwrap_or(&[]);
    // The inner side of a garment, which is a third of what a dressed body is made of.
    let inner = |t: usize| worn[t] > 1 && worn[t] % 2 == 1;
    // One looks up into it as well, and up a skirt.
    let low: Vec<[V3; 3]> = (0..4).map(|i| {
        let ((s, c), (u, v)) = ((i as f32 * 90. + 45.).to_radians().sin_cos(), (-42f32).to_radians().sin_cos());
        let way = [s * v, c * v, -u];
        let right = unit(cross(way, [0., 0., 1.]));
        [right, cross(right, way), way]
    }).collect();
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let beside = w.beside();
    let area: Vec<f32> = (0..n).into_par_iter().with_min_len(1024).map(|t| f.mesh.face_area(t)).collect();
    // By the edge of a coat its skirt need go aside but a little, and one sees there.
    let edge: Vec<Option<Bvh>> = (0..=worn.iter().max().map_or(0, |w| w / 2)).into_par_iter().map(|g| {
        if g == 0 || !person || !w.swings(g) { return None }
        let own: Vec<[u32; 3]> = (0..n).filter(|t| worn[*t] == g * 2).map(|t| tris[t]).collect();
        let at = &f.mesh.positions;
        let ends: Vec<[V3; 3]> = super::look::ends(at, &own, k).into_iter().map(|[a, b]| [a, b, b].map(|v| at[v as usize])).collect();
        Some(Bvh::new(ends))
    }).collect();
    let under: Vec<bool> = (0..n).into_par_iter().with_min_len(256).map(|t| person && worn[t] > 0 && w.covered(t) && !inner(t) && edge.get(w.over(t) as usize).and_then(Option::as_ref).is_some_and(|e| {
        let [a, b, c] = tris[t].map(|v| f.mesh.positions[v as usize]);
        e.nearest(mul(add(add(a, b), c), 1. / 3.), ASIDE * k).is_none()
    })).collect();
    // What of `shown` is but spots goes over to what came through.
    let spots = |came: &mut [f32], shown: &mut [f32]| {
        let mut had = vec![false; n];
        for t in 0..n {
            if had[t] || shown[t] <= 0. || !under[t] { continue }
            had[t] = true;
            let (mut piece, mut i, mut open, mut much) = (vec![t], 0, false, 0f32);
            while i < piece.len() {
                much += area[piece[i]];
                for b in beside[piece[i]].iter().map(|b| *b as usize).filter(|b| *b < n && shown[*b] > 0. && worn[*b] == worn[t]) {
                    if !under[b] { open = true } else if !std::mem::replace(&mut had[b], true) { piece.push(b) }
                }
                i += 1;
            }
            if !open && much < SPOT * k * k { for t in piece { came[t] += shown[t]; shown[t] = 0. } }
        }
    };
    let seen = |(c, i): &(Option<usize>, usize)| -> (Vec<f32>, Vec<f32>) {
        let at = match c { Some(c) => f.posed(&clips[*c].frames[*i], clips[*c].morphs.get(*i).map_or(&[], |m| m)), None => f.posed(&bends[*i], &[]) };
        let (mut came, mut shown) = (vec![0f32; n], vec![0f32; n]);
        for s in &from {
            let got = w.peeled(&at, s);
            got.behind.iter().for_each(|(t, a)| came[*t as usize] += a);
            got.through.iter().flat_map(|p| &p.faces).for_each(|(t, a)| came[*t as usize] += a);
            let faces = |t: usize| { let [a, b, c] = tris[t].map(|v| at[v as usize]); dot(cross(sub(b, a), sub(c, a)), s[2]) < 0. };
            // Of an inner side only what one looks at from within: its back is seen where it came through its own cloth.
            got.shown.iter().filter(|(t, _)| !inner(*t as usize) || faces(*t as usize)).for_each(|(t, a)| shown[*t as usize] += a);
        }
        spots(&mut came, &mut shown);
        // Each look from below by itself: up a skirt one sees most of a leg, and what came out of it is no part of that.
        for s in &low {
            let faces = |t: usize| { let [a, b, c] = tris[t].map(|v| at[v as usize]); dot(cross(sub(b, a), sub(c, a)), s[2]) < 0. };
            let mut own = vec![0f32; n];
            w.from(&at, s).shown.iter().filter(|(t, _)| (inner(*t as usize) || w.swings(w.over(*t as usize))) && faces(*t as usize)).for_each(|(t, a)| own[*t as usize] += a);
            spots(&mut came, &mut own);
            shown.iter_mut().zip(own).for_each(|(o, a)| *o += a);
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
    let mut all = came;
    for _ in 0..2 {
        let was = all.clone();
        all.iter_mut().enumerate().filter(|(_, a)| !**a).for_each(|(t, a)| *a = beside[t].iter().any(|b| was.get(*b as usize).is_some_and(|b| *b)));
    }
    let rest = &f.mesh.positions;
    let outer: Vec<usize> = (0..n).filter(|t| worn[*t] > 0 && worn[*t].is_multiple_of(2)).collect();
    let over = Bvh::new(outer.iter().map(|t| tris[*t].map(|v| rest[v as usize])).collect());
    let layers = worn.iter().map(|w| *w as usize / 2).max().unwrap_or(0) + 1;
    let bare: Vec<Option<Bvh>> = (0..layers).map(|l| {
        let own: Vec<[V3; 3]> = (0..n).filter(|t| shown[*t] && worn[*t] as usize / 2 == l).map(|t| tris[t].map(|v| rest[v as usize])).collect();
        (!own.is_empty()).then(|| Bvh::new(own))
    }).collect();
    // Of each garment what one sees of its inner side, and where it ends.
    let lined: Vec<[Option<Bvh>; 2]> = (0..layers).into_par_iter().map(|l| {
        if l == 0 { return [None, None] }
        let own: Vec<[u32; 3]> = (0..n).filter(|t| worn[*t] as usize == l * 2).map(|t| tris[t]).collect();
        let ends: Vec<[V3; 3]> = super::look::ends(rest, &own, k).into_iter().map(|[a, b]| [a, b, b].map(|v| rest[v as usize])).collect();
        let seen: Vec<[V3; 3]> = (0..n).filter(|t| inner(*t) && shown[*t] && worn[*t] as usize / 2 == l).map(|t| tris[t].map(|v| rest[v as usize])).collect();
        [seen, ends].map(|x| (!x.is_empty()).then(|| Bvh::new(x)))
    }).collect();
    let hips: Vec<f32> = f.joints.iter().zip(super::globals(&f.joints, &f.rest())).filter(|(j, _)| super::moved::plain(&j.name).starts_with("thigh_") && !j.name.contains("twist")).map(|(_, g)| g.t[2]).collect();
    let held = hips.iter().copied().fold(f32::MIN, f32::max) + HELD * k;
    // A hand that hangs under a coat's skirt is not dressed in it: it comes out in the next clip, or in a game's own pose.
    let mut hand = vec![false; f.joints.len()];
    for j in 0..hand.len() { hand[j] = named[j].starts_with("hand_") || f.joints[j].parent.is_some_and(|p| hand[p]) }
    let of_hand = |t: usize| tris[t].iter().all(|v| f.skin[*v as usize].iter().filter(|(b, _)| hand[*b as usize]).map(|x| x.1).sum::<f32>() > 0.5);
    // A glove is mostly on the hand; a long sleeve's cuff lies on it too, with a few of its faces.
    let mut much = vec![[0usize; 2]; layers];
    (0..n).filter(|t| worn[*t] > 1).for_each(|t| { let m = &mut much[worn[t] as usize / 2]; *m = [m[0] + 1, m[1] + usize::from(of_hand(t))] });
    let gloved: Vec<bool> = much.iter().map(|m| m[1] * 4 > m[0]).collect();
    let gone: Vec<usize> = (0..n).into_par_iter().with_min_len(256).filter(|t| {
        if !w.covered(*t) && inner(*t) {
            let g = worn[*t] / 2;
            if shown[*t] || !person || f.keeps.contains(&g) { return false }
            let [a, b, c]: [V3; 3] = tris[*t].map(|v| rest[v as usize]);
            let mid = mul(add(add(a, b), c), 1. / 3.);
            let far = [DEEP, IN[usize::from(w.swings(g))]];
            return !lined[g as usize].iter().zip(far).any(|(o, far)| o.as_ref().is_some_and(|o| o.nearest(mid, far * k).is_some())) && super::make::free(&over, mid, unit(cross(sub(b, a), sub(c, a))), k).take(FREE + 1).count() <= FREE;
        }
        let g = w.over(*t);
        if g > 0 && person && !of_hand(*t) && !f.keeps.contains(&g) {
            let [a, b, c]: [V3; 3] = tris[*t].map(|v| rest[v as usize]);
            let mid = mul(add(add(a, b), c), 1. / 3.);
            let way = unit(cross(sub(b, a), sub(c, a)));
            if (!w.swings(g) || mid[2] > held) && lined[g as usize][1].as_ref().is_some_and(|o| o.nearest(mid, BURIED * k).is_none())
                && super::make::free(&over, mid, if inner(*t) { mul(way, -1.) } else { way }, k).take(FREE + 1).count() <= FREE { return true }
        }
        // Skin in a shirt under a vest is as deep in the shirt as ever where the vest ends: in an armpit it was kept by the vest's armhole, and
        // stood out through the sleeve beside it.
        if g > 0 && worn[*t] == 0 && person && !of_hand(*t) {
            let [a, b, c]: [V3; 3] = tris[*t].map(|v| rest[v as usize]);
            let way = unit(cross(sub(b, a), sub(c, a)));
            let from = add(mul(add(add(a, b), c), 1. / 3.), mul(way, -UNDER * k));
            let own = over.ray(from, way, DEEP * k).map_or(0, |h| worn[outer[h.tri as usize]] / 2);
            if own > 0 && own != g && !w.swings(own) && !f.keeps.contains(&own) && lined[own as usize][1].as_ref().is_some_and(|o| o.nearest(from, BURIED * k).is_none())
                && super::make::free(&over, from, way, k).take(FREE + 1).count() <= FREE { return true }
        }
        if shown[*t] || !w.covered(*t) || of_hand(*t) && !gloved[w.over(*t) as usize] || f.keeps.contains(&w.over(*t)) { return false }
        let [a, b, c]: [V3; 3] = tris[*t].map(|v| rest[v as usize]);
        let mid = mul(add(add(a, b), c), 1. / 3.);
        if !all[*t] && bare[worn[*t] as usize / 2].as_ref().is_some_and(|o| o.nearest(mid, DEEP * k).is_some()) { return false }
        super::make::free(&over, mid, unit(cross(sub(b, a), sub(c, a))), k).take(FREE + 1).count() <= FREE
    }).collect();
    if gone.is_empty() { return gone }
    let mut out = vec![false; n];
    gone.iter().for_each(|t| out[*t] = true);
    let mut had = out.clone();
    for t in 0..n {
        if had[t] { continue }
        had[t] = true;
        let (mut piece, mut i, mut much, mut alone) = (vec![t], 0, 0f32, true);
        while i < piece.len() {
            let t = piece[i];
            much += area[t];
            alone &= person && w.covered(t) && !of_hand(t) && !f.keeps.contains(&w.over(t));
            for b in beside[t] {
                match b as usize { b if b >= n => alone = false, b if !out[b] && !std::mem::replace(&mut had[b], true) => piece.push(b), _ => {} }
            }
            i += 1;
        }
        if alone && much < ISLE * k * k { piece.into_iter().for_each(|t| out[t] = true) }
    }
    let gone: Vec<usize> = (0..n).filter(|t| out[*t]).collect();
    // In a deep crease the far side of a leg is what tells that the near side is before the cloth and not through it. Where a pose has
    // something through that had nothing with all of it there, what went from round it stays.
    let left = f.with_faces(|t| gone.binary_search(&t).is_err());
    let (Some(less), Some(of)) = (Worn::new(&left), left.mesh.u32s("worn")) else { return gone };
    let mid = |f: &Figure, t: usize| mul(f.mesh.face_verts(t).iter().fold([0.; 3], |s, v| add(s, f.mesh.positions[*v as usize])), 1. / 3.);
    let scraps: Vec<(u32, V3)> = poses.par_iter().filter_map(|(c, i)| {
        let c = (*c)?;
        let posed = |f: &Figure| f.posed(&clips[c].frames[*i], clips[c].morphs.get(*i).map_or(&[], |m| m));
        let at = posed(&left);
        let now = super::poke::bare(&left, &less, &from, &at);
        if now <= 0. || now <= super::poke::bare(f, &w, &from, &posed(f)) { return None }
        Some(from.iter().flat_map(|s| less.from(&at, s).through).flat_map(|p| p.faces).map(|(t, _)| (of[t as usize] / 2, mid(&left, t as usize))).collect::<Vec<_>>())
    }).flatten().collect();
    if scraps.is_empty() { return gone }
    gone.into_iter().filter(|t| { let m = mid(f, *t); !scraps.iter().any(|(l, p)| *l == worn[*t] / 2 && { let v = sub(m, *p); dot(v, v) < (STAYS * k).powi(2) }) }).collect()
}
