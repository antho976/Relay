//! What is made on the body that wears it, not cut or let fall: shoes ([`super::shoe`]) and gloves
//! ([`super::glove`]). Here is what they share: how one is put together of points and triangles that
//! know what they are of, how it becomes a part of a figure, and what garments round it and the skin
//! in it do.

pub mod trim;

use super::math::Trs;
use super::Figure;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// Marks which point as it was made each is, for its weights.
pub const MARK: &str = "mark:fitted";

/// What a part of it is of.
#[derive(Clone, Copy, PartialEq, Eq, Hash, Debug)]
pub enum Of {
    Upper,
    Trim,
    Lining,
    Elastic,
    Welt,
    Sole,
    /// A high heel, or a wedge.
    Heel,
    Thread,
    Lace,
    Metal,
}

/// A shoe or a glove as it is put together, in axes of its own.
#[derive(Default, Clone)]
pub struct Bits {
    pub at: Vec<V3>,
    /// The place whose weights each point has.
    pub by: Vec<V3>,
    /// 1 for what is of the sole, which no leg pulls at.
    pub low: Vec<f32>,
    pub tris: Vec<[u32; 3]>,
    pub of: Vec<Of>,
    /// The inner side, seen only from above.
    pub inner: Vec<bool>,
}

impl Bits {
    pub fn point(&mut self, p: V3, by: V3, low: f32) -> u32 {
        self.at.push(p);
        self.by.push(by);
        self.low.push(low);
        self.at.len() as u32 - 1
    }

    pub fn tri(&mut self, t: [u32; 3], of: Of, inner: bool) {
        self.tris.push(t);
        self.of.push(of);
        self.inner.push(inner);
    }

    /// A triangle turned to look the way `out` goes.
    pub fn facing(&mut self, t: [u32; 3], out: V3, of: Of) {
        let [a, b, c] = t.map(|v| self.at[v as usize]);
        self.tri(if dot(cross(sub(b, a), sub(c, a)), out) < 0. { [t[0], t[2], t[1]] } else { t }, of, false);
    }
}

/// Its materials by what they are of; none is that of the whole.
#[derive(Default)]
pub struct Mats<'a> {
    pub own: &'a str,
    pub trim: Option<&'a str>,
    pub lining: Option<&'a str>,
    pub sole: Option<&'a str>,
    pub heel: Option<&'a str>,
    pub lace: Option<&'a str>,
    pub metal: Option<&'a str>,
    pub thread: Option<&'a str>,
}

