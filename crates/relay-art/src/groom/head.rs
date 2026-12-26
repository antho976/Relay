//! Where on a body hair grows: a head's own frame, its hairline, and roots spread over skin.

use super::{ease, luck};
use crate::rig::human::growth;
use crate::rig::human::head::{hairline, Face};
use crate::rig::moved::plain;
use crate::rig::{globals, Figure, Hang};
use crate::tex::skin::FaceIs;
use crate::tex::visage::LAYERS;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// A place of a face as it is on the usual head, which all heads from the cage are made of: there in its centimetres, and
/// how far it is over the lips, the lids and the ears. What grows by it grows right on every face.
#[derive(Debug, Clone, Copy)]
pub struct Usual {
    pub at: V3,
    pub lip: f32,
    pub lid: f32,
    pub ear: f32,
}

/// The skin of such a head, to find that of any place on it.
struct Usually {
    tree: Bvh,
    of: Vec<[[f32; 6]; 3]>,
}

impl Usually {
    fn new(f: &Figure) -> Option<Usually> {
        let l: Vec<&[f32]> = LAYERS.iter().map(|n| f.mesh.f32s(n)).collect::<Option<_>>()?;
        // What is no face is marked as far below it.
        let (mut tris, mut of) = (Vec::new(), Vec::new());
        for t in f.mesh.tris().filter(|t| t.iter().all(|v| l[2][*v as usize] > -19.)) {
            tris.push(t.map(|v| f.mesh.positions[v as usize]));
            // Of a coarse face a side may go over the middle: left is told from right, as the marks do not.
            of.push(t.map(|v| std::array::from_fn(|k| if k == 0 { l[0][v as usize].abs().copysign(f.mesh.positions[v as usize][0]) } else { l[k][v as usize] })));
        }
        (!tris.is_empty()).then(|| Usually { tree: Bvh::new(tris), of })
    }

    fn at(&self, p: V3, most: f32) -> Option<Usual> {
        let (_, q, t) = self.tree.nearest(p, most)?;
        let [a, b, c] = self.tree.triangles()[t as usize];
        let n = cross(sub(b, a), sub(c, a));
        let all = dot(n, n).max(1e-20);
        let (v, w) = (dot(cross(sub(q, a), sub(c, a)), n) / all, dot(cross(sub(b, a), sub(q, a)), n) / all);
        let m = &self.of[t as usize];
        let x: [f32; 6] = std::array::from_fn(|k| m[0][k] * (1. - v - w) + m[1][k] * v + m[2][k] * w);
        Some(Usual { at: [x[0].abs(), x[1], x[2]], lip: x[3], lid: x[4], ear: x[5] })
    }

    /// The box round what is ear on both sides, its places by `at` and `cm`, their sideways way without its sign.
    fn ears(&self, at: V3, cm: f32) -> Option<(V3, V3)> {
        let own = self.tree.triangles().iter().zip(&self.of).filter(|(_, m)| m.iter().all(|m| m[5] > 0.5)).flat_map(|(t, _)| t.iter());
        own.map(|p| { let l = mul(sub(*p, at), 1. / cm); [l[0].abs(), l[1], l[2]] }).fold(None, |b, l| {
            let (lo, hi): (V3, V3) = b.unwrap_or((l, l));
            Some((std::array::from_fn(|k| lo[k].min(l[k])), std::array::from_fn(|k| hi[k].max(l[k]))))
        })
    }

