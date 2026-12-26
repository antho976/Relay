//! Heads as people have them: a few thousand points that went through the scans of many real heads, and the ways those
//! differ from each other (ICT-FaceKit's light model, MIT; `assets/scan`). Who somebody is, is how far they go along each
//! of those ways; a slider goes the way real faces do that have more of it. What no scan has, a child, great age, a
//! pointed ear, is laid on it as the cage ([`super::bust`]) does it: each point knows its place on the usual head of the cage,
//! which is also what paint, hair and brows go by.

use super::bust::{base, ease, Base, Chains, Eye, Head, Like, Of, BALL};
use super::build::{HumanRecipe, FACE};
use super::cage::{Net, Nets};
use super::skin::Skin;
use crate::tex::noise::{hash, unit as share};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::sync::OnceLock;

/// How far round the ball the iris reaches: a scan's ball is larger than the cage's.
pub const IRIS: f32 = 0.405;

/// Something beside the skin: teeth, gums, a tongue; their left half.
struct Extra { name: String, faces: Vec<Vec<u32>>, at: Vec<V3>, ids: Vec<Vec<V3>> }

pub struct Scan {
    pub base: Base,
    /// For each way people differ, how far each point goes for one standard deviation of it.
    ids: Vec<Vec<V3>>,
    shapes: Vec<(String, Vec<V3>)>,
    /// For each slider, how far along each way it goes for one standard deviation of its own.
    ways: Vec<(String, Vec<f32>)>,
    /// The ball's middle and size, and what each way does to them.
    eye: Vec<[f32; 4]>,
    /// How far the jaw turns, and about what: back and up.
    pub jaw: [f32; 3],
    extra: Vec<Extra>,
    /// Loops round the eye from the opening out, and round the mouth from its inside out; which lip; what it is.
    lid: Vec<u8>,
    lip: Vec<u8>,
    upper: Vec<bool>,
    is: Vec<u8>,
    /// Where each point is on the cage's finest net.
    carry: Vec<([u32; 3], [f32; 3])>,
    /// The points beside each point.
    pub beside: Vec<Vec<u32>>,
    /// How much of the head a point is: 1, and 0 down the neck, which is the body's.
    own: Vec<f32>,
    /// How far each point goes as somebody ages, whole at seventy-five.
    aged: Vec<V3>,
    /// Of a point down the neck, the one on the jaw's edge or under the skull that it hangs from.
    pub hung: Vec<u32>,
    /// An ear's middle height, its top, and how far back that is.
    ear: V3,
}

/// Whether somebody's head is made from the scans: whoever is built like a person, and a goblin. An ogre, an orc and a troll could be too
/// ([`super::brute::Brute::onto_scan`]), once their necks are whole on it.
pub fn scanned(h: &HumanRecipe) -> bool {
    !matches!(h.kind.as_str(), "toon" | "ogre" | "orc" | "troll")
}

/// What a head of this kind is made on.
pub fn base_of(h: &HumanRecipe) -> &'static Base { if scanned(h) { &scan().base } else { base() } }

struct Read<'a>(&'a [u8]);

impl Read<'_> {
    fn take(&mut self, n: usize) -> &[u8] { let (a, b) = self.0.split_at(n); self.0 = b; a }
    fn u(&mut self) -> usize { let b = self.take(4); u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as usize }
    fn name(&mut self) -> String { String::from_utf8_lossy(self.take(16)).trim_end_matches('\0').into() }
    fn small(&mut self) -> Vec<u8> { let n = self.u(); let v = self.take(n).to_vec(); self.take((4 - n % 4) % 4); v }
    fn block(&mut self) -> Vec<f32> {
        let n = self.u();
        let b = self.take(4);
        let step = f32::from_le_bytes([b[0], b[1], b[2], b[3]]);
        self.take(2 * n).as_chunks::<2>().0.iter().map(|b| i16::from_le_bytes(*b) as f32 * step).collect()
    }
    fn places(&mut self) -> Vec<V3> { self.block().as_chunks::<3>().0.to_vec() }
    fn faces(&mut self) -> Vec<Vec<u32>> {
        let (n, all) = (self.u(), self.u());
        let v: Vec<u32> = self.take(2 * all).as_chunks::<2>().0.iter().map(|b| u16::from_le_bytes(*b) as u32).collect();
        self.take((4 - 2 * all % 4) % 4);
        let mut i = 0;
        (0..n).map(|_| { let k = v[i] as usize; let f = v[i + 1..=i + k].to_vec(); i += k + 1; f }).collect()
    }
}

pub fn scan() -> &'static Scan {
    static SCAN: OnceLock<Scan> = OnceLock::new();
    crate::threads::once(&SCAN, load)
}

