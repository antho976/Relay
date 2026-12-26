//! What a garment hangs on. It takes the weights of what is under it, a sleeve's of the arm's and
//! the rest's of all but the arms, or a coat would follow the hands that hang beside it. Close to
//! what is under it it keeps them, for two sheets with the same weights cannot go through each
//! other; the further off it hangs the more they are evened out: a skirt has no seam where one leg
//! is nearer than the other.

use super::{hang, Figure};
use crate::cloth::Sewn;
use rayon::prelude::*;
use std::sync::Arc;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;

type Weights = Vec<(u16, f32)>;

/// How far off what is under it a cloth starts to hang by itself, and where it does so wholly.
const NEAR: f32 = 0.012;
const FAR: f32 = 0.09;

/// The weights of the points of a garment `m`, by the sheet it fell as: both of its sides get
/// the same. Then those of the sheet's own points. `quick`: tried in its poses but twice.
pub fn weights(m: &Mesh, sewn: &Sewn, under: &Figure, f: &Figure, quick: bool) -> (Vec<Weights>, Vec<Weights>) {
    // It goes by the bones and how high it stands, and is given no more: so its key says all there is.
    let f = &Figure { joints: f.joints.clone(), pitch: f.pitch, high: f.high, ..Default::default() };
    let Some(d) = crate::tex::shelf::disk() else { return found(m, sewn, under, f, quick) };
    let key = {
        use crate::cache::{floats, put};
        let mut h = blake3::Hasher::new();
        h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(if quick { b"quick" } else { b"" }).update(&postcard::to_allocvec(&(&f.joints, [f.pitch, f.high], under.mesh.u32s("worn"), &sewn.fabric, &sewn.held, sewn.t, sewn.strap, &sewn.ride, &sewn.edges, &sewn.points, &sewn.tris)).expect("numbers"));
        for m in [m, &under.mesh] { h.update(&[m.positions.len() as u64, m.corner_verts.len() as u64].map(u64::to_le_bytes).concat()); put(&mut h, floats(&m.positions).chain(m.corner_verts.iter().copied())) }
        put(&mut h, under.skin.iter().flatten().flat_map(|(j, w)| [*j as u32, w.to_bits()]));
        *h.finalize().as_bytes()
    };
    if let Some(w) = crate::shelf::thing(&d, "dress", &key) { return w }
    let from = std::time::Instant::now();
    let w = Arc::new(found(m, sewn, under, f, quick));
    if crate::shelf::long(from) { let w = w.clone(); crate::shelf::later(move || crate::shelf::put_thing(&d, "dress", &key, &*w)) }
    Arc::unwrap_or_clone(w)
}

fn found(m: &Mesh, sewn: &Sewn, under: &Figure, f: &Figure, quick: bool) -> (Vec<Weights>, Vec<Weights>) {
    if sewn.strap {
        let sheet = sheet(sewn, under, f, false);
        let whole = Figure { mesh: Mesh::from_triangles(sewn.points.iter().map(|p| p.0).collect(), &sewn.tris), skin: sheet.iter().cloned().map(hang).collect(), ..Default::default() };
        return (sewn_on(m, &whole, sewn.t), sheet);
    }
    if let Some(r) = &sewn.ride {
        // Folds go along with the smooth sheet they stand on, and that hangs as a garment does.
        let (few, own) = (Sewn { points: r.at.iter().map(|p| (*p, r.arm)).collect(), tris: r.tris.clone(), held: r.held.clone(), fabric: sewn.fabric, t: sewn.t, ..Default::default() }, |w: &[Weights]| -> Vec<super::Hang> { ridden(&r.with(), w).into_iter().map(|w| hang(most(w, 4))).collect() });
        let sheet = tried(&few, self::sheet(&few, under, f, false), under, f, quick);
        let whole = Figure { mesh: Mesh::from_triangles(sewn.points.iter().map(|p| p.0).collect(), &sewn.tris), skin: own(&sheet), ..Default::default() };
        return (sewn_on(m, &whole, sewn.t), sheet);
    }
    let mut clock = crate::now::clock("weights");
    let sheet = sheet(sewn, under, f, true);
    clock.at("of its sheet");
    let sheet = tried(sewn, sheet, under, f, quick);
    clock.at("tried in poses");
    let pts: Vec<V3> = sewn.points.iter().map(|p| p.0).collect();
    let whole = Figure { mesh: Mesh::from_triangles(pts, &sewn.tris), skin: sheet.iter().cloned().map(hang).collect(), ..Default::default() };
    (sewn_on(m, &whole, sewn.t), sheet)
}

/// The weights of what goes along with a sheet of few points, each by a few of its points.
pub(super) fn ridden(with: &[Vec<(u32, f32)>], w: &[Weights]) -> Vec<Weights> {
    with.par_iter().with_min_len(512).map(|r| {
        let mut out: Weights = Vec::with_capacity(8);
        for (k, x) in r.iter().filter(|r| r.1 > 0.) {
            for (b, y) in &w[*k as usize] {
                match out.iter_mut().find(|o| o.0 == *b) { Some(o) => o.1 += x * y, None => out.push((*b, x * y)) }
            }
        }
        out
    }).collect()
}

