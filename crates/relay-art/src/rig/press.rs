//! One garment under another. Cut round a shirt as it hangs, a coat would be cut for its folds and
//! come out a size larger with each thing worn beneath; and a shirt that stands out further than the
//! coat over it comes through. So what is put on later is cut round what is under it pressed flat
//! ([`flat`]), and what is under it is then pressed to lie within it ([`tucked`]).

use super::{smooth_normals, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};

/// Cloth pressed on a body still lies this far off it; what stands off further than the second is no part of what lies on it, and stays.
const THIN: f32 = 0.003;
const FAR: [f32; 2] = [0.07, 0.12];
/// How far past the edge of what is over it a garment goes from pressed to as it hangs.
const EDGE: f32 = 0.03;
/// And so far past it is still drawn in: a shirt goes into its trousers from above the waistband.
const CINCH: f32 = 0.02;
/// A sleeve is under what is no sleeve, a vest's shoulder, only where it faces nearly as that does and stands out little past it:
/// one that comes out of the armhole hangs beside the vest, however near, and goes round an arm.
const SAME: f32 = 0.7;
const PAST: f32 = 0.025;
/// As much of a pocket stands out of a coat's skirt that hangs on it.
const BARELY: f32 = 0.014;

/// The points of a dressed figure with its clothes pressed towards `bare`, the same with none on.
/// Each nearer than it was, and none past another: what was further out stays so.
pub fn flat(f: &Figure, bare: &Figure) -> Vec<V3> {
    let mut at = f.mesh.positions.to_vec();
    let Some(worn) = f.mesh.u32s("worn") else { return at };
    let mut cloth = vec![false; at.len()];
    f.mesh.tris().zip(worn).filter(|(_, w)| **w > 0).for_each(|(t, _)| t.iter().for_each(|v| cloth[*v as usize] = true));
    let skin = Bvh::of(&bare.mesh);
    at.par_iter_mut().zip(&cloth).with_min_len(256).filter(|(_, c)| **c).for_each(|(p, _)| {
        let Some((d, q, t)) = skin.nearest(*p, FAR[1]).filter(|n| n.0 > THIN) else { return };
        let [a, b, c] = skin.triangles()[t as usize];
        if dot(sub(*p, q), cross(sub(b, a), sub(c, a))) <= 0. { return }
        let x = ((d - FAR[0]) / (FAR[1] - FAR[0])).clamp(0., 1.);
        let d1 = d - (d - THIN) * 0.85 * (1. - x * x * (3. - 2. * x));
        *p = add(q, mul(sub(*p, q), d1 / d));
    });
    at
}

/// A garment as one sheet, and how thick it is.
pub struct Layer {
    pub at: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
    pub thick: f32,
    /// Which of its points are of a sleeve: an arm by the side is not under the coat's side.
    pub arm: Vec<bool>,
    /// Under this nothing of it is pressed: it swings there.
    pub from: f32,
}

/// How each place of a garment moves to lie under what is over it.
pub struct Moves {
    /// The way out of the garment at its points, and what lies over it, for what is sewn on it and stands further out.
    up: Vec<V3>,
    arm: Vec<bool>,
    /// And is no part of it that swings.
    from: f32,
    over: Vec<std::sync::Arc<Over>>,
    tree: Bvh,
    tris: Vec<[u32; 3]>,
    by: Vec<V3>,
}

impl Moves {
    /// A garment that stays as it lies.
    pub fn still(l: &Layer) -> Moves {
        Moves { tree: Bvh::new(l.tris.iter().map(|t| t.map(|v| l.at[v as usize])).collect()), tris: l.tris.clone(), by: vec![[0.; 3]; l.at.len()], up: smooth_normals(&Mesh::from_triangles(l.at.to_vec(), &l.tris)), arm: l.arm.clone(), from: l.from, over: Vec::new() }
    }

