//! A fish: one closed skin with a mouth that opens and a lid over its gills, fins as webs between
//! rays, and scales that its paint lays in rows from what each point is told. In lengths of its
//! own, snout to tail, its lowest at z = 0.

use super::flesh::*;
use super::{BoneAt, LifeRecipe};
use crate::rig::grow::Form;
use crate::rig::human::field::{Node, Path, Piece, Shape, What};
use crate::rig::human::skin::Skin;
use crate::rig::human::Human;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::f32::consts::PI;

/// What the numbers of a point are.
pub mod told {
    /// From the snout to the tail, or a fin's root to its edge; from the back down to the belly, or along a fin.
    pub const ALONG: usize = 0;
    pub const ROUND: usize = 1;
    pub const OVER: usize = 2;
    /// How many rows of scales lie before it, of [`super::ROWS`].
    pub const ROW: usize = 3;
    /// 1 where scales are, 0 on the head and in the mouth.
    pub const SCALED: usize = 4;
    pub const KIND: usize = 5;
}

pub mod kind {
    pub const SKIN: f32 = 0.;
    pub const MOUTH: f32 = 1.;
    pub const FIN: f32 = 2.;
    pub const TAIL: f32 = 3.;
    pub const LIP: f32 = 4.;
}

/// Rows of scales from the gills to the tail, and how many there are from back to belly.
pub const ROWS: f32 = 34.;
pub const ROUND: f32 = 13.;

pub struct Plan { feelers: f32, bulk: f32, head: f32, fins: f32, tail: f32, mid: f32 }

const EYE: V3 = [0.0440, -0.382, 0.020];

impl Plan {
    pub fn new(r: &LifeRecipe) -> Plan {
        let bulk = r.get("bulk");
        Plan { feelers: r.get("feelers"), bulk, head: r.get("head"), fins: r.get("fins"), tail: r.get("tail"), mid: (0.085 + 0.118 * bulk + 0.085 * (r.get("fins") - 1.).max(0.)).max(0.045 + 0.157 * r.get("tail")) }
    }

    /// Along the middle: where, half as wide, how far to the back and to the belly.
    fn line(&self) -> Vec<Node> {
        let n = |y: f32, z: f32, w: f32, o: f32, u: f32| {
            let b = 1. + (self.bulk - 1.) * ease((y + 0.42) / 0.12) * ease((0.32 - y) / 0.2);
            Node { at: [0., y, self.mid + z], r: [w * b, w * b, o * b, u * b], square: 2.12 }
        };
        vec![n(-0.468, -0.022, 0.0180, 0.018, 0.015), n(-0.436, -0.014, 0.0350, 0.041, 0.031), n(-0.375, -0.004, 0.0515, 0.066, 0.055), n(-0.290, 0.002, 0.0660, 0.094, 0.084), n(-0.170, 0.004, 0.0735, 0.116, 0.111), n(-0.030, 0.003, 0.0690, 0.111, 0.112), n(0.100, 0.001, 0.0545, 0.084, 0.086), n(0.205, 0., 0.0345, 0.054, 0.052), n(0.280, 0., 0.0205, 0.0385, 0.0370), n(0.335, 0., 0.0115, 0.0385, 0.0385)]
    }

    /// How high its back and its belly are at a place, and how wide.
    fn at(&self, y: f32) -> [f32; 4] {
        let l = self.line();
        let of = |g: &dyn Fn(&Node) -> f32| between(&l.iter().map(|n| [n.at[1], g(n)]).collect::<Vec<_>>(), y);
        [of(&|n| n.at[2]), of(&|n| n.r[2]), of(&|n| n.r[3]), of(&|n| n.r[0])]
    }

