//! What several guns have: barrels, rails, screws and pins, triggers and their guards, grips, magazines, sights, stocks.

use super::gun::Gun;
use super::gun_bench::*;
use crate::recipe::Shape;

/// An outline without the points that are nearer than `near` to the line between their neighbours.
fn plain(l: &[P], near: f64) -> Vec<P> {
    let mut out: Vec<P> = Vec::new();
    let mut from = 0;
    for i in 1..l.len() {
        let (a, b) = (l[from], l[(i + 1) % l.len()]);
        let d = [b[0] - a[0], b[1] - a[1]];
        let k = d[0].hypot(d[1]).max(1e-9);
        if (from + 1..=i).any(|j| ((l[j][0] - a[0]) * d[1] - (l[j][1] - a[1]) * d[0]).abs() / k > near) { out.push(l[i]); from = i }
    }
    out.push(l[0]);
    if out.len() < 3 { l.to_vec() } else { out }
}

/// How a barrel looks from outside.
pub struct Barrel { pub from: f64, pub to: f64, pub r: f64, pub bore: f64, pub y: f64, pub z: f64 }

/// The round shield behind a cylinder, for a lathe: `r` wide, `deep` back from the plane it ends at. Fuller than a ball, and
/// of enough steps that no light shows them.
pub(super) fn dome(r: f64, deep: f64, end: f64) -> Vec<P> {
    let mut out: Vec<P> = (0..=9).map(|i| { let (s, c) = (i as f64 * std::f64::consts::PI / 18.).sin_cos(); [r * s.powf(0.84), end - (deep + end) * c.max(0.).powf(0.84)] }).collect();
    out.push([0., end]);
    out
}

impl Bench {
    /// A barrel with a crowned mouth one sees some way into: plain, heavy, fluted, ribbed or octagon.
    pub fn barrel(&mut self, bone: &'static str, b: &Barrel, look: &str) {
        let Barrel { from, to, r, bore, y, z } = *b;
        let deep = (bore * 7.).min((to - from) * 0.4);
        let r = if look == "heavy" { r * 1.24 } else { r };
        let c = (r - bore) * 0.34;
        // The mouth is dished a little round the bore and eased outside.
        let mouth = |r: f64| -> Vec<P> { vec![[r, to - c * 1.3], [r - c * 0.35, to - c * 0.35], [r - c * 1.2, to], [bore + c * 0.5, to - c * 0.25], [bore, to - c * 0.8], [bore, to - deep], [0., to - deep]] };
        let at = [0., y, z];
        let body = match look {
            "octagon" => {
                let a = r * 1.10;
                let k = a * (std::f64::consts::PI / 8.).tan();
                let side = vec![[y + a, z - k, 0.4], [y + a, z + k, 0.4], [y + k, z + a, 0.4], [y - k, z + a, 0.4], [y - a, z + k, 0.4], [y - a, z - k, 0.4], [y - k, z - a, 0.4], [y + k, z - a, 0.4]];
                cut(self.drawn(&side, &[], [from, to], 0.7), vec![self.turned(&[[0., to - deep], [bore, to - deep], [bore, to - 0.6], [bore + 1.1, to + 0.5], [0., to + 0.5]], at, To::Ahead)])
            }
            _ => {
                let mut p = vec![[0., from], [r, from]];
                p.extend(mouth(r));
                self.turned(&p, at, To::Ahead)
            }
        };
        let body = match look {
            // Six long hollows ground along it.
            "fluted" => {
                let (a, e) = (from + (to - from) * 0.16, to - (to - from) * 0.10);
                let f = r * 0.42;
                let one = self.turned_by(&[[0., a - f], [f * 0.75, a - f * 0.5], [f, a + f * 0.6], [f, e - f * 0.6], [f * 0.75, e + f * 0.5], [0., e + f]], [0., y, z + r * 1.13], To::Ahead, 12);
                cut(body, (0..6).map(|i| swung(one.clone(), [0., y, z], 0, 60. * i as f64 + 30.)).collect())
            }
            _ => body,
        };
        self.add(bone, "Barrel", body);
        // What is at the bottom of it is dark.
        let dark = self.turned(&[[0., to - deep - 0.4], [bore * 0.99, to - deep - 0.4], [bore * 0.99, to - deep + 0.3], [0., to - deep + 0.3]], at, To::Ahead);
        self.add(bone, "Dark", dark);
        if look == "ribbed" {
            let n = (((to - from) * 0.42 / 6.5) as usize).min(15);
            let step = (to - from) * 0.5 / n.max(1) as f64;
            for i in 0..n {
                let x = from + (to - from) * 0.12 + i as f64 * step;
                let s = self.turned(&[[r * 0.9, x], [r * 1.42, x + 0.5], [r * 1.42, x + 2.2], [r * 0.9, x + 2.7], [r * 0.9, x]], at, To::Ahead);
                self.add(bone, "Barrel", s);
            }
        }
    }

