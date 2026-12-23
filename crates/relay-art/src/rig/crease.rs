//! Creases in clothes that are cut to the body. A sleeve an arm can bend in has cloth to spare
//! while the arm hangs, and that is where it creases: at the crook of an elbow, under an arm, at the
//! waist, behind a knee. So the body is bent every way a body bends, and what its skin stretches and
//! draws in there is the cloth to spare at each place, and which way. The sheet is then made fine,
//! given that much more length, and let buckle: it cannot go into the body, does not like to bend,
//! and lies on the skin where it can ("Wrinkle Meshes", Mueller and Chentanez 2010, with the lengths
//! from the poses). How stiff it is says how broad its creases are. The light sheet keeps the broad
//! ones as its shape; the fine one is what a normal map is baked from.

use super::math::{slerp, Trs};
use super::moved::plain;
use super::wear::Sheet;
use super::{globals, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::collections::HashMap;
use std::sync::{Arc, Mutex};

/// How much of the way to a deep pose clothes are cut to give.
const GIVE: f32 = 0.55;
/// The most cloth there is to spare, as a share of its length: more would lie in folds over itself.
const MOST: f32 = 0.16;
/// Rounds of the search at each fineness.
const ROUNDS: usize = 220;

pub struct Ask<'a> {
    /// How much there is to spare: 1 a tailored jacket, 0 none.
    pub folds: f32,
    /// How broad a crease is, metres.
    pub wide: f32,
    /// How far off the skin the sheet lies.
    pub out: f32,
    /// How often the light sheet's triangles are cut in four.
    pub fine: u32,
    /// Lines it is sewn along.
    pub seams: &'a [Vec<([f64; 6], bool)>],
    /// Lines it is pulled along, each from where it is held: a crease runs down every one.
    pub pulls: &'a [Vec<([f64; 6], bool)>],
}

pub struct Creased {
    pub light: Sheet,
    pub fine: Sheet,
    /// Which of the pulls asked for do not lie on it.
    pub beside: Vec<usize>,
}

/// Cloth to spare at a point: a share of its length, each way, as xx yy zz xy xz yz.
pub(super) type Spare = [f32; 6];

fn along(s: &Spare, e: V3) -> f32 {
    s[0] * e[0] * e[0] + s[1] * e[1] * e[1] + s[2] * e[2] * e[2] + 2. * (s[3] * e[0] * e[1] + s[4] * e[0] * e[2] + s[5] * e[1] * e[2])
}

fn onto(s: &mut Spare, e: V3, k: f32) {
    let o = [e[0] * e[0], e[1] * e[1], e[2] * e[2], e[0] * e[1], e[0] * e[2], e[1] * e[2]];
    s.iter_mut().zip(o).for_each(|(s, o)| *s += o * k);
}