    pub fn bones(&self) -> Vec<BoneAt> {
        let m = self.mid;
        let mut out: Vec<BoneAt> = vec![("root".into(), None, [0.; 3])];
        let mut put = |n: &str, up: &str, at: V3| out.push((n.into(), Some(up.into()), at));
        put("body", "root", [0., -0.160, m]);
        put("head", "body", [0., -0.245, m]);
        put("jaw", "head", [0., -0.395, m - 0.022]);
        for (n, up, y) in [("spine_01", "body", -0.060), ("spine_02", "spine_01", 0.050), ("spine_03", "spine_02", 0.150), ("tail_01", "spine_03", 0.240), ("tail_02", "tail_01", 0.325), ("tail_03", "tail_02", 0.400)] { put(n, up, [0., y, m]) }
        let [_, o, u, _] = self.at(-0.02);
        put("fin_back_01", "spine_01", [0., -0.050, m + o - 0.005]);
        put("fin_back_02", "fin_back_01", [0., -0.020, m + o + 0.055]);
        put("fin_under", "spine_03", [0., 0.160, m - self.at(0.16)[2] + 0.004]);
        for (s, k) in [("l", 1.), ("r", -1.)] {
            put(&format!("gill_{s}"), "head", [0.052 * k, -0.325, m]);
            let r = self.breast();
            put(&format!("fin_breast_01_{s}"), "body", [r[0][0] * k, r[0][1], r[0][2]]);
            put(&format!("fin_breast_02_{s}"), &format!("fin_breast_01_{s}"), [r[1][0] * k, r[1][1], r[1][2]]);
            put(&format!("fin_belly_{s}"), "spine_01", [0.026 * k * self.bulk, -0.035, m - 0.90 * u]);
        }
        out
    }

    /// The root of a breast fin, and the middle of it.
    fn breast(&self) -> [V3; 2] {
        let a = [0.0665 * self.bulk, -0.222, self.mid - 0.046 * self.bulk];
        [a, add(a, mul(unit([0.55, 0.74, -0.40]), 0.075 * self.fins))]
    }
}

pub fn make(r: &LifeRecipe, names: Vec<String>) -> Result<Human, String> {
    let p = Plan::new(r);
    let mut b = Body::new(names);
    let budget = r.tris as f32;
    let fine = (budget / 14_000.).sqrt().clamp(0.6, 2.);
    let some = |n: f32, least: usize| ((n * fine).round() as usize).max(least);
    head(&p, &mut b, &some);
    fins(&p, &mut b, &some);
    let left = (budget - b.tris() as f32).max(0.4 * budget);
    skin_of(&p, &mut b, left);
    Ok(b.done(r.size as f32))
}

fn egg(at: V3, r: V3) -> Shape { Shape::Lump(Form::Egg { at, r, turn: STRAIGHT }) }