    /// A sight and light rail: a low bar with a dovetailed edge, slots across it at one spacing. `to`: the way it looks.
    pub fn rail(&mut self, bone: &'static str, mat: &'static str, x: P, at: P, to: To) {
        const STEP: f64 = 10.;
        const TOOTH: f64 = 5.4;
        let n = ((x[1] - x[0] + STEP - TOOTH) / STEP).floor().max(1.) as usize;
        let from = x[0] + ((x[1] - x[0]) - (n as f64 * STEP - (STEP - TOOTH))) / 2.;
        let turn = match to { To::Up => 0., To::Left => -90., To::Right => 90., _ => 180. };
        let set = |s: Shape| swung(s, [0., at[0], at[1]], 0, turn);
        let (y, z) = (at[0], at[1]);
        // Its foot and the floor of the slots, then the teeth with their slanted sides.
        let foot = self.drawn(&[[y - 7.8, z - 1., 0.], [y + 7.8, z - 1., 0.], [y + 7.8, z + 3.2, 0.3], [y - 7.8, z + 3.2, 0.3]], &[], x, 0.5);
        self.add(bone, mat, set(foot));
        let side = [[y - 7.8, z + 2.6, 0.], [y + 7.8, z + 2.6, 0.], [y + 10.6, z + 5.1, 0.], [y + 8.2, z + 7.6, 0.], [y - 8.2, z + 7.6, 0.], [y - 10.6, z + 5.1, 0.]];
        for i in 0..n {
            let a = from + i as f64 * STEP;
            let tooth = self.drawn(&side, &[], [a, a + TOOTH], 0.45);
            self.rubbed(bone, mat, 0.3, set(tooth));
        }
    }

    /// The head of a screw that stands out of a side: with a slot, or six-sided inside.
    pub fn screw(&mut self, bone: &'static str, at: Q, to: To, r: f64, hex: bool, turn: f64) {
        let h = r * 0.42;
        let head = self.turned(&[[0., -0.6], [r, -0.6], [r, h * 0.55], [r * 0.80, h], [0., h]], [0.; 3], To::Up);
        let tool = if hex { self.turned_by(&[[0., h - r * 0.42], [r * 0.52, h - r * 0.42], [r * 0.52, h + 1.], [0., h + 1.]], [0.; 3], To::Up, 6) } else { self.block([-r * 1.2, -r * 0.13, h - r * 0.34], [r * 1.2, r * 0.13, h + 1.], 0.) };
        let s = swung(cut(head, vec![tool]), [0.; 3], 2, turn);
        let s = match to { To::Left => swung(s, [0.; 3], 0, -90.), To::Right => swung(s, [0.; 3], 0, 90.), To::Down => swung(s, [0.; 3], 0, 180.), To::Ahead => swung(s, [0.; 3], 1, 90.), To::Back => swung(s, [0.; 3], 1, -90.), To::Up => s };
        self.rubbed(bone, "Bright", 0.35, shift(s, at));
    }