/// The weights of a garment's points `m` by those of the sheet it was made from, `t` thick. Each point
/// stands half of that off the one it came from, or a hem's more, and is known by it: where two
/// layers lie on each other the nearest would often be the other one's. What was put in between is
/// found along the sheet from a neighbour's, and only what has none goes by what is nearest.
pub(super) fn sewn_on(m: &Mesh, sheet: &Figure, t: f32) -> Vec<Weights> {
    const CELL: f32 = 0.004;
    let from = &sheet.mesh.positions;
    let cell = |p: V3| p.map(|x| (x / CELL).floor() as i32);
    let mut held: std::collections::HashMap<[i32; 3], Vec<u32>> = std::collections::HashMap::with_capacity(from.len());
    from.iter().enumerate().for_each(|(i, p)| held.entry(cell(*p)).or_default().push(i as u32));
    let up = super::smooth_normals(&sheet.mesh);
    let most = t * 0.9 + 1e-4;
    let r = (most / CELL).ceil() as i32;
    let find = |p: V3| -> Option<u32> {
        let c = cell(p);
        let mut best = (3e-5, None);
        for x in -r..=r { for y in -r..=r { for z in -r..=r {
            for i in held.get(&[c[0] + x, c[1] + y, c[2] + z]).into_iter().flatten() {
                let d = len(sub(p, from[*i as usize]));
                // Straight off it: where one front lies over the other, a point of that one is as far off by chance.
                if d > t * 0.3 && dot(sub(p, from[*i as usize]), up[*i as usize]).abs() < d * 0.9 { continue }
                let off = [0., 0.5, 0.9].iter().map(|k| (d - t * k).abs()).fold(f32::MAX, f32::min);
                if off < best.0 { best = (off, Some(*i)) }
            }
        } } }
        best.1
    };
    let own = |h: &super::Hang| -> Weights { h.iter().filter(|x| x.1 > 0.).copied().collect() };
    let mut of: Vec<Option<u32>> = m.positions.par_iter().with_min_len(256).map(|p| find(*p)).collect();
    let near = round(&m.tris().collect::<Vec<_>>(), m.vertices());
    // A pocket, a placket or a button is no part of the sheet: a point of it known by a point of the
    // sheet is so by chance. The one furthest from the sheet's edges is put by what is nearest, and
    // the rest are found from it, so that a strip along one edge of an open front stays on that one
    // where the other edge lies over it.
    let tris: Vec<[u32; 3]> = sheet.mesh.tris().collect();
    let mut trim = vec![false; of.len()];
    let mut seen = vec![false; of.len()];
    let mut edges: Option<Vec<V3>> = None;
    let whole = relay_mesh::bvh::Bvh::of(&sheet.mesh);
    for v in 0..of.len() {
        if std::mem::replace(&mut seen[v], true) { continue }
        let (mut piece, mut i) = (vec![v as u32], 0);
        while i < piece.len() {
            for n in &near[piece[i] as usize] { if !std::mem::replace(&mut seen[*n as usize], true) { piece.push(*n) } }
            i += 1;
        }
        if piece.len() < 3 || piece.iter().filter(|v| of[**v as usize].is_some()).count() * 3 >= piece.len() { continue }
        piece.iter().for_each(|v| (of[*v as usize], trim[*v as usize]) = (None, true));
        let edges = edges.get_or_insert_with(|| rim(&tris).into_iter().step_by(3).map(|v| from[v as usize]).collect());
        let deep = |v: u32| edges.iter().map(|e| { let d = sub(m.positions[v as usize], *e); d[0] * d[0] + d[1] * d[1] + d[2] * d[2] }).fold(f32::MAX, f32::min);
        let Some(first) = piece.iter().step_by(piece.len().div_ceil(200)).map(|v| (deep(*v), *v)).max_by(|a, b| a.0.total_cmp(&b.0)) else { continue };
        let p = m.positions[first.1 as usize];
        of[first.1 as usize] = whole.nearest(p, f32::MAX).and_then(|(_, q, t)| tris[t as usize].into_iter().min_by(|a, b| len(sub(q, from[*a as usize])).total_cmp(&len(sub(q, from[*b as usize])))));
    }
    let mut out: Vec<Option<Weights>> = of.iter().map(|i| i.map(|i| own(&sheet.skin[i as usize]))).collect();
    let along = round(&tris, from.len());
    let mut on: Vec<Vec<u32>> = vec![Vec::new(); from.len()];
    tris.iter().enumerate().for_each(|(t, v)| v.iter().for_each(|v| on[*v as usize].push(t as u32)));
    for k in 0..400 {
        // From a neighbour's place along the sheet to where it is nearest to this point.
        let next: Vec<Option<(u32, Weights)>> = (0..out.len()).into_par_iter().map(|v| {
            if of[v].is_some() || k > 7 && !trim[v] { return None }
            let p = m.positions[v];
            let far = |i: u32| len(sub(p, from[i as usize]));
            let mut at = near[v].iter().filter_map(|n| of[*n as usize]).min_by(|a, b| far(*a).total_cmp(&far(*b)))?;
            while let Some(n) = along[at as usize].iter().copied().min_by(|a, b| far(*a).total_cmp(&far(*b))).filter(|n| far(*n) < far(at)) { at = n }
            let (t, q) = on[at as usize].iter().map(|t| (*t, relay_mesh::bvh::closest_on_tri(p, &tris[*t as usize].map(|v| from[v as usize])))).min_by(|a, b| len(sub(p, a.1)).total_cmp(&len(sub(p, b.1))))?;
            let [a, b, c] = tris[t as usize].map(|v| from[v as usize]);
            let part = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))];
            let whole = part.iter().sum::<f32>().max(1e-12);
            let mut w: Weights = Vec::new();
            for (v, k) in tris[t as usize].iter().zip(part) {
                for (b, x) in own(&sheet.skin[*v as usize]) {
                    match w.iter_mut().find(|y| y.0 == b) { Some(y) => y.1 += x * k / whole, None => w.push((b, x * k / whole)) }
                }
            }
            Some((at, w))
        }).collect();
        if next.iter().all(Option::is_none) { break }
        for (v, n) in next.into_iter().enumerate() {
            if let Some((at, w)) = n { (of[v], out[v]) = (Some(at), Some(w)) }
        }
    }
    let left: Vec<usize> = (0..out.len()).filter(|v| out[*v].is_none()).collect();
    let most = sheet.skin.iter().flatten().map(|x| x.0).max().unwrap_or(0);
    let got = super::grow::copied(&left.iter().map(|v| m.positions[*v]).collect::<Vec<_>>(), sheet, &(0..=most).map(Some).collect::<Vec<_>>());
    left.into_iter().zip(got).for_each(|(v, w)| out[v] = Some(w));
    out.into_iter().map(Option::unwrap_or_default).collect()
}

