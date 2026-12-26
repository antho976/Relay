//! The body below the head as MakeHuman's artists made it (`assets/body`, CC0): one skin for each sex, three ages, three
//! builds and three weights, mixed as a recipe says, laid on our bones limb by limb, and known by how far off it is, as the
//! rest of the field is.

use super::body::Bones;
use super::build::HumanRecipe;
use super::stand::Stand;
use super::hand;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::sync::OnceLock;

/// How often what holds a point is evened out with what holds those beside it.
const ROUNDS: usize = 5;

static FILE: &[u8] = include_bytes!("../../../assets/body/body.bin");

/// Places in the file's list of parts.
mod part {
    pub const TRUNK: u8 = 0;
    pub const NECK: u8 = 1;
    pub const HEAD: u8 = 2;
    pub const CLAVICLE: u8 = 3;
    pub const UPPER: u8 = 4;
    pub const LOWER: u8 = 5;
    pub const HAND: u8 = 6;
    /// The four of the palm, then five fingers of three.
    pub const PALM: u8 = 7;
    pub const FINGER: u8 = 11;
    pub const THIGH: u8 = 26;
    pub const CALF: u8 = 27;
    pub const FOOT: u8 = 28;
}

/// And in that of its joints.
mod joint {
    pub const NECK: usize = 0;
    pub const HEAD: usize = 1;
    pub const SHOULDER: usize = 2;
    pub const ELBOW: usize = 3;
    pub const WRIST: usize = 4;
    pub const HIP: usize = 5;
    pub const KNEE: usize = 6;
    pub const ANKLE: usize = 7;
    /// Five of four: thumb first, its three joints and its end.
    pub const FINGER: usize = 8;
    /// The big toe's three, then four toes of four.
    pub const TOE: usize = 28;
}

struct Base {
    faces: Vec<[u32; 4]>,
    /// Which parts hold each, and how much.
    by: Vec<Vec<(u8, f32)>>,
    /// The same as its makers had it.
    own: Vec<Vec<(u8, f32)>>,
    /// Points, then joints.
    at: Vec<V3>,
    points: usize,
    off: Vec<i16>,
    shapes: usize,
    step: f32,
}

fn base() -> &'static Base {
    static B: OnceLock<Base> = OnceLock::new();
    B.get_or_init(|| {
        let u = |i: usize| u32::from_le_bytes([FILE[i], FILE[i + 1], FILE[i + 2], FILE[i + 3]]);
        let [n, nf, nj, _, ns] = std::array::from_fn(|k| u(4 + 4 * k) as usize);
        let step = f32::from_bits(u(24));
        let mut i = 28;
        let faces: Vec<[u32; 4]> = (0..nf).map(|f| std::array::from_fn(|k| { let j = i + (f * 4 + k) * 2; u16::from_le_bytes([FILE[j], FILE[j + 1]]) as u32 })).collect();
        i += nf * 8;
        let mut by: Vec<Vec<(u8, f32)>> = (0..n).map(|v| (0..4).map(|k| (FILE[i + v * 4 + k], FILE[i + n * 4 + v * 4 + k] as f32 / 255.)).filter(|x| x.1 > 0.).collect()).collect();
        let own = by.clone();
        // They are laid on limbs that lie otherwise than their own: over a longer way than a bent joint wants, or a web folds.
        let mut near: Vec<Vec<u32>> = vec![Vec::new(); n];
        for f in &faces { for k in 0..4 { let (a, b) = (f[k], f[(k + 1) % 4]); near[a as usize].push(b); near[b as usize].push(a) } }
        near.iter_mut().for_each(|x| { x.sort_unstable(); x.dedup() });
        for _ in 0..ROUNDS {
            by = (0..n).map(|v| {
                let mut w: Vec<(u8, f32)> = by[v].iter().map(|(b, w)| (*b, w * 0.5)).collect();
                for x in &near[v] { for (b, y) in &by[*x as usize] { let y = y * 0.5 / near[v].len() as f32; match w.iter_mut().find(|x| x.0 == *b) { Some(x) => x.1 += y, None => w.push((*b, y)) } } }
                w
            }).collect();
        }
        i += n * 8;
        let at = (0..n + nj).map(|v| std::array::from_fn(|k| f32::from_bits(u(i + (v * 3 + k) * 4)))).collect();
        i += (n + nj) * 12;
        let off = FILE[i..].as_chunks::<2>().0.iter().map(|b| i16::from_le_bytes([b[0], b[1]])).collect();
        Base { faces, by, own, at, points: n, off, shapes: ns, step }
    })
}