fn skin_of(p: &Plan, b: &mut Body, tris: f32) {
    let m0 = p.mid;
    let mut m = pieces();
    m.put(Shape::Path(Box::new(Path::new(&p.line(), [0., 0., 1.], [0.016, 0.004]))), What::Join(0.01), false);
    // Cheeks, the bridge over the eyes, the hump behind the head.
    m.egg([0.030, -0.335, m0 - 0.010], [0.034, 0.055, 0.050], [0.; 3], 0.03, true);
    m.egg([0., -0.388, m0 + 0.022], [0.030, 0.056, 0.024], [24., 0., 0.], 0.035, false);
    let eye = add(EYE, [0., 0., m0]);
    // The lid over its gills, a plate with a free edge; a furrow before it, and a rim round the eye.
    press(&mut m, [-0.12, -0.42, m0 - 0.12], [0.12, -0.17, m0 + 0.10], move |q| {
        let z = q[2] - m0;
        let edge = -0.262 + 0.052 * (1. - ((z + 0.012) / 0.092).powi(2)).max(-0.6);
        let d = q[1] - edge;
        let on = ease((0.082 - (z + 0.012).abs()) / 0.02) * ease((q[0].abs() - 0.012) / 0.012);
        let lid = if d < 0. { (d / 0.050).exp() } else { 1. - ease(d / 0.0055) };
        let before = (-((d + 0.062 + 0.10 * (z + 0.03).max(0.)) / 0.0065).powi(2)).exp();
        let e = len(sub([q[0].abs(), q[1], q[2]], eye));
        let rim = (-((e - 0.0265) / 0.0045).powi(2)).exp() * 0.0022;
        on * (0.0072 * lid - 0.0024 * before) + rim
    });
    // Nostrils.
    m.raise([0.021, -0.428, m0 + 0.026], [0.0055, 0.007, 0.006], [0.; 3], -0.007, true);
    // The mouth: lips round a gap that goes back between the jaws.
    m.pieces.push(Piece::new(egg([0., -0.480, m0 - 0.0275], [0.0250, 0.044, 0.0056]), What::Take(0.004), m.part));
    m.pieces.push(Piece::new(egg([0., -0.452, m0 - 0.0285], [0.0185, 0.032, 0.0085]), What::Take(0.004), m.part));
    let lip = move |q: V3| { let v = [(q[0]) / 0.0270, (q[1] + 0.480) / 0.047, (q[2] - m0 + 0.0275) / 0.0135]; (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt() };
    press(&mut m, [-0.04, -0.50, m0 - 0.055], [0.04, -0.41, m0 + 0.005], move |q| 0.0042 * (-((lip(q) - 1.05) / 0.36).powi(2)).exp() * ease((-0.415 - q[1]) / 0.02));
    // The sockets.
    for s in [1f32, -1.] { m.pieces.push(Piece::new(egg([(eye[0] + 0.004) * s, eye[1], eye[2]], [0.017, 0.0215, 0.0215]), What::Take(0.003), m.part)) }
    let size = move |q: V3| {
        let a = [q[0].abs(), q[1], q[2]];
        let e = len(sub(a, eye));
        let l = len(sub(q, [0., -0.468, m0 - 0.028]));
        let gill = { let z = q[2] - m0; let edge = -0.262 + 0.052 * (1. - ((z + 0.012) / 0.092).powi(2)).max(-0.6); (q[1] - edge).abs() };
        (0.021f32).min(0.0060 + 0.22 * (e - 0.026).max(0.)).min(0.0052 + 0.16 * (l - 0.03).max(0.)).min(0.0085 + 0.30 * gill)
    };
    let (s, up, _) = skin(m, [0., -0.1, m0 + 0.1], 0.0046, tris, &size);
    let chain: Vec<V3> = [-0.33f32, -0.245, -0.160, -0.060, 0.050, 0.150, 0.240, 0.325, 0.40].iter().map(|y| [0., *y, 0.]).collect();
    let ids: Vec<u16> = ["head", "head", "body", "spine_01", "spine_02", "spine_03", "tail_01", "tail_02", "tail_02"].iter().map(|n| b.id(n)).collect();
    let jaw = b.id("jaw");
    let gills = [b.id("gill_l"), b.id("gill_r")];
    let held: Vec<Held> = s.at.iter().map(|q| {
        let x = on_chain(&chain, [0., q[1], 0.]);
        let mut w: Held = Vec::new();
        for (j, k) in held_on(&ids, x, 0.5) { match w.iter_mut().find(|y| y.0 == j) { Some(y) => y.1 += k, None => w.push((j, k)) } }
        let z = q[2] - m0;
        // The lower jaw, from its corner on; and the lid.
        let j = ease((-0.418 - q[1]) / 0.022) * ease((-0.0275 - z) / 0.0035 + 0.5);
        let edge = -0.262 + 0.052 * (1. - ((z + 0.012) / 0.092).powi(2)).max(-0.6);
        let d = q[1] - edge;
        let g = if d < 0.0015 { ease((d + 0.055) / 0.050) * ease((0.070 - (z + 0.012).abs()) / 0.03) * ease((q[0].abs() - 0.02) / 0.02) } else { 0. };
        for (bone, k) in [(jaw, j), (gills[usize::from(q[0] < 0.)], 0.85 * g)] { if k > 0.004 { w.iter_mut().for_each(|x| x.1 *= 1. - k); w.push((bone, k)) } }
        w
    }).collect();
    // Rows of scales, each as long as it is wide where it lies.
    let steps = 400;
    let dense: Vec<f32> = (0..steps).map(|i| { let y = -0.30 + 0.66 * i as f32 / steps as f32; let [_, o, u, w] = p.at(y); 1. / ((o + u) / 2. + w).powf(0.62) }).collect();
    let all: f32 = dense.iter().sum();
    let sums: Vec<f32> = dense.iter().scan(0., |a, d| { *a += d / all; Some(*a) }).collect();
    let row = |y: f32| sums[(((y + 0.30) / 0.66 * steps as f32).clamp(0., steps as f32 - 1.)) as usize];
    let mut mats = Vec::new();
    let told: Vec<Told> = s.at.iter().zip(&up).map(|(q, n)| {
        let [c, o, u, w] = p.at(q[1]);
        let z = q[2] - c;
        let a = (q[0].abs() / w).atan2(z / if z > 0. { o } else { u }) / PI;
        let edge = { let z = q[2] - m0; -0.262 + 0.052 * (1. - ((z + 0.012) / 0.092).powi(2)).max(-0.6) };
        let on = ease((q[1] - edge) / 0.004);
        let inside = q[1] < -0.408 && lip(*q) < 0.93;
        [q[1] + 0.5, a, n[2], row(q[1]), on, if inside { kind::MOUTH } else if q[1] < -0.40 && lip(*q) < 1.45 { kind::LIP } else { kind::SKIN }]
    }).collect();
    mats.extend(s.tris.iter().map(|t| if t.iter().all(|v| told[*v as usize][5] == kind::MOUTH) { "Mouth".to_string() } else { "Scales".to_string() }));
    // What is in the mouth takes no part of the paint of the lips beside it.
    let told = told.into_iter().map(|mut t| { if t[5] == kind::MOUTH { t[5] = kind::LIP } t }).collect();
    b.put_as(s, mats, false, held, told, Some(up));
}

/// Its eyes, the feelers at the corners of its mouth.
fn head(p: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let at = add(EYE, [-0.0055, 0., p.mid]);
    let look = unit([1., -0.16, 0.10]);
    let [y, x, z] = axes(look, [0., 0., 1.]);
    let r = 0.0200 * p.head;
    let s = ball(at, [r, r, r * 0.86], [z, x, y], some(9., 6), some(16., 10));
    let told = s.at.iter().map(|q| [dot(unit(sub(*q, at)), look), 0., 0., 0.5, 0., 0.]).collect();
    let up = s.at.iter().map(|q| unit(sub(*q, at))).collect();
    let held = vec![vec![(b.id("head"), 1.)]; s.at.len()];
    b.put(s, "Eye", true, held, told, Some(up));
    if p.feelers < 0.1 { return }
    let from = [0.0225, -0.446, p.mid - 0.029];
    let line = [[-0.004, 0.004, 0.], [0.006, -0.003, -0.012], [0.012, 0.004, -0.026], [0.013, 0.014, -0.036]].map(|d| add(from, mul(d, p.feelers)));
    let (s, uv) = along(&line, &[[0., 0.0030], [0.6, 0.0020], [1., 0.0008]], 1., 7, [0., 0., 1.], 5, [0.; 2]);
    let n = s.at.len();
    b.put(s, "Scales", true, vec![vec![(b.id("jaw"), 0.4), (b.id("head"), 0.6)]; n], uv.iter().map(|[_, v]| [0.05 + 0.02 * v, 0.6, 0., 0., 0., kind::LIP]).collect(), None);
}

/// A web between rays: `rays` lines from its root to its edge, `rows` places along each. `line(ray, along)`
/// says where, `out` which way it faces.
struct Web<'a> { rays: usize, rows: usize, thick: f32, line: &'a dyn Fn(f32, f32) -> V3, kind: f32, spiny: f32 }