/// What the skin does at each point of a sheet as the body bends.
fn spare(sheet: &Sheet, f: &Figure, under: &super::wear::Under, ask: &Ask) -> Vec<Spare> {
    let body = Figure { joints: f.joints.clone(), mesh: under.mesh.clone(), skin: under.skin.to_vec(), ..Default::default() };
    let rest = body.rest();
    let on = |p: &[V3]| -> Vec<V3> { sheet.of.iter().map(|(a, b, x)| lerp(p[*a as usize], p[*b as usize], *x)).collect() };
    let still = on(&under.mesh.positions);
    // By triangle: how it is drawn out and in, in each pose; the pose that does most to it counts most.
    let mut all: Vec<(Spare, f32)> = vec![([0.; 6], 0.); sheet.tris.len()];
    for pose in super::range::poses(&body, false) {
        let half: Vec<Trs> = rest.iter().zip(&pose).map(|(a, b)| Trs { t: lerp(a.t, b.t, GIVE), r: slerp(a.r, b.r, GIVE), s: a.s }).collect();
        let bent = on(&body.posed(&half, &[]));
        all.par_iter_mut().zip(&sheet.tris).for_each(|(o, t)| {
            let [a, b, c] = t.map(|v| still[v as usize]);
            let [p, q, r] = t.map(|v| bent[v as usize]);
            let (d1, d2) = (sub(b, a), sub(c, a));
            let n = cross(d1, d2);
            if dot(n, n) < 1e-16 { return }
            let e1 = unit(d1);
            let e2 = cross(unit(n), e1);
            let (x1, x2, y2) = (dot(d1, e1), dot(d2, e1), dot(d2, e2));
            // The two ways of the rest plane, where they went.
            let g1 = mul(sub(q, p), 1. / x1);
            let g2 = mul(sub(sub(r, p), mul(g1, x2)), 1. / y2);
            let (a, b, c) = (dot(g1, g1), dot(g1, g2), dot(g2, g2));
            let (m, d) = ((a + c) / 2., (((a - c) / 2.).powi(2) + b * b).sqrt());
            let turn = 0.5 * (2. * b).atan2(a - c);
            let mut s = [0.; 6];
            for (l, w) in [(m + d, turn), (m - d, turn + std::f32::consts::FRAC_PI_2)] {
                let by = l.max(1e-4).sqrt() - 1.;
                // Drawn out, it needs the length; drawn in, it has kept the crease.
                let k = if by > 0. { by * 0.55 } else { by * -0.65 };
                onto(&mut s, add(mul(e1, w.cos()), mul(e2, w.sin())), k.min(0.2));
            }
            let much = s[0] + s[1] + s[2];
            for (o, s) in o.0.iter_mut().zip(s) { *o += s * much }
            o.1 += much;
        });
    }
    let mut at: Vec<(Spare, f32)> = vec![([0.; 6], 0.); sheet.pos.len()];
    for ((s, much), t) in all.iter().zip(&sheet.tris) {
        let [a, b, c] = t.map(|v| still[v as usize]);
        let area = len(cross(sub(b, a), sub(c, a)));
        if *much < 1e-6 { t.iter().for_each(|v| at[*v as usize].1 += area); continue }
        for v in t {
            let o = &mut at[*v as usize];
            for (o, s) in o.0.iter_mut().zip(s) { *o += s / much * area }
            o.1 += area;
        }
    }
    let mut at: Vec<Spare> = at.into_iter().map(|(s, a)| s.map(|x| x / a.max(1e-12))).collect();
    // A trunk's cloth hangs from the shoulders or is drawn in at the waist: it slides over a belly where a sleeve gathers.
    let trunk: Vec<bool> = f.joints.iter().map(|j| ["pelvis", "spine"].iter().any(|n| j.name.starts_with(n))).collect();
    for (s, (a, b, x)) in at.iter_mut().zip(&sheet.of) {
        let on = |v: u32| under.skin[v as usize].iter().filter(|w| trunk[w.0 as usize]).map(|w| w.1).sum::<f32>();
        let k = 1. - 0.6 * (on(*a) * (1. - x) + on(*b) * x).clamp(0., 1.);
        s.iter_mut().for_each(|s| *s *= k);
    }
    // A skin on four bones bends in sudden places; cloth shares it out.
    let near = near(sheet.pos.len(), &sheet.tris);
    for _ in 0..4 {
        at = at.iter().enumerate().map(|(i, s)| {
            let n = near.of(i);
            std::array::from_fn(|k| 0.4 * s[k] + 0.6 * n.iter().map(|j| at[*j as usize][k]).sum::<f32>() / n.len().max(1) as f32)
        }).collect();
    }
    // Sleeves and legs are cut long, and gather above where they end.
    let g = globals(&f.joints, &rest);
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let find = |n: &str| names.iter().position(|x| x == n).map(|j| g[j].t);
    let limbs: Vec<(V3, V3, [f32; 2])> = ["_l", "_r"].iter().flat_map(|s| [("upperarm", "lowerarm", [0.026, 0.04]), ("lowerarm", "hand", [0.03, 0.075]), ("thigh", "calf", [0.006, 0.02]), ("calf", "foot", [0.012, 0.06])].map(|(a, b, k)| Some((find(&format!("{a}{s}"))?, find(&format!("{b}{s}"))?, k)))).flatten().collect();
    at.par_iter_mut().zip(&sheet.at).for_each(|(s, p)| {
        let near = limbs.iter().map(|(a, b, k)| {
            let way = sub(*b, *a);
            let t = dot(sub(*p, *a), way) / dot(way, way).max(1e-9);
            let d = len(sub(*p, lerp(*a, *b, t.clamp(0., 1.))));
            (d / len(way), t, unit(way), k, a, b)
        }).min_by(|a, b| a.0.total_cmp(&b.0));
        if let Some((d, t, way, k, a, b)) = near.filter(|n| n.0 < 0.42 && (-0.05..1.15).contains(&n.1)) {
            let x = ((t - 0.45) / 0.5).clamp(0., 1.);
            // Nothing hangs quite straight: here it goes a little round the limb one way, there the other.
            let aside = cross(way, unit(sub(*p, lerp(*a, *b, t))));
            let lean = 0.75 * crate::tex::noise::smooth(p.map(|x| x / 0.11 + 5.7), 23, [0; 3]);
            let way = unit(add(way, mul(aside, lean)));
            onto(s, way, (k[0] + (k[1] - k[0]) * x * x * (3. - 2. * x)) * (1. - (d / 0.42).powi(4)));
        }
        s.iter_mut().for_each(|x| *x *= ask.folds);
        let much = s[0] + s[1] + s[2];
        if much > MOST { s.iter_mut().for_each(|x| *x *= MOST / much) }
    });
    at
}