    /// Pins right through, a hair proud of both sides.
    pub fn pins(&mut self, bone: &'static str, half: f64, at: &[Q]) {
        for [x, z, r] in at {
            let p = self.turned(&[[0., -half - 0.45], [r * 0.72, -half - 0.45], [*r, -half + 0.1], [*r, half - 0.1], [r * 0.72, half + 0.45], [0., half + 0.45]], [*x, 0., *z], To::Left);
            // Of the gun's own steel, as blue as what it is in: a bright one is a white dot from afar.
            self.rubbed(bone, "Steel", 0.1, p);
        }
    }

    /// A round thickening on both sides where a pin goes through, `proud` of a side `half` from the middle.
    pub fn bosses(&mut self, bone: &'static str, mat: &'static str, half: f64, proud: f64, at: &[Q]) {
        for [x, z, r] in at { for (s, to) in [(1., To::Left), (-1., To::Right)] {
            let p = self.turned_by(&[[0., -1.], [*r, -1.], [*r, proud - 0.5], [r - 0.5, proud], [0., proud]], [*x, s * half, *z], to, if self.fine.seg > 1 { 32 } else { 14 });
            self.rubbed(bone, mat, 0.2, p);
        } }
    }

    /// Letters and numbers cut into a side and filled, as a maker marks one, in the tool's own sans letters. They stand a hair
    /// off it, so that no picture's pixels show in them. `at`: where the first begins, as one reads it, `y`: the side, right
    /// ones below 0; `size`: how high a capital is.
    pub fn stamp(&mut self, bone: &'static str, mat: &'static str, words: &str, at: P, y: f64, size: f64) {
        if self.fine.loft < 20 { return }
        let Ok(letters) = crate::model::text::text(words, size, "sans", 1.6, 0., 0.) else { return };
        let ahead = if y > 0. { -1. } else { 1. };
        let near = size * if self.fine.seg > 1 { 0.008 } else { 0.08 };
        let put = |l: &Vec<P>| -> Vec<Q> {
            let mut l: Vec<Q> = plain(l, near).iter().map(|q| [at[0] + ahead * q[0], at[1] + q[1], 0.]).collect();
            if ahead < 0. { l.reverse() }
            l
        };
        for (outer, holes) in &letters {
            let s = self.mill(&put(outer), &holes.iter().map(put).collect::<Vec<_>>(), if y > 0. { [y - 0.3, y + 0.08] } else { [y - 0.08, y + 0.3] }, 0.);
            self.add(bone, mat, s);
        }
    }

    /// A trigger on its pin, `at`. `look`: "curved" for a finger; "hooked", far round it; "flat" with a foot; "bladed", with a
    /// thin one let into its face; "thin", one of an old gun.
    pub fn trigger(&mut self, parent: &'static str, at: P, long: f64, look: &str) {
        self.joint("trigger", parent, [at[0], 0., at[1]]);
        let [x, z] = at;
        let k = long / 22.;
        let to = |l: &[Q]| -> Vec<Q> { l.iter().map(|[a, b, r]| [x + a * k, z + b * k, r * k]).collect() };
        let l = match look {
            "flat" => to(&[[-4., 3., 1.5], [4.6, 3., 1.5], [4.4, -6., 8.], [5.4, -20.6, 1.4], [2.6, -23., 1.4], [0.2, -19., 5.], [-1.6, -6., 8.]]),
            "hooked" => to(&[[-4., 3., 1.5], [4.4, 3., 1.5], [2.6, -5., 6.], [0.8, -11.4, 8.], [2.8, -17.4, 6.], [7.8, -20.4, 1.2], [6.2, -23.4, 1.4], [0., -20.6, 6.], [-3.8, -12., 8.], [-2.8, -4., 6.]]),
            _ => to(&[[-4., 3., 1.5], [4.2, 3., 1.5], [3.4, -5., 6.], [2.0, -11., 9.], [3.0, -17., 6.], [6.2, -20.8, 1.2], [4.0, -23.4, 1.2], [-0.6, -19.4, 5.], [-2.4, -12., 9.], [-2.6, -5., 6.]]),
        };
        let w = match look { "thin" => 2.4, "flat" => 3.8, _ => 3.4 };
        let t = self.mill(&l, &[], [-w, w], 0.8 * k);
        self.rubbed("trigger", "Bright", 0.9, t);
        if look == "bladed" {
            let blade = self.mill(&to(&[[1., -5., 0.], [4.4, -5.4, 2.], [3.2, -11., 6.], [3.9, -16., 3.], [5., -18.4, 0.6], [1., -17., 0.]]), &[], [-1.1, 1.1], 0.4);
            self.rubbed("trigger", "Steel", 0.8, blade);
        }
    }

