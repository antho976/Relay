//! Guns for two hands: the rifle, the shotgun, the submachine gun, the sniper's rifle and one that never was.

use super::gun::Gun;
use super::gun_bench::*;
use super::gun_fit::Mounts;
use super::gun_parts::Barrel;
use crate::recipe::Shape;

impl Bench {
    /// The end of a wooden stock, whose last ring this is: a thin line of metal and a pad. Where a strap goes on it.
    pub(super) fn butt(&mut self, last: Ring) -> Q {
        let e = last.at[0];
        let at = |d: f64, o: f64| Ring { at: [e - d, 0., last.at[2]], ..last.out(o) };
        let line = self.loft(&[at(-0.4, 0.5), at(2.6, 0.5)], [0., 0.]);
        self.add("gun", "Steel", line);
        let pad = self.loft(&[at(2.6, 0.2), at(8., 0.4), at(15., -0.6)], [0., 4.]);
        let pad = cut(pad, (0..7).map(|i| self.block([e - 30., -40., last.at[2] - last.long + 12. + i as f64 * last.long * 0.27], [e - 17.4, 40., last.at[2] - last.long + 14.6 + i as f64 * last.long * 0.27], 0.)).collect());
        self.rubbed("gun", "Rubber", 0.5, pad);
        [e + 60., 0., last.at[2] - last.long * 0.72]
    }

    /// What goes to the shoulder. `x`, `z`: where it leaves the receiver, `h` half as high as that is there, `long` to its
    /// end; `drop`: how far a wooden one falls away from the barrel's line, 1 for a shotgun's.
    pub(super) fn stock(&mut self, g: &Gun, x: f64, z: f64, h: f64, long: f64, drop: f64) -> Q {
        let e = x - long;
        let hard = if g.grip == "wood" || g.grip == "ivory" { g.hand() } else { "Polymer" };
        match g.stock.as_str() {
            "none" => {
                let cap = self.drawn(&rect(-14., z - h, 14., z + h, 5.), &[], [x - 7., x], 1.6);
                self.rubbed("gun", "Steel", 0.3, cap);
                let eye = self.wire(&(0..14).map(|i| { let (s, c) = (i as f64 / 14. * std::f64::consts::TAU).sin_cos(); [x - 10. - 6. * c, 0., z - 2. + 9. * s] }).collect::<Vec<_>>(), 2., true);
                self.rubbed("gun", "Steel", 0.6, eye);
            }
            "wire" => {
                // Two pressed struts with slots in them, a brace under, a plate for the shoulder; it folds at a block with a pin.
                let hub = self.block([x - 16., -13., z - h * 0.9], [x + 1., 13., z + h * 0.9], 2.4);
                self.rubbed("gun", "Steel", 0.3, hub);
                let pin = self.turned(&[[0., 0.], [3.4, 0.], [4., 0.6], [4., 2.6], [3., 3.4], [0., 3.4]], [x - 8., 0., z + h * 0.9 - 0.4], To::Up);
                self.rubbed("gun", "Bright", 0.4, pin);
                let (a, c) = (x - 13., e + 8.);
                let third = (a - c - 34.) / 3.;
                let slots: Vec<Vec<Q>> = (0..3).map(|i| { let p = c + 20. + i as f64 * third; rect(p, z + 2.4, p + third - 8., z + 6.6, 2.) }).collect();
                for s in [1., -1.] {
                    let strut = self.mill(&[[a, z + 9.6, 1.5], [c - 4., z + 8.6, 2.], [c - 4., z - 0.6, 3.], [c + 14., z - 0.2, 5.], [a, z - 0.6, 1.5]], &slots, if s > 0. { [8.4, 12.4] } else { [-12.4, -8.4] }, 0.9);
                    self.rubbed("gun", "Steel", 0.45, strut);
                }
                let brace = self.mill(&[[c + 96., z + 6., 3.], [c + 78., z + 6., 3.], [c - 2., z - 74., 4.], [c - 2., z - 88., 3.], [c + 6., z - 88., 5.], [c + 98., z - 0.6, 5.]], &[vec![[c + 77., z - 1.6, 3.], [c + 7., z - 71., 3.], [c + 9.6, z - 77., 2.], [c + 84., z - 3.4, 2.]]], [-4., 4.], 1.2);
                self.rubbed("gun", "Steel", 0.4, brace);
                for d in [84., 14.] { let rung = self.rod([c + d, -8.8, z + 4.4], To::Left, 2.6, 17.6, 0.2); self.add("gun", "Bright", rung) }
                let plate = self.drawn(&rect(-13.4, z - 90., 13.4, z + 14., 6.), &[], [c - 5., c], 1.4);
                self.rubbed("gun", "Steel", 0.5, plate);
                self.pad(c - 4.6, z - 91., z + 15., 14.2);
            }
            "classic" => {
                // Wood drawn back from the receiver: a wrist, a comb, and a butt with a pad.
                let k = [ring([x + 2., z - 1.], h, 15.5, 3.4, 90.), ring([x - long * 0.10, z - 4. * drop], h * 0.88, 14.6, 2.8, 93.), ring([x - long * 0.23, z - 14. * drop], h * 0.86, 14.6, 2.4, 96.), ring([x - long * 0.38, z - 26. * drop], h * 1.12, 16.4, 2.3, 96.), ring([x - long * 0.62, z - 39. * drop], h * 1.6, 18.6, 2.3, 94.), ring([x - long * 0.86, z - 48. * drop], h * 2.02, 19.8, 2.4, 91.), ring([e, z - 51. * drop], h * 2.2, 20.2, 2.4, 90.)];
                let rings = through(&k, if self.fine.seg > 1 { 6 } else { 3 });
                let body = self.loft(&rings, [0., 0.]);
                self.rubbed("gun", if g.grip == "polymer" { "Wood" } else { g.hand() }, 0.6, body);
                self.butt(rings[rings.len() - 1]);
            }
            "skeleton" => {
                // Milled out of one plate, its cheek rest and its pad on it.
                let top = z + h * 0.55;
                let c = top - 12.6;
                // The tube that holds the spring, turned, with a collar and a nut where it goes into the receiver.
                let tube = self.turned(&[[0., e + 6.], [11.6, e + 6.], [12.6, e + 7.], [12.6, x - 22.], [13.4, x - 21.], [13.4, x - 14.], [12.6, x - 13.], [12.6, x - 11.], [15.6, x - 10.], [15.6, x - 1.4], [14.4, x], [0., x]], [0., 0., c], To::Ahead);
                let bites = (0..8).map(|i| swung(self.block([x - 11., -1.8, c + 13.4], [x - 5., 1.8, c + 18.], 0.), [0., 0., c], 0, i as f64 * 45. + 22.5)).collect();
                self.rubbed("gun", "Alloy", 0.4, cut(tube, bites));
                // One strut from under it to the foot, moulded, waisted; its sides hollowed so that it is a rib with two flanges.
                let outer = [[x - 26., c - 6., 5.], [x - 26., z - h - 7., 9.], [x - 58., z - h - 13., 24.], [e + 58., z - 72., 30.], [e + 24., z - 101., 12.], [e + 3., z - 101., 7.], [e + 3., top + 2., 7.], [e + 25., top + 2., 7.], [e + 25., c - 9., 5.]];
                let hole = [[x - 46., c - 20., 9.], [x - 62., z - h - 3., 12.], [e + 52., z - 56., 22.], [e + 27., z - 77., 9.], [e + 27., c - 20., 8.]];
                let web = self.mill(&outer, &[hole.to_vec()], [-11.4, 11.4], 4.2);
                let mut t = Vec::new();
                for s in [1., -1.] {
                    let y = |d: f64| if s > 0. { [11.4 - d, 30.] } else { [-30., -11.4 + d] };
                    t.push(self.mill(&[[x - 66., z - h - 7.2, 3.], [e + 60., z - 63.6, 8.], [e + 57., z - 67.4, 3.], [x - 64., z - h - 10.6, 3.]], &[], y(2.2), 0.));
                    t.push(self.mill(&rect(e + 11., z - 92., e + 17., c - 24., 3.), &[], y(2.2), 0.));
                }
                // A strap goes through its foot.
                t.push(self.mill(&rect(e + 9., c - 17., e + 19., c - 14., 1.5), &[], [-30., 30.], 0.));
                self.rubbed("gun", hard, 0.45, cut(web, t));
                let rest = self.loft(&through(&[ring([e + 30., top + 0.6], 5., 12., 3., 90.), ring([e + 74., top + 3.4], 8., 14.8, 2.8, 90.), ring([x - 66., top + 0.6], 5., 11.8, 3., 90.)], if self.fine.seg > 1 { 6 } else { 3 }), [3., 3.]);
                self.rubbed("gun", "Rubber", 0.7, rest);
                for (s, to) in [(1., To::Left), (-1., To::Right)] {
                    // Two bolts through the clamp, and the socket a strap's stud is pushed into.
                    for d in [32., 40.] { self.screw("gun", [x - d, s * 11.2, z - h - 3.2], to, 2.6, true, 0.) }
                    let cup = self.turned(&[[3.4, 0.], [5.6, 0.], [5.6, 0.7], [5., 1.2], [3.8, 1.2], [3.4, 0.8], [3.4, 0.]], [e + 14., s * 11.1, z - 95.5 + 0.], to);
                    self.rubbed("gun", "Bright", 0.3, cup);
                    let deep = self.turned(&[[0., 0.], [3.5, 0.], [3.5, 0.3], [0., 0.3]], [e + 14., s * 11.2, z - 95.5], to);
                    self.add("gun", "Dark", deep);
                }
                self.pad(e + 4., z - 106., top + 6., 14.);
            }
            _ => {
                // A tube with a stock that slides on it.
                let tube = self.turned(&[[0., x - long * 0.62], [13., x - long * 0.62], [14.4, x - long * 0.62 + 2.], [14.4, x - 10.], [17.2, x - 9.], [17.2, x - 1.], [14., x + 1.], [0., x + 1.]], [0., 0., z], To::Ahead);
                self.rubbed("gun", "Steel", 0.4, tube);
                let nut: Vec<Shape> = (0..6).map(|i| swung(self.block([x - 12., -2.2, z + 15.4], [x - 4., 2.2, z + 20.], 0.), [0., 0., z], 0, i as f64 * 60.)).collect();
                let ring_ = cut(self.turned(&[[13., x - 9.6], [18.6, x - 9.6], [18.6, x - 2.4], [13., x - 2.4], [13., x - 9.6]], [0., 0., z], To::Ahead), nut);
                self.add("gun", "Steel", ring_);
                let a = x - long * 0.26;
                let outer = [[a, z + 19., 6.], [e + 4., z + 21., 5.], [e + 4., z - 92., 5.], [e + 20., z - 95., 8.], [e + 44., z - 56., 22.], [a - 24., z - 27., 12.], [a, z - 22., 5.]];
                let hole = [[e + 24., z - 22., 5.], [e + 24., z - 71., 6.], [e + 47., z - 41., 12.], [a - 58., z - 24.5, 4.]];
                let body = self.mill(&outer, &[hole.to_vec()], [-18.6, 18.6], 2.6);
                let mut tools: Vec<Shape> = Vec::new();
                for s in [1., -1.] {
                    let y = |d: f64| if s > 0. { [18.6 - d, 30.] } else { [-30., -18.6 + d] };
                    // Drawn in toward its foot, with a long hollow along the tube.
                    tools.push(self.mill(&[[a + 4., z - 19., 0.], [e - 4., z - 22., 0.], [e - 4., z - 120., 0.], [a + 4., z - 120., 0.]], &[], y(5.6), 0.));
                    tools.push(self.mill(&[[a - 12., z + 8., 4.], [e + 26., z + 8., 4.], [e + 26., z - 6., 4.], [a - 12., z - 6., 4.]], &[], y(1.8), 0.));
                    tools.push(self.flat(&[[e + 60., s * 20., 0.], [a + 4., s * 15.4, 0.], [a + 4., s * 40., 0.], [e + 60., s * 40., 0.]], &[], [z - 60., z + 60.], 0.));
                }
                self.rubbed("gun", hard, 0.45, cut(body, tools));
                let lever = self.mill(&[[a - 6., z - 24., 2.], [a - 44., z - 26., 2.], [a - 40., z - 35., 4.], [a - 12., z - 31., 5.]], &[], [-7., 7.], 1.2);
                self.rubbed("gun", hard, 0.6, lever);
                self.pad(e + 4., z - 92., z + 20., 16.5);
            }
        }
        // Where a strap is fixed under it.
        match g.stock.as_str() {
            "none" => [x - 13., 0., z - 12.],
            "wire" => [e + 98., 0., z - 1.],
            "classic" => [x - long * 0.62, 0., z - 39. * drop - h * 1.6 - 1.],
            "skeleton" => [e + 15., 0., z - 102.],
            _ => [e + 13., 0., z - 94.],
        }
    }