/// Who is next to whom, all in one list.
pub(super) struct Near { from: Vec<u32>, to: Vec<u32> }

impl Near {
    #[inline]
    pub(super) fn of(&self, i: usize) -> &[u32] { &self.to[self.from[i] as usize..self.from[i + 1] as usize] }
}

pub(super) fn near(n: usize, tris: &[[u32; 3]]) -> Near {
    let mut all: Vec<(u32, u32)> = tris.iter().flat_map(|t| (0..3).flat_map(|k| [(t[k], t[(k + 1) % 3]), (t[(k + 1) % 3], t[k])])).collect();
    all.par_sort_unstable();
    all.dedup();
    let mut from = vec![0u32; n + 1];
    all.iter().for_each(|(a, _)| from[*a as usize + 1] += 1);
    (0..n).for_each(|i| from[i + 1] += from[i]);
    Near { from, to: all.into_iter().map(|x| x.1).collect() }
}

/// A sheet on its way: where it lies on the body, and where it has gone.
#[derive(Clone, Default)]
pub(super) struct Level {
    /// Flat on the body.
    pub base: Vec<V3>,
    pub pos: Vec<V3>,
    pub at: Vec<V3>,
    pub up: Vec<V3>,
    pub spare: Vec<Spare>,
    pub tris: Vec<[u32; 3]>,
}

/// The edges one triangle has, as it goes along them.
pub(super) fn edges_of(tris: &[[u32; 3]]) -> Vec<(u32, u32)> { super::wear::hems(tris) }