    /// A bow bent in one sweep: each corner of radius 6 and up goes over into its sides by degrees, so none is seen in it.
    pub fn bow(&self, l: &[Q]) -> Vec<Q> {
        let n = l.len();
        let mut out: Vec<Q> = Vec::new();
        for i in 0..n {
            let (a, b, c) = (l[(i + n - 1) % n], l[i], l[(i + 1) % n]);
            if b[2] < 6. { out.push(b); continue }
            // From how far off it begins to turn: no more than half way to the next one.
            let to = |p: Q| { let d = [p[0] - b[0], p[1] - b[1]]; let k = d[0].hypot(d[1]); let back = (b[2] * 1.9).min(k * 0.5) / k; [b[0] + d[0] * back, b[1] + d[1] * back] };
            let (from, end) = (to(a), to(c));
            let (u, v) = ([b[0] - from[0], b[1] - from[1]], [end[0] - b[0], end[1] - b[1]]);
            let turn = (u[0] * v[1] - u[1] * v[0]).atan2(dot(u, v)).abs().to_degrees();
            let k = (turn / (self.fine.turn * 0.42)).ceil().max(2.) as usize;
            for j in 0..=k {
                let t = j as f64 / k as f64;
                let p: P = std::array::from_fn(|x| from[x] * (1. - t) * (1. - t) + b[x] * 2. * t * (1. - t) + end[x] * t * t);
                if out.last().is_none_or(|q| (q[0] - p[0]).hypot(q[1] - p[1]) > 0.05) { out.push([p[0], p[1], 0.]) }
            }
        }
        if out.len() > 1 && (out[0][0] - out[out.len() - 1][0]).hypot(out[0][1] - out[out.len() - 1][1]) < 0.05 { out.pop(); }
        out
    }

    /// The bow round a trigger: outline and hole, from the side.
    pub fn guard(&mut self, bone: &'static str, mat: &'static str, outer: &[Q], hole: &[Q], half: f64) {
        let g = self.mill(&self.bow(outer), &[self.bow(hole)], [-half, half], (half * 0.42).min(1.5));
        self.rubbed(bone, mat, 0.25, g);
    }

    /// Rings of a pistol grip that leans back from `top` by `lean` degrees, `long` down.
    pub fn grip_rings(&self, top: P, lean: f64, long: f64, size: P, square: f64, per: usize) -> Vec<Ring> {
        let (s, c) = lean.to_radians().sin_cos();
        let at = |d: f64, k: f64, w: f64, l: f64, ahead: f64| ring([top[0] - s * d + ahead, top[1] - c * d], size[0] * k, size[1] * w, square, -lean * l);
        let l = [at(0., 1.02, 0.86, 0.35, 0.), at(long * 0.14, 0.95, 0.90, 0.7, -0.8), at(long * 0.32, 0.965, 1.0, 0.95, -0.4), at(long * 0.52, 1.0, 1.05, 1., 0.), at(long * 0.72, 0.965, 1.02, 1., 0.3), at(long * 0.90, 0.985, 0.98, 1., 0.), at(long, 1.02, 0.98, 1., 0.)];
        through(&l, if self.fine.seg > 1 { 5 } else { per })
    }