/// The points on a sheet's edges.
fn rim(tris: &[[u32; 3]]) -> Vec<u32> {
    let mut sides: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::new();
    tris.iter().for_each(|t| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]].iter().for_each(|e| *sides.entry([e[0].min(e[1]), e[0].max(e[1])]).or_default() += 1));
    let mut out: Vec<u32> = sides.into_iter().filter(|e| e.1 == 1).flat_map(|e| e.0).collect();
    out.sort_unstable();
    out.dedup();
    out
}

/// Of cloth round two legs, which of them each point goes round (1 or -1), below where the two part.
fn legs(tris: &[[u32; 3]], pts: &[V3], mid: f32) -> Vec<Option<f32>> {
    // From the lowest up, joined to what it is sewn to, until a piece goes from the one leg to the other.
    let mut order: Vec<u32> = (0..pts.len() as u32).collect();
    order.sort_by(|a, b| pts[*a as usize][2].total_cmp(&pts[*b as usize][2]).then(a.cmp(b)));
    let near = round(tris, pts.len());
    let mut up: Vec<u32> = (0..pts.len() as u32).collect();
    // Of each piece: how far it goes to either side, and the sum of its points.
    let mut has: Vec<(f32, f32, f64)> = pts.iter().map(|p| { let x = p[0] - mid; (x, x, x as f64) }).collect();
    let mut done = vec![false; pts.len()];
    fn top(up: &mut [u32], mut v: u32) -> u32 { while up[v as usize] != v { up[v as usize] = up[up[v as usize] as usize]; v = up[v as usize] } v }
    for v in order {
        let mine: Vec<u32> = near[v as usize].iter().filter(|i| done[**i as usize]).map(|i| top(&mut up, *i)).collect();
        let all = mine.iter().map(|r| has[*r as usize]).fold(has[v as usize], |a, b| (a.0.min(b.0), a.1.max(b.1), 0.));
        if all.0 < -0.04 && all.1 > 0.04 && mine.iter().any(|r| has[*r as usize].2 > 0.) && mine.iter().any(|r| has[*r as usize].2 < 0.) { break }
        done[v as usize] = true;
        for r in mine { let (r, v) = (top(&mut up, r), top(&mut up, v)); if r != v { let (a, b) = (has[r as usize], has[v as usize]); up[r as usize] = v; has[v as usize] = (a.0.min(b.0), a.1.max(b.1), a.2 + b.2) } }
    }
    (0..pts.len() as u32).map(|v| done[v as usize].then(|| { let h = has[top(&mut up, v) as usize]; if h.2 >= 0. { 1. } else { -1. } })).collect()
}