/// How much of each of its shapes a recipe asks for.
fn shares(h: &HumanRecipe) -> Vec<(usize, f32)> {
    let between = |x: f32| -> [f32; 3] { let x = x * 2. - 1.; if x < 0. { [-x, 1. + x, 0.] } else { [0., 1. - x, x] } };
    let masc = h.masc.clamp(0., 1.) as f32;
    let young = ((20. - h.age as f32) / 9.).clamp(0., 1.);
    let old = ((h.age as f32 - 32.) / 50.).clamp(0., 1.);
    // Its least of each together is a famine's, not a slim person's.
    // A half of it is one who uses his body, which is past the file's middle, and the most is past the file's strongest: it was made of
    // everybody. The file's heaviest is stout; ours is half as far again. A child has neither.
    let (m, w) = (h.muscle as f32, h.weight.min(1.) as f32);
    let fat = (2. * w - 1.).max(0.);
    // Under fat less of the usual muscle is seen, and all of a strong one's.
    let strong = if m < 0.5 { 0.12 + (1.20 + 0.10 * masc) * m } else { 0.72 + 0.05 * masc + (0.9 - 0.45 * young) * (m - 0.5) } - 0.22 * fat * (1. - m);
    let heavy = if w < 0.5 { 0.14 + 0.72 * w } else { 0.5 + (1.75 - 0.6 * young) * (w - 0.5) };
    let (muscle, weight) = (between(strong.clamp(0., 1.)), between(heavy.clamp(0., 1.)));
    // What goes past the file's ends goes on by each alone: the two together, twice as far, are no body.
    let more = [2. * (strong - 1.).max(0.), 2. * (heavy - 1.).max(0.)];
    let mut out = Vec::new();
    for (s, a) in [1. - masc, masc].into_iter().enumerate() {
        for (g, b) in [young, (1. - young) * (1. - old), old * (1. - young)].into_iter().enumerate() {
            for (m, c) in muscle.into_iter().enumerate() {
                for (w, d) in weight.into_iter().enumerate() {
                    let past = match (m, w) { (2, 1) => more[0], (1, 2) => more[1], (1, 1) => -more[0] - more[1], _ => 0. };
                    let much = a * b * (c * d + past);
                    if much.abs() > 1e-4 { out.push((((s * 3 + g) * 3 + m) * 3 + w, much)) }
                }
            }
        }
    }
    // What a heavy one carries in front: a man most of it, a woman more on her hips, and either the more with years.
    if fat > 0. { out.push((54, fat.powf(1.4) * (0.46 + 0.44 * masc) * (1. - 0.6 * young) * (1. + 0.3 * old) * (1. - 0.4 * h.muscle as f32))) }
    out
}

/// A limb's own directions: along it, and which of its sides is which.
#[derive(Clone, Copy)]
struct Way {
    a: V3,
    axes: [V3; 3],
    long: f32,
}

fn way(a: V3, b: V3, roll: V3) -> Way {
    let d = sub(b, a);
    let x = unit(d);
    let z = unit(sub(roll, mul(x, dot(roll, x))));
    Way { a, axes: [x, cross(z, x), z], long: len(d) }
}

/// A limb of the file's laid on one of ours: as long as ours, `wide` times as thick.
#[derive(Clone, Copy)]
struct Laid {
    from: Way,
    to: Way,
    wide: f32,
}