    /// A grip of two panels let in between metal straps that show down its back, its front and round its foot. It begins at
    /// `seam` (from its front to its back, x, z, r), the line its frame ends at too, so neither lies on the other. `half`: half as
    /// broad as the straps.
    #[allow(clippy::too_many_arguments)]
    pub fn inlet(&mut self, bone: &'static str, wood: &'static str, strap: &'static str, used: f32, rings: &[Ring], seam: &[Q], half: f64) {
        let (a, c) = (seam[0], seam[seam.len() - 1]);
        // Drawn in as it comes out, a small round would turn inside out: its two ends are corners.
        let line: Vec<Q> = seam.iter().map(|q| if q[2] < 6. { [q[0], q[1], 0.] } else { *q }).collect();
        let below = [&line[..], &[[-160., c[1], 0.], [-160., -170., 0.], [40., -170., 0.], [40., a[1], 0.]]].concat();
        let metal = keep(self.loft(rings, [0., 2.8]), self.mill(&below, &[], [-half, half], 0.));
        self.rubbed(bone, strap, 0.6, metal);
        let body = self.loft(&rings.iter().map(|r| r.out(0.35)).collect::<Vec<_>>(), [0., 2.8]);
        let l = self.trace(&below);
        for s in [1., -1.] { let tool = self.drafted(&l, [(half - 0.2) * s, 32. * s], 0.03); self.rubbed(bone, wood, used, keep(body.clone(), tool)) }
    }

    /// Scales let onto the sides of a grip: what is inside `outline` of the grip stood out by `out`.
    pub fn scales(&mut self, bone: &'static str, g: &Gun, rings: &[Ring], out: f64, outline: &[Q]) {
        let mat = g.hand();
        let big: Vec<Ring> = rings.iter().map(|r| r.out(out)).collect();
        let body = self.loft(&big, [0., 0.]);
        // Its edge slants in as it comes out, so it catches the light all round.
        let wide = rings.iter().fold(0f64, |m, r| m.max(r.wide));
        let l = self.trace(outline);
        for s in [1., -1.] {
            let tool = self.drafted(&l, [wide * 0.78 * s, (wide + out + 2.) * s], 0.5);
            self.rubbed(bone, mat, 0.8, keep(body.clone(), tool));
        }
    }

