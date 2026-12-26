//! A hand as it is made: its skin, the bones of its fingers and how each bends, seen from the
//! wrist as it is at rest. [`super::grip`] closes it on things; [`ready`] has the poses a hand takes
//! by itself. Turns are of the rest, so a skeleton whose bones stand turned any way does the same.

use super::math::{axis, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::moved::plain;
use super::{globals, Figure};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

pub const DIGITS: [&str; 5] = ["thumb", "index", "middle", "ring", "pinky"];
/// How far each digit is bent, in degrees, 0 for straight on from the palm however the body was made. A
/// finger: at its knuckle, spread from the middle one, at its second joint, at its third. A thumb: out in
/// front of the palm, in along it, rolled to face the fingers, then its two joints; 0 as human()'s rests.
pub type Digits = [[f32; 5]; 5];
/// How far each goes: a living hand's.
pub const LEAST: Digits = [[-12., -28., -20., -12., -12.], [-22., -16., 0., 0., 0.], [-22., -10., 0., 0., 0.], [-22., -16., 0., 0., 0.], [-22., -24., 0., 0., 0.]];
pub const MOST: Digits = [[56., 34., 62., 58., 76.], [92., 16., 108., 74., 0.], [92., 10., 108., 74., 0.], [92., 16., 108., 74., 0.], [92., 24., 108., 74., 0.]];

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct Finger {
    /// Its bones from the knuckle out; the same again where a hand has fewer.
    pub joints: Vec<usize>,
    /// Their places and the end of the last, from the wrist.
    pub at: Vec<V3>,
    /// About what it bends, toward the palm.
    pub flex: V3,
    /// Its points, by the bone that has most of each.
    pub skin: Vec<Vec<usize>>,
    /// Those of the last bone that look where it feels: the pad.
    pub pad: Vec<usize>,
    /// How thick it is, half through, at its last joint.
    pub thick: f32,
    /// How far each of its numbers is there at rest.
    pub rest: [f32; 5],
}

/// A point of the skin and what of the hand moves it: 0 the hand itself, then three to a digit.
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct Point {
    pub p: V3,
    pub out: V3,
    pub by: [(u8, f32); 4],
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct Hand {
    /// 0 left, 1 right.
    pub side: usize,
    pub joint: usize,
    /// The hand's bone at rest, in the figure.
    pub rest: Trs,
    /// Toward the fingers, out of the palm, toward the thumb: at rest, each across the others.
    pub ahead: V3,
    pub palm: V3,
    pub thumb: V3,
    /// From the wrist to the middle knuckle, and how wide it is across the knuckles.
    pub long: f32,
    pub wide: f32,
    /// How large against a grown man's: 1 for one whose palm is 8.6 cm long.
    pub k: f32,
    pub digits: [Option<Finger>; 5],
    pub skin: Vec<Point>,
    pub tris: Vec<[u32; 3]>,
    /// The points of the palm's own side.
    pub inside: Vec<usize>,
    /// Its four fingers are in one pouch, a mitten's, and go as one.
    pub together: bool,
}

/// Which of a hand's slots a bone is: 0 for the hand and all on it that is no finger.
pub fn slots(f: &Figure, hand: usize, digits: &[Option<Finger>; 5]) -> Vec<Option<u8>> {
    (0..f.joints.len()).map(|j| {
        let mut k = Some(j);
        while let Some(i) = k {
            if i == hand { return Some(0) }
            for (d, finger) in digits.iter().enumerate() {
                if let Some(n) = finger.as_ref().and_then(|x| x.joints.iter().position(|q| *q == i)) { return Some((1 + d * 3 + n) as u8) }
            }
            k = f.joints[i].parent;
        }
        None
    }).collect()
}

impl Point {
    /// Which slot moves it most.
    pub fn most(&self) -> usize { self.by.iter().copied().fold((0u8, -1f32), |a, b| if b.1 > a.1 { b } else { a }).0 as usize }
}

impl Hand {
    /// The hand of a side, or what a word says it is: `hand_l`, `l`, `left`. `not`: parts that are held, no skin of it.
    pub fn of(f: &Figure, name: &str, not: &[u32]) -> Result<Hand, String> {
        let side = side_of(name).ok_or_else(|| format!("which hand? \"hand_l\" or \"hand_r\", not {name:?}"))?;
        let s = ["_l", "_r"][side];
        let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
        let joint = names.iter().position(|n| *n == format!("hand{s}")).ok_or_else(|| format!("the body has no hand{s}"))?;
        let g = globals(&f.joints, &f.rest());
        let wrist = g[joint].t;
        let find = |d: &str| -> Vec<usize> { (1..=3).filter_map(|i| names.iter().position(|n| *n == format!("{d}_{i:02}{s}"))).collect() };
        let elbow = f.joints[joint].parent.map_or(add(wrist, [0., 0., 0.2]), |p| g[p].t);
        let knuckle = |d: &str| find(d).first().map(|j| sub(g[*j].t, wrist));
        let mid = knuckle("middle").or_else(|| knuckle("index")).unwrap_or_else(|| mul(unit(sub(wrist, elbow)), 0.33 * len(sub(wrist, elbow))));
        let out = super::parts::palm(f, &g, joint).unwrap_or_else(|| { let a = unit(mid); let s = if side == 0 { 1. } else { -1. }; unit(cross(cross(a, [-s, 0., 0.]), a)) });
        let ahead = unit(sub(mid, mul(out, dot(mid, out))));
        let mut thumb = cross(out, ahead);
        // Out of the palm of a left hand is ahead turned to the thumb; of a right hand the other way.
        if side == 1 { thumb = mul(thumb, -1.) }
        let thumb = knuckle("index").zip(knuckle("pinky")).map_or(thumb, |(a, b)| if dot(sub(a, b), thumb) < 0. { mul(thumb, -1.) } else { thumb });
        let long = len(mid).max(1e-3);
        let wide = knuckle("index").zip(knuckle("pinky")).map_or(long * 0.72, |(a, b)| len(sub(a, b))).max(long * 0.2) + long * 0.22;
        let mut digits: [Option<Finger>; 5] = Default::default();
        for (d, name) in DIGITS.iter().enumerate() {
            let joints = find(name);
            if joints.is_empty() { continue }
            let mut at: Vec<V3> = joints.iter().map(|j| sub(g[*j].t, wrist)).collect();
            let last = if at.len() > 1 { sub(at[at.len() - 1], at[at.len() - 2]) } else { mul(ahead, long * 0.3) };
            at.push(add(at[at.len() - 1], mul(last, 0.95)));
            let along = unit(sub(at[at.len() - 1], at[0]));
            let faces = if d == 0 { unit(sub(mul(out, 0.55), mul(thumb, 0.83))) } else { out };
            let flex = unit(cross(along, faces));
            digits[d] = Some(Finger { joints, at, flex, skin: Vec::new(), pad: Vec::new(), thick: 0.008 * long / 0.086, rest: [0.; 5] });
        }
        let slot = slots(f, joint, &digits);
        let part = f.mesh.u32s("part");
        let mut mine = vec![u32::MAX; f.mesh.vertices()];
        let mut tris = Vec::new();
        let mut skin: Vec<Point> = Vec::new();
        for t in 0..f.mesh.faces() {
            if part.is_some_and(|p| not.contains(&p[t])) { continue }
            let v = f.mesh.face_verts(t);
            let whole = v.iter().all(|v| f.skin[*v as usize].iter().map(|(j, w)| if slot[*j as usize].is_some() { *w } else { 0. }).sum::<f32>() > 0.6);
            if !whole || v.len() != 3 { continue }
            let mut t = [0u32; 3];
            for (o, v) in t.iter_mut().zip(v) {
                let m = &mut mine[*v as usize];
                if *m == u32::MAX {
                    *m = skin.len() as u32;
                    let mut by = [(0u8, 0f32); 4];
                    let mut rest = 1f32;
                    for (j, w) in f.skin[*v as usize].iter().filter(|(_, w)| *w > 0.) {
                        let Some(s) = slot[*j as usize].filter(|s| *s > 0) else { continue };
                        if let Some(b) = by.iter_mut().skip(1).find(|b| b.1 == 0. || b.0 == s) { *b = (s, b.1 + w); rest -= w }
                    }
                    by[0] = (0, rest.max(0.));
                    skin.push(Point { p: sub(f.mesh.positions[*v as usize], wrist), out: [0.; 3], by });
                }
                *o = *m;
            }
            tris.push(t);
        }
        // Rigid things that hang on the hand alone are worn or held; the skin bends.
        let mut n = vec![[0f32; 3]; skin.len()];
        for t in &tris {
            let [a, b, c] = t.map(|v| skin[v as usize].p);
            let d = cross(sub(b, a), sub(c, a));
            t.iter().for_each(|v| n[*v as usize] = add(n[*v as usize], d));
        }
        skin.iter_mut().zip(n).for_each(|(p, n)| p.out = unit(n));
        let mut h = Hand { side, joint, rest: g[joint], ahead, palm: out, thumb, long, wide, k: long / 0.086, digits, skin, tris, inside: Vec::new(), together: false };
        h.sort();
        Ok(h)
    }

    /// Which points are whose, how thick the fingers are, and how far out their ends.
    fn sort(&mut self) {
        let of: Vec<usize> = self.skin.iter().map(Point::most).collect();
        for d in 0..5 {
            let Some(f) = &mut self.digits[d] else { continue };
            let n = f.joints.len();
            f.skin = (0..n).map(|k| (0..of.len()).filter(|i| of[*i] == 1 + d * 3 + k).collect()).collect();
            let (a, b) = (f.at[n - 1], f.at[n]);
            // The way of its end is its skin's: a rig's last bone has no other to say.
            let mid = f.skin[n - 1].iter().fold([0f32; 3], |s, i| add(s, sub(self.skin[*i].p, a)));
            let along = if f.skin[n - 1].len() >= 4 && dot(unit(mid), unit(sub(b, a))) > 0.7 { unit(mid) } else { unit(sub(b, a)) };
            let far = f.skin[n - 1].iter().map(|i| dot(sub(self.skin[*i].p, a), along)).fold(0f32, f32::max);
            if far > 1e-4 { f.at[n] = add(a, mul(along, far)) }
            let feels = unit(cross(f.flex, along));
            f.pad = f.skin[n - 1].iter().copied().filter(|i| { let p = &self.skin[*i]; dot(p.out, feels) > 0.55 && dot(sub(p.p, a), along) > far * 0.3 }).collect();
            let mut r: Vec<f32> = f.pad.iter().map(|i| dot(sub(self.skin[*i].p, a), feels)).collect();
            r.sort_unstable_by(f32::total_cmp);
            if let Some(r) = r.get(r.len() / 2).filter(|r| **r > 1e-4) { f.thick = *r }
        }
        for d in 0..5 {
            let Some(f) = &self.digits[d] else { continue };
            // How far it is bent there, about what it bends about.
            let bent = |a: V3, b: V3, about: V3| -> f32 { let flat = |v: V3| unit(sub(v, mul(about, dot(v, about)))); let (a, b) = (flat(a), flat(b)); dot(cross(a, b), about).atan2(dot(a, b)).to_degrees() };
            let bone = |k: usize| sub(f.at[(k + 1).min(f.at.len() - 1)], f.at[k.min(f.at.len() - 2)]);
            let n = f.joints.len();
            let rest = if d == 0 {
                let m = unit(bone(0));
                let out = dot(m, self.palm).clamp(-1., 1.).asin().to_degrees();
                let side = dot(m, self.thumb).atan2(dot(m, self.ahead)).to_degrees();
                [out - OWN[0], OWN[1] - side, 0., if n > 1 { bent(bone(0), bone(1), f.flex) - OWN[2] } else { 0. }, if n > 2 { bent(bone(1), bone(2), f.flex) - OWN[3] } else { 0. }]
            } else {
                [bent(self.ahead, bone(0), f.flex), 0., if n > 1 { bent(bone(0), bone(1), f.flex) } else { 0. }, if n > 2 { bent(bone(1), bone(2), f.flex) } else { 0. }, 0.]
            };
            if let Some(f) = &mut self.digits[d] { f.rest = rest.map(|x| x.clamp(-60., 80.)) }
        }
        // Skin that hangs on two fingers past their first joints is round both.
        let own: Vec<usize> = (0..of.len()).filter(|i| of[*i] > 4 && !(of[*i] - 1).is_multiple_of(3)).collect();
        let shared = own.iter().filter(|i| { let p = &self.skin[**i]; let d = (of[**i] - 1) / 3; p.by.iter().filter(|b| b.0 > 3 && (b.0 as usize - 1) / 3 != d).map(|b| b.1).sum::<f32>() > 0.12 }).count();
        self.together = own.len() > 40 && shared * 2 > own.len();
        self.inside = (0..of.len()).filter(|i| (of[*i] == 0 || of[*i] > 3 && (of[*i] - 1).is_multiple_of(3) && self.skin[*i].by[0].1 > 0.2) && dot(self.skin[*i].out, self.palm) > 0.35 && dot(self.skin[*i].p, self.ahead) > self.long * 0.2).collect();
    }

    pub fn has_fingers(&self) -> bool {
        self.digits[1..].iter().any(Option::is_some)
    }

    /// Whether its fingers are made straight, as bodies are to be rigged, and not as a hand hangs.
    pub fn straight(&self) -> bool {
        let all: Vec<f32> = self.digits[1..].iter().flatten().map(|f| f.rest[0] + f.rest[2] + f.rest[3]).collect();
        !all.is_empty() && all.iter().sum::<f32>() / (all.len() as f32) < 42.
    }

    /// Each joint's turn from rest, about the model's axes as the hand is at rest.
    pub fn turns(&self, digit: usize, d: &[f32; 5]) -> [Q; 3] {
        let Some(f) = &self.digits[digit] else { return [STILL; 3] };
        let deg = |a: V3, x: f32| axis(a, x.to_radians());
        let d: [f32; 5] = std::array::from_fn(|k| d[k] - f.rest[k]);
        let s = if self.side == 0 { 1. } else { -1. };
        if digit == 0 {
            let along = unit(sub(f.at[1], f.at[0]));
            let in_ = deg(mul(self.palm, -s), d[1]);
            let lift = unit(cross(turn(in_, along), self.palm));
            let first = qmul(deg(lift, d[0]), qmul(in_, deg(mul(along, s), d[2])));
            return [first, deg(f.flex, d[3]), deg(f.flex, d[4])];
        }
        // Spread is away from the middle finger, on the thumb's side and on the other.
        let way = if digit == 1 || digit == 2 { 1. } else { -1. };
        // From ahead toward the thumb, about the palm's way out.
        // As they close they lean to the middle one, as fingers do that point to the root of the thumb: straight down they would stand apart.
        let bent = ((d[0] - 30.) / 55.).clamp(0., 1.);
        let lean = [0., 7., 0., 6., 12.][digit] * bent * bent * (3. - 2. * bent) * dot(cross(self.ahead, self.palm), mul(self.thumb, -way)).signum();
        [qmul(deg(self.ahead, lean), qmul(deg(mul(self.palm, -s * -way), d[1]), deg(f.flex, d[0]))), deg(f.flex, d[2]), deg(f.flex, d[3])]
    }

    /// What moves each slot's points, from the wrist at rest to the wrist as it is.
    pub fn moves(&self, d: &Digits) -> [Trs; 16] {
        let mut out = [Trs::HERE; 16];
        for (k, f) in self.digits.iter().enumerate() {
            let Some(f) = f else { continue };
            let turns = self.turns(k, &d[k]);
            let mut m = Trs::HERE;
            for (i, q) in turns.iter().enumerate().take(f.joints.len()) {
                let p = f.at[i];
                m = m.then(&Trs { t: sub(p, turn(*q, p)), r: *q, s: [1.; 3] });
                out[1 + k * 3 + i] = m;
            }
        }
        out
    }

    pub fn point(&self, i: usize, m: &[Trs; 16]) -> V3 {
        let p = &self.skin[i];
        let mut o = mul(p.p, p.by[0].1);
        for (s, w) in p.by.iter().skip(1).filter(|b| b.1 > 0.) { o = add(o, mul(m[*s as usize].point(p.p), *w)) }
        o
    }

    /// The end of a finger, and which way its pad looks.
    pub fn tip(&self, digit: usize, m: &[Trs; 16]) -> Option<(V3, V3)> {
        let f = self.digits[digit].as_ref()?;
        let n = f.joints.len();
        let by = &m[digit * 3 + n];
        let (a, b) = (f.at[n - 1], f.at[n]);
        let along = unit(sub(b, a));
        let feels = unit(cross(f.flex, along));
        Some((by.point(add(lerp(a, b, 0.62), mul(feels, f.thick))), turn(by.r, feels)))
    }

    /// Its skin in a pose as something to run into: the parts of it the slots say.
    pub fn wall(&self, m: &[Trs; 16], slots: impl Fn(usize) -> bool) -> Side {
        let at: Vec<V3> = (0..self.skin.len()).map(|i| self.point(i, m)).collect();
        let tris: Vec<[V3; 3]> = self.tris.iter().filter(|t| t.iter().all(|v| slots(self.skin[*v as usize].most()))).map(|t| t.map(|v| at[v as usize])).collect();
        Side::new(tris)
    }

    /// All of its skin in a pose, put elsewhere.
    pub fn wall_in(&self, m: &[Trs; 16], to: &Trs) -> Side {
        let at: Vec<V3> = (0..self.skin.len()).map(|i| to.point(self.point(i, m))).collect();
        Side::new(self.tris.iter().map(|t| t.map(|v| at[v as usize])).collect())
    }

    /// Fingers of a pose given to a frame: each joint turned from its rest.
    pub fn onto(&self, f: &Figure, rest: &[Trs], pose: &mut [Trs], d: &Digits, by: impl Fn(usize) -> f32) {
        for (k, finger) in self.digits.iter().enumerate() {
            let Some(finger) = finger else { continue };
            let much = by(k);
            if much <= 0. { continue }
            for (j, q) in finger.joints.iter().zip(self.turns(k, &d[k])) {
                let own = norm(qmul(f.joints[*j].rest.r, qmul(inv(rest[*j].r), qmul(q, rest[*j].r))));
                pose[*j].r = if much >= 1. { own } else { slerp(pose[*j].r, own, much) };
            }
        }
    }
}

pub fn side_of(name: &str) -> Option<usize> {
    match name.to_lowercase().as_str() {
        "l" | "left" | "hand_l" => return Some(0),
        "r" | "right" | "hand_r" => return Some(1),
        _ => {}
    }
    match plain(name).as_str() { "hand_l" => Some(0), "hand_r" => Some(1), _ => None }
}

/// Skin that is open, as something with an outside: how far a point is over it, below zero under it.
pub struct Side {
    tree: Bvh,
    /// Which edges of each triangle no other has: past them there is no under.
    rim: Vec<[bool; 3]>,
}

impl Side {
    pub fn new(tris: Vec<[V3; 3]>) -> Side {
        let tree = Bvh::new(tris);
        let mut n: std::collections::HashMap<[[u32; 3]; 2], u8> = Default::default();
        let edge = |t: &[V3; 3], i: usize| { let mut e = [t[i].map(f32::to_bits), t[(i + 1) % 3].map(f32::to_bits)]; e.sort_unstable(); e };
        for t in tree.triangles() { for i in 0..3 { *n.entry(edge(t, i)).or_default() += 1 } }
        let rim = tree.triangles().iter().map(|t| [0, 1, 2].map(|i| n[&edge(t, i)] < 2)).collect();
        Side { tree, rim }
    }

    /// How far `p` is from the first of it on the way `d` from `above` before it: below nothing in cloth that has fallen in folds and
    /// flaps beside a point, whose nearest face may be the lining of one.
    pub fn over(&self, p: V3, d: V3, above: f32, most: f32) -> Option<f32> {
        if self.tree.triangles().is_empty() { return None }
        self.tree.ray(add(p, mul(d, -above)), d, above + most).map(|h| h.t - above)
    }

    pub fn far(&self, p: V3, most: f32) -> Option<f32> {
        if self.tree.triangles().is_empty() { return None }
        let (d, q, t) = self.tree.nearest(p, most)?;
        let t3 = &self.tree.triangles()[t as usize];
        let n = cross(sub(t3[1], t3[0]), sub(t3[2], t3[0]));
        if dot(sub(p, q), n) >= 0. { return Some(d) }
        let on = |i: usize| { let (a, b) = (t3[i], t3[(i + 1) % 3]); let e = sub(b, a); len(cross(sub(q, a), e)) < len(e) * 1e-5 + 1e-9 };
        if (0..3).any(|i| self.rim[t as usize][i] && on(i)) { None } else { Some(-d) }
    }
}

/// How human()'s thumb is at rest: its first bone out of the palm and away from the fingers, then the
/// bends of the other two.
const OWN: [f32; 4] = [-4.5, 33., 0., 0.];

/// The poses a hand takes by itself.
pub const READY: [&str; 12] = ["relaxed", "open", "fist", "point", "claw", "flat", "salute", "hip", "thumb_up", "pray", "cup", "spread"];

/// One by its name. A finger curls more than the one before it from the index out, as they do.
pub fn ready(name: &str) -> Option<Digits> {
    let f = |c: [f32; 4], spread: [f32; 4], pip: [f32; 4], dip: [f32; 4], thumb: [f32; 5]| -> Digits {
        std::array::from_fn(|d| if d == 0 { thumb } else { [c[d - 1], spread[d - 1], pip[d - 1], dip[d - 1], 0.] })
    };
    Some(match name {
        "relaxed" => f([13., 19., 26., 33.], [-2., 0., -2.5, -5.], [25., 30., 35., 39.], [11., 13., 15., 17.], [18., 8., 14., 11., 16.]),
        "open" => f([-3., -4., -3., -1.], [6., 0., 5., 12.], [2., 0., 2., 6.], [0.; 4], [8., -14., 0., 0., -4.]),
        "fist" => f([86., 87., 88., 89.], [-4., 0., -4., -10.], [112., 109., 108., 107.], [75., 73., 72., 72.], [42., 26., 44., 40., 44.]),
        "point" => f([4., 80., 84., 87.], [0., 0., -4., -10.], [6., 102., 104., 102.], [2., 54., 58., 58.], [42., 20., 40., 34., 40.]),
        "claw" => f([-14., -16., -14., -10.], [9., 0., 8., 18.], [52., 56., 56., 52.], [38., 42., 42., 38.], [28., -18., 18., 10., 38.]),
        "flat" => f([-8., -8., -8., -8.], [0., 0., 0., 1.], [-0., 0., 0., 0.], [0.; 4], [2., 8., 0., 0., 0.]),
        "salute" => f([-4., -4., -4., -4.], [-4., 0., -4., -9.], [2., 2., 2., 2.], [0.; 4], [10., 26., 10., 8., 10.]),
        "hip" => f([36., 40., 46., 52.], [2., 0., 2., 4.], [30., 34., 38., 42.], [14., 16., 18., 20.], [4., -22., 0., 6., 8.]),
        "thumb_up" => f([84., 85., 86., 87.], [-4., 0., -4., -10.], [103., 104., 104., 102.], [54., 56., 58., 58.], [-6., -24., 0., -6., -10.]),
        "pray" => f([-6., -6., -6., -5.], [-4., 0., -4., -9.], [0.; 4], [0.; 4], [0., 14., 0., 4., 0.]),
        "cup" => f([22., 26., 28., 30.], [-3., 0., -3., -8.], [24., 28., 30., 32.], [14., 16., 18., 18.], [30., 18., 24., 10., 14.]),
        "spread" => f([-12., -12., -12., -12.], [15., 0., 13., 24.], [0.; 4], [0.; 4], [18., -26., 0., -6., -8.]),
        _ => return None,
    })
}

/// How the hands of a figure hang with nothing in them: a person's a little bent, and great heavy ones half closed.
pub fn resting(f: &Figure) -> Option<Digits> {
    let usual = ready("relaxed")?;
    let g = super::globals(&f.joints, &f.rest());
    let at = |n: &str| f.joint(n).map(|j| g[j].t);
    let (Some(wrist), Some(middle), Some(head)) = (at("hand_l"), at("middle_01_l"), at("head")) else { return Some(usual) };
    // The palm beside a person's of that height.
    let great = len(sub(middle, wrist)) / (0.0525 * head[2].abs().max(1e-3));
    let heavy: Digits = [[30., 14., 24., 18., 20.], [30., 0., 44., 24., 0.], [35., 0., 48., 26., 0.], [41., -1., 52., 28., 0.], [47., -3., 55., 30., 0.]];
    Some(mix(&usual, &heavy, ((great - 1.2) / 0.3).clamp(0., 1.)))
}

pub fn mix(a: &Digits, b: &Digits, x: f32) -> Digits {
    std::array::from_fn(|d| std::array::from_fn(|k| a[d][k] + (b[d][k] - a[d][k]) * x))
}

pub fn held_in(d: &mut Digits) {
    for (x, (lo, hi)) in d.iter_mut().zip(LEAST.iter().zip(&MOST)) { for k in 0..5 { x[k] = x[k].clamp(lo[k], hi[k]) } }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn body() -> Figure {
        let e = crate::engine::Engine::default();
        let r = e.recipe("t.star", "f = Figure(\"A\")\nf.human(tris=8000)\nf.done()\n").unwrap();
        (*e.figures(None, &r, &[]).unwrap()[0].figure).clone()
    }

    #[test]
    fn each_joint_bends_the_way_its_number_says_on_both_hands() {
        let f = body();
        for side in ["hand_l", "hand_r"] {
            let h = Hand::of(&f, side, &[]).unwrap();
            assert!(h.palm[2] < -0.2 && dot(h.ahead, [0., 0., -1.]) > 0.3 && h.thumb[1] < -0.8, "{side}: {:?} {:?} {:?}", h.palm, h.ahead, h.thumb);
            let end = |d: &Digits, k: usize| h.tip(k, &h.moves(d)).unwrap().0;
            let none = Digits::default();
            let went = |k: usize, j: usize, x: f32| { let mut d = none; d[k][j] = x; sub(end(&d, k), end(&none, k)) };
            for (k, name) in DIGITS.iter().enumerate().skip(1) {
                for j in [0, 2, 3] { assert!(dot(went(k, j, 20.), h.palm) > 0.0008, "{side} {name} {j}") }
                if k != 2 { assert!(dot(went(k, 1, 12.), h.thumb) * if k == 1 { 1. } else { -1. } > 0.002, "{side} {name} spreads") }
            }
        }
    }
}