/// The weights of the sheet's own points.
/// `limbs`: it may have an armhole or a fork, as what is sewn round one line of a body has not.
fn sheet(sewn: &Sewn, under: &Figure, f: &Figure, limbs: bool) -> Vec<Weights> {
    let names: Vec<String> = f.joints.iter().map(|j| super::moved::plain(&j.name)).collect();
    let arm = crate::cloth::wear::arm_bones(f, &names);
    let of_arm = |v: u32| under.skin[v as usize].iter().filter(|(j, _)| arm[*j as usize]).map(|x| x.1).sum::<f32>();
    let rest = under.with_faces(|t| under.mesh.face_verts(t).iter().map(|v| of_arm(*v)).sum::<f32>() < 1.5);
    let rest = if rest.mesh.faces() == 0 { under } else { &rest };
    // A cuff goes with the forearm: not with the hand that bends out of it, nor with a thumb.
    let hand: Vec<Option<u16>> = (0..f.joints.len()).map(|j| {
        let side = names[j].strip_prefix("hand_").or_else(|| ["thumb_", "index_", "middle_", "ring_", "pinky_"].iter().find_map(|n| names[j].strip_prefix(n)).and_then(|n| n.rsplit('_').next()))?;
        names.iter().position(|n| n.strip_prefix("lowerarm_") == Some(side)).map(|i| i as u16)
    }).collect();
    let to: Vec<Option<u16>> = (0..f.joints.len()).map(|j| hand[j].or(Some(j as u16))).collect();
    let pts: Vec<V3> = sewn.points.iter().map(|p| p.0).collect();
    let normal = super::smooth_normals(&Mesh::from_triangles(pts.clone(), &sewn.tris));
    let (all, trunk) = (Bvh::of(&under.mesh), Bvh::of(&rest.mesh));
    let near = round(&sewn.tris, pts.len());
    // A hand's width down from the armhole a sleeve lies on its arm alone, and the side on the trunk: where the two hang against each
    // other each would take some of what the other is on, and be drawn out from arm to side as the arm goes up.
    let apart = APART * super::poke::size(f);
    let hung: Vec<bool> = if limbs && sewn.points.iter().any(|p| p.1) && sewn.points.iter().any(|p| !p.1) {
        along(sewn, &near, (0..pts.len()).map(|v| near[v].iter().any(|i| sewn.points[*i as usize].1 != sewn.points[v].1)).collect(), apart).into_iter().map(|d| d >= apart).collect()
    } else { vec![false; pts.len()] };
    let limb = hung.iter().zip(&sewn.points).any(|(h, p)| *h && p.1).then(|| under.with_faces(|t| under.mesh.face_verts(t).iter().map(|v| of_arm(*v)).sum::<f32>() > 1.5)).filter(|l| l.mesh.faces() > 0);
    // Straight in from the cloth is what it lies on: the shirt's sleeve under a jacket's side at the
    // armpit, but not a hand that hangs outside a coat. Where nothing is, the nearest there is; and where a fold looks down along
    // the leg, what is in from it is a knee far below, and what it lies on is beside it.
    let on: Vec<(V3, bool, f32)> = pts.par_iter().zip(&normal).zip(&sewn.points).zip(&hung).with_min_len(256).map(|(((p, n), s), hung)| {
        if let Some(h) = if *hung && !s.1 { &trunk } else { &all }.ray(add(*p, mul(*n, 0.002)), mul(*n, -1.), FAR).filter(|h| all.nearest(*p, (h.t - 0.012) / 2.5).is_none()) {
            // An arm that hangs a hand's width off a coat's side is not what that side lies on.
            return (add(*p, mul(*n, 0.002 - h.t)), s.1 || !hung && h.t < NEAR * 2., h.t);
        }
        let d = if s.1 { &all } else { &trunk }.nearest(*p, FAR * 2.).map_or(FAR * 2., |n| n.0);
        (*p, s.1, d)
    }).collect();
    let at: Vec<V3> = on.iter().map(|o| o.0).collect();
    let (mut arms, body) = (super::grow::copied(&at, under, &to), super::grow::copied(&at, rest, &to));
    if let Some(limb) = &limb {
        let far: Vec<usize> = (0..pts.len()).filter(|v| hung[*v] && sewn.points[*v].1).collect();
        let got = super::grow::copied(&far.iter().map(|v| at[*v]).collect::<Vec<_>>(), limb, &to);
        far.into_iter().zip(got).for_each(|(v, w)| arms[v] = w);
    }
    let own: Vec<Weights> = arms.into_iter().zip(body).zip(&on).map(|((a, b), o)| if o.1 { a } else { b }).collect();
    // How far each point keeps to what is under it.
    // Round an armhole and a fork less: there the cloth passes from the arm to the side, and from leg to leg, over a hand's width, not from one thread to the next.
    let fork = !sewn.points.iter().any(|p| p.1);
    let wide = if fork { HOLE[2] } else { HOLE[0] };
    let hole = if limbs { from_hole(sewn, &near, &own, wide) } else { vec![f32::MAX; pts.len()] };
    // The hem of a short sleeve is a finger under the armpit, and goes with its arm all the same.
    let hem = rim(&sewn.tris).into_iter().filter(|v| sewn.points[*v as usize].1).map(|v| hole[v as usize]).fold(f32::MAX, f32::min);
    let sleeve = HOLE[1].min((hem * 0.5).max(0.012));
    // Where the one leg's cloth meets the other's: not from thread to thread, but each a long way down its own.
    let (own, forked) = if fork && limbs {
        let most = FORK * super::poke::size(f);
        let thigh = ["thigh_l", "thigh_r"].map(|n| names.iter().position(|x| x == n).map(|i| i as u16));
        // The inside of a wide leg may lie nearer the other: it goes with its own all the same.
        let mirror: Vec<Option<(bool, u16)>> = names.iter().map(|n| {
            let left = n.contains("_l") && !n.contains("_r");
            let over = if left { n.replacen("_l", "_r", 1) } else { n.replacen("_r", "_l", 1) };
            ["thigh", "calf", "foot", "ball"].iter().any(|b| n.starts_with(b)).then(|| names.iter().position(|x| *x == over)).flatten().map(|i| (left, i as u16))
        }).collect();
        let hips = super::globals(&f.joints, &f.rest());
        let mid = thigh.map(|t| t.map_or(0., |t| hips[t as usize].t[0]));
        let mid = (mid[0] + mid[1]) / 2.;
        // By the leg it was sewn round and not by where it hangs: where thighs touch, the cloth of the one goes over the middle.
        let side = legs(&sewn.tris, &pts, mid);
        let own: Vec<Weights> = own.into_iter().zip(&pts).zip(&side).map(|((w, p), side)| {
            let x = match side { Some(s) => s * 0.03, _ => p[0] - mid };
            let of = |l: bool| w.iter().filter(|x| mirror[x.0 as usize].is_some_and(|m| m.0 == l)).map(|x| x.1).sum::<f32>();
            let over = if x.abs() < 0.004 { 0. } else if of(x < 0.) > of(x > 0.) { 1. } else { ((x.abs() - 0.004) / 0.026).min(1.) };
            if over <= 0. || of(x < 0.) <= 0. { return w }
            let mut out: Weights = Vec::new();
            let mut put = |b: u16, s: f32| if s > 0. { match out.iter_mut().find(|o| o.0 == b) { Some(o) => o.1 += s, None => out.push((b, s)) } };
            for (b, s) in w { match mirror[b as usize] { Some((l, o)) if l != (x > 0.) => { put(o, s * over); put(b, s * (1. - over)) } _ => put(b, s) } }
            out
        }).collect();
        // How much more it is of the left leg than of the right.
        let of: Vec<f32> = own.iter().map(|w| w.iter().map(|x| mirror[x.0 as usize].map_or(0., |m| if m.0 { x.1 } else { -x.1 })).sum::<f32>() / w.iter().map(|x| x.1).sum::<f32>().max(1e-9)).collect();
        let from: Vec<bool> = (0..pts.len()).map(|v| near[v].iter().any(|i| { let (a, b) = (of[v], of[*i as usize]); a * b < 0. && (a - b).abs() > 0.08 })).collect();
        let low = pts.iter().zip(&from).filter(|x| *x.1).map(|x| x.0[2]).fold(f32::MAX, f32::min);
        let far = along(sewn, &near, from, most);
        // On shorts there is less of a leg to do it in.
        let hem = rim(&sewn.tris).into_iter().filter(|v| pts[*v as usize][2] < low).map(|v| far[v as usize]).fold(f32::MAX, f32::min).max(most * 0.25);
        let most = most.min(hem * 0.9);
        (laid(sewn, &near, own, &far, most), far.into_iter().map(|d| (d / most).min(1.)).collect())
    } else { (own, Vec::new()) };
    let keep: Vec<f32> = on.iter().zip(&hole).zip(&sewn.points).enumerate().map(|(v, ((o, d), s))| { let x = ((FAR - o.2) / (FAR - NEAR)).clamp(0., 1.); let e = (d / if s.1 { sleeve } else { wide }).min(forked.get(v).copied().unwrap_or(1.)); (0.6 * x * x * x) * e * e + 0.002 }).collect();
    // Each time carries it on by one thread of the sheet, and so far takes that many squared.
    let step = sewn.tris.iter().map(|t| len(sub(pts[t[0] as usize], pts[t[1] as usize]))).sum::<f32>() / sewn.tris.len().max(1) as f32;
    let times = if !limbs { 80 } else { ((wide * 0.8 / step.max(1e-4)).powi(2) as usize).clamp(80, 400) };
    held(&near, own, &keep, times)
}