    /// Keeps it under this too.
    pub fn within(&mut self, o: std::sync::Arc<Over>) { self.over.push(o) }

    /// How the points `tris` are of went from where they were to where they are.
    pub fn along(was: &[V3], now: &[V3], tris: Vec<[u32; 3]>) -> Moves {
        let by = now.iter().zip(was).map(|(a, b)| sub(*a, *b)).collect();
        Moves { up: vec![[0.; 3]; was.len()], arm: Vec::new(), from: f32::MIN, over: Vec::new(), tree: Bvh::new(tris.iter().map(|t| t.map(|v| was[v as usize])).collect()), tris, by }
    }

    /// Where a point that goes along with the garment is then.
    pub fn at(&self, p: V3) -> V3 {
        let Some((_, q, t)) = self.tree.nearest(p, 0.05) else { return p };
        let [a, b, c] = self.tree.triangles()[t as usize];
        let part = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))];
        let whole = part.iter().sum::<f32>().max(1e-12);
        let (to, up) = self.tris[t as usize].iter().zip(part).fold((p, [0.; 3]), |(p, n), (v, k)| (add(p, mul(self.by[*v as usize], k / whole)), add(n, mul(self.up[*v as usize], k))));
        // A collar is no part of the sheet, and is kept under all the same.
        self.over.iter().fold(to, |p, o| match o.look(p, 0.03) {
            Some((way, out, past, arm)) if p[2] > o.from.max(self.from) - 0.1 && past < 0.006 && out > -o.room && (self.arm[self.tris[t as usize][0] as usize] == arm || dot(way, unit(up)) > SAME && out < PAST) => sub(p, mul(way, out + o.room)),
            _ => p,
        })
    }
}

/// Cloth as what is strapped over it draws it in: no further off the skin than its folds take when they lie flat, a tenth of the rest for each
/// fold that is left. A plate that stood off as far as a loose trouser leg does would be a bucket round it.
pub fn drawn(at: &[V3], skin: &Bvh, flat: f32) -> Vec<V3> {
    at.par_iter().map(|p| match skin.nearest(*p, 0.25) { Some((d, q, _)) if d > flat => add(q, mul(sub(*p, q), (flat + (d - flat) * 0.1) / d)), _ => *p }).collect()
}

/// Which leg each point of a garment goes round, 1 the one on the +X side and -1 the other: of what is a tube round each under the fork. 0 for all else.
fn legs(l: &Layer, [mid, high]: [f32; 2]) -> Vec<i8> {
    let mut up: Vec<u32> = (0..l.at.len() as u32).collect();
    fn root(p: &mut [u32], mut x: u32) -> u32 { while p[x as usize] != x { p[x as usize] = p[p[x as usize] as usize]; x = p[x as usize] } x }
    for t in l.tris.iter().filter(|t| t.iter().all(|v| l.at[*v as usize][2] < high)) { for k in 1..3 { let (a, b) = (root(&mut up, t[0]), root(&mut up, t[k])); up[a.max(b) as usize] = a.min(b) } }
    let mut sum: std::collections::HashMap<u32, (f32, u32)> = Default::default();
    let of: Vec<u32> = (0..l.at.len() as u32).map(|v| root(&mut up, v)).collect();
    for (v, r) in of.iter().enumerate() { let s = sum.entry(*r).or_default(); *s = (s.0 + l.at[v][0] - mid, s.1 + 1) }
    of.iter().map(|r| { let (x, n) = sum[r]; if n < 20 || (x / n as f32).abs() < 0.03 { 0 } else if x > 0. { 1 } else { -1 } }).collect()
}

