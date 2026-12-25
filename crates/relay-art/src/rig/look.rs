//! What a camera sees of a dressed body in a pose: from ten sides, drawn small, which face is in front
//! at each point, and whether it came through the cloth that covered it as it was made. A
//! point of skin 3 mm out of a shirt is a fault where one sees it and none in the pit of an arm, and
//! only looking tells the two apart.

use super::Figure;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};

/// Further than this under a garment nothing is covered by it, nor by what swings.
const DEEP: f32 = 0.06;
const SWINGS: f32 = 0.25;
/// Further before it than this it is something else that is there.
const FAR: f32 = 0.15;
/// A garment's edge is this wide.
const LIP: f32 = 0.012;
/// How large a point of the picture is.
const POINT: f32 = 0.004;
/// The most points a picture is across.
const ACROSS: f32 = 900.;
/// What is through by less than this does not show: a thread's thickness.
const THIN: f32 = 0.0015;
const NONE: u32 = u32::MAX;

/// The clothes of a figure, ready to be looked at in any pose.
pub struct Worn {
    tris: Vec<[u32; 3]>,
    /// The garment whose outer side each face is, 0 for all else, and whether it is by an edge of it.
    of: Vec<u32>,
    rim: Vec<bool>,
    /// The garment that covers each face at rest, 0 for none.
    under: Vec<u32>,
    /// Of the body itself or the outer side of what it wears: not a lining, nor hair.
    own: Vec<bool>,
    swings: Vec<bool>,
    k: f32,
}

/// One patch of what came through, from one side.
#[derive(Debug, Clone)]
pub struct Patch {
    pub garment: u32,
    /// How far through, metres, and how much of it one sees, square metres.
    pub deep: f32,
    pub area: f32,
    /// Its faces with how much of each one sees, and the one furthest through.
    pub faces: Vec<(u32, f32)>,
    pub worst: u32,
}

/// What is seen from one side.
#[derive(Default)]
pub struct Sight {
    pub through: Vec<Patch>,
    /// The faces that show and came through nothing, and how much of each one sees, square metres.
    pub shown: Vec<(u32, f32)>,
    /// Those before their cover with something else before them; found only where asked for.
    pub behind: Vec<(u32, f32)>,
}

/// From which sides one looks: the way right, the way up in the picture, and the way in.
pub fn sides() -> Vec<[V3; 3]> {
    (0..8).map(|i| (i as f32 * 45., 8f32)).chain([(25., 48.), (205., 48.)]).map(|(turn, tilt)| {
        let ((s, c), (u, v)) = (turn.to_radians().sin_cos(), tilt.to_radians().sin_cos());
        let way = [s * v, c * v, -u];
        let right = unit(cross(way, [0., 0., 1.]));
        [right, cross(right, way), way]
    }).collect()
}

/// Which points are within `far` of one of those marked.
fn near(at: &[V3], marked: &[bool], far: f32) -> Vec<bool> {
    let cell = |p: V3| p.map(|x| (x / far).floor() as i32);
    let mut held: std::collections::HashMap<[i32; 3], Vec<u32>> = Default::default();
    marked.iter().enumerate().filter(|m| *m.1).for_each(|(v, _)| held.entry(cell(at[v])).or_default().push(v as u32));
    at.par_iter().zip(marked).with_min_len(512).map(|(p, m)| {
        let c = cell(*p);
        *m || (0..27).any(|i| held.get(&[c[0] + i % 3 - 1, c[1] + i / 3 % 3 - 1, c[2] + i / 9 - 1]).is_some_and(|h| h.iter().any(|v| { let d = sub(at[*v as usize], *p); dot(d, d) < far * far })))
    }).collect()
}