/// As far along the cloth from an armhole, on the side of the body and on the arm, its points go less by what they lie on, and
/// from a fork. A sleeve that stays behind has the arm come through it; the side has room to give.
const HOLE: [f32; 3] = [0.12, 0.05, 0.13];
/// So far from its armhole along the cloth a sleeve has nothing of the side in it, nor the side of the sleeve.
const APART: f32 = 0.14;
/// And so far down its own leg the cloth at a fork goes by the other as well.
const FORK: f32 = 0.26;

/// From leg to leg along the cloth: what hangs at a fork goes half by each, and less by the other the farther down its own it is.
fn laid(sewn: &Sewn, near: &[Vec<u32>], own: Vec<Weights>, far: &[f32], wide: f32) -> Vec<Weights> {
    let at = |v: usize| sewn.points[v].0;
    let mean = |of: &[u32]| -> Weights {
        let mut out: Weights = Vec::new();
        for i in of { let s = own[*i as usize].iter().map(|x| x.1).sum::<f32>().max(1e-9); for (b, x) in &own[*i as usize] { match out.iter_mut().find(|o| o.0 == *b) { Some(o) => o.1 += x / s, None => out.push((*b, x / s)) } } }
        let s = out.iter().map(|x| x.1).sum::<f32>().max(1e-9);
        out.iter_mut().for_each(|x| x.1 /= s);
        out
    };
    // The fork's own points, each with the mean of those a hand's width round it on it; the rest go by the nearest of them.
    let on: Vec<u32> = (0..far.len() as u32).filter(|v| far[*v as usize] == 0.).collect();
    if on.is_empty() { return own }
    let mid: Vec<Weights> = on.par_iter().map(|v| mean(&on.iter().copied().filter(|i| len(sub(at(*i as usize), at(*v as usize))) < 0.03).collect::<Vec<_>>())).collect();
    let mut from: Vec<Option<u32>> = vec![None; far.len()];
    on.iter().enumerate().for_each(|(k, v)| from[*v as usize] = Some(k as u32));
    let mut order: Vec<u32> = (0..far.len() as u32).filter(|v| far[*v as usize] < wide).collect();
    order.sort_by(|a, b| far[*a as usize].total_cmp(&far[*b as usize]).then(a.cmp(b)));
    for v in &order {
        if from[*v as usize].is_some() { continue }
        from[*v as usize] = near[*v as usize].iter().filter(|i| from[**i as usize].is_some()).min_by(|a, b| (far[**a as usize] + len(sub(at(**a as usize), at(*v as usize)))).total_cmp(&(far[**b as usize] + len(sub(at(**b as usize), at(*v as usize)))))).and_then(|i| from[*i as usize]);
    }
    own.iter().enumerate().map(|(v, w)| {
        let Some(k) = from[v].filter(|_| far[v] < wide) else { return w.clone() };
        let t = far[v] / wide;
        let s = w.iter().map(|x| x.1).sum::<f32>().max(1e-9);
        let mut out: Weights = w.iter().map(|(b, x)| (*b, x / s * t)).collect();
        for (b, x) in &mid[k as usize] { match out.iter_mut().find(|o| o.0 == *b) { Some(o) => o.1 += x * (1. - t), None => out.push((*b, x * (1. - t))) } }
        out
    }).collect()
}

/// How far each point is from where what is under it goes over from one limb to the next at once, along the cloth, up to a little over `wide`.
fn from_hole(sewn: &Sewn, near: &[Vec<u32>], own: &[Weights], wide: f32) -> Vec<f32> {
    let share = |w: &Weights, b: u16| w.iter().find(|x| x.0 == b).map_or(0., |x| x.1);
    let all = |w: &Weights| w.iter().map(|x| x.1).sum::<f32>().max(1e-9);
    let jump = |a: &Weights, b: &Weights| { let (s, t) = (all(a), all(b)); a.iter().map(|x| (x.1 / s - share(b, x.0) / t).max(0.)).sum::<f32>() };
    along(sewn, near, (0..near.len()).map(|v| near[v].iter().any(|i| sewn.points[*i as usize].1 != sewn.points[v].1 || jump(&own[v], &own[*i as usize]) > 0.4)).collect(), wide)
}

/// How far along the cloth each point is from any of these, up to a little over `wide`.
fn along(sewn: &Sewn, near: &[Vec<u32>], from: Vec<bool>, wide: f32) -> Vec<f32> {
    let at = |v: usize| sewn.points[v].0;
    let mut far: Vec<f32> = from.into_iter().map(|f| if f { 0. } else { f32::MAX }).collect();
    for _ in 0..90 {
        let next: Vec<f32> = (0..far.len()).into_par_iter().with_min_len(512).map(|v| near[v].iter().map(|i| far[*i as usize]).zip(&near[v]).filter(|x| x.0 < wide).map(|(d, i)| d + len(sub(at(v), at(*i as usize)))).fold(far[v], f32::min)).collect();
        if next == far { break }
        far = next;
    }
    far
}