/// Every triangle cut in four, the base rounded as it is (Loop's rule; hems stay where they are).
pub(super) fn finer(l: &Level) -> Level {
    let n = l.base.len();
    let mut mid: HashMap<(u32, u32), (u32, [u32; 2], u8)> = HashMap::with_capacity(l.tris.len() * 2);
    let mut order: Vec<(u32, u32)> = Vec::with_capacity(l.tris.len() * 3 / 2);
    let mut tris = Vec::with_capacity(l.tris.len() * 4);
    for t in &l.tris {
        let m: [u32; 3] = std::array::from_fn(|k| {
            let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
            let e = mid.entry((a.min(b), a.max(b))).or_insert_with(|| { order.push((a.min(b), a.max(b))); ((n + order.len() - 1) as u32, [0; 2], 0) });
            if e.2 < 2 { e.1[e.2 as usize] = c; }
            e.2 += 1;
            e.0
        });
        tris.extend([[t[0], m[0], m[2]], [m[0], t[1], m[1]], [m[2], m[1], t[2]], m]);
    }
    let mut hem = vec![false; n];
    for (a, b) in &order { if mid[&(*a, *b)].2 != 2 { hem[*a as usize] = true; hem[*b as usize] = true } }
    let near = near(n, &l.tris);
    let ends: Vec<(u32, u32, Option<[u32; 2]>)> = order.iter().map(|e| { let m = &mid[e]; (e.0, e.1, (m.2 == 2).then_some(m.1)) }).collect();
    let smooth = |v: &[V3]| -> Vec<V3> {
        let mut out: Vec<V3> = (0..n).into_par_iter().map(|i| {
            let r = near.of(i);
            if hem[i] || r.len() < 3 { return v[i] }
            let b = if r.len() == 3 { 3. / 16. } else { 3. / (8. * r.len() as f32) };
            r.iter().fold(mul(v[i], 1. - b * r.len() as f32), |s, j| add(s, mul(v[*j as usize], b)))
        }).collect();
        out.par_extend(ends.par_iter().map(|(a, b, over)| {
            let (a, b) = (v[*a as usize], v[*b as usize]);
            over.map_or_else(|| lerp(a, b, 0.5), |[c, d]| add(mul(add(a, b), 0.375), mul(add(v[c as usize], v[d as usize]), 0.125)))
        }));
        out
    };
    let halves = |v: &[V3]| -> Vec<V3> { v.iter().copied().chain(ends.iter().map(|(a, b, _)| lerp(v[*a as usize], v[*b as usize], 0.5))).collect() };
    let gone: Vec<V3> = l.pos.iter().zip(&l.base).map(|(p, b)| sub(*p, *b)).collect();
    let (base, gone) = (smooth(&l.base), smooth(&gone));
    Level {
        pos: base.iter().zip(&gone).map(|(b, g)| add(*b, *g)).collect(),
        at: halves(&l.at),
        up: halves(&l.up).into_iter().map(unit).collect(),
        spare: l.spare.iter().copied().chain(ends.iter().map(|(a, b, _)| { let (a, b) = (&l.spare[*a as usize], &l.spare[*b as usize]); std::array::from_fn(|k| (a[k] + b[k]) / 2.) })).collect(),
        base, tris,
    }
}

/// A piece of a line a sheet is pulled along, and how much of the pull is left there.
struct Pull { a: V3, b: V3, much: f32 }

/// Cloth pulled along a line has some to spare across it, and starts out as the crease it will be.
fn pulled(l: &mut Level, pulls: &[Pull], tree: &Bvh, wide: f32) {
    let far = wide * 1.5;
    let Level { base, pos, up, spare, .. } = l;
    pos.par_iter_mut().zip(spare.par_iter_mut()).zip(base.par_iter().zip(up.par_iter())).for_each(|((p, s), (b, u))| {
        let Some((.., i)) = tree.nearest(*b, far) else { return };
        let k = &pulls[i as usize];
        let way = sub(k.b, k.a);
        let near = add(k.a, mul(way, (dot(sub(*b, k.a), way) / dot(way, way).max(1e-12)).clamp(0., 1.)));
        let d = len(sub(*b, near)) / far;
        let fall = (1. - d * d).max(0.).powi(2) * k.much;
        onto(s, unit(cross(*u, way)), 0.34 * fall);
        *p = add(*p, mul(*u, wide * 0.17 * fall * (d * 1.5 / 0.6 * std::f32::consts::PI).cos()));
    });
}