    /// What makes a moulded magazine stiff and easy to hold: bars across its lower half that stop short of a spine down each
    /// side, two lines where its halves were welded, a plate under it with the catch that holds that.
    fn moulded_ribs(&mut self, path: &dyn Fn(f64) -> Ring, long: f64) {
        let first = long * 0.40;
        let n = ((long - 18. - first) / 8.2).floor().max(1.) as usize;
        // What is hidden of a bar inside the box is not worth more sides than its corners need.
        let coarse = Bench { fine: Fine { loft: self.fine.loft.min(if self.fine.seg > 1 { 64 } else { 20 }), ..self.fine }, ..Bench::new("game") };
        let along = |r: Ring, k: f64| -> P { let (s, c) = r.lean.to_radians().sin_cos(); [r.at[0] + c * k, r.at[2] + s * k] };
        for i in 0..n {
            let d = first + i as f64 * 8.2;
            // Round its front, and round its back, up to the spine.
            let whole = if self.fine.seg > 1 { coarse.loft(&[path(d).out(0.1), path(d + 0.7).out(0.95), path(d + 3.1).out(0.95), path(d + 3.8).out(0.1)], [0., 0.]) } else { coarse.loft(&[path(d + 0.4).out(0.95), path(d + 3.5).out(0.95)], [0., 0.]) };
            let (p, q) = (along(path(d - 3.), 0.), along(path(d + 7.), 0.));
            let gap = self.mill(&[[p[0] - 4.4, p[1], 0.], [p[0] + 4.4, p[1], 0.], [q[0] + 4.4, q[1], 0.], [q[0] - 4.4, q[1], 0.]], &[], [-40., 40.], 0.);
            self.rubbed("magazine", "Polymer", 0.45, cut(whole, vec![gap]));
        }
        let (steps, round) = if self.fine.seg > 1 { (12, 12) } else { (4, 8) };
        for s in [1., -1.] {
            let spine: Vec<Ring> = (0..=steps).map(|i| { let r = path(44. + (long - 50.) * i as f64 / steps as f64); Ring { at: [r.at[0], s * (r.wide - 0.2), r.at[2]], long: 3.1, wide: 1.2, square: 4., lean: r.lean, egg: 0. } }).collect();
            let bar = Bench { fine: Fine { loft: round, ..self.fine }, ..Bench::new("game") }.loft(&spine, [0.8, 0.]);
            self.rubbed("magazine", "Polymer", 0.45, bar);
        }
        let end = path(long + 9.);
        let latch = self.turned(&[[0., -2.], [3.6, -2.], [3.6, 0.4], [3., 0.9], [0., 0.9]], [end.at[0], 0., end.at[2] - 0.6], To::Down);
        self.rubbed("magazine", "Steel", 0.5, swung(latch, end.at, 1, -end.lean));
    }

    /// Rubber for the shoulder, grooved.
    fn pad(&mut self, x: f64, low: f64, high: f64, half: f64) {
        let pad = self.drawn(&rect(-half, low, half, high, half * 0.55), &[], [x - 13., x + 0.6], 3.);
        let n = ((high - low - 16.) / 12.).floor() as usize;
        let cuts = (0..n).map(|i| self.block([x - 20., -60., low + 10. + i as f64 * 12.], [x - 10.6, 60., low + 13.8 + i as f64 * 12.], 0.)).collect();
        self.rubbed("gun", "Rubber", 0.5, cut(pad, cuts));
    }

    /// A pistol grip under a receiver, its scales on it.
    pub(super) fn handle(&mut self, g: &Gun, top: P, lean: f64, long: f64) -> Vec<Ring> {
        // Behind its top a web runs up for the fork of the hand; its back swells into the palm, and its foot is flared so the hand stays on it.
        let (s, c) = lean.to_radians().sin_cos();
        let long = long * 0.93;
        let at = |d: f64, k: f64, w: f64, l: f64, ahead: f64| ring([top[0] - s * d * long + ahead, top[1] - c * d * long], 20.4 * k, 13.6 * w, 2.7, -lean * l);
        let k = [at(0., 1.52, 0.80, 0.25, -9.6), at(0.05, 1.32, 0.84, 0.4, -6.4), at(0.11, 1.05, 0.86, 0.65, -2.4), at(0.20, 0.93, 0.90, 0.9, -0.6), at(0.36, 0.96, 1.0, 1., -0.8), at(0.55, 1.03, 1.07, 1.05, -1.2), at(0.74, 0.97, 1.02, 1., -0.2), at(0.90, 1.01, 0.99, 0.9, 0.4), at(1., 1.13, 1.03, 0.8, 0.8)];
        let rings = if self.fine.seg > 1 { through(&k, 5) } else { k.to_vec() };
        let body = self.loft(&rings, [0., 3.]);
        let mat = if g.grip == "rubber" { "Polymer" } else { g.hand() };
        self.rubbed("gun", mat, if g.grip == "wood" || g.grip == "ivory" { 0.8 } else { 0.5 }, body);
        if g.grip != "wood" && g.grip != "ivory" {
            let p = |d: f64, a: f64, r: f64| [top[0] - s * d + c * a, top[1] - c * d - s * a, r];
            self.scales("gun", g, &rings, 0.9, &[p(22., -12.5, 5.), p(22., 15., 6.), p(long - 12., 16., 6.), p(long - 12., -14., 6.), p(long * 0.5, -16., 14.)]);
        }
        rings
    }

    /// What tames the flash: a tube with long slots, or a block with ports to the sides.
    fn muzzle(&mut self, bone: &'static str, x: f64, z: f64, r: f64, bore: f64, ports: bool) -> f64 {
        let at = [0., 0., z];
        if ports {
            let e = x + 58.;
            let w = r * 1.12;
            let body = self.drawn(&[[-w, z - w * 0.7, 2.], [-w * 0.6, z - w, 2.], [w * 0.6, z - w, 2.], [w, z - w * 0.7, 2.], [w, z + w * 0.7, 2.], [w * 0.6, z + w, 2.], [-w * 0.6, z + w, 2.], [-w, z + w * 0.7, 2.]], &[], [x, e], 1.4);
            let mut t = vec![self.turned(&[[0., x - 2.], [bore + 1.2, x - 2.], [bore + 1.2, e - 1.4], [bore + 3., e + 1.], [0., e + 1.]], at, To::Ahead)];
            for i in 0..3 { let a = x + 13. + i as f64 * 14.; t.push(self.mill(&[[a, z - r * 0.56, 1.6], [a + 8., z - r * 0.56, 1.6], [a + 5., z + r * 0.56, 1.6], [a - 3., z + r * 0.56, 1.6]], &[], [-50., 50.], 0.)) }
            self.rubbed(bone, "Barrel", 0.4, cut(body, t));
            let core = self.turned(&[[0., x], [bore + 1., x], [bore + 1., x + 7.], [0., x + 7.]], at, To::Ahead);
            self.add(bone, "Dark", core);
            e
        } else {
            let e = x + 44.;
            let body = self.turned(&[[0., x], [r * 0.9, x], [r * 1.06, x + 1.4], [r * 1.06, x + 7.], [r, x + 8.], [r, e - 1.6], [r - 1.4, e], [bore + 1.6, e], [bore + 0.8, e - 1.2], [bore + 0.8, x + 6.], [0., x + 6.]], at, To::Ahead);
            let t = (0..5).map(|i| swung(self.flat(&snub(&[[x + 14., -1.6, 0.], [e - 6., -1.6, 0.], [e - 6., 1.6, 0.], [x + 14., 1.6, 0.]], 1.), &[], [z + bore * 0.4, z + r + 4.], 0.), at, 0, i as f64 * 60. - 120.)).collect();
            self.rubbed(bone, "Barrel", 0.4, cut(body, t));
            e
        }
    }
}