/// Shares of at most `n` bones. Bones of the back, `back` in order, that lie next to each other move
/// nearly alike, so the least of them goes to those beside it before a limb's share is left out: an
/// armpit hangs on three of the back, the collar bone and the arm, and without the arm it tears.
pub(super) fn few(mut w: Weights, n: usize, back: &[u16]) -> Weights {
    let place = |b: u16| back.iter().position(|x| *x == b);
    while w.len() > n {
        let mut on: Vec<(usize, usize)> = w.iter().enumerate().filter_map(|(i, x)| place(x.0).map(|p| (p, i))).collect();
        if on.len() < 2 { break }
        on.sort_unstable();
        let k = (0..on.len()).min_by(|a, b| w[on[*a].1].1.total_cmp(&w[on[*b].1].1)).unwrap_or(0);
        let (i, x) = (on[k].1, w[on[k].1].1);
        match (k.checked_sub(1).map(|k| on[k]), on.get(k + 1)) {
            (Some((a, i)), Some((b, j))) => { let t = (on[k].0 - a) as f32 / (b - a) as f32; w[i].1 += x * (1. - t); w[*j].1 += x * t }
            (Some((_, i)), None) => w[i].1 += x,
            (None, Some((_, j))) => w[*j].1 += x,
            _ => {}
        }
        w.remove(i);
    }
    most(w, n)
}

/// The bones of the back of a body, from the hips up.
pub(super) fn back(f: &Figure) -> Vec<u16> {
    let names: Vec<String> = f.joints.iter().map(|j| super::moved::plain(&j.name)).collect();
    std::iter::once("pelvis".to_string()).chain((1..10).map(|i| format!("spine_{i:02}"))).filter_map(|n| names.iter().position(|x| *x == n).map(|i| i as u16)).collect()
}

/// How many times at most a garment's weights are tried in the poses a body takes.
const TURNS: usize = 16;