/// How a garment goes in under the plates strapped over it, `thick` they and it together; the cloth beside them gives as much as it has to.
/// None when none is over it. `fork`: between what two legs, and under what height, each trouser leg goes in on its own.
pub fn strapped(l: &Layer, plates: &Bvh, skin: &Bvh, thick: f32, fork: Option<[f32; 2]>) -> Option<Moves> {
    let of = fork.map_or_else(|| vec![0i8; l.at.len()], |f| legs(l, f));
    let mid = fork.map_or(0., |f| f[0]);
    // How far in a place has to go.
    let lack = |p: V3, leg: i8| -> V3 {
        // A wide leg is nearer the other's knee than its own: drawn in under the plate on that, the two were one web.
        let Some((d, q, _)) = skin.nearest(p, 0.25).filter(|x| x.0 > 1e-4 && (leg == 0 || (x.1[0] - mid) * leg as f32 > 0.)) else { return [0.; 3] };
        let way = mul(sub(p, q), 1. / d);
        // Through the sheet from the skin out, or a little short of it.
        match plates.ray(q, way, d + thick) { Some(h) if h.t - thick < d => mul(way, (h.t - thick).max(d.min(0.0015)) - d), _ => [0.; 3] }
    };
    let mut beside: Vec<Vec<u32>> = vec![Vec::new(); l.at.len()];
    for t in &l.tris { for k in 0..3 { beside[t[k] as usize].extend([t[(k + 1) % 3], t[(k + 2) % 3]]) } }
    let mut by = vec![[0f32; 3]; l.at.len()];
    // A few times over: where a point went in, what is nearest under it is another place. And between its points too: a face whose
    // corners all miss the plate's edge can still lie across it.
    for round in 0..4 {
        let now: Vec<V3> = l.at.iter().zip(&by).map(|(a, b)| add(*a, *b)).collect();
        let mut more: Vec<V3> = now.par_iter().zip(&of).map(|(p, o)| lack(*p, *o)).collect();
        let within: Vec<[V3; 4]> = l.tris.par_iter().map(|t| {
            let c = t.map(|i| now[i as usize]);
            let mid = |a: V3, b: V3| mul(add(a, b), 0.5);
            [mid(c[0], c[1]), mid(c[1], c[2]), mid(c[2], c[0]), mul(add(add(c[0], c[1]), c[2]), 1. / 3.)].map(|p| lack(p, of[t[0] as usize]))
        }).collect();
        for (t, w) in l.tris.iter().zip(&within) { for (k, m) in w.iter().enumerate() { for c in 0..3 {
            if k < 3 && c == (k + 2) % 3 { continue }
            let own = &mut more[t[c] as usize];
            if len(*m) > len(*own) { *own = *m }
        } } }
        if more.iter().all(|b| len(*b) < 2e-4) { if round == 0 { return None } break }
        let least: Vec<V3> = by.iter().zip(&more).map(|(a, b)| add(*a, *b)).collect();
        by = least.clone();
        for _ in 0..16 {
            let was = by.clone();
            by.par_iter_mut().enumerate().for_each(|(i, b)| {
                let n = beside[i].len();
                if n == 0 { return }
                let mean = mul(beside[i].iter().fold([0.; 3], |s, j| add(s, was[*j as usize])), 0.97 / n as f32);
                // As far in as it must be at least.
                *b = if len(mean) > len(least[i]) { mean } else { least[i] };
            });
        }
    }
    let now: Vec<V3> = l.at.iter().zip(&by).map(|(a, b)| add(*a, *b)).collect();
    Some(Moves::along(&l.at, &now, l.tris.clone()))
}