/// A box of a receiver, a rail all along its top, a curved magazine before the hand. The receiver's back is x = 0.
pub fn rifle(g: &Gun, b: &mut Bench) -> Mounts {
    const RAIL: f64 = 17.;
    let fore = 190. + 185. * g.length;
    let l = fore + 85. * g.length;
    let wood = matches!(g.grip.as_str(), "wood" | "ivory");
    // ---- upper receiver
    let sec = [[-13., -13., 1.], [13., -13., 1.], [15.8, -7., 2.], [15.8, 6., 4.], [10.4, 17.4, 2.], [-10.4, 17.4, 2.], [-15.8, 6., 4.], [-15.8, -7., 2.]];
    let up = b.drawn(&sec, &[], [0., 190.], 1.2);
    let mut t = vec![
        b.mill(&rect(100., -6.6, 162., 8.4, 3.), &[], [-30., -5.], 0.),
        b.mill(&rect(92., 2.6, 178., 7.4, 2.4), &[], [12., 30.], 0.),
        b.mill(&[[4., -6., 0.], [4., 8., 0.], [-2., 8., 0.], [-2., -14., 0.], [14., -14., 0.]], &[], [-30., 30.], 0.),
        // The line it parts from the lower one at, and a step under the rail.
        b.block([-2., 12.2, -13.6], [200., 20., -12.1], 0.), b.block([-2., -20., -13.6], [200., -12.2, -12.1], 0.),
        b.block([14., 11.4, 14.4], [182., 20., 20.], 0.), b.block([14., -20., 14.4], [182., -11.4, 20.], 0.),
        b.mill(&rect(176., -5., 186., 4., 1.6), &[], [15., 30.], 0.), b.mill(&rect(176., -5., 186., 4., 1.6), &[], [-30., -15.], 0.),
    ];
    // Panels milled a little into its sides.
    for y in [[15.1, 30.], [-30., -15.1]] { t.push(b.mill(&[[20., -5., 2.], [84., -5., 2.], [84., 5., 2.], [30., 5., 4.]], &[], y, 0.)) }
    b.rubbed("gun", "Alloy", 0.35, cut(up, t));
    b.rail("gun", "Alloy", [3., fore - 4.], [0., RAIL - 1.], To::Up);
    // The lump that throws cases ahead, the plug of the closing help, the port's lid hung open.
    let lump = b.mill(&[[84., -7., 0.], [99., -7., 0.], [99., 8.4, 1.], [94., 8.4, 2.]], &[], [-20.6, -13.], 2.4);
    b.rubbed("gun", "Alloy", 0.3, lump);
    let lid = b.mill(&rect(101., -21., 161., -8., 2.), &[], [-17.4, -15.4], 0.5);
    b.add("gun", "Steel", cut(lid, vec![b.mill(&rect(108., -18., 154., -11., 1.5), &[], [-20., -16.8], 0.)]));
    let hinge = b.rod([99., -16.4, -7.6], To::Ahead, 1.5, 64., 0.3);
    b.add("gun", "Bright", hinge);
    // Its housing stands out of the side as a round tower laid back, the button comes out of that behind.
    let help = |p: Shape| swung(p, [70., -13.4, 2.], 2, 24.);
    let tower = b.turned(&[[0., -16.], [5., -13.], [7.6, -7.], [7.6, 9.], [6.9, 9.8], [0., 9.8]], [70., -13.4, 2.], To::Back);
    b.rubbed("gun", "Alloy", 0.35, help(tower));
    let stem = b.turned(&[[0., 8.], [4.4, 8.], [4.4, 13.], [0., 13.]], [70., -13.4, 2.], To::Back);
    b.rubbed("gun", "Bright", 0.3, help(stem));
    let button = b.knurl([57.4, -13.4, 2.], To::Back, 6.2, 4.6, if b.fine.seg > 1 { 30 } else { 16 }, 0.5);
    let face = b.turned(&[[0., 0.], [5.5, 0.], [5., 0.9], [0., 1.3]], [52.9, -13.4, 2.], To::Back);
    b.rubbed("gun", "Steel", 0.7, help(button));
    b.rubbed("gun", "Steel", 0.7, help(face));
    // ---- the bolt, seen through the port, with its handle on the left
    b.joint("bolt", "gun", [130., 0., 0.]);
    let bolt = b.turned(&[[0., 98.], [11.6, 98.], [12.4, 99.], [12.4, 164.], [0., 164.]], [0., 0., 1.], To::Ahead);
    let bolt = cut(bolt, vec![b.block([112., -14., 9.5], [150., 14., 20.], 0.), b.turned(&[[0., 140.], [3.2, 140.], [3.2, 156.], [0., 156.]], [0., -12.6, 2.], To::Ahead)]);
    b.rubbed("bolt", "Bright", 0.6, bolt);
    let knob = b.turned(&[[0., 0.], [2.6, 0.], [2.6, 14.], [0., 14.]], [168., 6., 5.], To::Left);
    b.rubbed("bolt", "Steel", 0.6, knob);
    // A small hooked tab close to the side, with teeth for the finger across its face.
    let tab = b.flat(&[[164.4, 17.2, 1.4], [172.4, 17.2, 2.], [173.4, 24., 3.], [170.6, 29.4, 2.4], [165.4, 29.4, 2.], [166.4, 23., 5.]], &[], [0.6, 9.4], 1.);
    let teeth = (0..if b.fine.seg > 1 { 4 } else { 0 }).map(|i| b.block([172.2, 18., 1.7 + i as f64 * 1.9], [180., 40., 2.5 + i as f64 * 1.9], 0.)).collect::<Vec<_>>();
    b.rubbed("bolt", "Steel", 0.8, if teeth.is_empty() { tab } else { cut(tab, teeth) });
    // What draws it: two ears behind, over the stock.
    let ears = b.flat(&[[-9., -21., 3.], [-10., 0., 0.], [-9., 21., 3.], [-3., 21., 2.], [0., 9., 4.], [6., 9., 0.], [6., -9., 0.], [0., -9., 4.], [-3., -21., 2.]], &[], [9.8, 15.], 1.1);
    let teeth = [1., -1.].iter().flat_map(|s| (0..2).map(move |i| (*s, i))).map(|(s, i)| { let y = s * (15.4 + i as f64 * 2.4); b.block([-12., y - 0.45, 5.], [-8.2, y + 0.45, 20.], 0.) }).collect();
    b.rubbed("gun", "Steel", 0.8, cut(ears, teeth));
    // ---- lower receiver, with the well and the bow
    let low = b.mill(&[[1., -12.4, 1.], [186., -12.4, 1.], [186., -21., 4.], [179., -28., 6.], [175.6, -51., 4.], [111., -56., 4.], [112., -40., 9.], [104., -31., 7.], [24., -31., 9.], [8., -27., 7.], [1., -22., 4.]], &[], [-12.6, 12.6], 1.7);
    // The well: forged a little thicker than the rest, a round step where it begins, flared at its mouth.
    let thick = b.mill(&[[113.4, -17.4, 7.], [177.6, -17.4, 6.], [177.6, -24., 5.], [174.6, -50., 3.], [111.4, -55., 3.], [112.4, -38., 9.]], &[], [-14.2, 14.2], 1.9);
    let lip = b.mill(&[[110.6, -50.4, 2.], [175.2, -45.6, 2.], [174.8, -51.8, 2.], [110., -57., 2.]], &[], [-15.2, 15.2], 1.9);
    // Bars for the fingers across its front, fine ones.
    let mut t: Vec<Shape> = (0..7).map(|i| { let z = -27.4 - i as f64 * 2.7; b.block([177.6 + i as f64 * -0.4, -30., z - 1.2], [190., 30., z], 0.) }).collect();
    for s in [1., -1.] {
        let y = |d: f64, h: f64| if s > 0. { [h - d, 30.] } else { [-30., -h + d] };
        // One shallow field milled into the forging, following its outline, that the maker's mark stands in.
        t.push(b.mill(&[[120., -23.6, 4.], [170.4, -23.6, 4.], [168.2, -42.6, 3.], [118.4, -46.6, 3.], [118.8, -36., 9.]], &[], y(0.8, 14.2), 0.));
        // A step all along above the trigger, where the milled deck meets the forged side.
        t.push(b.mill(&[[24., -12., 0.], [92., -12., 0.], [92., -15.2, 1.5], [24., -15.2, 1.5]], &[], y(0.7, 12.6), 0.));
        // And the edge behind the grip's screw, relieved.
        t.push(b.mill(&[[-4., -24.6, 0.], [9., -24.6, 3.], [16., -34., 0.], [-4., -34., 0.]], &[], y(1.2, 12.6), 0.));
    }
    let path = |d: f64| { let f = d / 430.; let (s, c) = f64::sin_cos(f); ring([143. + 430. * (1. - c), -26. - 430. * s], 26.5, 10.6, 5., f.to_degrees() + 1.) };
    let hole: Vec<Ring> = [20., 50.].map(|d| path(d).out(0.7)).to_vec();
    t.push(b.loft(&hole, [0., 0.]));
    b.rubbed("gun", "Alloy", 0.35, cut(join(low, vec![thick, lip]), t));
    b.bosses("gun", "Alloy", 12.4, 1.5, &[[12., -19.4, 6.], [181., -19., 5.6]]);
    b.guard("gun", "Alloy", &[[116., -29., 0.], [115., -50., 8.], [106., -60.5, 12.], [80., -61.6, 14.], [60., -58.5, 13.], [51.4, -44., 9.], [49., -29., 0.]], &[[111., -34.6, 6.], [110.6, -48., 8.], [103., -56.2, 11.], [80., -57.4, 13.], [63.6, -54.6, 11.], [57., -43., 8.], [55.6, -34.6, 6.]], 5.4);
    // The pin the bow turns on, and the one behind that is driven through.
    b.pins("gun", 5.7, &[[111.6, -40., 1.5], [53.6, -40., 1.3]]);
    b.trigger("gun", [82., -31.], 22., "curved");
    // The two that hold its halves together: a head with a dish in it, pushed from the other side.
    for (x, r) in [(12., 3.7), (181., 3.5)] { for (s, to) in [(1., To::Left), (-1., To::Right)] { let p = b.turned(&[[0., -0.6], [r, -0.6], [r - 0.2, 0.7], [r * 0.62, 0.7], [r * 0.36, 0.], [0., 0.]], [x, s * 13.9, if x < 20. { -19.4 } else { -19. }], to); b.rubbed("gun", "Steel", 0.5, p) } }
    b.pins("gun", 12.6, &[[80., -22.5, 1.9], [60., -22.5, 1.9]]);
    let sel = b.turned(&[[0., 0.], [5.4, 0.], [5.4, 2.4], [4.6, 3.2], [0., 3.2]], [44., 12.4, -21.], To::Left);
    let bar = b.mill(&[[42., -18.4, 2.], [60., -17.8, 2.], [61., -22., 2.], [42., -23.6, 2.]], &[], [14.6, 18.], 0.9);
    b.rubbed("gun", "Steel", 0.8, sel);
    b.rubbed("gun", "Steel", 0.8, cut(bar, (0..3).map(|i| b.block([52.4 + i as f64 * 2.4, 17.3, -30.], [53.6 + i as f64 * 2.4, 20., -10.], 0.)).collect()));
    // Its other end on the right, with a short arm for a left hand's thumb.
    let sel = b.turned(&[[0., 0.], [5.2, 0.], [5.2, 1.4], [4.6, 2.], [2.2, 2.], [1.8, 1.4], [0., 1.4]], [44., -12.4, -21.], To::Right);
    b.rubbed("gun", "Steel", 0.6, sel);
    let bar = b.mill(&[[44., -18.6, 1.6], [57., -18.8, 1.6], [57.6, -21.8, 1.6], [44., -23.4, 1.6]], &[], [-16., -13.6], 0.8);
    b.rubbed("gun", "Steel", 0.7, bar);
    let press = b.turned(&[[0., 0.], [5., 0.], [5., 2.], [4.2, 2.8], [0., 2.4]], [103., -12.4, -23.], To::Right);
    b.rubbed("gun", "Steel", 0.8, press);
    // A fence round that, so that nothing presses it by chance.
    let fence = b.mill(&[[93., -14.6, 3.], [111., -14.6, 3.], [111., -31., 3.], [97., -31., 4.], [93., -27., 4.]], &[vec![[96.4, -17., 3.], [109., -17., 3.], [109., -29., 3.], [98.6, -29., 4.], [96.4, -26.4, 3.]]], [-15.2, -11.6], 0.7);
    b.rubbed("gun", "Alloy", 0.3, fence);
    for (x, z) in [(66., -20.2), (57., -28.)] { let m = b.turned(&[[0., -0.4], [1., -0.4], [1., 0.06], [0., 0.06]], [x, 12.6, z], To::Left); b.add("gun", "Mark", m) }
    b.stamp("gun", "Mark", "R4-018256", [124., -40.6], -13.4, 2.3);
    // What only a look from close by reads is left to the finer one.
    if b.fine.seg > 1 {
        b.stamp("gun", "Mark", "CAL. 5.7 MM", [124., -36.6], -13.4, 1.7);
        for (w, x, z) in [("SAFE", 35.2, -14.4), ("FIRE", 47.6, -27.6)] { b.stamp("gun", "Mark", w, [x, z], -12.6, 1.5) }
    }
    b.stamp("gun", "Mark", "SAFE", [74., -20.9], 12.6, 1.5);
    b.stamp("gun", "Mark", "FIRE", [52.6, -31.2 + 1.4], 12.6, 1.5);
    let catch = b.mill(&[[96., -14., 2.], [110., -14., 2.], [109., -20., 1.], [104., -28., 2.], [98., -28., 2.], [100., -20., 1.]], &[], [12., 15.4], 0.9);
    b.rubbed("gun", "Steel", 0.7, catch);
    b.handle(g, [38., -26.], 21., 98.);
    // ---- the barrel in its hand guard
    b.barrel("gun", &Barrel { from: 188., to: l, r: 8.4, bore: 3.6, y: 0., z: 0. }, &g.barrel);
    let e = if g.has("silencer") { l } else { b.muzzle("gun", l - 4., 0., 11., 3.6, false) };
    if wood {
        // Two halves of wood round it, a steel cap at each end, the finger groove along the sides.
        let k = [ring([194., -4.], 21., 20., 3., 90.), ring([240., -5.], 22.4, 21.4, 2.8, 90.), ring([fore - 40., -4.], 20.4, 19., 2.8, 90.), ring([fore - 8., -3.], 18.4, 17., 3., 90.)];
        let body = b.loft(&through(&k, 3), [0., 0.]);
        let mut t = vec![b.block([100., -40., 12.], [fore + 10., 40., 60.], 0.), b.turned(&[[0., 180.], [11., 180.], [11., fore + 9.], [0., fore + 9.]], [0.; 3], To::Ahead)];
        for s in [1., -1.] { let r = [ring([222., 0.], 4.4, 5., 2., 90.), ring([fore - 40., 0.], 4.4, 5., 2., 90.)].map(|r| Ring { at: [r.at[0], s * 23., -2.], ..r }); t.push(b.loft(&r, [4., 4.])) }
        for i in 0..4 { let x = 226. + i as f64 * (fore - 290.) / 3.; t.push(b.mill(&rect(x, 5., x + 22., 9., 2.), &[], [-60., 60.], 0.)) }
        b.rubbed("gun", g.hand(), 0.6, cut(body, t));
        for x in [189., fore - 9.] { let r = if x < 200. { 22. } else { 19.4 }; let c = b.loft(&[ring([x, -4.], r, r - 0.6, 3., 90.), ring([x + 7., -4.], r, r - 0.6, 3., 90.)], [1.2, 1.2]); b.rubbed("gun", "Steel", 0.4, cut(c, vec![b.block([100., -40., 15.], [fore + 10., 40., 60.], 0.)])) }
    } else {
        let sec = [[-12., -21., 2.], [12., -21., 2.], [18.6, -13., 3.], [18.6, 7., 3.], [11., 16.6, 2.], [-11., 16.6, 2.], [-18.6, 7., 3.], [-18.6, -13., 3.]];
        let tube = b.drawn(&sec, &[(0..16).map(|i| { let (s, c) = (i as f64 / 16. * std::f64::consts::TAU).sin_cos(); [13.6 * c, 13.6 * s - 1., 0.] }).collect()], [189., fore], 1.2);
        let n = ((fore - 215.) / 38.).floor().max(1.) as usize;
        let step = (fore - 212.) / n as f64;
        let mut t = Vec::new();
        for i in 0..n {
            let x = 204. + i as f64 * step;
            t.push(b.mill(&rect(x, -8., x + step - 9., 1.4, 4.7), &[], [-50., 50.], 0.));
            t.push(b.flat(&snub(&[[x, -4.6, 0.], [x + step - 9., -4.6, 0.], [x + step - 9., 4.6, 0.], [x, 4.6, 0.]], 2.8), &[], [-60., -8.], 0.));
        }
        // Its nose cut back below.
        t.push(b.mill(&[[fore - 14., -24., 0.], [fore + 3., -24., 0.], [fore + 3., -6., 0.]], &[], [-50., 50.], 0.));
        b.rubbed("gun", "Polymer", 0.5, cut(tube, t));
        for x in [196.] { for s in [1., -1.] { b.screw("gun", [x, s * 18.6, -3.], if s > 0. { To::Left } else { To::Right }, 3., true, 0.) } }
    }
    // Gas block and its pipe, the front post on a foot, the back sight folded up.
    let block = b.mill(&[[fore + 6., -11., 2.], [fore + 26., -11., 2.], [fore + 26., 9., 2.], [fore + 20., 16., 2.], [fore + 6., 16., 2.]], &[], [-10.4, 10.4], 1.6);
    b.rubbed("gun", "Steel", 0.4, block);
    let pipe = b.rod([fore - 12., 0., 12.], To::Ahead, 2.6, 20., 0.3);
    b.add("gun", "Bright", pipe);
    if !g.has("scope") && !g.has("reddot") {
        let top = RAIL + 6.6;
        let foot = b.mill(&[[fore - 30., top - 3., 1.], [fore - 8., top - 3., 1.], [fore - 10., top + 6., 2.], [fore - 26., top + 6., 2.]], &[], [-11.6, 11.6], 1.);
        b.rubbed("gun", "Steel", 0.4, foot);
        let ears = cut(b.mill(&[[fore - 25., top + 4., 0.], [fore - 11., top + 4., 0.], [fore - 14., top + 24., 3.], [fore - 21., top + 24., 3.]], &[], [-9., 9.], 1.), vec![b.turned(&[[0., fore - 40.], [6.6, fore - 40.], [6.6, fore], [0., fore]], [0., 0., top + 17.5], To::Ahead), b.block([fore - 40., -4.2, top + 18.], [fore, 4.2, top + 40.], 0.)]);
        b.rubbed("gun", "Steel", 0.5, ears);
        let post = b.turned(&[[0., top + 5.], [1.6, top + 5.], [1.2, top + 17.4], [0., top + 17.4]], [fore - 18., 0., 0.], To::Up);
        b.rubbed("gun", "Bright", 0.4, post);
        let foot = b.mill(&[[10., top - 3., 1.], [34., top - 3., 1.], [32., top + 6., 2.], [12., top + 6., 2.]], &[], [-11.6, 11.6], 1.);
        b.rubbed("gun", "Steel", 0.4, foot);
        let leaf = cut(b.drawn(&[[-9., top + 3., 0.], [9., top + 3., 0.], [9., top + 20., 5.], [4., top + 25., 4.], [-4., top + 25., 4.], [-9., top + 20., 5.]], &[], [17., 23.], 1.), vec![b.turned(&[[0., 0.], [2.2, 0.], [2.2, 60.], [0., 60.]], [0., 0., top + 17.5], To::Ahead)]);
        b.rubbed("gun", "Steel", 0.5, leaf);
        let nut = b.turned(&[[0., 0.], [5., 0.], [5., 4.], [4.4, 4.6], [0., 4.6]], [20., -11.4, top + 2.], To::Right);
        b.rubbed("gun", "Steel", 0.6, nut);
    }
    // ---- the magazine
    let long = if g.has("longmag") { 215. } else { 141. };
    let n = if b.fine.seg > 1 { 16 } else { 8 };
    let rings: Vec<Ring> = (0..=n).map(|i| path(4. + (long - 4.) * i as f64 / n as f64)).collect();
    b.magazine("gun", &rings, [4.9, 52.], [8., 2.4, 2.], if wood { "Steel" } else { "Polymer" }, wood);
    if !wood { b.moulded_ribs(&path, long) }
    let back = b.stock(g, 1., -1., 15., 238., 0.62);
    let hold = [24., 0., -66.];
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "gun", [(fore + 200.) / 2., 0., -22.]);
    b.point("muzzle", "gun", [e, 0., 0.]);
    b.point("eject", "gun", [130., -16., 2.]);
    b.bump([0., -16., -32.], [190., 16., 25.], 0.);
    b.bump([190., -19., -22.], [fore, 19., 25.], 0.);
    b.bump([fore, -11., -12.], [e, 11., 16.], 0.);
    b.bump([112., -12., -150.], [172., 12., -32.], 14.);
    b.bump([2., -14., -122.], [44., 14., -30.], -21.);
    if g.stock != "none" { b.bump([-245., -18., -96.], [0., 18., 20.], 0.) }
    Mounts { hold, sight: Some(("gun", [[8., 180.], [RAIL + 6.6, 0.]])), muzzle: ("gun", [l, 0.], 8.4), under: Some(("gun", [fore - 74., if wood { -24. } else { -21. }])), side: Some(("gun", [fore - 66., if wood { 18. } else { 18.6 }, -2.])), sling: Some([[fore - 14., 0., -22.], back]) }
}