/// Where a garment ends, by its outer side: its hems, not the edge of a pocket, a band or a fly that is sewn on it, past which its cloth goes on.
pub(super) fn ends(at: &[V3], own: &[[u32; 3]], k: f32) -> Vec<[u32; 2]> {
    let mut sides: Vec<([u32; 2], u32)> = own.iter().enumerate().flat_map(|(n, t)| (0..3).map(move |i| { let (a, b) = (t[i], t[(i + 1) % 3]); ([a.min(b), a.max(b)], n as u32) })).collect();
    sides.sort_unstable();
    let once: Vec<([u32; 2], u32)> = sides.chunk_by(|a, b| a.0 == b.0).filter(|c| c.len() == 1).map(|c| c[0]).collect();
    if once.is_empty() { return Vec::new() }
    let face = |t: usize| own[t].map(|v| at[v as usize]);
    let way = |[a, b, c]: [V3; 3]| unit(cross(sub(b, a), sub(c, a)));
    let tree = Bvh::new((0..own.len()).map(face).collect());
    once.into_par_iter().with_min_len(256).filter(|(e, t)| {
        let (f, n) = (face(*t as usize), way(face(*t as usize)));
        let [a, b] = e.map(|v| at[v as usize]);
        let mid = mul(add(a, b), 0.5);
        let out = { let o = unit(cross(sub(b, a), n)); let c = mul(add(add(f[0], f[1]), f[2]), 1. / 3.); if dot(o, sub(mid, c)) < 0. { mul(o, -1.) } else { o } };
        let from = add(mid, add(mul(out, 0.004 * k), mul(n, 0.004 * k)));
        !tree.ray(from, mul(n, -1.), 0.013 * k).is_some_and(|h| dot(way(face(h.tri as usize)), n) > 0.3)
    }).map(|x| x.0).collect()
}

/// Each of these faces once, in order, with its points' area.
fn tally(all: &[u32], px: f32) -> Vec<(u32, f32)> { all.chunk_by(|a, b| a == b).map(|c| (c[0], c.len() as f32 * px * px)).collect() }

impl Worn {
    /// None of a figure that wears nothing.
    pub fn new(f: &Figure) -> Option<Worn> {
        let worn = f.mesh.u32s("worn").filter(|w| w.iter().any(|w| *w > 1))?;
        let (swing, k) = (f.mesh.u32s("swing"), super::poke::size(f));
        let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
        let of: Vec<u32> = worn.iter().map(|w| if w % 2 == 0 { w / 2 } else { 0 }).collect();
        let most = of.iter().copied().max().unwrap_or(0) as usize;
        let mut swings = vec![false; most + 1];
        if let Some(s) = swing { of.iter().zip(s).filter(|x| *x.1 > 0).for_each(|(g, _)| swings[*g as usize] = true) }
        swings[0] = false;
        // ---- its edges
        let at = &f.mesh.positions;
        let mut edge = vec![false; at.len()];
        for g in 1..=most as u32 {
            let own: Vec<[u32; 3]> = tris.iter().zip(&of).filter(|x| *x.1 == g).map(|x| *x.0).collect();
            ends(at, &own, k).iter().flatten().for_each(|v| edge[*v as usize] = true);
        }
        // The lip of a boot is many small faces wide.
        let lip = near(at, &edge, LIP * k);
        let rim: Vec<bool> = tris.iter().zip(&of).map(|(t, g)| *g > 0 && t.iter().any(|v| lip[*v as usize])).collect();
        // ---- what is under what: straight out from each face, the garment there that faces the same way
        let over: Vec<Vec<usize>> = (0..most).map(|l| (0..tris.len()).filter(|t| of[*t] as usize > l).collect()).collect();
        let trees: Vec<Bvh> = over.iter().map(|o| Bvh::new(o.iter().map(|t| tris[*t].map(|v| at[v as usize])).collect())).collect();
        let normal = super::smooth_normals(&f.mesh);
        let under = (0..tris.len()).into_par_iter().with_min_len(512).map(|t| {
            let l = worn[t] as usize / 2;
            // Inner sides cover nothing and are covered by all; what hangs over it as hair does is not under it.
            if l >= most || worn[t] == 0 && swing.is_some_and(|s| s[t] > 0) { return 0 }
            let v = tris[t].map(|v| at[v as usize]);
            let p = mul(add(add(v[0], v[1]), v[2]), 1. / 3.);
            let n = unit(tris[t].iter().fold([0.; 3], |s, v| add(s, normal[*v as usize])));
            // A lining is under what its outer side is under.
            let n = if worn[t] % 2 == 1 { mul(n, -1.) } else { n };
            for (n, far) in [(n, DEEP), (n, SWINGS)] {
                let Some(h) = trees[l].ray(sub(p, mul(n, 0.001 * k)), n, far * k) else { continue };
                let o = over[l][h.tri as usize];
                let [a, b, c] = tris[o].map(|v| at[v as usize]);
                if dot(n, cross(sub(b, a), sub(c, a))) > 0. && (h.t < DEEP * k || swings[of[o] as usize]) { return of[o] }
            }
            0
        }).collect();
        let own = (0..tris.len()).map(|t| if worn[t] == 0 { swing.is_none_or(|s| s[t] == 0) } else { worn[t] % 2 == 0 }).collect();
        Some(Worn { tris, of, rim, under, own, swings, k })
    }

