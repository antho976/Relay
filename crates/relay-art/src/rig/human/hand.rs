//! A hand on its arm: where its joints are, its skin from the cage in `paw.rs`, brought to the wrist there is, and what
//! holds that skin. Metres on a hand whose palm is 8.55 cm from wrist to middle knuckle.

use super::body::{Bones, Make, Nail};
use super::build::HumanRecipe;
use super::cast::shares;
use super::field::{self, Field, Limb, Ring, Shape, What};
use super::paw::{self, Held};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

pub const NAMES: [&str; 5] = ["thumb", "index", "middle", "ring", "pinky"];

/// Where each digit's three joints are at rest: along the hand, toward the little finger, out of its back.
/// The knuckles lie in an arc both ways, and the fingers fan a little from them.
const KNUCKLE: [V3; 5] = [[0.0170, -0.0190, -0.0050], [0.0845, -0.0268, -0.0010], [0.0853, -0.0045, 0.0010], [0.0805, 0.0165, -0.0006], [0.0725, 0.0350, -0.0042]];
const LONG: [[f32; 3]; 5] = [[0.0446, 0.0335, 0.0270], [0.0420, 0.0245, 0.0208], [0.0460, 0.0285, 0.0220], [0.0425, 0.0273, 0.0216], [0.0340, 0.0198, 0.0188]];
/// Degrees each points aside, and how thick it is beside the first finger.
const FAN: [f32; 5] = [0., -5., -1., 3.5, 9.];
const THICK: [f32; 5] = [1.18, 1.0, 1.03, 0.97, 0.85];

/// The hand's own directions: on from the wrist, across to the little finger, out of its back.
pub struct Frame {
    pub wrist: V3,
    pub long: V3,
    pub side: V3,
    pub up: V3,
    pub k: f32,
}

impl Frame {
    pub fn new(b: &Bones) -> Frame {
        let wrist = b.at("hand_l");
        let mut f = Frame::of(wrist, b.at("lowerarm_l"), 1.);
        f.k = len(sub(b.at("middle_01_l"), wrist)) / 0.0855;
        f
    }

    fn of(wrist: V3, elbow: V3, k: f32) -> Frame {
        let long = unit(sub(wrist, elbow));
        let out = [std::f32::consts::FRAC_1_SQRT_2, 0., std::f32::consts::FRAC_1_SQRT_2];
        let up = unit(sub(out, mul(long, dot(out, long))));
        let side = cross(up, long);
        Frame { wrist, long, side: if side[1] < 0. { mul(side, -1.) } else { side }, up, k }
    }

    pub fn at(&self, p: V3) -> V3 {
        add(self.wrist, self.way(mul(p, self.k)))
    }

    pub fn way(&self, p: V3) -> V3 {
        add(mul(self.long, p[0]), add(mul(self.side, p[1]), mul(self.up, p[2])))
    }

    /// A place, in the hand's own metres.
    pub fn of_place(&self, p: V3) -> V3 {
        let d = mul(sub(p, self.wrist), 1. / self.k);
        [dot(d, self.long), dot(d, self.side), dot(d, self.up)]
    }
}

/// Where the joints of a left hand's digits are, thumb first, for a hand `k` times the usual.
pub fn joints(wrist: V3, elbow: V3, k: f32) -> [[V3; 3]; 5] {
    let f = Frame::of(wrist, elbow, k);
    std::array::from_fn(|i| {
        let a = KNUCKLE[i];
        let mut p = a;
        let mut out = [f.at(a); 3];
        for j in 0..2 {
            let d = if i == 0 {
                [[0.0330, -0.0265, -0.0140], [0.0275, -0.0150, -0.0115]][j]
            } else {
                // They rest a little curled, each bone more than the last.
                let (s, c) = FAN[i].to_radians().sin_cos();
                let curl = [0.14 + 0.02 * i as f32, 0.40 + 0.03 * i as f32][j];
                [c, s, -curl]
            };
            p = add(p, mul(unit(d), LONG[i][j]));
            out[j + 1] = f.at(p);
        }
        out
    })
}