/// Lets the sheet go where its length takes it.
fn buckle(l: &mut Level, ask: &Ask, seams: Option<&Bvh>, wide: f32, share: f32) {
    let n = l.base.len();
    let near = near(n, &l.tris);
    let step = near.to.iter().enumerate().map(|_| 0.).sum::<f32>() + {
        let (s, k) = (0..n).step_by((n / 4000).max(1)).flat_map(|i| near.of(i).iter().map(move |j| (i, *j as usize))).fold((0., 0usize), |(s, k), (i, j)| (s + len(sub(l.base[i], l.base[j])), k + 1));
        s / k.max(1) as f32
    };
    // How long each piece between two points would be, laid flat.
    let ends: Vec<u32> = (0..n as u32).flat_map(|i| std::iter::repeat_n(i, near.of(i as usize).len())).collect();
    let rest: Vec<f32> = near.to.par_iter().zip(&ends).map(|(j, i)| {
        let (i, j) = (*i as usize, *j as usize);
        let d = sub(l.base[j], l.base[i]);
        let long = len(d).max(1e-7);
        let e = mul(d, 1. / long);
        let more = (along(&l.spare[i], e) + along(&l.spare[j], e)) / 2. * share;
        long * (1. + more.max(0.))
    }).collect();
    // How far each point is from a hem: there it is sewn.
    let mut hem = vec![f32::MAX; n];
    let mut seen: HashMap<(u32, u32), u8> = HashMap::with_capacity(l.tris.len() * 3 / 2);
    for t in &l.tris { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); *seen.entry((a.min(b), a.max(b))).or_default() += 1 } }
    let mut edge: Vec<u32> = seen.iter().filter(|(_, k)| **k == 1).flat_map(|((a, b), _)| [*a, *b]).collect();
    edge.sort_unstable();
    edge.dedup();
    edge.iter().for_each(|v| hem[*v as usize] = 0.);
    let mut at = edge;
    let mut far = 0.;
    while far < 0.02 && !at.is_empty() {
        far += step;
        let mut next = Vec::new();
        for i in &at { for j in near.of(*i as usize) { if hem[*j as usize] == f32::MAX { hem[*j as usize] = far; next.push(*j) } } }
        at = next;
    }
    if let Some(t) = seams { hem.par_iter_mut().zip(&l.base).for_each(|(h, p)| if let Some((d, ..)) = t.nearest(*p, 0.02) { *h = h.min(d + 0.002) }) }
    // Stiffness against bending and against leaving the skin, so that what buckles first is `wide`.
    let stiff: Vec<[f32; 2]> = (0..n).into_par_iter().map(|i| {
        let p = l.base[i];
        // No two creases are as broad.
        let own = wide * (1.08 + 0.55 * crate::tex::noise::smooth(p.map(|x| x / (wide * 3.2) + 7.3), 11, [0; 3]));
        let hk = (step * std::f32::consts::TAU / own.max(step * 2.4)).min(2.7);
        let lie = 0.0105 * hk * hk;
        let bend = lie * 16. / hk.powi(4);
        [bend, lie + if hem[i] < 0.012 { 2. * (1. - hem[i] / 0.012).powi(2) } else { 0. }]
    }).collect();
    let most = stiff.iter().map(|s| 12. + 4. * s[0] + s[1]).fold(0., f32::max);
    let by = 1. / most;
    // It starts a hair off flat, in no order.
    let mut x: Vec<V3> = l.pos.par_iter().zip(&l.base).zip(&l.up).map(|((p, b), u)| add(*p, mul(*u, 0.06 * step * crate::tex::noise::smooth(b.map(|x| x / (wide * 0.6) + 3.1), 5, [0; 3])))).collect();
    let mut y = x.clone();
    let mut bent = vec![[0f32; 3]; n];
    let low = -0.62 * ask.out;
    let high = 0.42 * wide + ask.out;
    for round in 0..ROUNDS {
        // How far each point is from the middle of those round it, against how it was on the body.
        bent.par_iter_mut().enumerate().for_each(|(i, o)| {
            let r = near.of(i);
            let m = r.iter().fold([0f32; 3], |s, j| add(s, sub(y[*j as usize], l.base[*j as usize])));
            *o = sub(mul(m, 1. / r.len().max(1) as f32), sub(y[i], l.base[i]));
        });
        let next: Vec<V3> = (0..n).into_par_iter().map(|i| {
            let (from, to) = (near.from[i] as usize, near.from[i + 1] as usize);
            let p = y[i];
            let gone = sub(p, l.base[i]);
            let [bend, lie] = stiff[i];
            // Toward the skin as it is, and more along it: cloth does not slide far on what it lies on.
            let u = l.up[i];
            let off = dot(gone, u);
            let mut g = add(mul(gone, lie + 0.05), mul(u, -0.05 * off));
            let mut b = [0f32; 3];
            for k in from..to {
                let j = near.to[k] as usize;
                let d = sub(p, y[j]);
                let long = len(d).max(1e-7);
                g = add(g, mul(d, (long - rest[k]) / long));
                b = add(b, bent[j]);
            }
            let b = sub(mul(b, 1. / (to - from).max(1) as f32), bent[i]);
            g = add(g, mul(b, bend));
            let mut q = sub(p, mul(g, by));
            // Never into the body, nor so far off that it would fold over.
            let off = dot(sub(q, l.base[i]), u);
            if off < low { q = add(q, mul(u, low - off)) } else if off > high { q = add(q, mul(u, high - off)) }
            q
        }).collect();
        let push = if round < 10 { 0.5 } else { 0.92 };
        y.par_iter_mut().zip(next.par_iter()).zip(&x).for_each(|((y, a), b)| *y = add(*a, mul(sub(*a, *b), push)));
        x = next;
    }
    l.pos = x;
}