/// Moves the points of the part `which` of a mesh along with the garment it is of, `t` thick or 0. Both of its sides go as the
/// middle between them does and stand off that as they did, straight out from how it lies then.
pub fn pressed(m: &mut Mesh, part: &[u32], which: u32, t: f32, by: &Moves) {
    let own: Vec<usize> = (0..m.faces()).filter(|t| part[*t] == which).collect();
    let normals = |at: &[V3]| -> Vec<V3> {
        let mut n = vec![[0f32; 3]; at.len()];
        for t in &own { let v = m.face_verts(*t); let d = cross(sub(at[v[1] as usize], at[v[0] as usize]), sub(at[v[2] as usize], at[v[0] as usize])); v.iter().for_each(|v| n[*v as usize] = add(n[*v as usize], d)) }
        n.into_par_iter().map(|n| if len(n) > 0. { unit(n) } else { n }).collect()
    };
    let was = normals(&m.positions);
    let mut at: Vec<V3> = m.positions.par_iter().zip(&was).with_min_len(256).map(|(p, n)| if *n == [0.; 3] { *p } else { by.at(sub(*p, mul(*n, t / 2.))) }).collect();
    let now = normals(&at);
    at.par_iter_mut().zip(&was).zip(&now).with_min_len(256).filter(|((_, w), _)| **w != [0.; 3]).for_each(|((p, w), n)| *p = add(*p, mul(if *n == [0.; 3] { *w } else { *n }, t / 2.)));
    if let Some(mut n) = m.v3s("normal").map(<[V3]>::to_vec) {
        for t in &own { for (k, v) in m.face_verts(*t).iter().enumerate() {
            let (a, b) = (was[*v as usize], now[*v as usize]);
            if dot(a, b) < 0.99999 && len(a) > 0.5 && len(b) > 0.5 { let c = t * 3 + k; n[c] = unit(super::math::turn(super::math::between(a, b), n[c])) }
        } }
        m.set_layer("normal", Domain::Corner, Data::V3(std::sync::Arc::new(n)));
    }
    m.positions = std::sync::Arc::new(at);
}

/// A garment that lies over another, as it is once it is thinned: between two of its points it cuts a corner.
pub struct Over {
    tree: Bvh,
    tris: Vec<[u32; 3]>,
    up: Vec<V3>,
    arm: Vec<bool>,
    /// How thick it is, and a hair.
    room: f32,
    from: f32,
}

impl Over {
    /// Of the outer side of the part `which` of a mesh, `side` 0 there, made of the sheet `l`.
    pub fn of(m: &Mesh, part: &[u32], side: &[u32], which: u32, l: &Layer) -> Option<Over> {
        let tris: Vec<[u32; 3]> = m.tris().enumerate().filter(|(t, _)| part[*t] == which && side[*t] == 0).map(|(_, t)| t).collect();
        if tris.is_empty() { return None }
        let few = Mesh::from_triangles(m.positions.to_vec(), &tris).compact();
        let sheet = Bvh::new(l.tris.iter().map(|t| t.map(|v| l.at[v as usize])).collect());
        let arm = few.positions.par_iter().with_min_len(256).map(|p| sheet.nearest(*p, 0.1).is_some_and(|n| l.arm[l.tris[n.2 as usize][0] as usize])).collect();
        Some(Over { tree: Bvh::of(&few), tris: few.tris().collect(), up: smooth_normals(&few), arm, room: l.thick + 0.0012, from: l.from })
    }

    /// The way out of it by a point, how far out that is, how far past its edge, and whether its sleeve is there.
    fn look(&self, p: V3, far: f32) -> Option<(V3, f32, f32, bool)> {
        let (_, q, t) = self.tree.nearest(p, far)?;
        let [a, b, c] = self.tree.triangles()[t as usize];
        let part = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))];
        let way = unit(self.tris[t as usize].iter().zip(part).fold([0.; 3], |s, (v, k)| add(s, mul(self.up[*v as usize], k))));
        let out = dot(sub(p, q), way);
        Some((way, out, len(sub(sub(p, q), mul(way, out))), self.arm[self.tris[t as usize][0] as usize]))
    }
}