    /// Where the lashes stand on one lid of the eye at `eye`, from its inner corner to the outer: the front of its rim.
    fn rim(&self, eye: V3, low: bool, reach: f32) -> Vec<V3> {
        const FRONT: f32 = 0.33;
        let side = eye[0].signum();
        let mut on: Vec<(f32, V3)> = Vec::new();
        for (t, m) in self.tree.triangles().iter().zip(&self.of) {
            if t.iter().any(|p| len(sub(*p, eye)) > reach) || m.iter().any(|m| (m[4] > 5.) != low) { continue }
            for k in 0..3 {
                let (a, b) = (m[k][4] - if low { 10. } else { 0. } - FRONT, m[(k + 1) % 3][4] - if low { 10. } else { 0. } - FRONT);
                if (a < 0.) == (b < 0.) { continue }
                let p = lerp(t[k], t[(k + 1) % 3], a / (a - b));
                let d = sub(p, eye);
                // Round the eye from the nose outward: the corner there may lie below its middle.
                let turn = (if low { -d[2] } else { d[2] }).atan2(d[0] * side);
                on.push((if turn < -std::f32::consts::FRAC_PI_2 { -turn - std::f32::consts::TAU } else { -turn }, p));
            }
        }
        on.sort_by(|a, b| a.0.total_cmp(&b.0));
        on.into_iter().map(|x| x.1).collect()
    }
}

/// A head as hair sees it: places in its own centimetres, 0 in the middle of the skull, as [`Face::cm_of`] gives.
pub struct Head {
    pub at: V3,
    /// The length of a centimetre across, along and up it, and on the whole.
    pub cm: V3,
    pub size: f32,
    /// The face human() made, and how far it has been lifted since.
    face: Option<(Face, V3)>,
    usual: Option<Usually>,
    /// Whether the skin hair grows from says itself where its lids end: what is worn over it has its lids elsewhere.
    rims: bool,
    /// The box round its ears, in its centimetres, both as if on the left.
    pub ears: Option<(V3, V3)>,
    /// How much of a man's brows it has.
    pub brows: f32,
    /// How full they are beside another's.
    pub full: f32,
}

impl Head {
    /// The head `human()` made, or one read off the skin that hangs on a bone of that name.
    pub fn of(f: &Figure, bare: &Figure, human: Option<&crate::rig::human::build::HumanRecipe>) -> Result<Head, String> {
        let g = globals(&f.joints, &f.rest());
        let j = f.joints.iter().position(|j| plain(&j.name) == "head");
        if let Some(h) = human {
            let face = crate::rig::human::face(h)?;
            let was = h.bones()?.iter().find(|b| b.0 == "head").map_or([0.; 3], |b| b.2);
            let lift = j.map_or([0.; 3], |j| sub(g[j].t, was));
            let own = Usually::new(bare);
            let (at, rims, usual) = (add(face.at, lift), own.is_some(), own.or_else(|| Usually::new(f)));
            // The skin that is worn on has no marks of a face on it: then those of the body as it is seen.
            let ears = usual.as_ref().and_then(|u| u.ears(at, face.cm));
            return Ok(Head { at, cm: [face.cm; 3], size: face.cm, face: Some((face, lift)), usual, rims, ears, brows: growth::brow_of(h), full: growth::brow_full(h) });
        }
        let j = j.ok_or("no bone named head: hair needs one, or on= a material it grows on, or lines=")?;
        let own: Vec<V3> = bare.mesh.positions.iter().zip(&bare.skin).filter(|(_, h)| h.iter().filter(|x| x.0 as usize == j).map(|x| x.1).sum::<f32>() > 0.6).map(|(p, _)| *p).collect();
        let foot = g[j].t;
        let top = own.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
        if own.len() < 12 || top <= foot[2] + 1e-4 { return Err("no skin hangs on the bone head, so there is nowhere for hair to grow".into()) }
        let up = (top - foot[2]) / 23.2;
        // The upper half of it, between brow and crown: no jaw, no ears.
        let ring: Vec<&V3> = own.iter().filter(|p| (foot[2] + 13.5 * up..foot[2] + 21. * up).contains(&p[2])).collect();
        let span = |k: usize| { let mut v: Vec<f32> = ring.iter().map(|p| p[k]).collect(); v.sort_by(f32::total_cmp); if v.is_empty() { (foot[k] - 8. * up, foot[k] + 8. * up) } else { (v[0], v[v.len() - 1]) } };
        let ((x0, x1), (y0, y1)) = (span(0), span(1));
        let cm = [((x1 - x0) / 14.8).clamp(0.5 * up, 2. * up), ((y1 - y0) / 19.4).clamp(0.5 * up, 2. * up), up];
        Ok(Head { at: [(x0 + x1) / 2., y0 + 9.3 * cm[1], foot[2] + 11.7 * up], cm, size: (cm[0] * cm[1] * cm[2]).cbrt(), face: None, usual: None, rims: false, ears: None, brows: 0.5, full: 1. })
    }