impl Web<'_> {
    fn mesh(&self) -> (Skin, Vec<Told>) {
        let (mut s, mut told) = (Skin::default(), Vec::new());
        // Two columns to a ray: on it, and the web between, which is cut in a little at the edge.
        let cols = self.rays * 2 + 1;
        let at = |c: usize, r: usize| {
            let (u, v) = (c as f32 / (cols - 1) as f32, r as f32 / self.rows as f32);
            let v = if c % 2 == 1 { v * (1. - self.spiny) } else { v };
            (self.line)(u, v)
        };
        for face in [1f32, -1.] {
            let first = s.at.len() as u32;
            for r in 0..=self.rows {
                for c in 0..cols {
                    let q = at(c, r);
                    let (a, z) = (at(c.saturating_sub(1), r), at((c + 1).min(cols - 1), r));
                    let (d, e) = (at(c, r.saturating_sub(1)), at(c, (r + 1).min(self.rows)));
                    let n = unit(cross(sub(z, a), sub(e, d)));
                    let v = r as f32 / self.rows as f32;
                    let t = self.thick * (1. - 0.86 * v.powf(0.7)) * if c % 2 == 0 { 1. } else { 0.42 };
                    s.at.push(add(q, mul(n, face * t)));
                    let u = c as f32 / (cols - 1) as f32;
                    told.push([v, u, n[2], u * self.rays as f32 / 32., 0., self.kind]);
                }
            }
            let w = cols as u32;
            for r in 0..self.rows as u32 {
                for c in 0..w - 1 {
                    let (a, b, d, e) = (first + r * w + c, first + r * w + c + 1, first + (r + 1) * w + c + 1, first + (r + 1) * w + c);
                    if face > 0. { s.tris.extend([[a, b, d], [a, d, e]]) } else { s.tris.extend([[a, d, b], [a, e, d]]) }
                }
            }
        }
        // Its edge, from one side round to the other.
        let (w, far) = (cols as u32, self.rows as u32);
        let other = (far + 1) * w;
        let round = (0..w - 1).map(|c| [c, c + 1]).chain((0..far).map(|r| [r * w + w - 1, (r + 1) * w + w - 1])).chain((0..w - 1).map(|c| [far * w + c + 1, far * w + c])).chain((0..far).map(|r| [(r + 1) * w, r * w]));
        for [a, b] in round { s.tris.extend([[b, a, a + other], [b, a + other, b + other]]) }
        // Whichever way round its rays were given, its sides face out.
        let room: f32 = s.tris.iter().map(|t| { let [a, b, c] = t.map(|v| s.at[v as usize]); dot(a, cross(b, c)) }).sum();
        if room < 0. { s.tris.iter_mut().for_each(|t| t.swap(1, 2)) }
        (s, told)
    }
}