/// A digit: its joints, its end, and the way its nail looks.
pub struct Digit {
    pub at: [V3; 4],
    pub nail: V3,
    /// How thick it is, beside a first finger of the usual hand.
    pub thick: f32,
}

pub fn digits(h: &HumanRecipe, b: &Bones) -> [Digit; 5] {
    let f = Frame::new(b);
    let slim = (0.885 + 0.115 * h.masc as f32) * (0.95 + 0.05 * h.muscle as f32 + 0.05 * (h.weight.min(1.4) as f32 - 0.5)) * (1. + 0.07 * h.young()) * if super::brute::of(&h.kind).is_some() { 1.15 } else { 1. };
    std::array::from_fn(|i| {
        let j: [V3; 3] = std::array::from_fn(|n| b.at(&format!("{}_0{}_l", NAMES[i], n + 1)));
        let d = unit(add(unit(sub(j[2], j[1])), mul(f.up, if i == 0 { 0. } else { -0.10 })));
        // A thumb looks across the palm, a quarter turned from the fingers.
        let nail = if i == 0 { f.way([0., -0.86, 0.60]) } else { f.up };
        Digit { at: [j[0], j[1], j[2], add(j[2], mul(d, LONG[i][2] * f.k * (0.96 + 0.04 * h.masc as f32)))], nail, thick: THICK[i] * slim * f.k }
    })
}

fn off(d: V3, n: V3) -> V3 {
    unit(sub(d, mul(n, dot(d, n))))
}

/// A nail to each finger of the left hand.
pub fn nails(h: &HumanRecipe, b: &Bones) -> Vec<Nail> {
    digits(h, b).iter().enumerate().map(|(i, d)| {
        let way = unit(sub(d.at[3], d.at[2]));
        let up = off(d.nail, way);
        let t = len(sub(d.at[3], d.at[2]));
        let (wide, long) = if i == 0 { (0.0066, 0.29) } else { (0.0057, 0.275) };
        Nail { at: add(d.at[2], mul(way, t * 0.70)), way, up, wide: wide * d.thick, long: long * t }
    }).collect()
}

/// How much bone and cord show, and how thick palm and fingers are beside the usual ones.
fn built(h: &HumanRecipe) -> (f32, f32, f32) {
    // A brute's hands are heavy, though not as much as its arms.
    let girth = super::body::girth(h) * (0.4 + 0.6 * super::brute::girth(h).1[1]);
    let (old, young, masc, fat) = (h.old(), h.young(), h.masc as f32, (h.weight.min(1.4) as f32 - 0.5) * 2.);
    let lean = (1. - 2. * h.weight as f32).max(0.);
    let slim = (0.90 + 0.10 * masc) * (0.82 + 0.18 * girth) * (1. + 0.05 * young) * (1. + 0.05 * fat.max(0.));
    let bony = ((0.22 + 0.30 * masc + 0.40 * lean + 0.35 * old + 0.20 * h.muscle as f32) * (1. - 0.75 * young) - 0.3 * fat.max(0.)).clamp(0.05, 1.4);
    (bony, slim, 1. + 0.05 * fat + 0.03 * young)
}