fn load() -> Scan {
    let mut r = Read(&include_bytes!("../../../assets/scan/head.bin")[8..]);
    let (n, modes, many, sliders) = (r.u(), r.u(), r.u(), r.u());
    let faces = r.faces();
    let (mut at, still, over) = (r.places(), r.places(), r.places());
    let (lid, lip, upper, is) = (r.small(), r.small(), r.small(), r.small());
    let upper: Vec<bool> = upper.iter().map(|x| *x > 0).collect();
    let ids: Vec<Vec<V3>> = (0..modes).map(|_| r.places()).collect();
    let shapes = (0..many).map(|_| { let n = r.name(); (n, r.places()) }).collect();
    let ways = (0..sliders).map(|_| { let n = r.name(); (n, r.block()) }).collect();
    let eye = r.block().as_chunks::<4>().0.to_vec();
    let j = r.block();
    let extra = (0..r.u()).map(|_| { let name = r.name(); let faces = r.faces(); let at = r.places(); Extra { name, faces, at, ids: (0..30).map(|_| r.places()).collect() } }).collect();
    // ---- where each point is on the cage
    let b = base();
    let own: Vec<[u32; 3]> = b.nets.tris(&b.still, &|_| 2).into_iter().filter(|(_, f)| !b.nets.0[0].faces[*f as usize].iter().any(|v| matches!(b.of[*v as usize], Of::Bag(..)))).map(|t| t.0).collect();
    let tree = Bvh::new(own.iter().map(|t| t.map(|v| b.still[v as usize])).collect());
    let carry: Vec<([u32; 3], [f32; 3])> = still.par_iter().map(|q| {
        let Some((_, p, t)) = tree.nearest(*q, 50.) else { return ([0; 3], [1., 0., 0.]) };
        let v = own[t as usize];
        (v, super::cast::shares(p, v.map(|v| b.still[v as usize])))
    }).collect();
    let neck = b.nets.smooth(&b.of.iter().map(|o| [0., if let Of::Neck(t) = o { *t } else { 0. }]).collect::<Vec<_>>());
    let down = b.nets.smooth(&b.down);
    let read = |l: &[[f32; 2]], i: usize| (0..3).map(|k| l[carry[i].0[k] as usize][1] * carry[i].1[k]).sum::<f32>();
    let rim = |i: usize| is[i] & 4 > 0;
    let of: Vec<Of> = (0..n).map(|i| {
        let (e, m, t) = (lid[i], lip[i], read(&neck, i));
        if rim(i) { Of::Neck(1.) } else if is[i] & 1 > 0 { Of::Bag(1, if upper[i] { 2 } else { 8 }) } else if is[i] & 2 > 0 || e < 2 { Of::Lid(0, 4) } else if e < 10 { Of::Lid(e.div_ceil(2).min(5), 4) }
        else if m < 15 { Of::Lip((m / 4).min(3), if upper[i] { 2 } else { 8 }) } else if over[i][2] > 0.5 { Of::Ear(2, 0) } else if t > 0.02 { Of::Neck(t.min(0.98)) } else { Of::Skin }
    }).collect();
    let mut beside = vec![Vec::new(); n];
    for f in &faces { for k in 0..f.len() { let (a, b) = (f[k], f[(k + 1) % f.len()]); beside[a as usize].push(b); beside[b as usize].push(a) } }
    beside.iter_mut().for_each(|v| { v.sort_unstable(); v.dedup() });
    // Down the neck a scan already spreads into its shoulders, which are the body's to say: there it is the usual neck of the cage.
    at.iter_mut().zip(&of).zip(&still).for_each(|((p, o), q)| if let Of::Neck(t) = o { let w = ease(*t / 0.75); p[0] += (q[0] - p[0]) * w; p[1] += (q[1] - p[1]) * w });
    // The mouth's lining keeps clear of the lips it lies behind, or it comes through them when they are drawn in.
    let mut deep = vec![u32::MAX; n];
    let mut now: std::collections::VecDeque<usize> = (0..n).filter(|i| is[*i] & 1 == 0).collect();
    now.iter().for_each(|i| deep[*i] = 0);
    while let Some(v) = now.pop_front() { for x in &beside[v] { if deep[*x as usize] == u32::MAX { deep[*x as usize] = deep[v] + 1; now.push_back(*x as usize) } } }
    (0..n).filter(|i| is[*i] & 1 > 0).for_each(|i| at[i][1] += 0.35 * ease(deep[i] as f32 / 4.));
    let own: Vec<f32> = of.iter().map(|o| if let Of::Neck(t) = o { 1. - ease(*t / 0.5) } else { 1. }).collect();
    at.iter_mut().for_each(|p| if p[0].abs() < 1e-3 { p[0] = 0. });
    let share = |i: usize| if let Of::Neck(t) = of[i] { t } else { 0. };
    let hung = (0..n).map(|i| {
        let mut v = i;
        // Straight up, from row to row.
        while share(v) > 0.03 {
            let Some(x) = beside[v].iter().map(|x| *x as usize).filter(|x| is[*x] & 3 == 0 && share(*x) < share(v)).min_by(|a, b| { let off = |x: usize| (share(x) - share(v)) / len(sub(at[x], at[v])).max(1e-3); off(*a).total_cmp(&off(*b)) }) else { break };
            v = x;
        }
        v as u32
    }).collect();
    let ear = {
        let all: Vec<V3> = (0..n).filter(|i| over[*i][2] > 0.7).map(|i| at[i]).collect();
        let (lo, hi) = all.iter().fold((f32::MAX, f32::MIN), |a, p| (a.0.min(p[2]), a.1.max(p[2])));
        let top: Vec<f32> = all.iter().filter(|p| p[2] > hi - 0.4).map(|p| p[1]).collect();
        [(lo + hi) / 2. + 0.2, hi, top.iter().sum::<f32>() / top.len().max(1) as f32]
    };
    let aged = ageing(&at, &lid, &lip, &is);
    let nets = Nets::new(Net::new(faces, at.iter().map(|p| p[0] == 0.).collect()), 1);
    // ---- lines along loops: the cheapest way from one of its points to another. A loop is not whole everywhere, and then
    // the way goes over the ones beside it.
    let along = |cost: &dyn Fn(usize) -> u32, from: usize, to: usize| -> Vec<u32> {
        let mut far = vec![(u32::MAX, from as u32); n];
        far[from].0 = 0;
        let mut now = std::collections::BinaryHeap::from([(std::cmp::Reverse(0), from as u32)]);
        while let Some((std::cmp::Reverse(c), v)) = now.pop() {
            if v == to as u32 { break }
            if c > far[v as usize].0 { continue }
            for x in &beside[v as usize] {
                let c = c + if *x == to as u32 { 1 } else { cost(*x as usize) };
                if c < far[*x as usize].0 { far[*x as usize] = (c, v); now.push((std::cmp::Reverse(c), *x)) }
            }
        }
        let mut out = vec![to as u32];
        while out[out.len() - 1] != from as u32 { out.push(far[out[out.len() - 1] as usize].1) }
        out.reverse();
        out
    };
    // What a point costs that is so many loops off, and one that is on the wrong side or inside.
    let cost = |loops: u8, k: u8, wrong: bool, inside: bool| match loops.abs_diff(k) { 0 => 1, 1 => 6, _ => 60 } + 30 * wrong as u32 + 60 * inside as u32;
    let most = |on: &dyn Fn(usize) -> bool, by: &dyn Fn(V3) -> f32| (0..n).filter(|i| on(*i)).max_by(|a, b| by(at[*a]).total_cmp(&by(at[*b]))).unwrap_or(0);
    let round = |k: u8| {
        let on = |i: usize| lid[i] == k && is[i] == 0;
        let (a, b) = (most(&on, &|p| -p[0]), most(&on, &|p| p[0]));
        // Which side of the line between the corners a point is on.
        let line = |p: V3| at[a][2] + (at[b][2] - at[a][2]) * (p[0] - at[a][0]) / (at[b][0] - at[a][0]);
        [true, false].map(|h| along(&|i| cost(lid[i], k, (at[i][2] > line(at[i])) != h, is[i] != 0), a, b))
    };
    let across = |k: u8, up: bool| {
        let on = |i: usize| lip[i] == k && is[i] == 0;
        let corner = most(&on, &|p| p[0]);
        let mid = most(&|i| on(i) && at[i][0] == 0. && upper[i] == up, &|p| p[2]);
        along(&|i| cost(lip[i], k, upper[i] != up, is[i] != 0), mid, corner)
    };
    let chains = Chains { lid: round(4), edge: round(2), line: [across(7, true), across(6, false)], red: [across(14, true), across(12, false)] };
    let down = (0..n).map(|i| [0., if rim(i) { 1. } else if is[i] & 3 > 0 { -0.6 } else { read(&down, i) }]).collect();
    // A scan's brows grow nearer to its eyes than the cage's, their inner ends most of all.
    let still: Vec<V3> = still.iter().map(|q| {
        let w = ease((q[0].abs() - 0.2) / 0.8) * (1. - ease((q[0].abs() - 5.8) / 1.4)) * ease((q[2] - 0.75) / 0.9) * (1. - ease((q[2] - 2.4) / 3.)) * ease((-3. - q[1]) / 2.);
        let q = [q[0], q[1], q[2] + w * (0.55 - 0.70 * ease((q[0].abs() - 1.) / 4.2) + 0.16 * (-((q[0].abs() - 3.5) / 1.1).powi(2)).exp())];
        if w > 0. { super::growth::ground().onto(q) } else { q }
    }).collect();
    let (still, over) = {
        // At the finest net's points too.
        let s = nets.smooth(&nets.through(&still, 6));
        let o = nets.smooth(&over.iter().map(|o| [1., o[0], o[1], o[2]]).collect::<Vec<_>>()).into_iter().map(|x| [x[1], x[2], x[3]]).collect();
        (s, o)
    };
    Scan { base: Base { names: Vec::new(), on: at, of, nets, still, over, down, chains: Some(chains) }, ids, shapes, ways, eye, jaw: [j[0], j[1], j[2]], extra, lid, lip, upper, is, carry, beside, own, aged, hung, ear }
}