    /// A stand-in for what has no head: `size` is the length of its centimetre.
    pub fn none(at: V3, size: f32) -> Head { Head { at, cm: [size; 3], size, face: None, usual: None, rims: false, ears: None, brows: 0.5, full: 1. } }

    pub fn l(&self, p: V3) -> V3 { std::array::from_fn(|k| (p[k] - self.at[k]) / self.cm[k]) }

    pub fn p(&self, l: V3) -> V3 { std::array::from_fn(|k| self.at[k] + l[k] * self.cm[k]) }

    pub fn face(&self) -> Option<(&Face, V3)> { self.face.as_ref().map(|(f, l)| (f, *l)) }

    /// A place on its skin as the usual head has it. Of the body as it is seen a helmet or a hood hides skin: what is left
    /// says nothing of a place under it, and there the face goes by its own measures.
    pub fn usual(&self, p: V3) -> Option<Usual> { self.usual.as_ref()?.at(p, if self.rims { 3. } else { 0.6 } * self.size) }

    /// 1 where the hair of a head grows, less at its edge, 0 beyond.
    pub fn scalp(&self, p: V3) -> f32 {
        if let Some(u) = self.usual(p) {
            // Its edge is no drawn line.
            let off = 0.4 * super::drift(mul(u.at, 0.7), 51)[0] + 0.25 * super::drift(mul(u.at, 2.1), 52)[0];
            let at = [u.at[0], u.at[1], u.at[2] + off];
            // Behind its edge it is thin for a finger's width yet.
            return growth::scalp(at, u.ear) * (0.40 + 0.60 * ease(growth::hairline(at) / 1.7));
        }
        if self.rims { return 0. }
        if let Some((f, up)) = &self.face { return FaceIs::Scalp.at(f, sub(p, *up)) }
        let l = self.l(p);
        let ear = (l[0].abs() - 7.9) / 0.4;
        let by = l[2] > 3.2 || (l[1] - 1.6).abs() > 3.;
        ease(hairline([l[0].abs(), l[1], l[2]]) / 0.9 + 0.35) * if by { 1. } else { 1. - ease(ear) }
    }

    /// How far above its hairline a place is, in centimetres.
    pub fn above(&self, p: V3) -> f32 {
        if let Some(u) = self.usual(p) { return growth::hairline(u.at) }
        let l = self.l(p);
        hairline([l[0].abs(), l[1], l[2]])
    }

    /// Whether a place is so near the brows that a face with a corner there may lie across them.
    pub fn by_brows(&self, p: V3) -> bool {
        self.usual(p).map_or_else(|| self.grows("brows", p) > 0., |u| u.at[1] < -3.5 && growth::off_brow(u.at, self.brows).0 < 1.8)
    }