/// What the arm ends in under the hand's skin, so that both meet on one shape.
pub fn wrist(m: &mut Make, h: &HumanRecipe, b: &Bones) {
    let f = Frame::new(b);
    let k = f.k;
    let (bony, slim, _) = built(h);
    let at = |x: f32, y: f32, z: f32| f.at([x, y, z]);
    // Back, inside, toward the little finger, toward the thumb.
    let flip = dot(cross(f.long, f.up), f.side) < 0.;
    let rows: Vec<Ring> = [(-0.006, 0.0170, 0.0188, 0.0268, 0.0268), (0.010, 0.0155, 0.0185, 0.0272, 0.0268), (0.026, 0.0110, 0.0130, 0.0215, 0.0205)].into_iter().map(|(t, back, front, little, thumb)| {
        let r = if flip { [back, front, thumb, little] } else { [back, front, little, thumb] };
        Ring { at: t * k, r: r.map(|x| x * k * slim), off: [0.; 2], square: 2.1 }
    }).collect();
    m.put(Shape::Limb(Box::new(Limb::new(f.wrist, f.long, f.up, &rows, [0.012 * k, 0.007 * k]))), What::Join(0.014 * k), true);
    // The outer bone's head, the inner one's edge, and two cords inside.
    let v = |x: f32, y: f32, z: f32| [x * k, y * k, z * k];
    let turn = [0., 45., 0.];
    m.raise(at(-0.014, 0.0190, 0.0115), v(0.0125, 0.0105, 0.011), turn, (0.0018 + 0.0026 * bony) * k, true);
    m.raise(at(-0.006, -0.0240, 0.0020), v(0.013, 0.009, 0.012), turn, (0.0006 + 0.0010 * bony) * k, true);
    for (y, by) in [(-0.0065, 1.), (0.0015, 0.8)] {
        m.ridge(&[at(-0.052, y * 0.8, -0.0205), at(-0.028, y, -0.0195), at(-0.006, y, -0.0190)], 0.0062 * k, by * (0.0003 + 0.0019 * bony) * k, true);
    }
}

/// Where the hand's skin begins, before the wrist.
const FROM: f32 = -0.014;

/// The left hand's skin, on its arm.
pub struct Hand {
    /// The finest net's points and how each faces, in the model.
    /// The nails' own are after them.
    pub at: Vec<V3>,
    pub up: Vec<V3>,
    held: Vec<Held>,
    nails: Vec<[u32; 3]>,
    f: Frame,
    far: field::Cast,
    tree: Bvh,
    /// The points of each of its triangles.
    of: Vec<[u32; 3]>,
}

impl Hand {
    /// `arm`: the body without it, with what [`wrist`] gave it.
    pub fn new(h: &HumanRecipe, b: &Bones, arm: &Field) -> Hand {
        let f = Frame::new(b);
        let base = paw::base();
        let (bony, slim, soft) = built(h);
        let d = digits(h, b);
        let like = paw::Like {
            at: std::array::from_fn(|i| d[i].at.map(|p| mul(f.of_place(p), 1e3))),
            nail: [0., -0.86, 0.60],
            thick: std::array::from_fn(|i| d[i].thick / f.k),
            slim, bony, soft,
        };
        let mut at = base.nets.smooth(&base.nets.through(&paw::hand(&like), 6));
        // Toward its open end it goes over into the arm there is.
        at.par_iter_mut().zip(&base.rim).for_each(|(p, rim)| {
            if rim[0] > 0.999 { p[0] = FROM * 1e3 }
            let much = 1. - paw::ease((p[0] - FROM * 1e3) / 30.);
            let r = (p[1] * p[1] + p[2] * p[2]).sqrt();
            if much > 0. && r > 1e-3 {
                let on = |t: f32| arm.at(f.at([p[0] * 1e-3, p[1] / r * t * 1e-3, p[2] / r * t * 1e-3]));
                let (mut lo, step) = (0f32, 1.5f32);
                while lo < 90. && on(lo + step) < 0. { lo += step }
                let mut hi = lo + step;
                for _ in 0..12 { let m = (lo + hi) / 2.; if on(m) < 0. { lo = m } else { hi = m } }
                let k = 1. + ((lo + hi) / 2. / r - 1.) * much;
                *p = [p[0], p[1] * k, p[2] * k];
            }
            *p = f.at(mul(*p, 1e-3));
        });
        let all: Vec<[u32; 3]> = base.nets.tris(&at, &|_| paw::LEVELS).iter().map(|t| t.0).collect();
        let mut up = super::cage::normals(&at, &all);
        let mut held = base.held.clone();
        // Each nail in its bed.
        let beds = nails(h, b);
        let last = |v: usize| (0..5).find(|d| held[v][3 + d * 3] > 0.5);
        at.iter_mut().zip(&up).enumerate().for_each(|(v, (p, n))| if let Some(d) = last(v) { *p = beds[d].press(*p, *n) });
        up = super::cage::normals(&at, &all);
        let ends = Bvh::new(all.iter().filter(|t| t.iter().all(|v| last(*v as usize).is_some())).map(|t| t.map(|v| at[v as usize])).collect());
        let mut nails = Vec::new();
        for (d, n) in beds.iter().enumerate() {
            let Some((p, u, t)) = paw::plate(n, &|p, w| ends.ray(p, w, 1.).map(|h| h.t)) else { continue };
            nails.extend(t.iter().map(|t| t.map(|v| v + at.len() as u32)));
            held.extend(p.iter().map(|_| std::array::from_fn::<f32, 16, _>(|i| f32::from(u8::from(i == 3 + d * 3)))));
            at.extend(p);
            up.extend(u);
        }
        let of: Vec<[u32; 3]> = base.nets.tris(&at, &|_| 1).iter().map(|t| t.0).collect();
        let tree = Bvh::new(of.iter().map(|t| t.map(|v| at[v as usize])).collect());
        let mut hand = Hand { at, up, held, nails, far: field::Cast { lo: [0.; 3], cell: 1., n: [2; 3], far: Default::default() }, f, tree, of };
        hand.far = hand.grid();
        hand
    }