    /// A magazine as it is seen when it is out: its body with pressed ribs, a foot, and the first rounds between its lips.
    /// `path`: rings from the mouth down; it goes with the joint "magazine", which leaves along it.
    #[allow(clippy::too_many_arguments)]
    pub fn magazine(&mut self, parent: &'static str, rings: &[Ring], round: P, foot: Q, mat: &'static str, ribs: bool) {
        let top = rings[0];
        self.joint("magazine", parent, top.at);
        let body = self.loft(rings, [0., 0.]);
        let n = rings.len();
        let body = if ribs {
            // Two hollows down each side.
            let line = |k: f64, w: f64, s: f64| -> Shape {
                let l: Vec<Ring> = (1..n - 1).map(|i| { let r = rings[i]; let (sn, c) = r.lean.to_radians().sin_cos(); Ring { at: [r.at[0] + c * r.long * k, s * (r.wide + 1.0), r.at[2] + sn * r.long * k], long: w, wide: 1.7, square: 2., lean: r.lean, egg: 0. } }).collect();
                Bench { fine: Fine { loft: if self.fine.seg > 1 { 12 } else { 8 }, ..self.fine }, ..Bench::new("game") }.loft(&l, [1., 1.])
            };
            cut(body, [1., -1.].iter().flat_map(|s| [line(0.36, 1.9, *s), line(-0.30, 1.9, *s)]).collect())
        } else { body };
        self.rubbed("magazine", mat, 0.35, body);
        let last = rings[n - 1];
        let (sn, c) = last.lean.to_radians().sin_cos();
        let down = |d: f64| [last.at[0] + sn * d, last.at[1], last.at[2] - c * d];
        // Its foot: how deep, and how much larger than the body ahead and to the sides.
        let base = |d: f64, o: f64| Ring { at: down(d), long: last.long + foot[1] + o, wide: last.wide + foot[2] + o, ..last };
        let foot_ = self.loft(&[base(-0.4, -0.5), base(foot[0], 0.)], [0.6, 1.4]);
        self.rubbed("magazine", "Polymer", 0.5, foot_);
        if round[0] > 0. {
            // Brass case, copper-coloured nose, lying nose ahead in the mouth, the next one under it at the other side.
            let (sn, c) = top.lean.to_radians().sin_cos();
            let (r, long) = (round[0], round[1]);
            for i in 0..2 {
                let d = r * 0.35 - i as f64 * r * 1.55;
                let y = top.wide * 0.30 * if i == 0 { 1. } else { -1. };
                let from = -long * 0.52;
                let at = [top.at[0] - sn * d + c * from, y, top.at[2] + c * d + sn * from];
                let prof = [[0., 0.], [r, 0.], [r * 0.99, long * 0.62], [r * 0.78, long * 0.69], [r * 0.70, long * 0.80], [r * 0.44, long * 0.93], [0., long]];
                let s = swung(self.turned_by(&prof, at, To::Ahead, if self.fine.seg > 1 { 32 } else { 10 }), at, 1, -top.lean);
                self.add("magazine", "Brass", s);
            }
        }
    }

    /// A notch behind and a post ahead, each with its spots to aim by.
    pub fn sights(&mut self, bone: &'static str, back: Q, front: Q, wide: f64, spots: bool) {
        let [x, z, h] = back;
        let l = [[x, z - 1., 0.], [x + 13., z - 1., 0.], [x + 12., z + h * 0.45, 1.], [x + 4., z + h, 1.], [x, z + h, 0.5]];
        let b = cut(self.mill(&l, &[], [-wide / 2., wide / 2.], 0.6), vec![self.block([x - 2., -1.7, z + h * 0.36], [x + 15., 1.7, z + h + 2.], 0.)]);
        self.rubbed(bone, "Steel", 0.5, b);
        let [x1, z1, h1] = front;
        let l = [[x1, z1 - 1., 0.], [x1 + 12., z1 - 1., 0.], [x1 + 9.5, z1 + h1 * 0.6, 2.], [x1 + 3.5, z1 + h1, 0.6], [x1, z1 + h1, 0.4]];
        let f = self.mill(&l, &[], [-1.75, 1.75], 0.4);
        self.rubbed(bone, "Steel", 0.6, f);
        if spots {
            for (x, y, z) in [(x, -wide * 0.27, z + h * 0.62), (x, wide * 0.27, z + h * 0.62), (x1, 0., z1 + h1 * 0.68)] {
                let d = self.turned(&[[0., -0.5], [1.0, -0.5], [1.0, 0.12], [0.8, 0.2], [0., 0.2]], [x, y, z], To::Back);
                self.add(bone, "Mark", d);
            }
        }
    }

    /// Slanted cuts for the fingers in both sides of a slide or a bolt.
    pub fn ridges(&self, x: P, z: P, y: f64, step: f64, slant: f64, deep: f64) -> Vec<Shape> {
        let n = ((x[1] - x[0]) / step).round().max(1.) as usize;
        (0..n).flat_map(|i| {
            let a = x[0] + i as f64 * step;
            let w = step * 0.46;
            let l = [[a, z[0], 0.], [a + w, z[0], 0.], [a + w + slant, z[1], 0.], [a + slant, z[1], 0.]];
            [self.mill(&l, &[], [y - deep, y + 3.], 0.), self.mill(&l, &[], [-y - 3., -y + deep], 0.)]
        }).collect()
    }
}