impl Laid {
    fn on(&self, p: V3) -> V3 {
        let d = sub(p, self.from.a);
        let q = self.from.axes.map(|x| dot(d, x));
        let q = [q[0] * self.to.long / self.from.long, q[1] * self.wide, q[2] * self.wide];
        (0..3).fold(self.to.a, |s, k| add(s, mul(self.to.axes[k], q[k])))
    }
}

/// The skin laid on our bones: the left half, coarse, and where the file's joints came to lie.
pub struct Mould {
    pub at: Vec<V3>,
    pub faces: Vec<[u32; 4]>,
    /// Which are of the hand or the foot, and made finer.
    pub fine: Vec<bool>,
    /// How much of each point is each finger's, and the whole arm's.
    pub fingers: Vec<[f32; 6]>,
    /// Each toe's joints and end, the big one first.
    pub toes: [[V3; 4]; 5],
}

/// A line through some places: `at` in order.
fn through(x: f32, at: &[(f32, f32)]) -> f32 {
    let i = at.windows(2).position(|w| x < w[1].0).unwrap_or(at.len() - 2);
    let (a, b) = (at[i], at[i + 1]);
    a.1 + (b.1 - a.1) * (x - a.0) / (b.0 - a.0)
}

pub fn mould(h: &HumanRecipe, b: &Bones) -> Mould {
    let base = base();
    let all = base.at.len();
    let shares = shares(h);
    debug_assert!(base.off.len() == all * 3 * base.shapes);
    let at: Vec<V3> = (0..all).into_par_iter().map(|v| std::array::from_fn(|k| base.at[v][k] + shares.iter().map(|(s, w)| base.off[(s * all + v) * 3 + k] as f32 * w).sum::<f32>() * base.step)).collect();
    let (skin, j) = at.split_at(base.points);
    // ---- how large it is, and how large ours is
    let s = super::body::scale(b);
    let floor = skin.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
    let g = s / ((j[joint::SHOULDER][2] - floor) / 1.41);
    let o = |n: &str| b.at(n);
    let (arm, elbow, wrist, thigh, knee, ankle, ball) = (o("upperarm_l"), o("lowerarm_l"), o("hand_l"), o("thigh_l"), o("calf_l"), o("foot_l"), o("ball_l"));
    // ---- the trunk: by height from the hips to the shoulders to the head, as wide as its bones
    let (hip, shoulder, neck) = (j[joint::HIP], j[joint::SHOULDER], j[joint::NECK]);
    let top = lerp(neck, j[joint::HEAD], 0.16);
    let head = o("head");
    let tall = [(hip[2], thigh[2]), (shoulder[2], arm[2]), (top[2], head[2])];
    let across = [(hip[2] - 0.10, thigh[0] / hip[0]), (hip[2] + 0.04, thigh[0] / hip[0]), (shoulder[2] - 0.12, arm[0] / shoulder[0]), (shoulder[2], arm[0] / shoulder[0]), (neck[2] - 0.02, g), (neck[2] + 1., g)];
    let deep = [(hip[2], thigh[1] - hip[1]), (shoulder[2] - 0.12, 0.5 * (arm[1] - shoulder[1])), (top[2], head[1] - top[1])];
    let trunk = |p: V3| -> V3 { [p[0] * (0.35 * g + 0.65 * through(p[2], &across)), p[1] * g + through(p[2], &deep), through(p[2], &tall)] };
    let shift = sub(arm, trunk(shoulder));
    // ---- limbs
    let fwd = [0., -1., 0.];
    let f = hand::Frame::new(b);
    let finger = |i: usize, n: usize| j[joint::FINGER + i * 4 + n];
    let mids = [finger(2, 0), finger(2, 1), finger(2, 2), finger(2, 3)];
    let middle = mids.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
    // Our wrist is where the hand begins, theirs a little up the arm: as far from the knuckle as a palm is beside a finger.
    let own_wrist = { let d = sub(j[joint::WRIST], mids[0]); add(mids[0], mul(unit(d), middle * 0.0855 / 0.0973)) };
    let kh = f.k * 0.0973 / middle;
    let side = sub(finger(4, 0), finger(1, 0));
    let own_long = unit(sub(mids[0], own_wrist));
    let own_up = unit(cross(own_long, side));
    let limb = |a: V3, c: V3, r: V3, x: V3, y: V3, q: V3, wide: f32| Laid { from: way(a, c, r), to: way(x, y, q), wide };
    let mut to: [Option<Laid>; 34] = [None; 34];
    to[part::UPPER as usize] = Some(limb(shoulder, j[joint::ELBOW], own_up, arm, elbow, f.up, g));
    to[part::LOWER as usize] = Some(limb(j[joint::ELBOW], own_wrist, own_up, elbow, wrist, f.up, 0.5 * (g + kh)));
    let d = hand::digits(h, b);
    to[part::HAND as usize] = Some(limb(own_wrist, mids[0], own_up, wrist, d[2].at[0], f.up, kh));
    for i in 1..5 { to[part::PALM as usize + i - 1] = Some(limb(own_wrist, finger(i, 0), own_up, wrist, d[i].at[0], f.up, kh)) }
    // How a thumb is turned: its nail faces this way in the hand of the file, as the hand's own directions have it.
    let own_side = unit(sub(side, mul(own_long, dot(side, own_long))));
    let nail = add(mul(own_side, THUMB[0]), mul(own_up, THUMB[1]));
    for (i, d) in d.iter().enumerate() {
        for n in 0..3 {
            let up = if i == 0 { nail } else { own_up };
            to[part::FINGER as usize + i * 3 + n] = Some(limb(finger(i, n), finger(i, n + 1), up, d.at[n], d.at[n + 1], d.nail, kh));
        }
    }
    let girth = g * (h.hips as f32).sqrt();
    to[part::THIGH as usize] = Some(limb(hip, j[joint::KNEE], fwd, thigh, knee, fwd, girth));
    to[part::CALF as usize] = Some(limb(j[joint::KNEE], j[joint::ANKLE], fwd, knee, ankle, fwd, girth));
    // ---- the foot stands on the floor, straight ahead: its ball on our ball's bone, the rest as it is
    let kf = super::foot::size(h, b, s) * 0.265 / length(skin, base);
    let (own_ankle, own_ball) = (j[joint::ANKLE], j[joint::TOE + 3]);
    let reach = (ankle[1] - ball[1]) + 0.004 * s;
    let foot = |p: V3| -> V3 {
        let y = own_ankle[1] - p[1];
        let whole = own_ankle[1] - own_ball[1];
        let y = if y < 0. { y * kf } else if y < whole { y * reach / whole } else { reach + (y - whole) * kf };
        [ankle[0] + (p[0] - own_ankle[0]) * kf * 0.975, ankle[1] - y, (p[2] - floor) * kf]
    };
    // ---- what is left of its head is the neck gone on up inside ours: no wider than it is half way, and soon at its end
    let axis = |z: f32| { let (a, c) = (neck, j[joint::HEAD]); a[1] + (c[1] - a[1]) * ((z - a[2]) / (c[2] - a[2])).clamp(0., 1.) };
    let (low, high) = (lerp(neck, j[joint::HEAD], 0.25)[2], lerp(neck, j[joint::HEAD], 0.75)[2]);
    // How far its skin is from its middle there, on each side of it: a neck is no pipe, and one drawn as wide before as it is at its
    // sides stands out in a collar under the chin.
    let round: Vec<(f32, f32)> = (0..skin.len()).filter(|v| (low..high).contains(&skin[*v][2]) && base.own[*v].iter().any(|x| x.0 == part::NECK && x.1 > 0.5)).map(|v| { let p = skin[v]; let y = p[1] - axis(p[2]); (p[0].atan2(-y), p[0].hypot(y)) }).collect();
    let wide = |a: f32| { let (r, w) = round.iter().fold((0f32, 1e-9f32), |(r, w), (b, x)| { let k = (-((a - b) / 0.22).powi(2)).exp(); (r + k * x, w + k) }); (r / w).max(0.02) };
    // As far as it goes, and beyond the first bound ever less.
    let least = |x: f32, from: f32, more: f32| if x < from { x } else { from + more * (1. - (-(x - from) / more).exp()) };
    let column = |p: V3| -> V3 {
        let y = axis(p[2]);
        let r = p[0].hypot(p[1] - y).max(1e-6);
        let wide = wide(p[0].atan2(y - p[1]));
        let k = least(r, wide, 0.07 * wide) / r;
        trunk([p[0] * k, y + (p[1] - y) * k, least(p[2], top[2], 0.07)])
    };
    let mut laid: Vec<V3> = (0..skin.len()).into_par_iter().map(|v| {
        let p = skin[v];
        let mut q = base.by[v].iter().filter(|x| x.1 > 0.).fold([0.; 3], |sum, (k, w)| {
            let x = match *k {
                part::TRUNK | part::NECK => trunk(p),
                part::CLAVICLE => add(trunk(p), mul(shift, (p[0] / shoulder[0]).clamp(0., 1.))),
                part::HEAD => column(p),
                part::FOOT.. => foot(p),
                k => to[k as usize].map_or(p, |l| l.on(p)),
            };
            add(sum, mul(x, *w))
        });
        if base.at[v][0] == 0. { q[0] = 0. }
        q
    }).collect();
    // ---- the neck runs up into the head there is, whose own is no wider than its jaw and goes back under its chin: from its root on
    // it is drawn in to that little by little, not in a step where the two meet
    {
        let (at, cm) = super::cast::place(h, b);
        let (root, end) = (b.at("neck_01")[2] - 0.008 * s, lerp(b.at("neck_01"), head, 0.84)[2]);
        let of: Vec<usize> = (0..skin.len()).filter(|v| laid[*v][2] > root && base.own[*v].iter().filter(|x| x.0 <= part::CLAVICLE).map(|x| x.1).sum::<f32>() > 0.5).collect();
        let (wide, fore) = of.iter().map(|v| laid[*v]).filter(|p| (p[2] - end).abs() < 0.016 * s).fold((1e-3f32, 1e-3f32), |(x, y), p| (x.max(p[0]), y.max(at[1] - p[1])));
        let (x, y) = ((5.75 * cm / wide).clamp(0.7, 1.), (5.0 * cm / fore).clamp(0.66, 1.));
        let mut soft: Vec<(usize, f32)> = Vec::new();
        for v in of {
            let p = &mut laid[v];
            let t = super::bust::ease((p[2] - root) / (end - root));
            p[0] *= 1. + (x - 1.) * t;
            if p[1] < at[1] { p[1] = at[1] + (p[1] - at[1]) * (1. + (y - 1.) * t) }
            soft.push((v, 0.65 * super::bust::ease((t - 0.25) / 0.45)));
        }
        // What was the underside of its own jaw lies there in folds: the more of that, the more it is evened out.
        soft.retain(|x| x.1 > 0.);
        let mut beside: std::collections::HashMap<usize, Vec<usize>> = soft.iter().map(|x| (x.0, Vec::new())).collect();
        for f in &base.faces { for k in 0..4 { let (a, b) = (f[k] as usize, f[(k + 1) % 4] as usize); if let Some(n) = beside.get_mut(&a) { n.push(b) }
            if let Some(n) = beside.get_mut(&b) { n.push(a) } } }
        for _ in 0..10 {
            let to: Vec<V3> = soft.iter().map(|(v, much)| { let n = &beside[v]; let m = mul(n.iter().fold([0.; 3], |s, o| add(s, laid[*o])), 1. / n.len().max(1) as f32); let q = lerp(laid[*v], if n.is_empty() { laid[*v] } else { m }, *much); [if base.at[*v][0] == 0. { 0. } else { q[0] }, q[1], q[2]] }).collect();
            soft.iter().zip(to).for_each(|((v, _), q)| laid[*v] = q);
        }
    }
    // ---- two fingers side by side leave air between them, or the skin made from them has them as one
    let whose = |v: usize| (1..5).find(|i| base.own[v].iter().filter(|(k, _)| (part::FINGER + 3 * *i as u8..part::FINGER + 3 * *i as u8 + 3).contains(k)).map(|x| x.1).sum::<f32>() > 0.8);
    let of: Vec<(usize, usize)> = (0..skin.len()).filter_map(|v| Some((v, whose(v)?))).collect();
    for _ in 0..3 {
        let by: Vec<V3> = of.par_iter().map(|(v, i)| {
            let p = laid[*v];
            let near = |i: usize| (0..3).map(|n| { let (a, c) = (d[i].at[n], d[i].at[n + 1]); let e = sub(c, a); add(a, mul(e, (dot(sub(p, a), e) / dot(e, e)).clamp(0., 1.))) }).min_by(|a, c| len(sub(p, *a)).total_cmp(&len(sub(p, *c)))).unwrap_or(p);
            of.iter().filter(|(_, o)| o.abs_diff(*i) == 1).map(|(w, _)| len(sub(p, laid[*w]))).min_by(f32::total_cmp).map_or([0.; 3], |far| {
                let short = (0.0052 * f.k - far).max(0.) * 0.5;
                let own = sub(near(*i), p);
                mul(own, (short / len(own).max(1e-6)).min(0.12))
            })
        }).collect();
        of.iter().zip(by).for_each(|((v, _), by)| laid[*v] = add(laid[*v], by));
    }
    let of_toe = |i: usize, n: usize| foot(j[joint::TOE + if i == 0 { n } else { 3 + (i - 1) * 4 + n }]);
    // The big one has a joint fewer: half way along its first bone stands for it.
    let toe = |i: usize, n: usize| if i > 0 { of_toe(i, n) } else { [of_toe(0, 0), lerp(of_toe(0, 0), of_toe(0, 1), 0.5), of_toe(0, 1), of_toe(0, 2)][n] };
    let fine = base.by.iter().map(|w| w.iter().filter(|x| (part::HAND..part::THIGH).contains(&x.0) || x.0 >= part::FOOT).map(|x| x.1).sum::<f32>() > 0.3).collect();
    let fingers = base.own.iter().map(|w| { let mut out = [0f32; 6]; for (k, w) in w { if (part::UPPER..part::THIGH).contains(k) { out[5] += w }
        if (part::FINGER..part::THIGH).contains(k) { out[((k - part::FINGER) / 3) as usize] += w } } out }).collect();
    Mould { at: laid, faces: base.faces.clone(), fine, fingers, toes: std::array::from_fn(|i| std::array::from_fn(|n| toe(i, n))) }
}