    /// How far past where it begins a place is.
    pub fn past(&self, p: V3) -> f32 {
        dot(sub(p, self.f.wrist), self.f.long) - FROM * self.f.k
    }

    /// How large it is beside the usual one.
    pub fn size(&self) -> f32 {
        self.f.k
    }

    /// The same, but nowhere near the plane where that runs on through the body.
    pub fn cut(&self, p: V3) -> f32 {
        if len(sub(p, self.f.wrist)) < 0.13 * self.f.k { self.past(p) } else { 1e3 }
    }

    /// How far off it places are, on a grid round it.
    fn grid(&self) -> field::Cast {
        let (lo, hi) = self.tree.bounds();
        let cell = 0.0021 * self.f.k;
        let lo: V3 = std::array::from_fn(|k| lo[k] - 4. * cell);
        let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] + 4. * cell - lo[k]) / cell).ceil() as usize + 1);
        let far = (0..n[0] * n[1] * n[2]).into_par_iter().map(|i| {
            let q = [lo[0] + (i % n[0]) as f32 * cell, lo[1] + (i / n[0] % n[1]) as f32 * cell, lo[2] + (i / n[0] / n[1]) as f32 * cell];
            let Some((d, on, t)) = self.tree.nearest(q, 1.) else { return 1f32 };
            let v = self.of[t as usize];
            let w = shares(on, v.map(|v| self.at[v as usize]));
            let out = (0..3).fold([0.; 3], |s, k| add(s, mul(self.up[v[k] as usize], w[k])));
            let d = if dot(sub(q, on), out) < 0. { -d } else { d };
            // It ends where the arm begins: under its open rim nothing says which side is in.
            d.max(-self.past(q) - 0.0015 * self.f.k)
        }).collect();
        field::Cast { lo, cell, n, far: std::sync::Arc::new(far) }
    }

    pub fn shape(&self) -> Shape {
        Shape::Cast(self.far.clone())
    }

    /// About `want` triangles, where the smooth surface is missed most: a point of the finest net each, or of a nail. A hand
    /// of few has its nails painted only.
    pub fn tris(&self, want: usize) -> Vec<[u32; 3]> {
        if want < self.nails.len() * 5 { return self.flesh(want) }
        let mut out = self.flesh(want - self.nails.len());
        out.extend(&self.nails);
        out
    }

    fn flesh(&self, want: usize) -> Vec<[u32; 3]> {
        let nets = &paw::base().nets;
        let miss = nets.misses(&self.at);
        let faces = &nets.0[0].faces;
        let level = |f: usize, may: f32| (0..miss.len()).find(|l| miss[*l][f] < may).unwrap_or(miss.len());
        // Round the wrist all are cut as finely, for the arm's skin has one size there.
        let end: Vec<bool> = faces.iter().map(|f| f.iter().filter(|v| paw::base().rim[**v as usize][0] > 0.999).count() > 1).collect();
        let most = |may: f32| (0..faces.len()).filter(|f| end[*f]).map(|f| level(f, may)).max().unwrap_or(0);
        let level = |f: usize, may: f32, most: usize| if end[f] { most } else { level(f, may) };
        let count = |may: f32| { let l = most(may); (0..faces.len()).map(|f| match level(f, may, l) { 0 => faces[f].len() - 2, l => (faces[f].len() * 2) << (2 * (l - 1)) }).sum::<usize>() };
        let of = |ask: usize| {
            let (mut lo, mut hi) = (1e-6 * self.f.k, self.f.k);
            for _ in 0..30 { let m = (lo * hi).sqrt(); if count(m) > ask { lo = m } else { hi = m } }
            let l = most(hi);
            nets.tris(&self.at, &|f| level(f, hi, l)).iter().map(|t| t.0).collect::<Vec<_>>()
        };
        // Where a finer face meets a coarser one there are more than each has by itself: asked for so much less.
        let (mut ask, mut all) = (want, of(want));
        for _ in 0..4 {
            if all.len() * 100 <= want * 102 { break }
            ask = ask * want / all.len();
            all = of(ask);
        }
        if all.len() * 100 > want * 104 { self.fewer(&all, want) } else { all }
    }

    /// Fewer than the cage itself has: points fall away where they are missed least, but not at the open end, nor where a joint bends.
    fn fewer(&self, all: &[[u32; 3]], want: usize) -> Vec<[u32; 3]> {
        let mut of: Vec<u32> = all.iter().flatten().copied().collect();
        of.sort_unstable();
        of.dedup();
        let index: Vec<u32> = all.iter().flatten().map(|v| of.binary_search(v).unwrap_or(0) as u32).collect();
        let at: Vec<V3> = of.iter().map(|v| self.at[*v as usize]).collect();
        let (rim, held) = (&paw::base().rim, &paw::base().held);
        let stay: Vec<bool> = of.iter().map(|v| rim[*v as usize][0] > 0.999).collect();
        let feel: Vec<f32> = of.iter().flat_map(|v| {
            let (u, w) = (self.up[*v as usize], &held[*v as usize]);
            [u[0], u[1], u[2], (1..16).map(|i| w[i] * ((i - 1) % 3 + 1) as f32).sum()]
        }).collect();
        let tilt = 0.0022 * self.f.k;
        let kept = meshopt::simplify_with_attributes_and_locks_decoder(&index, &at, &feel, &[tilt, tilt, tilt, 0.0035 * self.f.k], 4 * std::mem::size_of::<f32>(), &stay, (want * 3).min(index.len()), f32::MAX, meshopt::SimplifyOptions::ErrorAbsolute, None);
        kept.as_chunks::<3>().0.iter().map(|t| t.map(|v| of[v as usize])).collect()
    }

    /// How far apart the points of its open end are in some of its triangles.
    pub fn apart(&self, tris: &[[u32; 3]]) -> f32 {
        let end = |v: u32| paw::base().rim.get(v as usize).is_some_and(|r| r[0] > 0.999);
        let (sum, n) = tris.iter().flat_map(|t| (0..3).map(move |k| (t[k], t[(k + 1) % 3]))).filter(|(a, b)| end(*a) && end(*b)).fold((0f32, 0f32), |s, (a, b)| (s.0 + len(sub(self.at[a as usize], self.at[b as usize])), s.1 + 1.));
        sum / n.max(1.)
    }

    /// What holds a place on it: the palm, then each digit's three bones. `own`: the finest net's point it is, if it is one.
    pub fn held(&self, p: V3, own: Option<u32>) -> Held {
        let held = &self.held;
        if let Some(v) = own { return held[v as usize] }
        let Some((_, on, t)) = self.tree.nearest(p, 1.) else { let mut w = [0.; 16]; w[0] = 1.; return w };
        let v = self.of[t as usize];
        let w = shares(on, v.map(|v| self.at[v as usize]));
        std::array::from_fn(|i| (0..3).map(|k| held[v[k] as usize][i] * w[k]).sum())
    }
}