fn sheet(l: &Level) -> Sheet {
    Sheet { pos: l.pos.clone(), at: l.at.clone(), up: l.up.clone(), tris: l.tris.clone(), of: Vec::new() }
}

type Kept = Vec<([u8; 32], Arc<Creased>)>;
/// The last few: the same suit is asked for again at every change of paint.
static KEPT: Mutex<Kept> = Mutex::new(Vec::new());

/// A garment's sheet with its creases, light and fine.
pub fn creased(sheet_: &Sheet, f: &Figure, under: &super::wear::Under, ask: &Ask) -> Arc<Creased> {
    let mut h = blake3::Hasher::new();
    let mut put = |v: &[V3]| { h.update(&(v.len() as u64).to_le_bytes()); v.iter().flatten().for_each(|x| { h.update(&x.to_le_bytes()); }) };
    put(&sheet_.pos);
    put(&sheet_.at);
    f.joints.iter().for_each(|j| put(&[j.rest.t, [j.rest.r[0], j.rest.r[1], j.rest.r[2]], [j.rest.r[3], j.parent.map_or(-1., |p| p as f32), 0.], j.rest.s]));
    put(&[[ask.folds, ask.wide, ask.out], [ask.fine as f32, 0., 0.]]);
    under.skin.iter().for_each(|s| s.iter().take_while(|x| x.1 > 0.).for_each(|(j, w)| { h.update(&j.to_le_bytes()); h.update(&w.to_le_bytes()); }));
    ask.seams.iter().for_each(|s| { h.update(&s.len().to_le_bytes()); s.iter().flat_map(|p| p.0).for_each(|x| { h.update(&x.to_le_bytes()); }) });
    f.joints.iter().for_each(|j| { h.update(&(j.name.len() as u64).to_le_bytes()).update(j.name.as_bytes()); });
    h.update(b"pulls");
    ask.pulls.iter().for_each(|s| { h.update(&s.len().to_le_bytes()); s.iter().flat_map(|p| p.0).for_each(|x| { h.update(&x.to_le_bytes()); }) });
    sheet_.tris.iter().flatten().for_each(|v| { h.update(&v.to_le_bytes()); });
    let key = *h.finalize().as_bytes();
    if let Some((_, c)) = KEPT.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|(k, _)| *k == key) { return c.clone() }

    let own = Bvh::new(sheet_.tris.iter().map(|t| t.map(|v| sheet_.pos[v as usize])).collect());
    let mut beside = Vec::new();
    let pulls: Vec<Pull> = ask.pulls.iter().enumerate().flat_map(|(k, s)| {
        let mut segs = Vec::new();
        if super::panel::laid(s, &own, 0, false, &mut segs).is_err() || segs.is_empty() { beside.push(k) }
        let all: f32 = segs.iter().map(|s| len(sub(s.b, s.a))).sum();
        let mut gone = 0.;
        segs.into_iter().map(|s| {
            let t = (gone + len(sub(s.b, s.a)) / 2.) / all.max(1e-9);
            gone += len(sub(s.b, s.a));
            // Tightest near where it is held, and lost in the cloth at its end.
            Pull { a: s.a, b: s.b, much: (t / 0.12).min(1.) * (1. - ((t - 0.3).max(0.) / 0.7).powi(2)) }
        }).collect::<Vec<_>>()
    }).collect();
    let pull = (!pulls.is_empty()).then(|| Bvh::new(pulls.iter().map(|s| [s.a, s.b, s.b]).collect()));
    let seams = {
        let mut segs = Vec::new();
        // One that is not on this garment is of another.
        ask.seams.iter().for_each(|s| { let _ = super::panel::laid(s, &own, 0, false, &mut segs); });
        (!segs.is_empty()).then(|| Bvh::new(segs.iter().map(|s| [s.a, s.b, s.b]).collect()))
    };
    let mut l = Level { base: sheet_.pos.clone(), pos: sheet_.pos.clone(), at: sheet_.at.clone(), up: sheet_.up.clone(), spare: spare(sheet_, f, under, ask), tris: sheet_.tris.clone() };
    let long = |l: &Level| { let t = &l.tris; t.iter().step_by((t.len() / 3000).max(1)).map(|t| len(sub(l.base[t[1] as usize], l.base[t[0] as usize]))).sum::<f32>() / t.len().div_ceil((t.len() / 3000).max(1)) as f32 };
    // Fine enough that a crease is five points broad, and no finer than a machine holds.
    let mut light = None;
    let mut cut = 0;
    loop {
        if cut == ask.fine { light = Some(l.clone()) }
        let step = long(&l);
        let last = step * 4.6 <= ask.wide || l.tris.len() * 4 > 1_600_000;
        if last && cut >= ask.fine { break }
        l = finer(&l);
        cut += 1;
        let step = long(&l);
        let last = step * 4.6 <= ask.wide || l.tris.len() * 4 > 1_600_000;
        // Broad creases first, from part of what there is to spare; then those it is made for.
        if step * 3.2 <= ask.wide * 2.2 {
            let was = pull.as_ref().map(|t| { let was = l.spare.clone(); pulled(&mut l, &pulls, t, ask.wide * 1.2); was });
            buckle(&mut l, ask, seams.as_ref(), ask.wide.max(step * 3.2) * if last { 1. } else { 1.6 }, if last { 1. } else { 0.6 });
            if let Some(was) = was { l.spare = was }
        }
        if last && cut >= ask.fine { break }
    }
    // The light sheet is the fine one where its points are, evened to what it can show.
    let mut light = light.unwrap_or_else(|| l.clone());
    let near = near(l.pos.len(), &l.tris);
    let mut gone: Vec<V3> = l.pos.iter().zip(&l.base).map(|(p, b)| sub(*p, *b)).collect();
    for _ in 0..3 * cut.saturating_sub(ask.fine) {
        gone = (0..gone.len()).into_par_iter().map(|i| { let r = near.of(i); lerp(gone[i], mul(r.iter().fold([0.; 3], |s, j| add(s, gone[*j as usize])), 1. / r.len().max(1) as f32), 0.5) }).collect();
    }
    for i in 0..light.pos.len() { light.pos[i] = add(l.base[i], gone[i]) }
    let made = Arc::new(Creased { light: sheet(&light), fine: sheet(&l), beside });
    let mut kept = KEPT.lock().unwrap_or_else(|e| e.into_inner());
    kept.insert(0, (key, made.clone()));
    kept.truncate(6);
    made
}