/// Which way its thumb's nail faces: across to the little finger, out of the hand's back.
const THUMB: [f32; 2] = [-0.985, -0.17];

/// From its heel to the end of its longest toe.
fn length(skin: &[V3], base: &Base) -> f32 {
    let (a, b) = (0..skin.len()).filter(|v| base.by[*v].iter().filter(|x| x.0 >= part::FOOT).map(|x| x.1).sum::<f32>() > 0.5).fold((f32::MAX, f32::MIN), |(a, b), v| (a.min(skin[v][1]), b.max(skin[v][1])));
    b - a
}

impl Mould {
    /// Each face made four, and rounder (Catmull and Clark's way); the edge down the middle stays in the middle.
    pub fn rounder(self) -> Mould {
        let n = self.at.len();
        let mid = |f: &[u32; 4]| mul(f.iter().fold([0.; 3], |s, v| add(s, self.at[*v as usize])), 0.25);
        let faces: Vec<V3> = self.faces.iter().map(mid).collect();
        let mut edges: Vec<(u32, u32, u32, u32)> = self.faces.iter().enumerate().flat_map(|(i, f)| (0..4).map(move |k| { let (a, b) = (f[k], f[(k + 1) % 4]); (a.min(b), a.max(b), i as u32, k as u32) })).collect();
        edges.sort_unstable();
        let mut of = vec![[0u32; 4]; self.faces.len()];
        let mut at = self.at.clone();
        let (mut sum, mut count, mut rim) = (vec![[0f32; 3]; n], vec![0f32; n], vec![[u32::MAX; 2]; n]);
        let mut fine = self.fine.clone();
        let mut fingers = self.fingers.clone();
        let mean = |v: &[u32]| -> [f32; 6] { std::array::from_fn(|k| v.iter().map(|v| self.fingers[*v as usize][k]).sum::<f32>() / v.len() as f32) };
        for e in edges.chunk_by(|a, b| (a.0, a.1) == (b.0, b.1)) {
            let (a, b) = (e[0].0 as usize, e[0].1 as usize);
            let m = mul(add(self.at[a], self.at[b]), 0.5);
            e.iter().for_each(|x| of[x.2 as usize][x.3 as usize] = at.len() as u32);
            at.push(if e.len() == 2 { mul(add(mul(m, 2.), add(faces[e[0].2 as usize], faces[e[1].2 as usize])), 0.25) } else { m });
            fine.push(self.fine[a] || self.fine[b]);
            fingers.push(mean(&[e[0].0, e[0].1]));
            for (a, b) in [(a, b), (b, a)] {
                sum[a] = add(sum[a], m);
                count[a] += 1.;
                if e.len() == 1 { let r = &mut rim[a]; if r[0] == u32::MAX { r[0] = b as u32 } else { r[1] = b as u32 } }
            }
        }
        let mut round = vec![([0f32; 3], 0f32); n];
        for (f, m) in self.faces.iter().zip(&faces) { for v in f { let r = &mut round[*v as usize]; *r = (add(r.0, *m), r.1 + 1.) } }
        for v in 0..n {
            let p = self.at[v];
            at[v] = if rim[v][1] != u32::MAX { add(mul(p, 0.75), mul(add(self.at[rim[v][0] as usize], self.at[rim[v][1] as usize]), 0.125)) } else if round[v].1 < 3. { p } else {
                let k = round[v].1;
                mul(add(mul(round[v].0, 1. / k), add(mul(sum[v], 2. / count[v]), mul(p, k - 3.))), 1. / k)
            };
        }
        let first = at.len() as u32;
        let quads = self.faces.iter().enumerate().flat_map(|(i, f)| { let e = of[i]; let m = first + i as u32; let f = *f; (0..4).map(move |k| [f[k], e[k], m, e[(k + 3) % 4]]) }).collect();
        fine.extend(self.faces.iter().map(|f| f.iter().any(|v| self.fine[*v as usize])));
        fingers.extend(self.faces.iter().map(|f| mean(f)));
        at.extend(faces);
        Mould { at, faces: quads, fine, fingers, toes: self.toes }
    }

    pub fn tris(&self) -> Vec<[u32; 3]> {
        self.faces.iter().flat_map(|f| [[f[0], f[1], f[2]], [f[0], f[2], f[3]]]).collect()
    }
}

/// The body as a shape of the field.
pub fn stand(h: &HumanRecipe, b: &Bones) -> std::sync::Arc<Stand> {
    let m = mould(h, b).rounder().rounder();
    let tris = m.tris();
    std::sync::Arc::new(Stand::new(&m.at, &tris, &m.fine, 0.024 * super::body::scale(b), if h.tris > super::ROUND { super::stand::CLOSER } else { super::stand::STEPS }).with(&m.at, &tris, &m.fingers))
}