/// Two barrels side by side that tip down to load, in a round steel body with a wooden stock. The breech is x = 0.
pub fn shotgun(g: &Gun, b: &mut Bench) -> Mounts {
    let l = 130. + 510. * g.length;
    const Y: f64 = 11.6;
    let wood = if g.grip == "polymer" { "Polymer" } else { g.hand() };
    b.joint("barrel", "gun", [22., 0., -29.]);
    // ---- the barrels: thick at the breech, a hollow for the shell, thinner to the mouth
    for s in [1., -1.] {
        let y = s * Y;
        if matches!(g.barrel.as_str(), "plain" | "heavy") {
            let k = if g.barrel == "heavy" { 1.1 } else { 1. };
            let e = l * 0.4;
            let tube = b.turned(&[[0., 62.], [9.9, 62.], [9.9, 0.4], [10.9, 0.], [12.4 * k, 0.], [13.2 * k, 0.8], [13. * k, 30.], [11.9 * k, 110.], [11.1 * k, e], [10.8 * k, l - 1.], [10.1 * k, l], [9., l - 0.3], [8.5, l - 1.2], [8.5, l - 60.], [0., l - 60.]], [0., y, 0.], To::Ahead);
            b.rubbed("barrel", "Barrel", 0.35, tube);
            let dark = b.turned(&[[0., l - 60.4], [8.45, l - 60.4], [8.45, l - 59.6], [0., l - 59.6]], [0., y, 0.], To::Ahead);
            b.add("barrel", "Dark", dark);
        } else {
            b.barrel("barrel", &Barrel { from: 61., to: l, r: 11.2, bore: 8.5, y, z: 0. }, &g.barrel);
            let tube = b.turned(&[[0., 62.], [9.9, 62.], [9.9, 0.4], [10.9, 0.], [12.4, 0.], [13.2, 0.8], [13., 60.], [11.4, 74.], [0., 74.]], [0., y, 0.], To::Ahead);
            b.rubbed("barrel", "Barrel", 0.35, tube);
        }
    }
    // Between them a rib above, matted, and one below.
    let rib = b.drawn(&[[-4.4, 5., 0.], [4.4, 5., 0.], [3.6, 13.4, 0.8], [-3.6, 13.4, 0.8]], &[], [1., l - 1.5], 0.5);
    let n = if b.fine.seg > 1 { 60 } else { 24 };
    let cuts = (0..n).map(|i| { let x = 8. + (l - 40.) * i as f64 / n as f64; b.block([x, -2.6, 13.05], [x + (l - 40.) / n as f64 * 0.55, 2.6, 15.], 0.) }).collect();
    b.rubbed("barrel", "Barrel", 0.2, cut(rib, cuts));
    let low = b.drawn(&rect(-4., -11.6, 4., -6., 1.), &[], [200., l - 2.], 0.5);
    b.add("barrel", "Barrel", low);
    let bead = b.turned(&[[0., 0.], [1.1, 0.], [1.1, 1.2], [2.1, 2.], [2.4, 3.2], [1.9, 4.6], [0., 5.4]], [l - 8., 0., 13.], To::Up);
    b.rubbed("barrel", "Brass", 0.6, bead);
    // The lump it turns on, and the shells.
    let lump = b.mill(&[[4., -8., 0.], [44., -8., 0.], [44., -26., 4.], [30., -33., 6.], [8., -30., 5.]], &[], [-7.6, 7.6], 1.);
    b.add("barrel", "Bright", lump);
    b.joint("shells", "barrel", [0.; 3]);
    for s in [1., -1.] {
        let base = b.turned(&[[0., 0.1], [2.8, 0.1], [3., -0.5], [10.2, -0.5], [10.7, 0.], [10.7, 0.9], [9.75, 1.1], [9.75, 17.], [0., 17.]], [0., s * Y, 0.], To::Ahead);
        b.add("shells", "Brass", base);
        let hull = b.turned(&[[0., 16.], [9.6, 16.], [9.6, 57.], [8.6, 59.], [5., 59.], [4.4, 57.8], [0., 57.8]], [0., s * Y, 0.], To::Ahead);
        b.add("shells", "Shell", hull);
    }
    // The fore-end, cut to the barrels.
    let end = (l * 0.40).clamp(150., 250.);
    let k = [ring([37., -9.], 20., 25.6, 2.7, 90.), ring([70., -9.], 20.6, 26., 2.5, 90.), ring([end * 0.66, -7.], 19.4, 24.6, 2.4, 90.), ring([end - 10., -5.], 15.6, 22., 2.4, 90.), ring([end, -4.], 12.6, 19.6, 2.4, 90.)];
    let fore = b.loft(&through(&k, 3), [0., 3.]);
    let mut t: Vec<Shape> = [1., -1.].iter().map(|s| b.turned(&[[0., 30.], [13.1, 30.], [12., 110.], [11.3, end + 8.], [0., end + 8.]], [0., s * Y, 0.], To::Ahead)).collect();
    t.push(b.block([0., -60., -3.4], [end + 20., 60., 60.], 0.));
    b.rubbed("barrel", wood, 0.7, cut(fore, t));
    let iron = b.loft(&[ring([28., -9.], 19.6, 25.2, 2.8, 90.), ring([38., -9.], 20.3, 25.9, 2.8, 90.)], [0., 0.]);
    let t = [1., -1.].iter().map(|s| b.turned(&[[0., 10.], [12.9, 10.], [12.9, 60.], [0., 60.]], [0., s * Y, 0.], To::Ahead)).chain([b.block([0., -60., -5.], [60., 60., 60.], 0.), b.block([0., -20., -26.], [36., 20., 0.], 0.)]).collect();
    b.rubbed("barrel", "Steel", 0.3, cut(iron, t));
    let tip = b.mill(&[[end - 44., -24.5, 3.], [end - 20., -23.6, 3.], [end - 18., -19., 0.], [end - 46., -19., 0.]], &[], [-5., 5.], 1.);
    b.rubbed("barrel", "Steel", 0.5, tip);
    // ---- the body
    // The bar the barrels turn on, ahead; behind it one round body drawn in to what the wood's wrist is.
    let bar = b.mill(&[[32., -13.4, 1.], [32., -28., 8.], [16., -37.5, 10.], [-20., -38., 4.], [-20., -13.4, 0.]], &[], [-24.6, 24.6], 3.4);
    let bar = keep(bar, b.drawn(&[[-30., 20., 0.], [-25., -20., 10.], [-14., -39., 9.], [14., -39., 9.], [25., -20., 10.], [30., 20., 0.]], &[], [-70., 40.], 0.));
    let per = if b.fine.seg > 1 { 6 } else { 3 };
    let line = [ring([-1.2, -11.6], 26.6, 24.8, 3.6, 90.), ring([-12., -11.6], 26.4, 24.6, 3.4, 90.), ring([-28., -12.], 24.4, 21.8, 3., 91.), ring([-46., -12.], 20.6, 17.6, 3., 92.), ring([-64., -12.], 18., 15.9, 3.3, 91.)];
    let skin = |o: f64| through(&line.map(|r| r.out(o)), per);
    let body = join(b.loft(&skin(0.), [0., 0.]), vec![bar]);
    b.rubbed("gun", "Bright", 0.4, cut(body, vec![b.block([-0.9, -7.9, -40.], [34., 7.9, 0.], 0.)]));
    // A plate on each side that carries the lock, standing a little off the body, with a line cut inside its edge.
    let edge = [[-3., -1., 5.], [-3., -24., 7.], [-16., -30.5, 9.], [-38., -23., 14.], [-57., -13., 3.], [-40., -4.6, 12.], [-22., 4., 9.], [-10., 4.6, 5.]];
    let round = |b: &Bench, l: &[Q]| b.bow(&l.iter().map(|q| [q[0], q[1], q[2].max(6.)]).collect::<Vec<_>>());
    let inner = |k: f64| -> Vec<Q> { edge.map(|[x, z, r]| [-24. + (x + 24.) * (1. - k), -13. + (z + 13.) * (1. - k * 1.7), r * (1. - k)]).to_vec() };
    let big = b.loft(&skin(1.1), [0., 0.]);
    let groove = b.loft(&skin(0.65), [0., 0.]);
    for s in [1., -1.] {
        let y = if s > 0. { [6., 40.] } else { [-40., -6.] };
        let plate = keep(big.clone(), b.mill(&round(b, &edge), &[], y, 0.));
        let ring_ = cut(b.mill(&round(b, &inner(0.065)), &[round(b, &inner(0.10))], y, 0.), vec![groove.clone()]);
        b.rubbed("gun", "Bright", 0.5, cut(plate, vec![ring_]));
        let to = if s > 0. { To::Left } else { To::Right };
        // The round each barrel's fire is held by, over the plate.
        let fence = b.turned(&[[0., -13.], [5., -12.], [9., -8.6], [11.4, -3.], [11.8, 0.], [0., 0.]], [-0.9, s * 12.4, 1.6], To::Ahead);
        b.rubbed("gun", "Bright", 0.4, fence);
        let pin = b.turned(&[[0., -1.], [6., -1.], [6., 5.], [5.2, 5.6], [2., 5.6], [1.6, 5.1], [0., 5.1]], [22., s * 20., -26.], to);
        b.rubbed("gun", "Bright", 0.3, pin);
        for (x, y, z, r, t) in [(-11., 25.4, -20., 2.6, 30.), (-14., 25.2, -4., 2.2, 80.), (-41., 19.6, -13., 2.2, 130.)] { b.screw("gun", [x, s * y, z], to, r, false, t) }
    }
    b.stamp("gun", "Dark", "SG-40977", [2., -20.5], -24.62, 2.8);
    b.joint("lever", "gun", [-14., 0., 15.]);
    let lever = b.flat(&[[-7., -6.5, 5.], [-7., 6.5, 5.], [-16., 5.6, 4.], [-44., 3.6, 5.], [-60., 6., 4.], [-62., -6., 4.], [-44., -3.6, 5.], [-16., -5.6, 4.]], &[], [14.4, 19.8], 1.4);
    let lever = cut(lever, vec![b.mill(&[[-70., 25., 0.], [-20., 25., 0.], [-20., 19.9, 6.], [-46., 16.4, 14.], [-70., 17.2, 0.]], &[], [-20., 20.], 0.)]);
    b.rubbed("lever", "Steel", 0.8, swung(lever, [-14., 0., 16.], 1, -5.));
    b.screw("lever", [-14., 0., 19.4], To::Up, 3.4, false, 90.);
    let tang = b.flat(&[[-60., -5., 0.], [-60., 5., 0.], [-116., 3.4, 3.], [-122., 0., 1.], [-116., -3.4, 3.]], &[], [-40., 40.], 0.);
    // ---- the stock, with the tang let into its wrist
    let back = b.stock(g, -62., -11., 17.5, if g.stock == "classic" { 330. } else { 240. }, 1.);
    let wrist = g.stock == "classic";
    if wrist {
        let skin = |o: f64| through(&[ring([-60., -12.], 17.5 + o, 15.5 + o, 3.4, 90.), ring([-95., -15.], 15.4 + o, 14.6 + o, 2.8, 93.), ring([-138., -25.], 15.05 + o, 14.6 + o, 2.4, 96.)], 4);
        let strip = keep(b.loft(&skin(0.9), [0., 0.]), tang);
        let strip = cut(strip, vec![b.block([-200., -30., -80.], [0., 30., -14.], 0.)]);
        b.rubbed("gun", "Steel", 0.5, strip);
    }
    // Without a wrist to hold it has a grip under it.
    if !wrist { b.handle(g, [-50., -30.], 17., 98.); }
    let at = if wrist { -80. } else { -52. };
    let slide = b.block([at - 6., -4., if wrist { 0.6 } else { 5. }], [at + 6., 4., if wrist { 6.4 } else { 13. }], 1.);
    b.rubbed("gun", "Bright", 0.8, cut(slide, (0..3).map(|i| { let (x, z) = (at - 4. + i as f64 * 3.2, if wrist { 5.6 } else { 12.2 }); b.block([x, -6., z], [x + 1.4, 6., z + 3.], 0.) }).collect()));
    let bow: &[Q] = if wrist { &[[12., -35., 2.], [9., -58., 14.], [-9., -68., 16.], [-40., -66., 16.], [-56., -50., 8.], [-68., -39.5, 14.], [-112., -37.4, 2.2], [-112., -32., 1.], [-56., -30., 1.]] } else { &[[12., -35., 2.], [9., -58., 14.], [-9., -68., 16.], [-40., -66., 16.], [-56., -56., 4.], [-56., -30., 1.]] };
    b.guard("gun", "Steel", bow, &[[4., -40., 4.], [2.6, -55., 10.], [-11., -63., 13.], [-38., -61.4, 13.], [-52., -46., 6.], [-48., -40., 3.]], 5.);
    b.trigger("gun", [-12., -38.], 20., "thin");
    let second = swung(b.mill(&[[-39., -36., 1.], [-33., -36., 1.], [-34.4, -47., 8.], [-31.4, -56., 1.], [-34., -57.4, 1.], [-38.4, -48., 8.]], &[], [-2.4, 2.4], 0.7), [-36., 0., -38.], 1, 0.);
    b.rubbed("gun", "Bright", 0.8, second);
    let hold = if wrist { [-104., 0., -22.] } else { [-64., 0., -74.] };
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "barrel", [end * 0.62, 0., -26.]);
    b.point("muzzle", "barrel", [l, 0., 0.]);
    b.point("eject", "barrel", [0., 0., 0.]);
    b.bump([-64., -25., -38.], [36., 25., 16.], 0.);
    b.bump([30., -25., -28.], [end, 25., 14.], 0.);
    b.bump([end, -24., -12.], [l, 24., 14.], 0.);
    if g.stock != "none" { b.bump([-392., -20., -92.], [-64., 20., 4.], -5.) }
    Mounts { hold, sight: Some(("barrel", [[24., 110.], [13.2, 0.]])), muzzle: ("barrel", [l, 0.], 11.), under: None, side: None, sling: Some([[end + 60., 0., -11.], back]) }
}