/// What years do to the shape of a face, on the usual scan, so that it lies on the same points of everybody's: what sinks in or hangs, and
/// the folds. Nobody scanned was old. Nothing within the lids and lips moves, which the rest of the head's making says.
fn ageing(at: &[V3], lid: &[u8], lip: &[u8], is: &[u8]) -> Vec<V3> {
    // A place, its reach, and how far its middle goes: across, back and up, and out of the skin.
    type Pull = (V3, V3, V3, f32);
    const SUNK: [Pull; 11] = [
        // The temples, the hollow under the cheekbone, the pad on it that has slid down.
        ([6.6, -5.4, 3.4], [2.6, 4.0, 3.8], [0.; 3], -0.36), ([5.4, -6.4, -5.0], [2.3, 3.6, 2.8], [0.; 3], -0.38), ([3.9, -8.8, -2.9], [2.4, 2.2, 1.9], [0., 0.16, -0.08], 0.),
        // The jaw's edge beside the chin.
        ([4.3, -7.4, -9.8], [2.2, 2.8, 2.1], [0.24, -0.12, -0.42], 0.),
        // The brow, its outer end on the lid.
        ([4.7, -8.3, 1.45], [2.2, 2.2, 1.4], [0., -0.03, -0.30], 0.), ([3.0, -9.2, 1.7], [2.4, 2.0, 1.1], [0., 0.14, -0.06], 0.),
        // The nose's tip, the lip under it, the skin under the chin.
        ([0., -12.2, -4.0], [2.0, 2.4, 1.8], [0., 0.03, -0.20], 0.), ([0., -10.9, -6.0], [3.4, 2.2, 1.6], [0., 0.10, -0.12], 0.), ([0., -7.2, -12.2], [3.2, 4.0, 1.9], [0., 0., -0.35], 0.),
        // Ears grow all one's life.
        ([8.0, 1.0, -4.9], [2.2, 2.4, 2.4], [0., 0., -0.40], 0.), ([8.6, 1.5, -0.4], [2.0, 3.2, 2.2], [0.05, 0.04, 0.14], 0.),
    ];
    // Folds: a line, how wide; at each of its places how deep it is and how far the skin stands out beside it, on the side away from the nose.
    type Fold = (&'static [([f32; 3], f32, f32)], f32);
    const FOLDS: [Fold; 3] = [
        (&[([1.95, -9.8, -3.7], 0.10, 0.05), ([2.35, -9.7, -4.7], 0.20, 0.15), ([2.85, -9.4, -5.7], 0.20, 0.20), ([3.25, -9.1, -6.7], 0.15, 0.16), ([3.45, -8.8, -7.5], 0.03, 0.03)], 0.42),
        (&[([2.95, -9.1, -7.5], 0.04, 0.02), ([3.2, -8.9, -8.4], 0.13, 0.10), ([3.25, -8.6, -9.4], 0.13, 0.12), ([3.1, -8.5, -10.3], 0.04, 0.08)], 0.40),
        // The trough round the bag under the eye; its bag lies over it.
        (&[([1.55, -9.2, -0.95], 0.08, 0.), ([1.95, -9.4, -1.65], 0.15, 0.06), ([2.75, -9.4, -2.05], 0.13, 0.12), ([3.7, -8.9, -1.95], 0.08, 0.10), ([4.5, -8.1, -1.45], 0.02, 0.02)], 0.34),
    ];
    (0..at.len()).map(|i| {
        let p = at[i];
        let much = if is[i] & 1 > 0 { 0. } else { ((lid[i] as f32 - 3.) / 4.).clamp(0., 1.) * ((lip[i] as f32 - 8.) / 8.).clamp(0., 1.) };
        if much == 0. { return [0.; 3] }
        let out = unit([p[0], p[1] + 1., 0.]);
        let mut d = [0.; 3];
        for (c, r, by, up) in SUNK {
            let q = (0..3).map(|k| ((p[k] - c[k]) / r[k]).powi(2)).sum::<f32>().sqrt();
            d = add(d, mul(add(by, mul(out, up)), ease(1. - q)));
        }
        for (line, wide) in FOLDS {
            let (mut near, mut found) = (f32::MAX, (0., 0., 0.));
            for w in line.windows(2) {
                let (v, q) = (sub(w[1].0, w[0].0), sub(p, w[0].0));
                let t = (dot(q, v) / dot(v, v)).clamp(0., 1.);
                let off = sub(q, mul(v, t));
                let l = len(off);
                if l < near { near = l; found = (w[0].1 + (w[1].1 - w[0].1) * t, w[0].2 + (w[1].2 - w[0].2) * t, dot(off, cross(out, v))) }
            }
            // Away from the nose is to the left of a line that goes down, and up from the one under the eye.
            let s = near.copysign(found.2);
            let by = found.1 * (-((s - 2.1 * wide) / (1.15 * wide)).powi(2)).exp() - found.0 * (-(s / wide).powi(2)).exp();
            d = add(d, mul(out, by * ease((-3. - p[1]) / 2.)));
        }
        if p[0] == 0. { d[0] = 0. }
        mul(d, much)
    }).collect()
}

/// How far the years have come that change a face's shape: they begin to be seen past thirty.
pub fn years(age: f64) -> f32 { ((age as f32 - 27.) / 48.).clamp(0., 1.25).powf(0.75) }

/// How many standard deviations of people a slider's 1 is.
const FAR: f32 = 3.;

/// How far somebody goes along each way.
fn weights(s: &Scan, h: &HumanRecipe, like: &Like) -> Vec<f32> {
    let mut w = vec![0f32; s.ids.len()];
    let way = |n: &str| s.ways.iter().find(|x| x.0 == n).map(|x| &x.1);
    let masc = way("masc").map(|v| { let l = v.iter().map(|x| x * x).sum::<f32>().sqrt(); v.iter().map(|x| x / l).collect::<Vec<_>>() }).unwrap_or_default();
    if h.own() > 0 {
        // Three throws make a middling number likelier than an extreme one. None goes far along any way.
        let die = |i: usize| (0..3).map(|k| share(hash(i as i32, k, 71, h.own())) * 2. - 1.).sum::<f32>();
        let mut own: Vec<f32> = (0..w.len()).map(|i| 0.80 * die(i)).collect();
        // How manly it is, is said by itself.
        let along: f32 = own.iter().zip(&masc).map(|(a, b)| a * b).sum();
        own.iter_mut().zip(&masc).for_each(|(a, b)| *a -= 0.85 * along * b);
        w = own;
    }
    let mut go = |n: &str, by: f32| if let Some(v) = way(n).filter(|_| by != 0.) { w.iter_mut().zip(v).for_each(|(w, v)| *w += v * by) };
    for n in FACE { go(n, FAR * asked(h, n)) }
    let y = like.young;
    // Nobody under eighteen was scanned: a child is who has the most of what a child's face has, and the cage's child on top.
    for (n, by) in [("eye_size", 2.2), ("nose_long", -2.6), ("nose_wide", -1.2), ("nose_bridge", -1.8), ("nose_tip", 1.2), ("brow", -1.8), ("cheeks", 1.8), ("cheekbones", -0.8), ("jaw_wide", -1.4), ("chin", -1.2), ("eye_deep", -1.6), ("mouth_wide", -1.)] { go(n, by * y) }
    let man = (like.masc * 2. - 1.) * (1. - 0.7 * y);
    go("masc", if man > 0. { 4.9 } else { 4.2 } * man);
    go("lips", -0.8 * man);
    go("nose_wide", 0.8 * man);
    go("heavy", 1.6 * like.heavy);
    go("lean", 1.6 * like.lean);
    // However much is asked for at once, it is still somebody.
    w.iter().map(|x| 2.6 * (x / 2.6).tanh()).collect()
}

/// How far a slider was moved by what somebody said, without what their number did: the scans have their own people for that.
fn asked(h: &HumanRecipe, n: &str) -> f32 {
    let v = h.face(n);
    if h.seed > 0 && h.kind == "human" { (v - super::words::off(n, 3, h.seed) as f32).clamp(-1.5, 1.5) } else { v }
}

/// How much of what the cage does for a slider is laid on besides: all of what no scan has, some of what is told more plainly so.
fn beside(n: &str) -> f32 {
    match n {
        "ears_point" | "eye_fold" => 1.,
        "eye_size" | "lids" | "eye_open" | "ears_out" | "ears" | "mouth_curve" | "eye_tilt" | "eye_wide" => 0.65,
        "nose_long" | "nose_wide" | "chin" => 0.8,
        "mouth_wide" | "lips" | "nostrils" | "nose_ball" | "nose_tip" => 0.5,
        "uneven" | "nose_bend" => 0.,
        _ => 0.3,
    }
}

/// Somebody's head, in its centimetres.
pub fn head(h: &HumanRecipe, like: &Like) -> Head {
    let s = scan();
    let w = weights(s, h, like);
    // What the cage would add, carried over.
    let b = base();
    let on = |l: &Like| { let x = super::bust::head(b, l); (b.nets.smooth(&b.nets.through(&x.on, 4)), x.eye) };
    let (usual, u) = { static U: OnceLock<(Vec<V3>, Eye)> = OnceLock::new(); crate::threads::once(&U, || on(&Like { face: &|_| 0., masc: 0.5, old: 0., young: 0., heavy: 0., lean: 0. })) };
    let past = years(h.age);
    // What is no person goes farther than people do: the cage's share of it is whole.
    let odd = matches!(h.kind.as_str(), "goblin" | "orc" | "ogre" | "troll");
    let tip = asked(h, "ears_point").max(0.);
    let (more, e) = on(&Like { face: &|n| if n == "ears_point" { 0. } else { asked(h, n) } * if odd { beside(n).max(0.85) } else { beside(n) }, masc: 0.5, old: 0.8 * past, young: like.young, heavy: 0.55 * like.heavy, lean: 0.45 * like.lean });
    let mut on: Vec<V3> = (0..s.base.on.len()).into_par_iter().map(|i| {
        let mut p = s.base.on[i];
        // A head far from people's in shape gives way to its neck more slowly.
        let k = match s.base.of[i] { Of::Neck(t) if h.kind != "human" => 1. - ease(t / 0.85), _ => s.own[i] };
        if k > 0. {
            let mut d = w.iter().zip(&s.ids).fold([0.; 3], |d, (w, m)| add(d, mul(m[i], *w)));
            let (v, x) = &s.carry[i];
            (0..3).for_each(|j| d = add(d, mul(sub(more[v[j] as usize], usual[v[j] as usize]), x[j])));
            p = add(p, mul(add(d, mul(s.aged[i], past)), k));
        }
        if s.base.on[i][0] == 0. { p[0] = 0. } else { p[0] = p[0].max(1e-3) }
        p
    }).collect();
    if tip > 0. || odd { soften(&s.base.on, &mut on, 10) }
    // An ear drawn out to a point, back and up, by its own height: the cage's two sides of it lie too close to be told apart.
    if tip > 0. {
        let was = on.clone();
        for i in (0..on.len()).filter(|i| s.base.over[*i][2] > 0.) {
            let q = s.base.on[i];
            let u = ((q[2] - s.ear[0]) / (s.ear[1] - s.ear[0])).clamp(0., 1.) * ease((s.base.over[i][2] - 0.25) / 0.6);
            on[i] = add(on[i], mul([0.6 * u, 2.2 * u * u - 0.55 * (q[1] - s.ear[2]) * u, 4.6 * u.powf(1.6) * (-((q[1] - s.ear[2] - 0.3) / 1.5).powi(2)).exp()], tip));
        }
        soften(&was, &mut on, 3);
    }
    let mut at = w.iter().zip(&s.eye[1..]).fold(s.eye[0], |a, (w, m)| std::array::from_fn(|k| a[k] + w * m[k]));
    (0..3).for_each(|k| at[k] += e.at[k] - u.at[k]);
    // As large as people's: they differ in the lids round it, hardly in the ball.
    let r = (s.eye[0][3] + 0.6 * (at[3] - s.eye[0][3])) * (e.size / u.size);
    let mid = [at[0], at[1], at[2]];
    seal(s, &mut on);
    let mid = up_to(s, &on, mid, r);
    let mut h = Head { on, eye: Eye { at: mid, size: r / BALL, tilt: e.tilt, open: e.open } };
    lie(s, &mut h);
    h
}

/// What was done to the ears comes to neighbours alike: a scan's ear is thin and stands close to the skull, and what is laid on it by the
/// place on another head does not always find the same side of it.
pub fn soften(was: &[V3], on: &mut [V3], times: usize) {
    let s = scan();
    let mut near: Vec<u8> = s.base.over[..on.len()].iter().map(|o| if o[2] > 0.01 { 3 } else { 0 }).collect();
    for k in [3, 2] { for i in 0..near.len() { if near[i] == k { for x in &s.beside[i] { let x = *x as usize; near[x] = near[x].max(k - 1) } } } }
    let all: Vec<usize> = (0..near.len()).filter(|i| near[*i] > 0 && !matches!(s.base.of[*i], Of::Neck(_))).collect();
    let mut by: Vec<V3> = on.iter().zip(was).map(|(p, q)| sub(*p, *q)).collect();
    for _ in 0..times {
        let next: Vec<V3> = all.iter().map(|i| { let v = &s.beside[*i]; lerp(by[*i], mul(v.iter().fold([0.; 3], |a, x| add(a, by[*x as usize])), 1. / v.len() as f32), 0.7) }).collect();
        all.iter().zip(next).for_each(|(i, d)| by[*i] = d);
    }
    all.iter().for_each(|i| on[*i] = add(was[*i], by[*i]));
}

/// How far the ball's skin is from its middle, so far round from its front, in its own radii: the clear front stands out.
pub fn round(a: f32) -> f32 { 1. + 0.050 * (1. - (a / 0.50).powi(2)).max(0.).powf(1.35) }

/// How far a point is over the lips, 0 where they meet, 1 where their red ends and 3 well past it, and whether it is over the upper one.
pub fn over_lips(i: usize) -> (f32, bool) { let s = scan(); (if s.is[i] & 1 > 0 { 0. } else { s.base.over[i][0].max(0.) }, s.upper[i]) }

/// The ball moved forward or back until the lids' edges lie on it as near as they can: they are what is seen of where it is.
fn up_to(s: &Scan, on: &[V3], mid: V3, r: f32) -> V3 {
    let edge: Vec<V3> = (0..on.len()).filter(|i| s.lid[*i] == 2 && s.is[*i] == 0).map(|i| on[i]).collect();
    let mut c = mid;
    for _ in 0..12 {
        let (mut by, mut all) = (0., 1e-6);
        for p in &edge {
            let d = sub(*p, c);
            let l = len(d);
            let u = d[1] / l;
            by += (l - r * 1.012 * round((-u).clamp(-1., 1.).acos())) * u;
            all += u * u;
        }
        c[1] += (by / all).clamp(-0.2, 0.2);
    }
    c
}

/// The lids lie on the ball: their edge on it, what turns in behind them close round it, and the skin over them carried along.
pub fn lie(s: &Scan, h: &mut Head) {
    let (mid, r) = (h.eye.at, h.eye.size * BALL);
    let least = |p: V3, k: u8, sock: bool| -> (f32, f32) {
        let d = sub(p, mid);
        let l = len(d);
        let on = r * round((-d[1] / l.max(1e-6)).clamp(-1., 1.).acos());
        // As thick as a lid is.
        let (a, b) = if sock { (0.995, 1.012) } else { match k { 0 => (1.000, 1.012), 1 => (1.004, 1.016), 2 => (1.010, 1.022), 3 => (1.030, 1.09), 4 => (1.062, 1.20), 5 => (1.078, 9.), 6 => (1.085, 9.), _ => (1.09, 9.) } };
        (on * a, on * b)
    };
    let mut by = vec![0f32; h.on.len()];
    for k in 0..=9u8 {
        for i in (0..h.on.len()).filter(|i| s.lid[*i] == k && s.is[*i] & 1 == 0) {
            let l = len(sub(h.on[i], mid));
            let (lo, hi) = least(h.on[i], k, s.is[i] & 2 > 0);
            // As far as the loop inside it went, and then as thick as it has to be.
            let from: Vec<f32> = s.beside[i].iter().filter(|v| k > 2 && s.lid[**v as usize] == k - 1).map(|v| by[*v as usize]).collect();
            let went = if from.is_empty() { 0. } else { from.iter().sum::<f32>() / from.len() as f32 } * (1. - ease((k as f32 - 4.) / 6.));
            by[i] = (l + went).clamp(lo, hi) - l;
        }
    }
    for i in 0..h.on.len() {
        let sock = s.is[i] & 2 > 0;
        let d = sub(h.on[i], mid);
        let l = len(d);
        if sock { let (lo, hi) = least(h.on[i], 0, true); h.on[i] = add(mid, mul(d, l.clamp(lo * 0.985, hi) / l)) } else if by[i] != 0. { h.on[i] = add(mid, mul(d, (l + by[i]) / l)) }
    }
}

/// The lids of one awake and at ease: the upper one lies over the top of the iris, the lower one at its foot, whoever it is. A scan
/// has them as they were for the lamps, wide on one and nearly shut on the next: a quarter of that is left. What was asked for of them
/// (`eye_open`, `lids`), and age, moves them from there.
pub fn at_ease(h: &mut Head, who: &HumanRecipe) {
    let s = scan();
    let Some(c) = &s.base.chains else { return };
    let (mid, r) = (h.eye.at, h.eye.size * BALL);
    let iris = r * IRIS.sin();
    let die = |k: i32| share(hash(k, 5, 37, who.own())) * 2. - 1.;
    let line = |l: &[u32], by: Option<&[V3]>| -> f32 {
        let mut v: Vec<[f32; 2]> = l.iter().map(|i| { let p = by.map_or(h.on[*i as usize], |b| add(h.on[*i as usize], b[*i as usize])); [p[0], p[2]] }).collect();
        v.sort_by(|a, b| a[0].total_cmp(&b[0]));
        super::cast::read(&v, mid[0]) - mid[2]
    };
    let shut = feel(h, "blink");
    let (up, low, down) = (line(&c.lid[0], None), line(&c.lid[1], None), line(&c.lid[0], Some(&shut)));
    let (open, heavy) = (asked(who, "eye_open"), asked(who, "lids"));
    let (y, o) = (who.young(), years(who.age));
    // Over the iris by a sixth of it, less on a child; a heavy lid down to the pupil.
    let want = iris * (1. - 0.31 + 0.05 * die(1) + 0.20 * y + 0.34 * open - 0.34 * heavy - 0.10 * o - 0.05 * who.masc as f32);
    let want = want + (0.25 * (up - want)).clamp(-0.05, 0.05);
    let by = ((up - want) / (up - down).max(0.2)).clamp(-0.45, 0.6);
    let foot = -iris * (1. - 0.08 + 0.04 * die(2) + 0.14 * open.max(0.) + 0.05 * o);
    let foot = foot + (0.25 * (low - foot)).clamp(-0.04, 0.04);
    let lift = (foot - low).clamp(-0.2, 0.3);
    // The line between the corners parts what goes with either.
    let (a, b) = (h.on[c.lid[0][0] as usize], h.on[c.lid[0][c.lid[0].len() - 1] as usize]);
    for i in 0..h.on.len() {
        if s.is[i] & 1 > 0 { continue }
        let p = h.on[i];
        let over = p[2] - (a[2] + (b[2] - a[2]) * ((p[0] - a[0]) / (b[0] - a[0])).clamp(0., 1.));
        let high = ease(0.5 + over / 0.24);
        let k = if s.is[i] & 2 > 0 { 0. } else { s.lid[i] as f32 };
        // The lower lid slides up over the ball, and draws a little of the cheek along.
        let under = (1. - high) * (1. - ease((k - 4.) / 12.)) * ease(1.5 * (1. - (p[0] - mid[0]).abs() / 1.75));
        h.on[i] = add(add(p, mul(shut[i], by * high)), [0., 0., lift * under]);
    }
}

/// The lips of one at rest just touch.
fn seal(s: &Scan, on: &mut [V3]) {
    let at = |up: bool, k: std::ops::RangeInclusive<u8>, high: bool| {
        // How low the upper lip comes, or how high the lower one, over places across.
        let mut z = [if high { f32::MIN } else { f32::MAX }; 24];
        for i in (0..on.len()).filter(|i| s.is[*i] == 0 && s.upper[*i] == up && k.contains(&s.lip[*i])) {
            let c = (on[i][0] / 0.15) as usize;
            for c in c.saturating_sub(1)..=c + 1 { if let Some(z) = z.get_mut(c) { *z = if high { z.max(on[i][2]) } else { z.min(on[i][2]) } } }
        }
        z
    };
    let (up, low) = (at(true, 5..=9, false), at(false, 4..=8, true));
    let gap: Vec<f32> = up.iter().zip(&low).map(|(a, b)| if a.abs() < 1e3 && b.abs() < 1e3 { (a - b).clamp(-0.5, 0.5) } else { 0. }).collect();
    let gap: Vec<f32> = (0..gap.len()).map(|i| { let g = |k: usize| gap[k.min(gap.len() - 1)]; 0.25 * g(i.saturating_sub(1)) + 0.5 * g(i) + 0.25 * g(i + 1) }).collect();
    for i in 0..on.len() {
        let k = s.lip[i] as f32;
        if s.lip[i] > 20 || s.is[i] & 2 > 0 { continue }
        let x = on[i][0] / 0.15 - 0.5;
        let c = (x.max(0.) as usize).min(gap.len() - 2);
        let g = gap[c] + (gap[c + 1] - gap[c]) * (x - c as f32).clamp(0., 1.);
        let w = ease(k / 3.) * (1. - ease((k - 9.) / 8.));
        on[i][2] -= 0.5 * (g + 0.02) * w * if s.upper[i] { 1. } else { -1. };
    }
}

/// How each point goes in one of the ready shapes, whole on the left side.
pub fn feel(h: &Head, name: &str) -> Vec<V3> {
    let s = scan();
    let Some((_, d)) = s.shapes.iter().find(|x| x.0 == name) else { return vec![[0.; 3]; h.on.len()] };
    // Two of them are faint in the model.
    let by = match name { "brow_down" => 1.6, "squint" => 1.4, _ => 1. };
    let mut d: Vec<V3> = d.iter().zip(&s.own).zip(&h.on).map(|((d, k), p)| { let d = mul(*d, *k * by); if p[0] == 0. { [0., d[1], d[2]] } else { d } }).collect();
    // An open mouth shows the edges of its upper teeth: the lip over them is drawn up a little.
    if name == "jaw_open" {
        let front = (0..h.on.len()).filter(|i| s.is[*i] == 0 && s.lip[*i] < 9).map(|i| h.on[i][1]).fold(f32::MAX, f32::min);
        for i in (0..h.on.len()).filter(|i| s.upper[*i]) {
            let p = h.on[i];
            let near = if s.is[i] & 1 > 0 { 1. - ease((p[1] - front - 0.5) / 1.2) } else { 1. - ease((s.lip[i] as f32 - 5.) / 12.) };
            d[i] = add(d[i], mul([0., -0.03, 0.26], near * (1. - (p[0] / 2.4).powi(2)).max(0.)));
        }
    }
    if name == "blink" || name == "squint" { shut(s, h, &mut d, name == "blink") }
    d
}

/// Closing lids slide over this one's ball, and meet: an upper one goes as far as it has to for whom it is.
fn shut(s: &Scan, h: &Head, by: &mut [V3], whole: bool) {
    let (mid, r) = (h.eye.at, h.eye.size * BALL);
    let Some(c) = &s.base.chains else { return };
    let turn = |p: V3| { let d = sub(p, mid); d[2].atan2(-d[1]) };
    let line = |l: &[u32], by: &[V3]| { let mut v: Vec<[f32; 2]> = l.iter().map(|i| { let p = add(h.on[*i as usize], by[*i as usize]); [p[0], turn(p)] }).collect(); v.sort_by(|a, b| a[0].total_cmp(&b[0])); v };
    let rest = vec![[0.; 3]; by.len()];
    let (up0, low0, up1, low1) = (line(&c.lid[0], &rest), line(&c.lid[1], &rest), line(&c.lid[0], by), line(&c.lid[1], by));
    let read = super::cast::read;
    for i in (0..by.len()).filter(|i| (s.lid[*i] < 22 || s.is[*i] & 2 > 0) && s.is[*i] & 1 == 0) {
        let p = h.on[i];
        let mut d = by[i];
        let x = p[0];
        // The socket goes with the lid's innermost loop.
        let far = if s.is[i] & 2 > 0 { 0. } else { s.lid[i] as f32 };
        if whole && turn(p) > (read(&up0, x) + read(&low0, x)) / 2. {
            let (went, has) = (read(&up0, x) - read(&up1, x), read(&up0, x) - read(&low1, x) + 0.012);
            if went > 0.05 { let k = (has / went).clamp(0.4, 1.8); d = mul(d, 1. + (k - 1.) * (1. - ease((far - 8.) / 12.))) }
        }
        // At the end of its way, and half way too, it is over the ball: its lining close on it, its outer skin a lid's thickness farther out.
        let level = |q: V3| r * round((-q[1] / len(q).max(1e-6)).clamp(-1., 1.).acos()) * [1.004, 1.010, 1.018, 1.036, 1.066, 1.086][(far as usize).min(5)];
        let to = sub(add(p, d), mid);
        let half = sub(add(p, mul(d, 0.5)), mid);
        let off = len(to).max(1e-6);
        let near = 1. - ease((far - 5.) / 8.);
        let by_ball = if far <= 2. { level(to) - off + 1.25 * (level(half) - len(half)).max(0.) * 0.3 } else { ((level(half) - len(half)).max(0.) * 1.25).max(level(to) - off).max(0.) * near };
        if len(d) > 1e-4 { d = add(d, mul(to, by_ball / off)) }
        by[i] = d;
    }
}

/// The teeth, upper and lower, the gums over the upper ones, and the tongue with the gum it lies in: the left halves, of about so many triangles each.
pub fn mouth(h: &HumanRecipe, like: &Like, put: &dyn Fn(V3) -> V3, many: [usize; 4]) -> [Skin; 4] {
    let s = scan();
    let w = weights(s, h, like);
    let of = |name: &str, many: usize| {
        let Some(x) = s.extra.iter().find(|x| x.name == name) else { return Skin::default() };
        // As the lips before them go, so do the teeth.
        let at: Vec<V3> = (0..x.at.len()).map(|i| w.iter().zip(&x.ids).fold(x.at[i], |p, (w, d)| add(p, mul(d[i], *w)))).collect();
        // Lips and chin press on nothing when they are drawn in.
        let back = if x.name == "gum" || x.name == "tongue" { 0.30 } else { 0.08 };
        let tris: Vec<[u32; 3]> = x.faces.iter().flat_map(|f| (2..f.len()).map(|k| [f[0], f[k - 1], f[k]])).collect();
        let index = tris.concat();
        let up: Vec<f32> = super::cage::normals(&at, &tris).concat();
        let kept = meshopt::simplify_with_attributes_and_locks_decoder(&index, &at, &up, &[0.12; 3], 12, &vec![false; at.len()], (many * 3).min(index.len()), f32::MAX, meshopt::SimplifyOptions::ErrorAbsolute, None);
        let mut skin = Skin { at: at.iter().map(|p| put([p[0].max(0.) * 0.98, p[1] + back, p[2]])).collect(), tris: kept.as_chunks::<3>().0.to_vec() };
        skin.compact();
        skin
    };
    [of("upper", many[0]), of("lower", many[1]), of("gum", many[2]), of("tongue", many[3])]
}

/// A place of the usual head of the cage, found on the scans: the points it lies between and their shares.
pub fn find(q: V3) -> ([u32; 3], [f32; 3]) {
    static ON: OnceLock<(Bvh, Vec<[u32; 3]>)> = OnceLock::new();
    let b = &scan().base;
    let (tree, tris) = crate::threads::once(&ON, || {
        let bag = |f: u32| b.nets.0[0].faces[f as usize].iter().any(|v| matches!(b.of[*v as usize], Of::Bag(..) | Of::Lid(0, _)));
        let tris: Vec<[u32; 3]> = b.nets.tris(&b.still, &|_| 1).into_iter().filter(|(_, f)| !bag(*f)).map(|t| t.0).collect();
        (Bvh::new(tris.iter().map(|t| t.map(|v| b.still[v as usize])).collect()), tris)
    });
    let Some((_, p, t)) = tree.nearest(q, 50.) else { return ([0; 3], [1., 0., 0.]) };
    let v = tris[t as usize];
    (v, super::cast::shares(p, v.map(|v| b.still[v as usize])))
}

/// Where that is on somebody's head, its finest points given.
pub fn there(on: &[V3], q: V3) -> V3 {
    let (v, w) = find(q);
    (0..3).fold([0.; 3], |s, k| add(s, mul(on[v[k] as usize], w[k])))
}