impl Bits {
    /// A mesh of it with all the layers a part has, its points where `at` says; `flip`: it was turned over on the way.
    pub fn mesh(&self, at: Vec<V3>, flip: bool, mats: &Mats, slot: &mut dyn FnMut(&str) -> u32) -> Mesh {
        let tris: Vec<[u32; 3]> = self.tris.iter().map(|t| if flip { [t[0], t[2], t[1]] } else { *t }).collect();
        let points = at.len();
        let mut m = Mesh::from_triangles(at, &tris);
        let mut of: Vec<(Of, u32)> = Vec::new();
        let own: Vec<u32> = self.of.iter().map(|x| match of.iter().find(|y| y.0 == *x) {
            Some(y) => y.1,
            None => {
                let s = slot(match x {
                    Of::Upper => None,
                    Of::Trim | Of::Welt => mats.trim,
                    Of::Lining => mats.lining,
                    Of::Sole => mats.sole,
                    Of::Heel => mats.heel,
                    Of::Lace | Of::Elastic => mats.lace,
                    Of::Metal => mats.metal,
                    Of::Thread => mats.thread,
                }.unwrap_or(mats.own));
                of.push((*x, s));
                s
            }
        }).collect();
        crate::shapes::lay_box_uv(&mut m, 0, 1., (0., 0.));
        let n = m.faces();
        m.set_layer("mat", Domain::Face, Data::U32(Arc::new(own)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        m.set_layer("rand", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        // Its outer side, and what is behind that or stands on it: see [`super::poke`].
        m.set_layer("worn", Domain::Face, Data::U32(Arc::new(self.inner.iter().zip(&self.of).map(|(i, o)| u32::from(*i || !matches!(o, Of::Upper | Of::Trim | Of::Elastic))).collect())));
        m.set_layer(MARK, Domain::Point, Data::F32(Arc::new((0..points).map(|i| i as f32).collect())));
        m
    }
}

/// How one lies with what else is worn, places on the body as it was barefoot.
pub trait Over: Send + Sync {
    /// Whether nothing is seen of a place on the body in it.
    fn hides(&self, p: V3) -> bool;
    /// Where a place on the skin in it goes: a thin shoe presses a foot, a roomy one leaves it as it is.
    fn pressed(&self, p: V3) -> V3 { p }
    /// What a place on the skin in it hangs on, and how much it does: held by the shoe, it moves as that does.
    fn holds(&self, _: V3) -> Option<(Vec<(u16, f32)>, f32)> { None }
    /// Where a place on a garment tucked into it goes.
    fn tucked(&self, p: V3) -> V3;
    /// Where a place on a garment that hangs over it goes: clear of it.
    fn cleared(&self, p: V3) -> V3;
    /// Whether a garment `over` it covers a place on it.
    fn under(&self, p: V3, over: &relay_mesh::bvh::Bvh) -> bool;
}

/// One of a pair, made.
pub struct Fitted {
    pub name: String,
    /// Where it is on the body as it was barefoot, with the layers a part has.
    pub mesh: Mesh,
    /// What each of its points hangs on, by [`MARK`].
    pub hang: Vec<Vec<(u16, f32)>>,
    /// How many parts were worn when it was put on, whether those go into it, and whether the skin in it is left out.
    pub after: usize,
    pub tucks: bool,
    pub hide: bool,
    pub on: Box<dyn Over>,
}

/// `x` eased from 0 to 1.
pub fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// The smaller of two with the corner between them rounded over `k`.
pub fn least(a: f32, b: f32, k: f32) -> f32 {
    let h = (k - (a - b).abs()).max(0.) / k.max(1e-6);
    a.min(b) - h * h * k * 0.25
}

/// How a limb's thickness is held: round it, and along it.
const ROUND: usize = 48;
pub const ROWS: usize = 32;

/// How far a limb's skin is from a line through it, all round and all along, without corners.
#[derive(Clone, PartialEq)]
pub struct Limb {
    pub r: Vec<f32>,
    pub from: f32,
    pub to: f32,
}

impl Limb {
    /// `feel`: how far the skin is at a place along it and an angle, or that there is none. What is
    /// not there is as its neighbours round it are; `even`: how often it is evened out.
    pub fn new(from: f32, to: f32, usual: f32, even: usize, feel: impl Fn(f32, f32) -> Option<f32> + Sync) -> Limb {
        let mut raw: Vec<f32> = (0..ROWS * ROUND).into_par_iter().map(|i| feel(from + (to - from) * (i / ROUND) as f32 / (ROWS - 1) as f32, (i % ROUND) as f32 / ROUND as f32 * std::f32::consts::TAU).unwrap_or(f32::NAN)).collect();
        let mut was: Option<Vec<f32>> = None;
        for row in raw.chunks_mut(ROUND) {
            let there: Vec<usize> = (0..ROUND).filter(|i| row[*i].is_finite()).collect();
            // Where most of it is open it is as it was before.
            if there.len() * 5 < ROUND * 2 {
                match &was { Some(w) => row.copy_from_slice(w), None => row.fill(usual) }
                continue;
            }
            let own = row.to_vec();
            for (i, r) in row.iter_mut().enumerate().filter(|(_, r)| !r.is_finite()) {
                let next = |d: usize| (1..ROUND).map(|k| (k, own[(i + d * k) % ROUND])).find(|x| x.1.is_finite()).unwrap_or((1, usual));
                let ((a, x), (b, y)) = (next(1), next(ROUND - 1));
                *r = (x * b as f32 + y * a as f32) / (a + b) as f32;
            }
            was = Some(row.to_vec());
        }
        for n in 0..even {
            let was = raw.clone();
            for (i, r) in raw.iter_mut().enumerate() {
                let (j, k) = (i / ROUND, i % ROUND);
                let at = |j: usize, k: usize| was[j * ROUND + k % ROUND];
                let round = (at(j, k + ROUND - 1) + 2. * at(j, k) + at(j, k + 1)) / 4.;
                *r = if n % 2 == 0 { round } else { (at(j.saturating_sub(1), k) + 2. * round + at((j + 1).min(ROWS - 1), k)) / 4. };
            }
        }
        Limb { r: raw, from, to }
    }

    pub fn at(&self, z: f32, a: f32) -> f32 {
        let y = ((z - self.from) / (self.to - self.from)).clamp(0., 1.) * (ROWS - 1) as f32;
        let x = (a / std::f32::consts::TAU).rem_euclid(1.) * ROUND as f32;
        let (i, j) = (x.floor(), y.floor());
        let w = |f: f32| { let g = 1. - f; [g * g * g / 6., (3. * f * f * f - 6. * f * f + 4.) / 6., (3. * g * g * g - 6. * g * g + 4.) / 6., f * f * f / 6.] };
        let (u, v) = (w(x - i), w(y - j));
        let mut s = 0.;
        for (m, v) in v.iter().enumerate() {
            let q = (j as i32 + m as i32 - 1).clamp(0, ROWS as i32 - 1) as usize;
            for (n, u) in u.iter().enumerate() { s += self.r[q * ROUND + (i as usize + n + ROUND - 1) % ROUND] * u * v }
        }
        s
    }
}

/// Which side the piece of a garment lies on that a point is of, below `high`: 1 the left, -1 the right, 0 for what goes round
/// both. Wide legs touch in the middle, and a point of the one that is a hair over it is still none of the other's.
pub fn sides(m: &Mesh, part: &[u32], which: u32, high: f32) -> Vec<f32> {
    let mut up: Vec<u32> = (0..m.vertices() as u32).collect();
    fn root(up: &mut [u32], mut x: u32) -> u32 { while up[x as usize] != x { up[x as usize] = up[up[x as usize] as usize]; x = up[x as usize] } x }
    let mut own = vec![false; up.len()];
    for t in (0..m.faces()).filter(|t| part[*t] == which) {
        let v = m.face_verts(t);
        if v.iter().any(|v| m.positions[*v as usize][2] > high) { continue }
        for w in v { own[*w as usize] = true; let (a, b) = (root(&mut up, v[0]), root(&mut up, *w)); up[a.max(b) as usize] = a.min(b) }
    }
    let mut n = vec![[0u32; 2]; up.len()];
    for v in (0..up.len()).filter(|v| own[*v]) { let r = root(&mut up, v as u32) as usize; n[r][usize::from(m.positions[v][0] > 0.)] += 1 }
    (0..up.len()).map(|v| { let [r, l] = n[root(&mut up, v as u32) as usize]; if l > 4 * r { 1. } else if r > 4 * l { -1. } else { 0. } }).collect()
}

/// Moves the points of a garment `t` thick and turns its normals along. Both its sides go as the
/// middle between them does, so that they stay as far apart.
pub fn moved(m: &mut Mesh, part: &[u32], which: u32, t: f32, to: &dyn Fn(usize, V3) -> V3) {
    let own: Vec<usize> = (0..m.faces()).filter(|t| part[*t] == which).collect();
    let mut at = m.positions.to_vec();
    let normals = |at: &[V3]| -> Vec<V3> {
        let mut n = vec![[0f32; 3]; at.len()];
        for t in &own { let v = m.face_verts(*t); let d = cross(sub(at[v[1] as usize], at[v[0] as usize]), sub(at[v[2] as usize], at[v[0] as usize])); v.iter().for_each(|v| n[*v as usize] = add(n[*v as usize], d)) }
        n.into_iter().map(unit).collect()
    };
    let was = normals(&m.positions);
    at.iter_mut().zip(&was).enumerate().filter(|(_, (_, n))| len(**n) > 0.5).for_each(|(v, (p, n))| { let mid = sub(*p, mul(*n, t / 2.)); *p = add(to(v, mid), mul(*n, t / 2.)) });
    let now = normals(&at);
    if let Some(mut n) = m.v3s("normal").map(<[V3]>::to_vec) {
        for t in &own { for (k, v) in m.face_verts(*t).iter().enumerate() {
            let (a, b) = (was[*v as usize], now[*v as usize]);
            if dot(a, b) < 0.99999 && len(a) > 0.5 && len(b) > 0.5 { let c = t * 3 + k; n[c] = unit(super::math::turn(super::math::between(a, b), n[c])) }
        } }
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(n)));
    }
    m.positions = Arc::new(at);
}

/// Bends a mesh as the feet in it are: `held` is how surely each point goes with its foot.
fn bend(m: &mut Mesh, arches: &[super::shoe::Arch], held: &(dyn Fn(usize) -> f32 + Sync)) {
    let own = |p: V3| arches.iter().find(|a| a.own(p));
    let much: Vec<f32> = m.positions.par_iter().enumerate().map(|(i, p)| own(*p).map_or(0., |a| { let h = held(i); h + (1. - h) * a.near(*p) })).collect();
    if much.iter().all(|x| *x <= 0.) { return }
    for (name, line) in [("normal", false), ("tangent", true)] {
        let Some(was) = m.v3s(name).filter(|n| n.len() == m.corners()) else { continue };
        let now: Vec<V3> = was.par_iter().zip(&m.corner_verts[..]).map(|(n, v)| {
            let (p, x) = (m.positions[*v as usize], much[*v as usize]);
            match own(p).filter(|_| x > 0.) { None => *n, Some(a) if line => a.along(p, *n, x), Some(a) => a.turned(p, *n, x) }
        }).collect();
        m.set_layer(name, Domain::Corner, Data::V3(Arc::new(now)));
    }
    m.positions = Arc::new(m.positions.par_iter().zip(&much).map(|(p, x)| match own(*p).filter(|_| *x > 0.) { Some(a) => add(*p, a.moves(*p, *x)), None => *p }).collect());
}

impl Figure {
    /// Its feet and what is on them bent into its high heels; how each joint's place under its parent
    /// moves for it. No joint turns: a foot that a clip lays flat on the floor stands flat in its shoe.
    fn stood(&mut self) -> Vec<V3> {
        let mut shift = vec![[0f32; 3]; self.joints.len()];
        if self.arches.is_empty() { return shift }
        let arches = std::mem::take(&mut self.arches);
        let g = super::globals(&self.joints, &self.rest());
        let feet: Vec<usize> = (0..self.joints.len()).filter(|j| super::moved::plain(&self.joints[*j].name).starts_with("foot_")).collect();
        let of: Vec<bool> = (0..self.joints.len()).map(|j| feet.iter().any(|f| super::motion::under(self, j, *f))).collect();
        let moves: Vec<V3> = g.iter().zip(&of).map(|(g, on)| arches.iter().find(|a| *on && a.own(g.t)).map_or([0.; 3], |a| a.moves(g.t, 1.))).collect();
        for (k, j) in self.joints.iter().enumerate().filter(|(k, _)| of[*k]) {
            let Some(p) = j.parent else { continue };
            shift[k] = mul(super::math::turn(super::math::inv(g[p].r), sub(moves[k], moves[p])), 1. / g[p].s[2].max(1e-6));
        }
        let held = |skin: &[super::Hang]| -> Vec<f32> { skin.iter().map(|h| h.iter().filter(|(j, _)| of.get(*j as usize) == Some(&true)).map(|x| x.1).sum::<f32>().min(1.)).collect() };
        let own = held(&self.skin);
        bend(&mut self.mesh, &arches, &|i| own.get(i).copied().unwrap_or(0.));
        for s in &mut self.sways {
            let own = held(&s.wall.skin);
            bend(&mut s.wall.mesh, &arches, &|i| own.get(i).copied().unwrap_or(0.));
            if let super::swing::Kind::Sheet { sheet, whole, .. } = &mut s.kind {
                bend(&mut sheet.mesh, &arches, &|_| 0.);
                bend(whole, &arches, &|_| 0.);
            }
        }
        shift
    }