/// Short, of pressed steel over a moulded grip, a straight magazine ahead of the hand. The receiver's back is x = 0.
pub fn smg(g: &Gun, b: &mut Bench) -> Mounts {
    let fore = 196. + 92. * g.length;
    let l = fore + 20.;
    let sec = [[-14.4, -14., 1.], [14.4, -14., 1.], [16., -8., 2.], [16., 7., 9.], [8.6, 17., 5.], [-8.6, 17., 5.], [-16., 7., 9.], [-16., -8., 2.]];
    let up = b.drawn(&sec, &[], [0., 196.], 1.);
    let mut t = vec![b.mill(&rect(92., -3., 130., 9., 3.), &[], [-30., -4.], 0.), b.mill(&rect(110., 3.4, 184., 8., 2.2), &[], [11., 30.], 0.)];
    for s in [1., -1.] {
        // Long hollows pressed into its sides.
        let y = |d: f64| if s > 0. { [16. - d, 30.] } else { [-30., -16. + d] };
        t.push(b.mill(&rect(14., -7., 84., -2.6, 2.1), &[], y(1.), 0.));
        t.push(b.mill(&rect(14., 0.6, 84., 5., 2.1), &[], y(1.2), 0.));
        t.push(b.mill(&rect(138., -7., 188., -2.6, 2.1), &[], y(1.), 0.));
    }
    b.rubbed("gun", "Steel", 0.4, cut(up, t));
    b.rail("gun", "Steel", [6., 190.], [0., 16.], To::Up);
    // Its end is a cap that a catch holds; round the port a lip, and what throws the cases out behind it.
    let cap = b.drawn(&[[-15.4, -14.4, 2.], [15.4, -14.4, 2.], [17.2, -8., 3.], [17.2, 7., 9.], [9., 18.2, 5.], [-9., 18.2, 5.], [-17.2, 7., 9.], [-17.2, -8., 3.]], &[], [-1.5, 8.], 1.4);
    b.rubbed("gun", "Steel", 0.5, cap);
    let lip = b.mill(&rect(88., -6.4, 134., 11.6, 5.), &[rect(91.6, -3.4, 130.4, 9.2, 3.)], [-17.4, -12.], 0.8);
    b.rubbed("gun", "Steel", 0.6, cut(lip, vec![b.block([80., -14., -20.], [140., 0., 20.], 0.)]));
    b.joint("bolt", "gun", [110., 0., 0.]);
    let bolt = cut(b.turned(&[[0., 88.], [12.2, 88.], [12.8, 89.], [12.8, 134.], [0., 134.]], [0., 0., 1.6], To::Ahead), vec![b.turned(&[[0., 110.], [3.4, 110.], [3.4, 126.], [0., 126.]], [0., -13., 2.4], To::Ahead)]);
    b.rubbed("bolt", "Bright", 0.6, bolt);
    let knob = b.turned(&[[0., 0.], [3.2, 0.], [3.2, 13.], [6., 14.], [7.4, 17.], [6.4, 22.], [6.4, 24.], [7.6, 29.], [6., 33.], [0., 33.6]], [176., 6., 5.7], To::Left);
    b.rubbed("bolt", "Steel", 0.8, knob);
    // ---- the lower part, moulded in one with its bow
    let low = b.mill(&[[1., -12.4, 1.], [193., -12.4, 1.], [193., -27., 5.], [176., -33., 5.], [172., -66., 3.], [124., -68., 3.], [122., -38., 8.], [112., -30., 6.], [26., -30., 8.], [1., -24., 6.]], &[], [-14.6, 14.6], 2.4);
    let path = |d: f64| { let f = d / 1500.; let (s, c) = f64::sin_cos(f); ring([148. + 1500. * (1. - c), -26. - 1500. * s], 17.4, 9.4, 5., f.to_degrees()) };
    let mut t: Vec<Shape> = vec![b.loft(&[path(20.).out(0.7), path(60.).out(0.7)], [0., 0.])];
    for s in [1., -1.] {
        let y = |d: f64| if s > 0. { [14.6 - d, 30.] } else { [-30., -14.6 + d] };
        for i in 0..5 { t.push(b.mill(&rect(131., -37. - i as f64 * 6., 165., -34. - i as f64 * 6., 1.4), &[], y(0.9), 0.)) }
        t.push(b.mill(&[[32., -16.4, 2.], [108., -16.4, 2.], [104., -26., 4.], [36., -26., 4.]], &[], y(0.7), 0.));
    }
    b.rubbed("gun", "Polymer", 0.5, cut(low, t));
    b.guard("gun", "Polymer", &[[126., -28., 0.], [126., -60., 6.], [118., -68., 9.], [72., -68., 12.], [54., -52., 6.], [52., -28., 0.]], &[[119., -35., 5.], [119., -56., 8.], [113., -61.6, 8.], [75., -61.6, 11.], [62., -48., 8.], [62., -35., 5.]], 7.);
    b.trigger("gun", [88., -30.], 23., "hooked");
    b.handle(g, [40., -26.], 14., 96.);
    let sel = b.mill(&[[46., -16.6, 3.], [66., -18., 2.2], [66., -23.4, 2.2], [48., -25., 3.4]], &[], [14., 18.4], 0.9);
    b.rubbed("gun", "Steel", 0.8, sel);
    b.stamp("gun", "Mark", "S", [71., -28.4], 14.6, 2.6);
    b.stamp("gun", "Mark", "F", [46.6, -29.6], 14.6, 2.6);
    b.stamp("gun", "Mark", "M9-50342", [42., -22.6], -13.9, 3.);
    b.bosses("gun", "Polymer", 14.4, 1.3, &[[12., -19., 5.4], [184., -20., 5.4]]);
    let catch = b.mill(&[[113., -48., 2.], [122., -44., 2.], [123., -58., 2.], [116., -60., 2.]], &[], [-6., 6.], 1.2);
    b.rubbed("gun", "Steel", 0.8, catch);
    b.pins("gun", 15.7, &[[12., -19., 2.8], [184., -20., 2.8]]);
    b.pins("gun", 14., &[[80., -21., 1.9]]);
    // ---- a jacket with holes round the barrel, a stop for the hand under it
    b.barrel("gun", &Barrel { from: 190., to: l, r: 7.2, bore: 4.6, y: 0., z: 0. }, if g.barrel == "heavy" { "heavy" } else { &g.barrel });
    let jacket = b.turned(&[[11., 195.], [14.6, 195.], [14.6, fore - 1.4], [13.4, fore], [9.6, fore], [9.6, fore - 5.], [11., fore - 5.], [11., 195.]], [0.; 3], To::Ahead);
    let n = ((fore - 212.) / 16.).floor().max(1.) as usize;
    let mut t = Vec::new();
    for i in 0..n { let x = 210. + (fore - 222.) * (i as f64 + 0.5) / n as f64; for a in 0..4 { t.push(swung(b.turned_by(&[[0., 0.], [4.6, 0.], [4.6, 30.], [0., 30.]], [x + if a % 2 == 1 { 5. } else { 0. }, 0., 0.], To::Up, 12), [0.; 3], 0, a as f64 * 45. - 67.5)) } }
    b.rubbed("gun", "Steel", 0.5, cut(jacket, t));
    let nut = b.turned(&[[11.2, 194.], [18., 194.], [18.4, 195.], [18.4, 203.], [17.4, 204.], [11.2, 204.], [11.2, 194.]], [0.; 3], To::Ahead);
    let nut = cut(nut, (0..12).map(|i| swung(b.block([197., -1.6, 17.], [201.5, 1.6, 22.], 0.), [0.; 3], 0, 30. * i as f64)).collect());
    b.add("gun", "Steel", nut);
    let stop = b.mill(&[[190., -13., 0.], [fore - 5., -11.6, 2.], [fore - 5., -20., 4.], [fore - 16., -42., 7.], [fore - 30., -42., 6.], [fore - 44., -24., 12.], [190., -25., 4.]], &[], [-10., 10.], 2.2);
    let stop = cut(stop, vec![b.turned(&[[0., 180.], [14.5, 180.], [14.5, l], [0., l]], [0.; 3], To::Ahead)]);
    b.rubbed("gun", "Polymer", 0.7, stop);
    if !g.has("scope") && !g.has("reddot") { b.sights("gun", [12., 23., 11.], [174., 23., 11.], 19., true) }
    // ---- the magazine
    let long = if g.has("longmag") { 250. } else { 172. };
    let rings: Vec<Ring> = [4., 40., long * 0.5, long * 0.8, long].map(path).to_vec();
    b.magazine("gun", &rings, [4.6, 29.], [7., 1.8, 1.8], "Steel", true);
    let back = b.stock(g, 1., -1., 14.5, 224., 0.6);
    let hold = [30., 0., -64.];
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "gun", [fore - 50., 0., -26.]);
    b.point("muzzle", "gun", [l, 0., 0.]);
    b.point("eject", "gun", [111., -17., 3.]);
    b.bump([0., -17., -32.], [196., 17., 24.], 0.);
    b.bump([196., -18., -40.], [l, 18., 18.], 0.);
    b.bump([128., -11., -206.], [168., 11., -32.], 3.);
    b.bump([12., -14., -122.], [52., 14., -30.], -14.);
    if g.stock != "none" { b.bump([-226., -17., -100.], [0., 17., 16.], 0.) }
    Mounts { hold, sight: Some(("gun", [[8., 176.], [23.6, 0.]])), muzzle: ("gun", [l, 0.], 7.2), under: None, side: Some(("gun", [fore - 46., 14., 0.])), sling: Some([[190., 16., -6.], back]) }
}