/// The weights changed until the garment stays outside of what is under it, tried in the poses a body
/// takes: where it went inside it is given shares of the bones that take it out again.
fn tried(sewn: &Sewn, mut w: Vec<Weights>, under: &Figure, f: &Figure, quick: bool) -> Vec<Weights> {
    let body = seen(under);
    let bones = Figure { joints: f.joints.clone(), skin: under.skin.clone(), ..Default::default() };
    // A sleeve is asked of its arm alone first: in an armpit the side is nearer, and what is deep in the arm is outside of that.
    let names: Vec<String> = f.joints.iter().map(|j| super::moved::plain(&j.name)).collect();
    let arm = crate::cloth::wear::arm_bones(f, &names);
    let of_arm: Vec<bool> = under.skin.iter().map(|h| h.iter().filter(|(j, _)| arm[*j as usize]).map(|x| x.1).sum::<f32>() > 0.6).collect();
    // Outside of one thigh's bone nothing goes by the other leg, however well a share of it would take a hem out of the hip:
    // a shirt's end stood a quarter of the way to where the other one goes.
    let g = super::globals(&f.joints, &f.rest());
    let thigh = ["thigh_l", "thigh_r"].map(|n| names.iter().position(|x| x == n).map(|i| g[i].t[0]));
    let mid = match thigh { [Some(l), Some(r)] => Some(((l + r) / 2., (l - r).abs() / 2.)), _ => None };
    let leg: Vec<f32> = names.iter().map(|n| if !["thigh", "calf", "foot", "ball"].iter().any(|b| n.starts_with(b)) { 0. } else if n.contains("_l") && !n.contains("_r") { 1. } else { -1. }).collect();
    let far_leg = |p: V3, b: u16| mid.is_some_and(|(m, wide)| leg[b as usize] * (p[0] - m) < -wide);
    let arms: Vec<[u32; 3]> = if sewn.points.iter().any(|p| p.1) { body.iter().filter(|t| t.iter().all(|v| of_arm[*v as usize])).copied().collect() } else { Vec::new() };
    let poses: Vec<Pose> = super::range::poses(&bones, true).iter().step_by(if quick { 3 } else { 1 }).map(|p| {
        let by = f.moves(p);
        Pose { wall: Skin::new(under, &body, &by), arm: Skin::new(under, &arms, &by).open(&arms, under.mesh.vertices()), by }
    }).collect();
    let pts: Vec<V3> = sewn.points.iter().map(|p| p.0).collect();
    let near = round(&sewn.tris, pts.len());
    // As far off as it lies at rest, up to what keeps two layers apart.
    let rest = Skin::new(under, &body, &f.moves(&f.rest()));
    let gap: Vec<f32> = pts.par_iter().map(|p| rest.off(*p, 0.05).map_or(CLEAR, |o| o.0.clamp(0.0005, CLEAR))).collect();
    let mut hot = vec![0f32; pts.len()];
    let back = back(f);
    // What it takes is of the bones that hold this bit of it to start with, and not by a trace: turn by turn a knee's would come up into the
    // fork, from a thousandth to a half.
    // A sleeve has no fork, and what is rolled up to the elbow needs the little it has of the forearm.
    let trace = if arms.is_empty() { TRACE } else { 0. };
    let on: Vec<Vec<u16>> = (0..pts.len()).into_par_iter().with_min_len(256).map(|v| {
        let mut on: Vec<u16> = std::iter::once(&(v as u32)).chain(&near[v]).flat_map(|i| std::iter::once(i).chain(&near[*i as usize])).flat_map(|i| &w[*i as usize]).filter(|x| x.1 > trace).map(|x| x.0).collect();
        on.sort_unstable();
        on.dedup();
        on
    }).collect();
    // How much longer than at rest each thread of it gets in the poses, at the most.
    let threads: Vec<(u32, u32)> = near.iter().enumerate().flat_map(|(a, n)| n.iter().map(move |b| (a as u32, *b))).filter(|e| e.0 < e.1).collect();
    let drawn = |w: &[Weights]| -> Vec<f32> {
        let mut most = vec![0f32; threads.len()];
        for p in &poses {
            let at: Vec<V3> = pts.par_iter().zip(w).with_min_len(256).map(|(q, w)| placed(&p.by, w, *q)).collect();
            most.par_iter_mut().zip(&threads).with_min_len(1024).for_each(|(m, (a, b))| *m = m.max(len(sub(at[*a as usize], at[*b as usize])) - len(sub(pts[*a as usize], pts[*b as usize]))));
        }
        most
    };
    let was = drawn(&w);
    // One trouser leg is not asked more than that: where it lies on the other it would take that one's bones, and be a web between them.
    let sleeved = !arms.is_empty();
    for turn in 0..if quick { 2 } else if sleeved { TURNS } else { 6 } {
        w.iter_mut().for_each(|w| *w = few(std::mem::take(w), 4, &back));
        let next: Vec<Option<Weights>> = (0..pts.len()).into_par_iter().with_min_len(64).map(|v| {
            // Where each pose would have it.
            let goals: Vec<(V3, bool)> = poses.iter().map(|p| {
                let at = placed(&p.by, &w[v], pts[v]);
                let own = if sewn.points[v].1 { p.arm.off(at, 0.03).filter(|o| o.0 < gap[v]) } else { None };
                match own.or_else(|| p.wall.off(at, 0.06)) {
                    Some((d, n)) if d < gap[v] => (add(at, mul(n, gap[v] - d)), true),
                    _ => (at, false),
                }
            }).collect();
            if !goals.iter().any(|g| g.1) { return None }
            // Its own bones and those of the cloth round it.
            let mut from: Weights = w[v].iter().filter(|x| on[v].contains(&x.0) && !far_leg(pts[v], x.0)).copied().collect();
            if from.is_empty() { from = w[v].clone() }
            for b in &on[v] { if from.iter().all(|y| y.0 != *b) && !far_leg(pts[v], *b) { from.push((*b, 1e-4)) } }
            let from = most(from, super::fit::MOST);
            let mut wish = super::fit::Wish::new(from.len());
            for (p, (goal, moved)) in poses.iter().zip(&goals) {
                let off: Vec<V3> = from.iter().map(|(b, _)| sub(p.by[*b as usize].point(pts[v]), *goal)).collect();
                wish.place(&off, if *moved { 6. } else { 1. });
            }
            let mut own = [0f64; super::fit::MOST];
            own.iter_mut().zip(&from).for_each(|(o, x)| *o = x.1 as f64);
            let got = wish.best(&own, 0.002);
            Some(from.iter().zip(got).map(|(x, k)| (x.0, k as f32)).filter(|x| x.1 > 1e-3).collect())
        }).collect();
        if next.iter().all(Option::is_none) { break }
        for ((w, n), h) in w.iter_mut().zip(next).zip(&mut hot) {
            if let Some(n) = n { (*w, *h) = (n, 1.) }
        }
        // What changed is evened out into what is round it, and held to by the rest: less each time, or a
        // sleeve's hem would come to rest between what its arm asks and what the side beside it has.
        let own = if sleeved { (0.3 * 1.3f32.powi(turn as i32)).min(4.) } else { 0.3 };
        for _ in 0..3 { hot = (0..hot.len()).map(|v| near[v].iter().map(|i| hot[*i as usize] * 0.7).fold(hot[v], f32::max)).collect(); }
        let keep: Vec<f32> = hot.iter().map(|h| own + 3. * (1. - h)).collect();
        w = held(&near, w, &keep, 20);
    }
    // Two threads side by side may have found each its own way out, the one by the forearm and the other by the upper arm, and what is
    // between them tears as the elbow bends. That is evened out, no farther round than it takes, though it lies nearer the skin for it.
    let most = TORN * super::poke::size(f);
    let round = |hot: &[bool]| -> Vec<bool> { (0..hot.len()).into_par_iter().with_min_len(1024).map(|v| hot[v] || near[v].iter().any(|i| hot[*i as usize])).collect() };
    let mut hot = vec![false; pts.len()];
    for turn in 0..16 {
        let mut torn = vec![false; pts.len()];
        for (((a, b), now), was) in threads.iter().zip(drawn(&w)).zip(&was) { if now > most.max(was * 1.1) { (torn[*a as usize], torn[*b as usize]) = (true, true) } }
        if !torn.contains(&true) { break }
        // Farther only where it still tears.
        for _ in 0..2 + turn / 4 { torn = round(&torn) }
        hot.iter_mut().zip(torn).for_each(|(h, t)| *h |= t);
        let keep: Vec<f32> = hot.iter().map(|h| if *h { 0.1 } else { 1e4 }).collect();
        w = held(&near, w, &keep, 4);
    }
    w
}

/// A thread of a garment drawn out by more than this in a pose, metres on a grown body, is a tear.
const TORN: f32 = 0.015;

/// Less than this of a bone is what evening out left of it far from where it holds the cloth.
const TRACE: f32 = 0.02;

/// Two layers of cloth keep this far apart in every pose, unless they lay closer.
const CLEAR: f32 = 0.004;

struct Pose {
    by: Vec<relay_mesh::math::Xf>,
    wall: Skin,
    /// Its arms alone, which end at the shoulders.
    arm: Skin,
}

/// A surface in a pose, to be asked which side of it a point is on.
struct Skin {
    tree: Bvh,
    /// Which triangles are at its edge, past which there is no telling.
    edge: Vec<bool>,
    /// Each triangle's point normals, for a side that does not change over an edge.
    normal: Vec<[V3; 3]>,
}