/// A garment's faces kept under those over it, not its points alone: a long one goes from inside to inside across a crease of
/// what lies over it. Its points go in by as much as the middle of a face came out. How it then went, None where it was well.
pub fn faces_in(m: &Mesh, part: &[u32], side: &[u32], which: u32, l: &Layer, over: &[std::sync::Arc<Over>], skin: &Bvh) -> Option<Moves> {
    let tris: Vec<[u32; 3]> = m.tris().enumerate().filter(|(t, _)| part[*t] == which && side[*t] == 0).map(|(_, t)| t).collect();
    let own = Bvh::new(l.tris.iter().map(|t| t.map(|v| l.at[v as usize])).collect());
    let arm: Vec<bool> = tris.par_iter().with_min_len(256).map(|t| own.nearest(m.positions[t[0] as usize], 0.1).is_some_and(|n| l.arm[l.tris[n.2 as usize][0] as usize])).collect();
    let mut at = m.positions.to_vec();
    let near = super::dress::round(&tris, at.len());
    for _ in 0..4 {
        let up = |t: &[u32; 3]| { let [a, b, c] = t.map(|v| at[v as usize]); unit(cross(sub(b, a), sub(c, a))) };
        let need: Vec<([u32; 3], V3)> = tris.par_iter().zip(&arm).with_min_len(64).filter_map(|(t, arm)| {
            let (q, n) = (t.map(|v| at[v as usize]), up(t));
            let long = (0..3).map(|k| len(sub(q[k], q[(k + 1) % 3]))).fold(0., f32::max);
            let cuts = ((long / 0.01).ceil() as usize).clamp(2, 8);
            let mut worst = [0.; 3];
            for i in 0..=cuts { for j in 0..=cuts - i {
                let (x, y) = (i as f32 / cuts as f32, j as f32 / cuts as f32);
                let p = add(add(mul(q[0], 1. - x - y), mul(q[1], x)), mul(q[2], y));
                for o in over {
                    // Where that swings it is another shape in every pose, and only what is barely out of it as it hangs goes in.
                    let free = p[2] <= o.from;
                    let Some((way, out, past, same)) = o.look(p, 0.03).map(|l| (l.0, l.1, l.2, l.3 == *arm)) else { continue };
                    let deep = out + o.room - 0.0007;
                    if (!free || deep < BARELY) && past < 0.004 && dot(way, n) > if same { 0. } else { SAME } && (same || out < PAST) && deep > len(worst) { worst = mul(way, -deep) }
                }
            } }
            (worst != [0.; 3]).then_some((*t, worst))
        }).collect();
        if need.is_empty() { break }
        let mut by = vec![[0f32; 3]; at.len()];
        for (t, d) in &need { for v in t { if len(*d) > len(by[*v as usize]) { by[*v as usize] = *d } } }
        // Those beside them go half as far, so that no step is pressed into it.
        let half: Vec<V3> = by.iter().enumerate().map(|(v, d)| if *d != [0.; 3] { *d } else { mul(near[v].iter().map(|i| by[*i as usize]).fold([0.; 3], |a, b| if len(b) > len(a) { b } else { a }), 0.5) }).collect();
        at.par_iter_mut().zip(half).with_min_len(256).filter(|(_, d)| *d != [0.; 3]).for_each(|(p, d)| *p = out_of(skin, add(*p, d), 0.0008));
    }
    (at != *m.positions).then(|| Moves::along(&m.positions, &at, tris))
}

/// Lets a garment, by its number, fall again where it comes out from under another: its points as pressed, and which are under.
pub type Loosen<'a> = &'a dyn Fn(usize, &[V3], &[bool]) -> Option<Vec<V3>>;

/// Lays each garment, from the innermost out, within those over it.
pub fn tucked(all: &mut [Layer], skin: &Bvh, loosen: Loosen) {
    let mut now: Vec<Vec<V3>> = all.iter().map(|l| l.at.clone()).collect();
    for i in (0..all.len().saturating_sub(1)).rev() {
        for j in (i + 1..all.len()).rev() {
            let (inner, outer) = now.split_at_mut(j);
            under(&mut inner[i], &all[i], &outer[0], &all[j], skin);
        }
        let (inner, outer) = now.split_at_mut(i + 1);
        let covered: Vec<bool> = beneath(&inner[i], &all[i], &outer.iter().zip(&all[i + 1..]).collect::<Vec<_>>());
        if let Some(at) = loosen(i, &inner[i], &covered) { inner[i] = at }
    }
    all.iter_mut().zip(now).for_each(|(l, at)| l.at = at);
}