    /// How much hair of a kind grows at a place of the face.
    pub fn grows(&self, kind: &str, p: V3) -> f32 {
        let Some((f, up)) = &self.face else { return 0. };
        let of = self.usual(p);
        if self.rims && of.is_none() { return 0. }
        let p = sub(p, *up);
        let l = f.cm_of([p[0].abs(), p[1], p[2]]);
        let mouth = f.cm_of(f.mouth[0]);
        // It thins out over a finger's width, and goes on up to the lower lip in a tuft.
        let beard = || of.map_or_else(|| FaceIs::Beard.at(f, p), |u| {
            let b = growth::beard(u.at, u.lip, u.ear);
            let edge = 0.5 * super::drift(mul(u.at, 0.9), 53)[0] + 0.5 * super::drift(mul(u.at, 2.6), 54)[0];
            let [x, _, z] = u.at;
            // Of a moustache, which has a thumb's width and no more, all but the edge is full.
            let b = (b * (1. + 1.1 * ease((z + 7.7) / 0.5) * ease((3.9 - x.abs()) / 0.9))).min(1.);
            let tuft = ease((1.55 - x.abs()) / 0.9) * ease((-7.2 - z) / 0.5) * ease((z + 10.6) / 0.8) * ease((u.lip - 1.05) / 0.2);
            (b * (0.30 + 0.70 * ease(b * 1.1 + 0.25 * edge))).max(0.8 * tuft)
        });
        match kind {
            "brows" => of.map_or_else(|| FaceIs::Brow.at(f, p), |u| growth::brow(u.at, self.brows)),
            "moustache" => beard() * (0.35 + 0.65 * ease(l[0] / 0.7)) * ease((l[2] - mouth[2]) / 0.3 + 0.5) * ease((mouth[0] + 1. - l[0]) / 0.5),
            "goatee" => beard() * ease((mouth[0] + 0.7 - l[0]) / 0.6),
            // Under the nose there is a bare groove.
            // Over the lip it grows closest, but for the bare groove.
            _ => beard() * if l[2] > mouth[2] && l[0] < mouth[0] + 1. { 0.78 + 0.22 * ease(l[0] / 0.6) } else { 0.72 },
        }
    }

    /// Where lashes stand on a lid, the left eye's or the right one's, from the nose outward; nothing where the skin does not say.
    pub fn rim(&self, side: f32, low: bool) -> Vec<V3> {
        let (Some(u), Some((f, up))) = (&self.usual, &self.face) else { return Vec::new() };
        if !self.rims { return Vec::new() }
        let eye = add([f.eye[0] * side, f.eye[1], f.eye[2]], *up);
        u.rim(eye, low, 3. * f.cm)
    }

    /// Over the mouth: how far above the edge of the upper lip a place is, its own centimetres.
    pub fn over_lip(&self, p: V3) -> Option<f32> {
        let (f, up) = self.face.as_ref()?;
        let p = sub(p, *up);
        let l = f.cm_of([p[0].abs(), p[1], p[2]]);
        let end = f.cm_of(f.mouth[0]);
        let line = f.cm_of([0., 0., f.lips_at((p[0].abs()).min(f.mouth[0][0]))])[2];
        (l[2] > line && l[0] < end[0] + 1.1 && l[1] < end[1] + 1.5).then_some(l[2] - line - 0.45)
    }

    /// Whether a place is in one of the named parts of the head, with a soft edge.
    pub fn place(&self, name: &str, p: V3) -> f32 {
        let l = self.l(p);
        let round = l[0].atan2(1. - l[1]);
        match name {
            "top" => ease((l[2] - 6.2) / 0.8 + 0.5),
            "sides" => 1. - ease((l[2] - 6.2) / 0.8 + 0.5),
            "front" => ease((-0.5 - l[1]) / 1.2 + 0.5),
            "back" => ease((l[1] + 0.5) / 1.2 + 0.5),
            "nape" => ease((0.5 - l[2]) / 1. + 0.5) * ease((round.abs() - 1.5) / 0.2 + 0.5),
            "left" => ease(l[0] / 0.5 + 0.5),
            "right" => ease(-l[0] / 0.5 + 0.5),
            _ => 1.,
        }
    }
}

/// The parts of a head a call may name.
pub const PLACES: [&str; 7] = ["top", "sides", "back", "front", "nape", "left", "right"];

/// A place hair grows from: on which triangle, where, which way out, and how much grows there.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Seed {
    pub at: V3,
    pub up: V3,
    pub much: f32,
    pub tri: u32,
    pub on: [f32; 3],
}

/// Skin hair may grow on: its triangles, each with how much grows at its corners.
pub struct Skin<'a> {
    pub from: &'a Figure,
    pub tris: Vec<[u32; 3]>,
    much: Vec<[f32; 3]>,
    up: Vec<V3>,
    /// The area up to and with each triangle, by how much grows on it.
    sum: Vec<f64>,
}