fn fins(p: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let m = p.mid;
    let k = p.fins;
    // On its back: high in front on hard rays, low behind.
    let (y0, y1) = (-0.135, 0.185);
    let back = |u: f32, v: f32| -> V3 {
        let y = y0 + (y1 - y0) * u;
        let [c, o, ..] = p.at(y);
        let high = k * between(&[[0., 0.050], [0.10, 0.118], [0.22, 0.112], [0.55, 0.066], [0.85, 0.052], [1., 0.030]], u);
        let v0 = v * high + if v > 0. { 0. } else { -0.010 };
        [0., y + v * high * (0.55 + 0.45 * u) + 0.02 * v * v * k, c + o + v0 * 0.96]
    };
    let web = Web { rays: some(17., 9), rows: some(5., 3), thick: 0.0032, line: &back, kind: kind::FIN, spiny: 0.13 };
    let (s, told) = web.mesh();
    let ids = [b.id("spine_01"), b.id("spine_02"), b.id("spine_03"), b.id("fin_back_01"), b.id("fin_back_02")];
    let held = s.at.iter().zip(&told).map(|(q, t)| {
        // At its root as the back under it goes; its edge as its own bones do.
        let x = ((q[1] + 0.060) / 0.105).clamp(0., 1.999);
        let i = x as usize;
        let own = 0.75 * ease(t[0] / 0.9) * (1. - 0.75 * t[1]);
        let tip = own * ease((t[0] - 0.45) / 0.5);
        vec![(ids[i], (1. - (x - i as f32)) * (1. - own)), (ids[i + 1], (x - i as f32) * (1. - own)), (ids[3], own - tip), (ids[4], tip)].into_iter().filter(|w| w.1 > 0.004).collect()
    }).collect();
    b.put(s, "Fin", false, held, told, None);
    // Under it, behind the vent.
    let under = |u: f32, v: f32| -> V3 {
        let y = 0.130 + 0.095 * u;
        let [c, _, d, _] = p.at(y);
        let high = k * between(&[[0., 0.050], [0.18, 0.088], [0.6, 0.058], [1., 0.026]], u);
        [0., y + v * high * 0.75, c - d + if v > 0. { 0. } else { 0.010 } - v * high * 0.92]
    };
    let web = Web { rays: some(8., 5), rows: some(5., 3), thick: 0.0028, line: &under, kind: kind::FIN, spiny: 0.07 };
    let (s, told) = web.mesh();
    let (a, c) = (b.id("spine_03"), b.id("fin_under"));
    let held = told.iter().map(|t| { let w = ease(t[0] / 0.8); vec![(a, 1. - w), (c, w)].into_iter().filter(|w| w.1 > 0.004).collect() }).collect();
    b.put(s, "Fin", false, held, told, None);
    // The tail, forked.
    let tail = |u: f32, v: f32| -> V3 {
        let x = 2. * u - 1.;
        let a = x * 47f32.to_radians();
        let far = p.tail * (0.088 + 0.108 * x.abs().powf(1.35));
        let root = [0., 0.336 - 0.018 * x * x, m + 0.037 * x];
        // Its lobes bend back toward their ends.
        let bend = 0.030 * p.tail * v * v * x.abs();
        add(root, [0., v * far * a.cos() + bend, v * far * a.sin() * 1.06 + x * 0.012 * v])
    };
    let web = Web { rays: some(18., 10), rows: some(6., 4), thick: 0.0040, line: &tail, kind: kind::TAIL, spiny: 0.035 };
    let (s, told) = web.mesh();
    let ids = [b.id("tail_02"), b.id("tail_03")];
    let held = s.at.iter().map(|q| { let w = ease((q[1] - 0.345) / 0.10); vec![(ids[0], 1. - w), (ids[1], w)].into_iter().filter(|w| w.1 > 0.004).collect() }).collect();
    b.put(s, "Fin", false, held, told, None);
    // A pair at its breast, a pair at its belly.
    let paired = |root: V3, across: V3, way: V3, long: f32, fan: f32, droop: f32, rays: usize, rows: usize, thick: f32| {
        let (across, way) = (unit(across), unit(way));
        let line = move |u: f32, v: f32| -> V3 {
            let x = u - 0.35;
            let d = unit(add(way, mul(across, fan * x)));
            let l = long * between(&[[0., 0.86], [0.18, 1.0], [0.5, 0.86], [0.8, 0.60], [1., 0.42]], u);
            let at = add(root, mul(across, x * 0.040));
            add(add(at, mul(d, if v > 0. { v * l } else { -0.012 })), [0., 0., -droop * v * v * l])
        };
        Web { rays, rows, thick, line: &line, kind: kind::FIN, spiny: 0.05 }.mesh()
    };
    let r = p.breast();
    let (s, told) = paired(sub(r[0], [0.004, 0., 0.]), [-0.16, -0.10, -1.], sub(r[1], r[0]), 0.150 * k, 1.05, 0.12, some(11., 6), some(5., 3), 0.0026);
    let ids = [b.id("body"), b.id("fin_breast_01_l"), b.id("fin_breast_02_l")];
    let held = told.iter().map(|t| { let (a, z) = (ease(t[0] / 0.12 + 0.35), ease((t[0] - 0.30) / 0.5)); vec![(ids[0], 1. - a), (ids[1], a - a * z), (ids[2], a * z)].into_iter().filter(|w| w.1 > 0.004).collect() }).collect();
    b.put(s, "Fin", true, held, told, None);
    let [c, _, d, _] = p.at(-0.035);
    let (s, told) = paired([0.0235 * p.bulk, -0.035, c - 0.90 * d], [0.75, 0.35, 0.40], [0.42, 0.80, -0.62], 0.100 * k, 0.75, 0.05, some(8., 5), some(4., 3), 0.0026);
    let ids = [b.id("spine_01"), b.id("fin_belly_l")];
    let held = told.iter().map(|t| { let a = ease(t[0] / 0.2 + 0.2); vec![(ids[0], 1. - a), (ids[1], a)].into_iter().filter(|w| w.1 > 0.004).collect() }).collect();
    b.put(s, "Fin", true, held, told, None);
}