/// A long barrel on a tube with a bolt one turns and draws, in a long stock on two legs. The receiver's back is x = 0.
pub fn sniper(g: &Gun, b: &mut Bench) -> Mounts {
    let l = 228. + 470. * g.length;
    let wood = matches!(g.grip.as_str(), "wood" | "ivory");
    let mat = if wood { g.hand() } else { "Polymer" };
    let tube = b.turned(&[[0., 0.], [16., 0.], [17.4, 1.4], [17.4, 60.], [17.4, 200.], [18.6, 202.], [18.6, 226.], [17., 228.], [0., 228.]], [0.; 3], To::Ahead);
    let port = b.mill(&rect(94., -4., 174., 30., 4.), &[], [-30., 4.], 0.);
    let way = b.mill(&rect(52., -14., 74., 30., 3.), &[], [-30., 0.], 0.);
    let top = b.block([-5., -30., 14.8], [240., 30., 40.], 0.);
    let track = b.block([70., -30., -5.], [98., -11., 6.], 0.);
    b.rubbed("gun", "Alloy", 0.35, cut(tube, vec![port, way, top, track]));
    b.rail("gun", "Alloy", [4., 92.], [0., 14.], To::Up);
    b.rail("gun", "Alloy", [176., 226.], [0., 14.], To::Up);
    // ---- the bolt
    b.joint("bolt", "gun", [40., 0., 0.]);
    let bolt = b.turned(&[[0., -40.], [7., -40.], [11., -36.], [13.6, -28.], [13.6, -8.], [11.6, -4.], [11.6, 176.], [0., 176.]], [0.; 3], To::Ahead);
    let spiral: Vec<Shape> = (0..5).map(|i| swung(b.turned_by(&[[0., 84.], [2.6, 86.], [2.6, 164.], [0., 166.]], [0., 0., 12.6], To::Ahead, 8), [0.; 3], 0, 72. * i as f64 + 10.)).collect();
    b.rubbed("bolt", "Bright", 0.7, cut(bolt, spiral));
    let arm = b.wire(&super::loft::curve(&[[62., -9., -2.], [62., -18., -5.], [60., -27., -13.], [57., -36., -23.]], if b.fine.seg > 1 { 6 } else { 3 }).iter().map(|p| p.map(f64::from)).collect::<Vec<_>>(), 4.2, false);
    b.rubbed("bolt", "Bright", 0.7, arm);
    let r = 8.6;
    let knob = b.turned(&[[0., -r * 1.1], [r * 0.45, -r], [r * 0.82, -r * 0.62], [r, 0.], [r * 0.9, r * 0.5], [r * 0.6, r * 0.9], [r * 0.5, r * 1.4], [0., r * 1.4]], [0.; 3], To::Left);
    b.rubbed("bolt", "Barrel", 0.9, shift(swung(knob, [0.; 3], 0, 40.), [56., -40.4, -27.6]));
    // ---- the barrel
    b.barrel("gun", &Barrel { from: 224., to: l, r: 11.6, bore: 4.4, y: 0., z: 0. }, &g.barrel);
    let e = if g.has("silencer") { l } else { b.muzzle("gun", l - 5., 0., 15., 4.4, true) };
    // ---- what it lies in
    let fore = 440.;
    let body = if wood {
        let k = [ring([-8., -24.], 21., 20., 2.8, 90.), ring([60., -26.], 21., 22.6, 2.8, 90.), ring([180., -28.], 20.6, 24., 2.8, 90.), ring([300., -24.], 19., 23.4, 2.6, 90.), ring([fore - 10., -18.], 16., 20.4, 2.5, 90.), ring([fore, -17.], 14., 18., 2.4, 90.)];
        b.loft(&through(&k, 3), [0., 4.])
    } else {
        let side = b.mill(&[[-8., -6., 3.], [fore, -6., 4.], [fore, -26., 6.], [fore - 22., -38., 6.], [240., -44., 10.], [170., -52., 5.], [88., -52., 5.], [76., -44., 6.], [20., -44., 8.], [-8., -36., 5.]], &[], [-23., 23.], 4.);
        let mut t: Vec<Shape> = Vec::new();
        for s in [1., -1.] {
            let y = |d: f64| if s > 0. { [23. - d, 40.] } else { [-40., -23. + d] };
            for i in 0..4 { let x = 252. + i as f64 * 42.; t.push(b.mill(&rect(x, -26., x + 30., -15., 5.4), &[], y(6.), 0.)) }
            t.push(b.mill(&[[-20., -30., 0.], [90., -34., 6.], [180., -36., 6.], [240., -32., 0.], [230., -70., 0.], [-20., -70., 0.]], &[], y(3.4), 0.));
        }
        cut(side, t)
    };
    let bed = b.turned(&[[0., -30.], [17.8, -30.], [17.8, 228.], [15.6, 236.], [15.6, fore + 10.], [0., fore + 10.]], [0.; 3], To::Ahead);
    let above = b.block([-30., -40., -3.2], [fore + 10., 40., 40.], 0.);
    let way = b.mill(&[[44., 0., 0.], [48., -22., 5.], [72., -22., 5.], [76., 0., 0.]], &[], [-40., -14.], 0.);
    let path = |d: f64| ring([129. + d * 0.03, -24. - d], 36., 12.6, 5., 1.7);
    let well = b.loft(&[path(20.).out(0.8), path(60.).out(0.8)], [0., 0.]);
    b.rubbed("gun", mat, 0.5, cut(body, vec![bed, above, way, well]));
    b.handle(g, [8., -36.], 13., 98.);
    b.guard("gun", mat, &[[92., -44., 0.], [90., -68., 8.], [80., -76., 9.], [38., -76., 10.], [22., -62., 6.], [20., -44., 0.]], &[[84., -49., 5.], [83., -65., 8.], [76., -70.4, 8.], [41., -70.4, 9.], [30., -58., 7.], [30., -49., 5.]], 6.4);
    b.trigger("gun", [58., -44.], 22., "flat");
    b.pins("gun", 19.8, &[[190., -40., 2.6], [34., -39., 2.6]]);
    // On the left what lets the bolt out, and screws that draw the bed to the barrel.
    let let_out = b.mill(&[[18., -7., 3.], [46., -7., 3.], [46., -13., 2.], [32., -14.6, 3.], [18., -12.6, 2.]], &[], [21., 25.6], 1.);
    b.rubbed("gun", "Steel", 0.6, cut(let_out, (0..4).map(|i| b.block([21. + i as f64 * 2.6, 24.9, -20.], [22.2 + i as f64 * 2.6, 30., 0.], 0.)).collect()));
    if !wood { for s in [1., -1.] { for x in [108., 206.] { b.screw("gun", [x, s * 22.8, -14.], if s > 0. { To::Left } else { To::Right }, 3.2, true, 0.) } } }
    b.stamp("gun", "Mark", "L-770164", [176., -25.], if wood { 60. } else { 23. }, 3.2);
    let catch = b.mill(&[[80., -50., 2.], [92., -50., 2.], [91., -60., 3.], [84., -60., 3.]], &[], [-7., 7.], 1.2);
    b.rubbed("gun", "Steel", 0.8, catch);
    let long = if g.has("longmag") { 112. } else { 62. };
    b.magazine("gun", &[path(4.), path(30.), path(long - 14.), path(long)], [6.2, 66.], [6., 1.6, 1.8], "Steel", true);
    let back = b.stock(g, -6., -34., 15.5, 262., 0.5);
    if g.has("bipod") { b.bipod([fore - 34., 0., -37.]) }
    let hold = [0., 0., -76.];
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "gun", [300., 0., -42.]);
    b.point("muzzle", "gun", [e, 0., 0.]);
    b.point("eject", "gun", [134., -18., 8.]);
    b.bump([-8., -24., -52.], [fore, 24., 22.], 0.);
    b.bump([fore, -16., -16.], [e, 16., 16.], 0.);
    b.bump([-20., -14., -134.], [24., 14., -44.], -13.);
    if g.stock != "none" { b.bump([-270., -18., -124.], [-8., 18., -4.], 0.) }
    Mounts { hold, sight: Some(("gun", [[10., 220.], [21.6, 0.]])), muzzle: ("gun", [l, 0.], 11.6), under: Some(("gun", [330., if wood { -42. } else { -40. }])), side: Some(("gun", [fore - 74., 21., -20.])), sling: Some([[fore - 60., 0., -39.], back]) }
}