impl<'a> Skin<'a> {
    /// `much` says how much grows at a place, 0 to 1; `may` which faces are asked about at all.
    pub fn new(from: &'a Figure, may: impl Fn(usize) -> bool, much: impl Fn(V3) -> f32 + Sync) -> Skin<'a> {
        let at = &from.mesh.positions;
        let all: Vec<[u32; 3]> = from.mesh.tris().enumerate().filter(|(t, _)| may(*t)).map(|(_, v)| v).collect();
        let mut near = vec![false; at.len()];
        all.iter().flatten().for_each(|v| near[*v as usize] = true);
        let grows: Vec<f32> = at.par_iter().zip(&near).map(|(p, n)| if *n { much(*p) } else { 0. }).collect();
        let tris: Vec<[u32; 3]> = all.into_iter().filter(|t| t.iter().any(|v| grows[*v as usize] > 0.)).collect();
        let up = crate::rig::smooth_normals(&relay_mesh::Mesh::from_triangles(at.to_vec(), &tris));
        let mut sum = 0f64;
        let much: Vec<[f32; 3]> = tris.iter().map(|t| t.map(|v| grows[v as usize])).collect();
        let sums = tris.iter().zip(&much).map(|(t, m)| {
            let [a, b, c] = t.map(|v| at[v as usize]);
            sum += len(cross(sub(b, a), sub(c, a))) as f64 / 2. * ((m[0] + m[1] + m[2]) / 3.) as f64;
            sum
        }).collect();
        Skin { from, tris, much, up, sum: sums }
    }

    /// The skin itself, for a cap over it.
    pub fn cap(&self, mid: V3) -> super::cards::Cap {
        let mut to = std::collections::HashMap::new();
        let mut c = super::cards::Cap { mid, ..Default::default() };
        for (t, much) in self.tris.iter().zip(&self.much) {
            let own = std::array::from_fn(|k| *to.entry(t[k]).or_insert_with(|| {
                c.at.push(self.from.mesh.positions[t[k] as usize]);
                c.up.push(self.up[t[k] as usize]);
                c.much.push(much[k]);
                c.hang.push(self.from.skin[t[k] as usize]);
                c.at.len() as u32 - 1
            }));
            c.tris.push(own);
        }
        c
    }

    /// Square metres, counted by how much grows there.
    pub fn area(&self) -> f64 { self.sum.last().copied().unwrap_or(0.) }

    fn seed(&self, t: usize, u: f32, v: f32) -> Seed {
        let (u, v) = if u + v > 1. { (1. - u, 1. - v) } else { (u, v) };
        let w = [1. - u - v, u, v];
        let tri = self.tris[t];
        let of = |x: [V3; 3]| add(mul(x[0], w[0]), add(mul(x[1], w[1]), mul(x[2], w[2])));
        let m = self.much[t];
        Seed { at: of(tri.map(|v| self.from.mesh.positions[v as usize])), up: unit(of(tri.map(|v| self.up[v as usize]))), much: m[0] * w[0] + m[1] * w[1] + m[2] * w[2], tri: t as u32, on: w }
    }

    /// So many places, evenly over it and thinner where less grows.
    pub fn scatter(&self, many: usize, seed: u32) -> Vec<Seed> {
        let all = self.area();
        if all <= 0. { return Vec::new() }
        (0..many as u32).into_par_iter().map(|i| {
            // One in each of as many equal shares; where on its triangle, by its edge's own thinness.
            let x = (i as f64 + luck(seed, i, 1) as f64) / many as f64 * all;
            let t = self.sum.partition_point(|s| *s < x).min(self.tris.len() - 1);
            let mut s = self.seed(t, luck(seed, i, 2), luck(seed, i, 3));
            for k in 0..4 {
                let top = self.much[t].iter().copied().fold(0., f32::max);
                if luck(seed, i, 4 + k) * top <= s.much { break }
                s = self.seed(t, luck(seed, i, 12 + k), luck(seed, i, 22 + k));
            }
            s
        }).collect()
    }

    /// Places no nearer to each other than `apart`, as many as fit.
    pub fn spread(&self, apart: f32, seed: u32) -> Vec<Seed> {
        // By area alone: the edge is to be led as well as the middle.
        let mut sum = 0f64;
        let sums: Vec<f64> = self.tris.iter().map(|t| { let [a, b, c] = t.map(|v| self.from.mesh.positions[v as usize]); sum += len(cross(sub(b, a), sub(c, a))) as f64 / 2.; sum }).collect();
        if sums.is_empty() { return Vec::new() }
        let tries = ((sum / (apart * apart) as f64) * 9.).clamp(16., 1.2e6) as u32;
        let mut near = Near::new(apart);
        let mut out: Vec<Seed> = Vec::new();
        for i in 0..tries {
            // Evenly strewn, not in order: the golden step goes over all of it again and again.
            let x = (i as f64 * 0.618_033_988_749_894_9 + luck(seed, 0, 77) as f64).fract() * sum;
            let t = sums.partition_point(|s| *s < x).min(self.tris.len() - 1);
            let s = self.seed(t, luck(seed, i, 71), luck(seed, i, 72));
            if s.much <= 0.02 || near.any(s.at, apart, |j| len(sub(out[j as usize].at, s.at)) < apart) { continue }
            near.put(s.at, out.len() as u32);
            out.push(s);
        }
        out
    }

    /// What a place of it hangs on.
    pub fn hang(&self, s: &Seed) -> Hang {
        let mut w: Vec<(u16, f32)> = Vec::new();
        for (v, k) in self.tris[s.tri as usize].iter().zip(s.on) {
            for (j, x) in self.from.skin[*v as usize].iter().take_while(|x| x.1 > 0.) {
                match w.iter_mut().find(|y| y.0 == *j) { Some(y) => y.1 += x * k, None => w.push((*j, x * k)) }
            }
        }
        crate::rig::hang_on(w, 4)
    }
}

/// Places by where they are, to find those near one.
pub struct Near {
    cell: f32,
    of: std::collections::HashMap<[i32; 3], Vec<u32>>,
}

impl Near {
    pub fn new(cell: f32) -> Near { Near { cell: cell.max(1e-6), of: Default::default() } }