    /// What one sees of it from one of the [`sides`], with its points at `at`.
    pub fn from(&self, at: &[V3], side: &[V3; 3]) -> Sight { self.drawn(at, side, false) }

    /// The same, and what is in front of its cover with more that came through before it.
    pub fn peeled(&self, at: &[V3], side: &[V3; 3]) -> Sight { self.drawn(at, side, true) }

    fn drawn(&self, at: &[V3], [right, up, way]: &[V3; 3], peel: bool) -> Sight {
        let flat: Vec<V3> = at.iter().map(|p| [dot(*p, *right), dot(*p, *up), dot(*p, *way)]).collect();
        let (lo, hi) = flat.iter().fold(([f32::MAX; 2], [f32::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        let wide = (hi[0] - lo[0]).max(hi[1] - lo[1]);
        if !(wide.is_finite() && wide > 0.) { return Sight::default() }
        let px = (POINT * self.k.min(1.)).max(wide / ACROSS);
        let (w, h) = (((hi[0] - lo[0]) / px) as usize + 3, ((hi[1] - lo[1]) / px) as usize + 3);
        let place = |v: u32| { let p = flat[v as usize]; [(p[0] - lo[0]) / px + 1., (p[1] - lo[1]) / px + 1., p[2]] };
        let mut front = vec![(f32::MAX, NONE); w * h];
        let garments = self.swings.len() - 1;
        let mut cloth: Vec<Vec<f32>> = vec![vec![f32::MAX; w * h]; garments];
        let mut back = vec![vec![f32::MAX; w * h]; garments];
        // Each point of the picture a face lies on, how deep it is there, and whether the face looks away.
        let draw = |t: usize, on: &mut dyn FnMut(usize, f32, bool)| {
            let p = self.tris[t].map(place);
            let whole = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
            // What faces away counts too: a lining whose outer side was cut away shows its back, in a picture and in cloth of two sides.
            let away = whole < 0.;
            if whole.abs() <= 1e-6 { return }
            let min = |k: usize| p[0][k].min(p[1][k]).min(p[2][k]).ceil().max(0.) as usize;
            let max = |k: usize| p[0][k].max(p[1][k]).max(p[2][k]).floor() as usize;
            for y in min(1)..=max(1).min(h - 1) {
                for x in min(0)..=max(0).min(w - 1) {
                    let q = [x as f32, y as f32];
                    let part = |a: usize, b: usize| ((p[b][0] - p[a][0]) * (q[1] - p[a][1]) - (q[0] - p[a][0]) * (p[b][1] - p[a][1])) / whole;
                    let (c, a) = (part(0, 1), part(1, 2));
                    let b = 1. - a - c;
                    if a < 0. || b < 0. || c < 0. { continue }
                    let z = a * p[0][2] + b * p[1][2] + c * p[2][2];
                    let i = y * w + x;
                    on(i, z, away);
                }
            }
        };
        for t in 0..self.tris.len() {
            let (g, own) = (self.of[t] as usize, self.own[t]);
            draw(t, &mut |i, z, away| {
                if away && own { back[g.saturating_sub(1)..].iter_mut().filter(|b| z < b[i]).for_each(|b| b[i] = z) }
                if g > 0 && !away && z < cloth[g - 1][i] { cloth[g - 1][i] = z }
                if (z, t as u32) < front[i] { front[i] = (z, t as u32) }
            });
        }
        // ---- what is in front of the cloth that was over it
        let face = |t: u32| self.tris[t as usize].map(|v| at[v as usize]);
        let level = |t: u32| { let [a, b, c] = face(t); dot(unit(cross(sub(b, a), sub(c, a))), *way).abs() };
        // The outside of a garment as one looks at it: of one sheet, at whose inner side one looks up a hem, one sees the back.
        let outside = |t: u32, g: u32| t != NONE && self.of[t as usize] == g && !self.rim[t as usize] && { let [a, b, c] = face(t); dot(cross(sub(b, a), sub(c, a)), *way) < 0. };
        let deep: Vec<f32> = front.iter().enumerate().map(|(i, (z, t))| {
            if *t == NONE { return 0. }
            let g = self.under[*t as usize] as usize;
            if g == 0 { return 0. }
            let d = cloth[g - 1][i] - z;
            // With the far side of the leg between them, as a shin before the toe of its own shoe, it is not through it; nor with that of
            // the garment, when one looks in at its hem.
            if back[g - 1][i] > *z && back[g - 1][i] < cloth[g - 1][i] { return 0. }
            // Below nothing: through it by so little that it does not show, and yet no place where it shows of its own right.
            if d > THIN && d < FAR * self.k { d * level(*t).max(0.05) } else if d > 0. && d <= THIN { -1. } else { 0. }
        }).collect();
        let mut out = Sight::default();
        if peel {
            // What lies behind something else that came through shows as soon as that is cut away.
            for t in (0..self.tris.len()).filter(|t| self.under[*t] > 0) {
                let (g, mut n) = (self.under[t] as usize, 0usize);
                let far = FAR * self.k;
                draw(t, &mut |i, z, _| {
                    let (c, b) = (cloth[g - 1][i], back[g - 1][i]);
                    if front[i].1 != t as u32 && c - z > THIN && c - z < far && !(b > z && b < c) && self.under[front[i].1 as usize] > 0 { n += 1 }
                });
                if n > 0 { out.behind.push((t as u32, n as f32 * px * px)) }
            }
        }
        // ---- islands of what is covered in the midst of what covers it: no place where it shows of its own right, how little of it is through
        let mut island = vec![false; w * h];
        let mut done = vec![false; w * h];
        for i in 0..w * h {
            if done[i] || front[i].1 == NONE || self.under[front[i].1 as usize] == 0 { continue }
            let g = self.under[front[i].1 as usize];
            let (mut all, mut todo, mut met, mut round) = (vec![], vec![i], 0usize, 0usize);
            done[i] = true;
            while let Some(i) = todo.pop() {
                all.push(i);
                for j in [i - 1, i + 1, i - w, i + w] {
                    let t = front[j].1;
                    if t != NONE && self.under[t as usize] == g { if !done[j] { done[j] = true; todo.push(j) } continue }
                    round += 1;
                    if outside(t, g) && (front[j].0 - front[i].0).abs() < 0.03 * self.k { met += 1 }
                }
            }
            if met * 2 > round { all.iter().for_each(|i| island[*i] = true) }
        }
        done.fill(false);
        let mut trees: std::collections::HashMap<u32, Bvh> = Default::default();
        let mut legal = vec![false; w * h];
        for i in 0..w * h {
            if front[i].1 == NONE { continue }
            if deep[i] <= 0. { legal[i] = deep[i] == 0. && !island[i]; continue }
            if done[i] { continue }
            // A patch, by what garment it came through.
            let g = self.under[front[i].1 as usize];
            let (mut all, mut todo, mut met, mut round) = (vec![], vec![i], 0usize, 0usize);
            done[i] = true;
            while let Some(i) = todo.pop() {
                all.push(i);
                // An empty border is all round the picture.
                for j in [i - 1, i + 1, i - w, i + w] {
                    let t = front[j].1;
                    if t != NONE && deep[j] > 0. && self.under[t as usize] == g {
                        if !done[j] { done[j] = true; todo.push(j) }
                        continue;
                    }
                    round += 1;
                    if t != NONE && deep[j] < 0. && self.under[t as usize] == g { met += 1; continue }
                    // Where it comes out the cloth behind it goes on beside it; past a hem it does not.
                    if outside(t, g) && (front[j].0 - cloth[g as usize - 1][i]).abs() < 0.015 * self.k { met += 1 }
                }
            }
            let depth = all.iter().map(|i| deep[*i]).fold(0., f32::max);
            // Hardly met by it, it is bare skin beside a hem; a speck, or one half met, is told as neither.
            if met * 12 < round { all.iter().for_each(|i| legal[*i] = !island[*i]); continue }
            // A belly that hangs over a waistband meets it below only; what came through has cloth most of the way round.
            if met * 2 < round || depth < THIN || all.len() < 2 { continue }
            let worst = all.iter().copied().max_by(|a, b| deep[*a].total_cmp(&deep[*b]).then(b.cmp(a))).unwrap_or(i);
            let mut faces: Vec<u32> = all.iter().map(|i| front[*i].1).collect();
            faces.sort_unstable();
            let faces = tally(&faces, px);
            // An ankle that one sees by looking up a hem has its cloth over it all the same.
            let tree = &trees.entry(g).or_insert_with(|| { let own: Vec<usize> = (0..self.tris.len()).filter(|t| self.of[*t] == g).collect(); Bvh::new(own.iter().map(|t| face(*t as u32)).collect()) });
            let within = |t: u32| {
                let [a, b, c] = face(t);
                let n = unit(cross(sub(b, a), sub(c, a)));
                tree.ray(add(mul(add(add(a, b), c), 1. / 3.), mul(n, 5e-4)), n, DEEP * self.k).is_some_and(|h| { let [a, b, c] = tree.triangles()[h.tri as usize]; dot(n, cross(sub(b, a), sub(c, a))) > 0. })
            };
            if faces.iter().filter(|f| within(f.0)).map(|f| f.1).sum::<f32>() * 2. > faces.iter().map(|f| f.1).sum::<f32>() { continue }
            out.through.push(Patch { garment: g, deep: depth, area: all.len() as f32 * px * px, faces, worst: front[worst].1 });
        }
        let mut shown: Vec<u32> = front.iter().zip(&legal).filter(|x| *x.1).map(|x| x.0.1).collect();
        shown.sort_unstable();
        out.shown = tally(&shown, px);
        out
    }

    /// The faces beside each.
    pub fn beside(&self) -> Vec<[u32; 3]> {
        let mut sides: Vec<([u32; 2], u32)> = self.tris.iter().enumerate().flat_map(|(t, v)| (0..3).map(move |i| { let (a, b) = (v[i], v[(i + 1) % 3]); ([a.min(b), a.max(b)], t as u32) })).collect();
        sides.sort_unstable();
        let mut out = vec![[NONE; 3]; self.tris.len()];
        for s in sides.windows(2).filter(|s| s[0].0 == s[1].0) {
            for (a, b) in [(s[0].1, s[1].1), (s[1].1, s[0].1)] {
                if let Some(o) = out[a as usize].iter_mut().find(|o| **o == NONE) { *o = b }
            }
        }
        out
    }

    /// Whether a face lies under a garment at rest.
    pub fn covered(&self, t: usize) -> bool { self.under[t] > 0 }

    /// The garment a face lies under at rest, 0 for none.
    pub fn over(&self, t: usize) -> u32 { self.under[t] }

    /// Whether a garment, or some of it, swings.
    pub fn swings(&self, garment: u32) -> bool { self.swings[garment as usize] }

    /// The first face of a garment.
    pub fn first(&self, garment: u32) -> Option<usize> { self.of.iter().position(|g| *g == garment) }
}