impl Skin {
    fn new(f: &Figure, tris: &[[u32; 3]], by: &[relay_mesh::math::Xf]) -> Skin {
        let at: Vec<V3> = f.mesh.positions.par_iter().zip(&f.skin).map(|(p, h)| super::blend(by, h).point(*p)).collect();
        let mut n = vec![[0f32; 3]; at.len()];
        for t in tris {
            let [a, b, c] = t.map(|v| at[v as usize]);
            let d = cross(sub(b, a), sub(c, a));
            t.iter().for_each(|v| n[*v as usize] = add(n[*v as usize], d));
        }
        let n: Vec<V3> = n.into_iter().map(unit).collect();
        Skin { edge: Vec::new(), tree: Bvh::new(tris.iter().map(|t| t.map(|v| at[v as usize])).collect()), normal: tris.iter().map(|t| t.map(|v| n[v as usize])).collect() }
    }

    /// The same of a part of a surface.
    fn open(mut self, tris: &[[u32; 3]], points: usize) -> Skin {
        let mut open = vec![false; points];
        super::wear::hems(tris).into_iter().for_each(|(a, b)| (open[a as usize], open[b as usize]) = (true, true));
        self.edge = tris.iter().map(|t| t.iter().any(|v| open[*v as usize])).collect();
        self
    }

    /// How far outside of it a point is, below zero inside, and the way out.
    fn off(&self, p: V3, max: f32) -> Option<(f32, V3)> {
        let (d, q, t) = self.tree.nearest(p, max)?;
        if self.edge.get(t as usize) == Some(&true) { return None }
        let [a, b, c] = self.tree.triangles()[t as usize];
        let whole = len(cross(sub(b, a), sub(c, a))).max(1e-12);
        let part = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))];
        let n = unit(self.normal[t as usize].iter().zip(part).fold([0.; 3], |s, (n, k)| add(s, mul(*n, k / whole))));
        Some(if dot(sub(p, q), n) < 0. { (-d, n) } else { (d, n) })
    }
}

/// The faces of what is under a garment that lie on the outside: not a shirt's tail in the trousers
/// over it, which may go where it likes.
pub(super) fn seen(f: &Figure) -> Vec<[u32; 3]> {
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let layer = f.mesh.u32s("worn").map_or_else(|| vec![0; tris.len()], <[u32]>::to_vec);
    let tree = Bvh::of(&f.mesh);
    let at = &f.mesh.positions;
    tris.par_iter().enumerate().with_min_len(512).filter(|(t, v)| {
        let [a, b, c] = v.map(|v| at[v as usize]);
        let n = unit(cross(sub(b, a), sub(c, a)));
        let p = add(mul(add(add(a, b), c), 1. / 3.), mul(n, 0.0008));
        tree.ray(p, n, 0.03).is_none_or(|h| layer[h.tri as usize] <= layer[*t])
    }).map(|(_, v)| *v).collect()
}

fn placed(by: &[relay_mesh::math::Xf], w: &Weights, p: V3) -> V3 {
    let s: f32 = w.iter().map(|x| x.1).sum();
    w.iter().fold([0.; 3], |q, (b, k)| add(q, mul(by[*b as usize].point(p), k / s)))
}

/// Only the shares that weigh most, one in all.
pub(super) fn most(mut w: Weights, n: usize) -> Weights {
    w.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
    w.truncate(n);
    let s: f32 = w.iter().map(|x| x.1).sum::<f32>().max(1e-9);
    w.iter_mut().for_each(|x| x.1 /= s);
    w
}

/// The four shares that weigh most, each less the fifth: then one that comes in as another goes out
/// does so from nothing, and the cloth has no step there. The bigger shares are made a little bigger
/// first: where five weigh nearly alike, what is left of them after that is all noise, and points
/// stand out of the cloth.
pub(super) fn four(mut w: Weights) -> Weights {
    w.iter_mut().for_each(|x| x.1 = x.1.powf(1.2));
    w.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
    if let Some(next) = w.get(4).map(|x| x.1) {
        // Five alike would leave nothing.
        let less = next.min(w[0].1 * 0.98);
        w.iter_mut().for_each(|x| x.1 = (x.1 - less).max(0.));
    }
    most(w, 4)
}

/// The points round each point of a sheet.
pub(super) fn round(tris: &[[u32; 3]], n: usize) -> Vec<Vec<u32>> {
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); n];
    for t in tris {
        for k in 0..3 {
            near[t[k] as usize].extend([t[(k + 1) % 3], t[(k + 2) % 3]]);
        }
    }
    near.iter_mut().for_each(|n| { n.sort_unstable(); n.dedup(); });
    near
}

/// Weights evened out along a sheet, each point holding on to its own by `keep`: 0 not at all, 1 as
/// much as to all round it together.
pub(super) fn held(near: &[Vec<u32>], own: Vec<Weights>, keep: &[f32], times: usize) -> Vec<Weights> {
    let own: Vec<Weights> = own.into_iter().map(|mut w| { let s = w.iter().map(|x| x.1).sum::<f32>().max(1e-9); w.iter_mut().for_each(|x| x.1 /= s); w }).collect();
    let mut w = own.clone();
    for _ in 0..times {
        w = (0..w.len()).into_par_iter().with_min_len(256).map(|v| {
            let n = &near[v];
            if n.is_empty() { return own[v].clone() }
            let mut out: Weights = Vec::with_capacity(8);
            let mut put = |of: &Weights, k: f32| for (b, x) in of {
                match out.iter_mut().find(|(c, _)| c == b) { Some(e) => e.1 += x * k, None => out.push((*b, x * k)) }
            };
            let all = 1. / (1. + keep[v]);
            n.iter().for_each(|i| put(&w[*i as usize], all / n.len() as f32));
            put(&own[v], keep[v] * all);
            out.retain(|x| x.1 > 1e-4);
            out
        }).collect();
    }
    w
}