    /// Where its points are where those of another are, they are the other's.
    pub(crate) fn lies_as(&mut self, o: &Figure) {
        let same = |a: &mut Arc<Vec<V3>>, b: &Arc<Vec<V3>>| if a.len() == b.len() && a.iter().flatten().zip(b.iter().flatten()).all(|(a, b)| a.to_bits() == b.to_bits()) { *a = b.clone() };
        same(&mut self.mesh.positions, &o.mesh.positions);
        if let Some((a, b)) = self.bare.as_mut().zip(o.bare.as_ref()) { same(&mut Arc::make_mut(a).mesh.positions, &b.mesh.positions) }
    }

    /// It and all that is on it stand higher by what its soles are thick: the floor stays at 0, and so
    /// does the bone that stands on it. The clips it came with go along. A foot in a high heel is stood
    /// up in it first ([`Arch`](super::shoe::Arch)), with all that is on it.
    pub fn raised(&mut self) {
        let by = self.lift;
        if by == 0. { return }
        let up = Trs::at([0., 0., by]);
        let bent = self.stood();
        let g = super::globals(&self.joints, &self.rest());
        // What stands on the floor and what is there for a game's own feet to be put by.
        let floor: Vec<bool> = self.joints.iter().zip(&g).map(|(j, g)| g.t[2].abs() < 0.004 && (j.parent.is_none() || j.name.starts_with("ik_"))).collect();
        let shift: Vec<V3> = self.joints.iter().enumerate().map(|(k, j)| match j.parent {
            _ if floor[k] => [0.; 3],
            Some(p) if !floor[p] => [0.; 3],
            Some(p) => mul(super::math::turn(super::math::inv(g[p].r), [0., 0., by]), 1. / g[p].s[2].max(1e-6)),
            None => [0., 0., by],
        }).collect();
        let shift: Vec<V3> = shift.into_iter().zip(bent).map(|(a, b)| add(a, b)).collect();
        self.joints.iter_mut().zip(&shift).for_each(|(j, s)| j.rest.t = add(j.rest.t, *s));
        for c in &mut self.clips { for f in &mut c.frames { f.iter_mut().zip(&shift).for_each(|(t, s)| t.t = add(t.t, *s)) } }
        let higher = |m: &mut Mesh| m.positions = Arc::new(m.positions.iter().map(|p| up.point(*p)).collect());
        higher(&mut self.mesh);
        if let Some(b) = &mut self.bare { higher(&mut Arc::make_mut(b).mesh) }
        let all = vec![true; self.joints.len()];
        for s in &mut self.sways { s.goes(&up, &all); higher(&mut s.wall.mesh) }
        let down = Trs::at([0., 0., -by]);
        for h in &mut self.holds {
            let h = Arc::make_mut(h);
            let mut hand = (*h.hand).clone();
            hand.rest = up.then(&hand.rest);
            h.hand = Arc::new(hand);
            if let Some(o) = &mut h.on { o.grip.shape = o.grip.shape.moved(&up); o.grip.held = o.grip.held.then(&down); }
        }
    }
}