/// Which points of a garment lie under one of those over it, or are drawn in by its edge.
fn beneath(at: &[V3], l: &Layer, over: &[(&Vec<V3>, &Layer)]) -> Vec<bool> {
    let n = smooth_normals(&Mesh::from_triangles(at.to_vec(), &l.tris));
    let mut out = vec![false; at.len()];
    for (o, by) in over {
        let up = smooth_normals(&Mesh::from_triangles(o.to_vec(), &by.tris));
        let tree = Bvh::new(by.tris.iter().map(|t| t.map(|v| o[v as usize])).collect());
        out.par_iter_mut().enumerate().with_min_len(256).filter(|(v, u)| !**u && at[*v][2] > l.from).for_each(|(v, u)| {
            let Some((_, q, t)) = tree.nearest(at[v], 0.11) else { return };
            let way = unit(by.tris[t as usize].iter().fold([0.; 3], |s, v| add(s, up[*v as usize])));
            let (d, same) = (sub(at[v], q), by.arm[by.tris[t as usize][0] as usize] == l.arm[v]);
            let deep = dot(d, way);
            *u = deep < 0. && (same || dot(way, n[v]) > SAME) && len(sub(d, mul(way, deep))) < CINCH * 0.75;
        });
    }
    out
}

/// `at`, of the garment `l`, moved to lie within `over`, of `o`.
fn under(at: &mut [V3], l: &Layer, over: &[V3], o: &Layer, skin: &Bvh) {
    let sheet = |at: &[V3], tris: &[[u32; 3]]| Mesh::from_triangles(at.to_vec(), tris);
    let up = smooth_normals(&sheet(over, &o.tris));
    let own = smooth_normals(&sheet(at, &l.tris));
    let tree = Bvh::new(o.tris.iter().map(|t| t.map(|v| over[v as usize])).collect());
    // Its sleeves and its body by themselves: under an arm the shirt's sleeve is nearer to the coat's side than to the sleeve it is to lie in.
    let kinds = [false, true].map(|arm| { let of: Vec<[u32; 3]> = o.tris.iter().filter(|t| o.arm[t[0] as usize] == arm).copied().collect(); (Bvh::new(of.iter().map(|t| t.map(|v| over[v as usize])).collect()), of) });
    let gap = (l.thick + o.thick) / 2. + 0.0012;
    // How far one is to go, and which way.
    let need = |p: V3, n: V3, arm: bool| -> V3 {
        if p[2] < l.from { return [0.; 3] }
        let look = |tree: &Bvh, tris: &[[u32; 3]]| {
            let (_, q, t) = tree.nearest(p, 0.11)?;
            let [a, b, c] = tree.triangles()[t as usize];
            let part = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))];
            let way = unit(tris[t as usize].iter().zip(part).fold([0.; 3], |s, (v, k)| add(s, mul(up[*v as usize], k))));
            Some((q, way, dot(way, n), o.arm[tris[t as usize][0] as usize], dot(sub(p, q), way)))
        };
        let Some(mut at) = look(&tree, &o.tris) else { return [0.; 3] };
        if at.3 != arm && (at.2 < SAME || at.4 > PAST) {
            let (tree, tris) = &kinds[arm as usize];
            let Some(own) = (!tris.is_empty()).then(|| look(tree, tris)).flatten() else { return [0.; 3] };
            at = own;
        }
        let (q, way, to, _, out) = at;
        // What is folded under lies under what folds it.
        let deep = out + gap + (1. - to) * 0.5 * (l.thick * 1.5 + 0.001);
        if deep <= 0. || out > 0.1 { return [0.; 3] }
        // Past its edge it comes out as it hangs, over the next few centimetres.
        let x = ((len(sub(sub(p, q), mul(way, out))) - CINCH).max(0.) / EDGE.max(deep * 1.6)).min(1.);
        mul(way, -deep * (1. - x * x * (3. - 2. * x)))
    };
    let near = super::dress::round(&l.tris, at.len());
    let was = at.to_vec();
    let mut by: Vec<V3> = was.par_iter().zip(&own).zip(&l.arm).with_min_len(256).map(|((p, n), a)| need(*p, *n, *a)).collect();
    if by.iter().all(|d| *d == [0.; 3]) { return }
    // Evened out, so that nothing is pressed in a step, and then once more to where it is under.
    for _ in 0..6 {
        let even: Vec<V3> = by.par_iter().enumerate().with_min_len(512).map(|(v, d)| {
            let n = &near[v];
            if n.is_empty() { return *d }
            add(mul(*d, 0.5), mul(n.iter().fold([0.; 3], |s, i| add(s, by[*i as usize])), 0.5 / n.len() as f32))
        }).collect();
        by = even.into_par_iter().enumerate().with_min_len(256).map(|(v, d)| add(d, need(add(was[v], d), own[v], l.arm[v]))).collect();
    }
    at.par_iter_mut().zip(&by).with_min_len(256).for_each(|(p, d)| *p = out_of(skin, add(*p, *d), l.thick / 2. + 0.0008));
}