/// One that never was: a smooth shell round a lit core, coils ahead, a cell for a magazine. Its back is x = 0.
pub fn scifi(g: &Gun, b: &mut Bench) -> Mounts {
    let fore = 262.;
    let l = fore + 150. * g.length;
    let line = |o: f64| -> Vec<Q> { vec![[-60., 22. + o, 10.], [40., 27. + o, 20.], [190., 27. + o, 24.], [fore - 6. + o, 15., 8.], [fore + o, -6., 6.], [fore - 26., -20. - o, 10.], [168., -24. - o, 10.], [150., -46. - o, 8.], [88., -46. - o, 8.], [74., -30. - o, 10.], [0., -30. - o, 14.], [-60., -18. - o, 8.]] };
    let shell = b.mill(&line(0.), &[], [-20., 20.], 5.6);
    let mut t: Vec<Shape> = vec![
        // The bed the core lies open in, above; room for the lid.
        b.mill(&[[86., 40., 0.], [92., 17., 5.], [176., 17., 5.], [184., 40., 0.]], &[], [-13., 13.], 0.),
        // A step all along its foot.
        b.flat(&[[-80., 16.6, 0.], [fore + 20., 16.6, 0.], [fore + 20., 40., 0.], [-80., 40., 0.]], &[], [-60., -13.], 0.),
        b.flat(&[[-80., -40., 0.], [fore + 20., -40., 0.], [fore + 20., -16.6, 0.], [-80., -16.6, 0.]], &[], [-60., -13.], 0.),
        b.turned(&[[0., fore - 30.], [14.6, fore - 30.], [14.6, fore + 10.], [0., fore + 10.]], [0.; 3], To::Ahead),
    ];
    for s in [1., -1.] {
        let y = |d: f64| if s > 0. { [20. - d, 40.] } else { [-40., -20. + d] };
        // Seams between its panels, and a long hollow a strip of light lies in.
        t.push(b.mill(&[[56.6, 40., 0.], [60.2, 40., 0.], [48.4, 4., 0.], [56.2, -12., 0.], [56.2, -60., 0.], [52.8, -60., 0.], [52.8, -12., 0.], [44.8, 4., 0.]], &[], y(4.2), 0.));
        t.push(b.mill(&[[204.4, 40., 0.], [208., 40., 0.], [218.6, 4., 0.], [210.6, -12., 0.], [210.6, -60., 0.], [207.2, -60., 0.], [207.2, -12., 0.], [215., 4., 0.]], &[], y(4.2), 0.));
        // Bars to hold low on its body, and a hatch over the cell.
        for i in 0..4 { let x = 66. + i as f64 * 5.6; t.push(b.mill(&[[x, -15., 0.], [x + 2.8, -15., 0.], [x + 2.8, -26., 0.], [x, -26., 0.]], &[], y(5.2), 0.)) }
        t.push(b.mill(&rect(94., -42., 146., -16.4, 3.), &[rect(95.4, -40.6, 144.6, -17.8, 2.)], y(4.6), 0.));
        t.push(b.mill(&rect(160., -20.4, 196., -16.4, 1.6), &[], y(4.8), 0.));
        t.push(b.mill(&[[66., 6., 2.], [196., 6., 2.], [200., 1.6, 2.], [196., -2.8, 2.], [66., -2.8, 2.], [62., 1.6, 2.]], &[], y(2.4), 0.));
        for i in 0..5 { let x = -44. + i as f64 * 15.; t.push(b.mill(&snub(&[[x, 9., 0.], [x + 8., 9., 0.], [x + 3., -7., 0.], [x - 5., -7., 0.]], 1.1), &[], y(5.), 0.)) }
    }
    // Dark metal inside, which shows where one plate of the shell ends and the next begins.
    let core = cut(b.mill(&line(-2.6), &[], [-16.4, 16.4], 1.), vec![t[0].clone(), t[3].clone(), b.block([-70., 11., -60.], [36., 30., 60.], 0.), b.block([-70., -30., -60.], [36., -11., 60.], 0.)]);
    b.rubbed("gun", "Alloy", 0.2, core);
    b.rubbed("gun", "Polymer", 0.35, cut(shell, t));
    for s in [1., -1.] {
        let y = |a: f64, z: f64| if s > 0. { [a, z] } else { [-z, -a] };
        // A second skin over its shoulder, and one behind.
        let brow = b.mill(&[[221., 17., 3.], [243., 10.5, 4.], [247., 0., 4.], [237., -9., 4.], [217., -9., 3.], [224., 4., 3.]], &[], y(19., 22.), 1.3);
        b.rubbed("gun", "Polymer", 0.5, brow);
        let cheek = b.mill(&[[62., 22., 3.], [198., 22., 3.], [207., 12., 3.], [202., 10., 1.5], [58., 10., 1.5], [55., 14., 2.]], &[], y(19., 21.4), 1.1);
        b.rubbed("gun", "Polymer", 0.4, cut(cheek, vec![b.mill(&rect(150., 14.6, 192., 17.6, 1.4), &[], y(20.6, 30.), 0.)]));
        let knob = b.turned(&[[0., -1.], [6.4, -1.], [6.4, 1.6], [5.6, 2.4], [0., 2.4]], [18., s * 16.4, -21.], if s > 0. { To::Left } else { To::Right });
        b.rubbed("gun", "Alloy", 0.7, cut(knob, vec![b.block([10., s * 18.2, -22.], [26., s * 30., -20.], 0.)]));
        b.stamp("gun", "Dark", "07", if s > 0. { [139., -37.] } else { [100., -37.] }, s * 16.6, 9.);
        b.stamp("gun", "Dark", "CELL", if s > 0. { [122., -28.] } else { [119., -28.] }, s * 16.6, 3.);
        b.stamp("gun", "Dark", "X-2090", if s > 0. { [78., 14.4] } else { [66., 14.4] }, s * 21.4, 3.);
    }
    for s in [1., -1.] {
        let strip = b.mill(&[[70., 3.4, 1.2], [193., 3.4, 1.2], [195., 1.6, 1.], [193., -0.2, 1.2], [70., -0.2, 1.2], [68., 1.6, 1.]], &[], if s > 0. { [17., 18.4] } else { [-18.4, -17.] }, 0.3);
        b.add("gun", "Glow", strip);
        for (x, z, y) in [(232., 2., 21.9), (-49., 12.5, 19.9), (32., -8., 19.9)] { b.screw("gun", [x, s * y, z], if s > 0. { To::Left } else { To::Right }, 2.8, true, 0.) }
        let vent = b.block([-54., s * 12., -8.], [28., s * 15.2, 10.], 0.);
        b.add("gun", "Dark", vent);
    }
    // ---- the lower frame, of metal: a keel, the well, the bow
    let keel = b.mill(&[[-58., -16., 2.], [fore - 30., -15., 2.], [fore - 34., -26., 6.], [176., -31., 8.], [158., -53., 6.], [82., -53., 6.], [68., -37., 8.], [6., -37., 8.], [-58., -25., 5.]], &[], [-15.6, 15.6], 2.4);
    let path = |d: f64| ring([120. - d * 0.12, -30. - d], 25., 11., 6., -6.8);
    b.rubbed("gun", "Alloy", 0.4, cut(keel, vec![b.loft(&[path(10.).out(0.7), path(50.).out(0.7)], [0., 0.])]));
    b.guard("gun", "Alloy", &[[92., -34., 0.], [88., -64., 8.], [78., -74., 10.], [30., -74., 12.], [10., -60., 5.], [10., -34., 0.]], &[[81., -42., 5.], [79., -61., 8.], [73., -67.4, 8.], [35., -67.4, 10.], [22., -54., 8.], [22., -42., 5.]], 6.6);
    b.trigger("gun", [54., -38.], 23., "flat");
    b.handle(g, [-2., -33.], 15., 98.);
    // ---- the core in its bed, a rod of light in a cage that slides
    let core = b.rod([84., 0., 19.], To::Ahead, 5.2, 100., 1.2);
    b.add("gun", "Glow", core);
    b.joint("bolt", "gun", [134., 0., 19.]);
    for i in 0..4 { let x = 100. + i as f64 * 19.; let r = b.turned(&[[6., x], [10.8, x], [10.8, x + 7.], [6., x + 7.], [6., x]], [0., 0., 19.], To::Ahead); b.rubbed("bolt", "Bright", 0.4, r) }
    for a in [0., 120., 240.] { let bar = swung(b.rod([98., 0., 28.4], To::Ahead, 1.7, 68., 0.4), [0., 0., 19.], 0, a); b.rubbed("bolt", "Bright", 0.4, bar) }
    // The lid over it stands open a little; it is thrown up to cool.
    b.joint("vent", "gun", [88., 0., 26.]);
    let lid = b.mill(&[[88., 24., 2.], [184., 24., 2.], [180., 31.4, 5.], [96., 31.4, 5.]], &[], [-12.4, 12.4], 1.8);
    let slots = (0..6).map(|i| b.mill(&rect(104. + i as f64 * 12., 10., 111. + i as f64 * 12., 60., 0.), &[], [-8., 8.], 0.)).collect();
    b.rubbed("vent", "Alloy", 0.4, cut(lid, slots));
    // ---- coils round the barrel, ever smaller, between three rails
    let look = if g.barrel == "plain" { "octagon" } else { g.barrel.as_str() };
    b.barrel("gun", &Barrel { from: fore - 40., to: l + 6., r: 8.4, bore: 4.6, y: 0., z: 0. }, look);
    let n = ((l - fore - 34.) / 17.).floor().max(2.) as usize;
    for i in 0..n {
        let x = fore + 6. + i as f64 * (l - fore - 34.) / n as f64;
        let r = 17. - 3.6 * i as f64 / n as f64;
        let coil = b.turned(&[[8.4, x], [r - 1., x], [r, x + 1.4], [r, x + 6.6], [r - 1., x + 8.], [8.4, x + 8.], [8.4, x]], [0.; 3], To::Ahead);
        b.rubbed("gun", "Bright", 0.3, coil);
        let lit = b.turned(&[[8.55, x + 8.], [r - 3.4, x + 8.], [r - 3.4, x + 11.4], [8.55, x + 11.4], [8.55, x + 8.]], [0.; 3], To::Ahead);
        b.add("gun", "Glow", lit);
    }
    for a in [0., 125., 235.] {
        let rail = b.mill(&[[fore - 20., 14.4, 0.], [fore + 4., 16., 4.], [l - 24., 13.4, 4.], [l - 6., 13.4, 2.], [l - 6., 20., 2.], [l - 26., 20.4, 4.], [fore + 8., 23., 6.], [fore - 20., 20., 0.]], &[], [-4.2, 4.2], 1.2);
        b.rubbed("gun", "Polymer", 0.5, swung(rail, [0.; 3], 0, a));
    }
    let head = b.turned(&[[8.4, l - 24.], [14.6, l - 24.], [16.2, l - 22.], [16.2, l - 6.], [13., l + 2.], [9.4, l + 2.], [8.4, l], [8.4, l - 24.]], [0.; 3], To::Ahead);
    let head = cut(head, (0..6).map(|i| swung(b.block([l - 19., -2., 12.], [l - 9., 2., 24.], 0.), [0.; 3], 0, 60. * i as f64 + 30.)).collect());
    b.rubbed("gun", "Steel", 0.5, head);
    // ---- the cell: a body with a window on each side that is lit
    let long = if g.has("longmag") { 118. } else { 70. };
    b.magazine("gun", &[path(2.), path(24.), path(long - 8.), path(long)], [0., 0.], [8., 2., 2.4], "Polymer", false);
    for s in [1., -1.] {
        let c = path(long * 0.5 + 16.).at;
        let k = long * 0.5 - 20.;
        let pane = b.mill(&[[c[0] - 12. + k * 0.12, c[2] + k, 3.], [c[0] + 12. + k * 0.12, c[2] + k, 3.], [c[0] + 12. - k * 0.12, c[2] - k, 3.], [c[0] - 12. - k * 0.12, c[2] - k, 3.]], &[], if s > 0. { [9.6, 11.7] } else { [-11.7, -9.6] }, 0.5);
        b.add("magazine", "Glow", pane);
        for d in [-6., 6.] { let bar = b.block([c[0] - 14., s * 11.2, c[2] + d - 1.2], [c[0] + 14., s * 12.8, c[2] + d + 1.2], 0.4); b.add("magazine", "Steel", bar) }
    }
    // ---- a way to aim, and what goes to the shoulder
    b.rail("gun", "Alloy", [-42., 74.], [0., 22.], To::Up);
    if !g.has("scope") && !g.has("reddot") { b.sights("gun", [-34., 29., 10.], [200., 25., 14.], 18., false) }
    let back = b.stock(g, -58., 0., 17., 170., 0.6);
    let hold = [-12., 0., -72.];
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "gun", [208., 0., -24.]);
    b.point("muzzle", "gun", [l + 6., 0., 0.]);
    b.point("eject", "gun", [134., 0., 30.]);
    b.bump([-60., -20., -34.], [fore, 20., 31.], 0.);
    b.bump([fore, -20., -20.], [l + 6., 20., 23.], 0.);
    b.bump([88., -14., -110.], [140., 14., -40.], -7.);
    b.bump([-44., -14., -130.], [4., 14., -32.], -15.);
    if g.stock != "none" { b.bump([-232., -18., -106.], [-60., 18., 20.], 0.) }
    Mounts { hold, sight: Some(("gun", [[-38., 70.], [29.6, 0.]])), muzzle: ("gun", [l + 6., 0.], 8.4), under: Some(("gun", [214., -22.])), side: Some(("gun", [226., 20., 4.])), sling: Some([[fore - 40., 0., -25.], back]) }
}