    fn key(&self, p: V3) -> [i32; 3] { p.map(|x| (x / self.cell).floor() as i32) }

    pub fn put(&mut self, p: V3, i: u32) { self.of.entry(self.key(p)).or_default().push(i) }

    /// Whether any within `r` is so.
    pub fn any(&self, p: V3, r: f32, mut so: impl FnMut(u32) -> bool) -> bool {
        let (k, n) = (self.key(p), (r / self.cell).ceil() as i32);
        for x in -n..=n { for y in -n..=n { for z in -n..=n {
            if self.of.get(&[k[0] + x, k[1] + y, k[2] + z]).is_some_and(|v| v.iter().any(|i| so(*i))) { return true }
        } } }
        false
    }

    /// The nearest few that may be, nearest first, looking further and further round.
    pub fn nearest<const N: usize>(&self, p: V3, at: &[V3], may: impl Fn(u32) -> bool) -> Vec<(f32, u32)> {
        let mut out: Vec<(f32, u32)> = Vec::new();
        let k = self.key(p);
        for n in 0..12i32 {
            for x in -n..=n { for y in -n..=n { for z in -n..=n {
                if x.abs().max(y.abs()).max(z.abs()) != n { continue }
                for i in self.of.get(&[k[0] + x, k[1] + y, k[2] + z]).into_iter().flatten() {
                    if may(*i) { out.push((len(sub(at[*i as usize], p)), *i)) }
                }
            } } }
            // What is found within this ring is surely nearer than all beyond it.
            if out.iter().filter(|x| x.0 <= n as f32 * self.cell).count() >= N { break }
        }
        out.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
        out.truncate(N);
        out
    }
}