/// A point that is never pressed into the body, `least` off it.
fn out_of(skin: &Bvh, p: V3, least: f32) -> V3 {
    let Some((d, q, t)) = skin.nearest(p, 0.02) else { return p };
    let [a, b, c] = skin.triangles()[t as usize];
    let n = unit(cross(sub(b, a), sub(c, a)));
    let d = if dot(sub(p, q), n) < 0. { -d } else { d };
    if d < least { add(p, mul(n, least - d)) } else { p }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tube(r: impl Fn(f32) -> f32, z: std::ops::Range<i32>) -> Layer {
        let n = 24u32;
        let at: Vec<V3> = z.clone().flat_map(|z| { let z = z as f32 * 0.01; let r = r(z); (0..n).map(move |i| { let (s, c) = (i as f32 / n as f32 * std::f32::consts::TAU).sin_cos(); [r * c, r * s, z] }) }).collect();
        let tris = (0..z.len() as u32 - 1).flat_map(|k| (0..n).flat_map(move |i| { let (a, b) = (k * n + i, k * n + (i + 1) % n); [[a, b, b + n], [a, b + n, a + n]] })).collect();
        Layer { arm: vec![false; at.len()], at, tris, thick: 0.001, from: f32::MIN }
    }

    /// A sleeve that bulges past the one over it lies within that, and as it was well beyond its edge.
    #[test]
    fn a_sleeve_lies_within_the_one_over_it() {
        let skin = tube(|_| 0.04, 0..30);
        let skin = Bvh::new(skin.tris.iter().map(|t| t.map(|v| skin.at[v as usize])).collect());
        let bulge = |z: f32| 0.05 + 0.012 * (-((z - 0.12) / 0.03).powi(2)).exp();
        let was = tube(bulge, 0..30);
        let mut all = [tube(bulge, 0..30), tube(|_| 0.055, 5..30)];
        tucked(&mut all, &skin, &|_, _, _| None);
        for (p, q) in was.at.iter().zip(&all[0].at) {
            let q = *q;
            let r = |p: V3| p[0].hypot(p[1]);
            if p[2] > 0.06 { assert!(r(q) < 0.0545, "{} at {}", r(q), p[2]) }
            if p[2] < 0.005 { assert!((r(q) - r(*p)).abs() < 1e-4) }
            assert!(r(q) > 0.04);
        }
    }
}
