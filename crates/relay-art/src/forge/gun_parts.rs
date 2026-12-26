//! What several guns have: barrels, rails, screws and pins, triggers and their guards, grips, magazines, sights, stocks.

use super::gun::Gun;
use super::gun_bench::*;
use crate::recipe::Shape;

/// How a barrel looks from outside.
pub struct Barrel { pub from: f64, pub to: f64, pub r: f64, pub bore: f64, pub y: f64, pub z: f64 }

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
        let side = [[y - 7.8, z + 2.6, 0.], [y + 7.8, z + 2.6, 0.], [y + 10.6, z + 5.1, 0.], [y + 8.4, z + 7.6, 0.], [y - 8.4, z + 7.6, 0.], [y - 10.6, z + 5.1, 0.]];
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
            self.rubbed(bone, "Barrel", 0.3, p);
        }
    }

    /// A trigger on its pin, its face hollowed for a finger. `at`: the pin.
    pub fn trigger(&mut self, parent: &'static str, at: P, long: f64, thin: bool) {
        self.joint("trigger", parent, [at[0], 0., at[1]]);
        let [x, z] = at;
        let k = long / 22.;
        let l = [[-4., 3., 1.5], [4.2, 3., 1.5], [3.4, -5., 6.], [2.0, -11., 9.], [3.0, -17., 6.], [6.2, -20.8, 1.2], [4.0, -23.4, 1.2], [-0.6, -19.4, 5.], [-2.4, -12., 9.], [-2.6, -5., 6.]].map(|[a, b, r]| [x + a * k, z + b * k, r * k]);
        let w = if thin { 2.4 } else { 3.4 };
        let t = self.mill(&l, &[], [-w, w], 0.8 * k);
        self.rubbed("trigger", "Bright", 0.9, t);
        // Where the first finger lies on it, in the hollow of its front.
        self.point("finger", "trigger", [x + 2.0 * k, 0., z - 13. * k]);
    }

    /// The bow round a trigger: outline and hole, from the side.
    pub fn guard(&mut self, bone: &'static str, mat: &'static str, outer: &[Q], hole: &[Q], half: f64) {
        // Its bends run into one another, as a bow's do.
        let bent = |l: &[Q]| -> Vec<Q> { l.iter().map(|p| if p[2] >= 5. { [p[0], p[1], 60.] } else { *p }).collect() };
        let fine = Bench { fine: if self.fine.turn > 30. { self.fine } else { Fine { turn: self.fine.turn.min(8.), arc: self.fine.arc.min(0.035), ..self.fine } }, ..Bench::new("game") };
        let g = fine.mill(&bent(outer), &[bent(hole)], [-half, half], (half * 0.42).min(1.5));
        self.rubbed(bone, mat, 0.25, g);
    }

    /// Rings of a pistol grip that leans back from `top` by `lean` degrees, `long` down.
    pub fn grip_rings(&self, top: P, lean: f64, long: f64, size: P, square: f64) -> Vec<Ring> {
        let (s, c) = lean.to_radians().sin_cos();
        let at = |d: f64, k: f64, w: f64, l: f64, ahead: f64| ring([top[0] - s * d + ahead, top[1] - c * d], size[0] * k, size[1] * w, square, -lean * l);
        let l = [at(0., 1.02, 0.86, 0.35, 0.), at(long * 0.14, 0.95, 0.90, 0.7, -0.8), at(long * 0.32, 0.965, 1.0, 0.95, -0.4), at(long * 0.52, 1.0, 1.05, 1., 0.), at(long * 0.72, 0.965, 1.02, 1., 0.3), at(long * 0.90, 0.985, 0.98, 1., 0.), at(long, 1.02, 0.98, 1., 0.)];
        through(&l, if self.fine.seg > 1 { 5 } else { 2 })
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
            // Two hollows down each side; on what comes apart they end over its ribs.
            let drawn = self.apart && mat == "Polymer";
            let end = if drawn { (n - 1) * 11 / 20 } else { n - 1 };
            let line = |k: f64, w: f64, s: f64| -> Shape {
                let l: Vec<Ring> = (1..end).map(|i| { let r = rings[i]; let (sn, c) = r.lean.to_radians().sin_cos(); Ring { at: [r.at[0] + c * r.long * k, s * (r.wide + 1.0), r.at[2] + sn * r.long * k], long: w, wide: 1.7, square: 2., lean: r.lean, egg: 0. } }).collect();
                Bench { fine: Fine { loft: if self.fine.seg > 1 { 12 } else { 8 }, ..self.fine }, ..Bench::new("game") }.loft(&l, [1., 0.])
            };
            let mut t: Vec<Shape> = [1., -1.].iter().flat_map(|s| [line(0.36, 1.9, *s), line(-0.30, 1.9, *s)]).collect();
            // A moulded one has ribs to pull it by between them, low down.
            if mat == "Polymer" && !drawn { for i in 0..4 {
                let (at, k) = ((n - 1) as f64 * (0.52 + 0.11 * i as f64), 0.);
                let (a, f) = (rings[at as usize], at.fract());
                let b = rings[(at as usize + 1).min(n - 1)];
                let mid = |p: f64, q: f64| p + (q - p) * f;
                let (c, z, l) = (mid(a.at[0], b.at[0]), mid(a.at[2], b.at[2]), mid(a.long, b.long));
                for s in [1., -1.] {
                    let y = if s > 0. { [a.wide - 0.9, 40.] } else { [-40., 0.9 - a.wide] };
                    t.push(swung(self.block([c + l * (k - 0.72), y[0], z - 1.7], [c + l * (k + 0.74), y[1], z + 1.7], 0.), [c, 0., z], 1, -mid(a.lean, b.lean)));
                }
            } }
            if drawn { for i in 0..4 {
                // Ribs that stand out of it, round at their ends.
                let r = rings[((n - 1) as f64 * 0.62) as usize + i];
                for s in [1., -1.] {
                    let rib = self.mill(&rect(r.at[0] - r.long * 0.66, r.at[2] - 1.7, r.at[0] + r.long * 0.66, r.at[2] + 1.7, 1.7), &[], if s > 0. { [r.wide - 1.2, r.wide + 0.8] } else { [-r.wide - 0.8, 1.2 - r.wide] }, 0.5);
                    self.rubbed("magazine", mat, 0.6, swung(rib, r.at, 1, -r.lean));
                }
            } }
            cut(body, t)
        } else { body };
        self.rubbed("magazine", mat, 0.35, body);
        let last = rings[n - 1];
        let (sn, c) = last.lean.to_radians().sin_cos();
        let down = |d: f64| [last.at[0] + sn * d, last.at[1], last.at[2] - c * d];
        // Its foot: how deep, and how much larger than the body ahead and to the sides.
        let base = |d: f64, o: f64| Ring { at: down(d), long: last.long + foot[1] + o, wide: last.wide + foot[2] + o, ..last };
        let foot_ = self.loft(&[base(-0.4, -0.5), base(foot[0], 0.)], [0.6, 1.4]);
        self.rubbed("magazine", if mat == "Gear" { "Gear" } else { "Polymer" }, 0.5, foot_);
        if round[0] > 0. {
            // Brass case, copper-coloured nose, lying nose ahead in the mouth, the next one under it at the other side.
            let (sn, c) = top.lean.to_radians().sin_cos();
            let (r, long) = (round[0], round[1]);
            for i in 0..2 {
                let d = r * 0.35 - i as f64 * r * 1.55;
                let y = top.wide * 0.30 * if i == 0 { 1. } else { -1. };
                let from = -long * 0.52;
                let at = [top.at[0] - sn * d + c * from, y, top.at[2] + c * d + sn * from];
                let prof = [[0., 0.], [r * 0.94, 0.], [r, long * 0.02], [r * 0.99, long * 0.62], [r * 0.80, long * 0.68], [r * 0.72, long * 0.80], [r * 0.46, long * 0.92], [r * 0.14, long * 0.99], [0., long]];
                let s = swung(self.turned_by(&prof, at, To::Ahead, if self.fine.seg > 1 { 20 } else { 10 }), at, 1, -top.lean);
                self.add("magazine", "Brass", s);
            }
        }
    }

    /// A notch behind and a post ahead, each with its spots to aim by.
    pub fn sights(&mut self, bone: &'static str, back: Q, front: Q, wide: f64, spots: bool) {
        if self.apart { return self.footed(bone, back, front, wide, spots) }
        let [x, z, h] = back;
        let l = [[x, z - 1., 0.], [x + 13., z - 1., 0.], [x + 12., z + h * 0.45, 1.], [x + 4., z + h, 1.], [x, z + h, 0.5]];
        let b = cut(self.mill(&l, &[], [-wide / 2., wide / 2.], 0.6), vec![self.block([x - 2., -1.7, z + h * 0.36], [x + 15., 1.7, z + h + 2.], 0.)]);
        self.rubbed(bone, "Gear", 0.5, b);
        let [x1, z1, h1] = front;
        let l = [[x1, z1 - 1., 0.], [x1 + 12., z1 - 1., 0.], [x1 + 9.5, z1 + h1 * 0.6, 2.], [x1 + 3.5, z1 + h1, 0.6], [x1, z1 + h1, 0.4]];
        let f = self.mill(&l, &[], [-1.75, 1.75], 0.4);
        self.rubbed(bone, "Gear", 0.6, f);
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
