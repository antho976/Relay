//! Guns for two hands: the rifle, the shotgun, the submachine gun, the sniper's rifle and one that never was.

use super::gun::Gun;
use super::gun_bench::*;
use super::gun_fit::Mounts;
use super::gun_parts::Barrel;
use crate::recipe::Shape;
use std::f64::consts::PI;

/// A shotgun's wrist from the scallops of its body to where its butt begins, `x` and `z` those of the stock: it turns down
/// behind the triggers, for a hand that goes round it to have the front one ahead of its finger, and the comb begins behind the thumb.
fn half_grip(x: f64, z: f64) -> Vec<Ring> {
    // How far back, its top and its underside, and half its breadth there.
    let k = [(-2., 16.5, -18.5, 15.5), (14., 14., -22., 14.8), (26., 8.4, -31., 14.4), (38., 2.4, -44.5, 14.4), (50., -2., -58.5, 14.8), (61., -4., -71., 15.3), (71., -4., -82.5, 15.6), (81., -3.2, -88.5, 15.8), (90., -2.6, -86., 15.9), (98., -2.2, -74., 15.9), (108., -2.8, -60., 16.), (121., -5.2, -50.4, 16.2)];
    k.iter().enumerate().map(|(i, (d, top, low, wide))| ring([x - d, z + (top + low) / 2.], (top - low) / 2., *wide, if i < 2 { 3.4 - 0.5 * i as f64 } else { 2.4 }, 90. + (i as f64 - 6.).max(0.))).collect()
}

impl Bench {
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
                // One steel rod bent round, on a block it folds at.
                let hub = self.block([x - 16., -13., z - h * 0.9], [x + 1., 13., z + h * 0.9], 2.4);
                self.rubbed("gun", "Steel", 0.3, hub);
                for s in [1., -1.] {
                    let r: Vec<Q> = super::loft::curve(&[[x - 4., 10.5 * s, z + 4.], [x - 60., 11.5 * s, z + 3.], [e + 50., 12.5 * s, z - 20.], [e + 22., 12.5 * s, z - 33.], [e + 13., 12.5 * s, z - 60.], [e + 9., 12.5 * s, z - 90.]].map(|p| p.map(|v| v as f32)), if self.fine.seg > 1 { 6 } else if self.apart && self.fine.off < 0.2 { 5 } else { 3 }).iter().map(|p| p.map(f64::from)).collect();
                    let bar = if self.apart { self.bar(&r, 3.6) } else { self.wire(&r, 3.6, false) };
                    self.rubbed("gun", "Steel", 0.4, bar);
                    let pin = self.rod([x - 8., s * 11., z + 4.], if s > 0. { To::Left } else { To::Right }, 5.4, 4.6, 1.);
                    self.rubbed("gun", "Bright", 0.4, pin);
                }
                // All of it hangs under the line of the rods, so that an eye comes down to the sights over them.
                let at = z;
                let z = z - 30.;
                // A curved butt of steel with a ribbed rubber face; the rods run down into it.
                let face = [[e + 5., z + 13., 3.], [e + 1., z - 20., 60.], [e + 2.4, z - 60., 60.], [e - 3., z - 108., 4.], [e + 5., z - 111., 4.], [e + 10., z - 96., 14.], [e + 12., z - 56., 40.], [e + 14., z - 6., 14.], [e + 13., z + 12.4, 2.6]];
                let butt = self.mill(&face, &[], [-17.4, 17.4], 2.2);
                self.rubbed("gun", "Steel", 0.6, butt);
                let skin = [[e + 5.4, z + 9., 1.], [e + 0.4, z - 20., 60.], [e + 1.8, z - 60., 60.], [e - 3., z - 104., 1.], [e - 8., z - 103., 1.], [e - 3.4, z - 60., 60.], [e - 4.8, z - 20., 60.], [e + 0.2, z + 10., 1.]];
                let skin = self.plain().mill(&skin, &[], [-15.4, 15.4], 0.);
                let skin = cut(skin, (0..9).map(|i| self.block([e - 20., -30., z - 97. + i as f64 * 11.4], [e - if i < 2 { 5.4 } else { 2.2 }, 30., z - 93.4 + i as f64 * 11.4], 0.)).collect());
                self.rubbed("gun", "Rubber", 0.7, skin);
                // The rods end in two sockets on its front.
                for s in [1., -1.] {
                    let boss = self.mill(&[[e + 6., z - 46., 0.], [e + 15.4, z - 47., 2.4], [e + 15.4, z - 67., 2.4], [e + 6., z - 70., 0.]], &[], if s > 0. { [6.4, 18.4] } else { [-18.4, -6.4] }, 1.2);
                    self.rubbed("gun", "Steel", 0.5, boss);
                    self.screw("gun", [e + 10.8, s * 18.2, z - 57.], if s > 0. { To::Left } else { To::Right }, 2.6, true, 0.);
                }
                let bar = self.rod([e + 40., -13., at - 24.6], To::Left, 3.2, 26., 0.6);
                self.rubbed("gun", "Steel", 0.4, bar);
            }
            "classic" => {
                // Wood drawn back from the receiver: a wrist, a comb, and a butt with a pad.
                let k = [ring([x + 2., z - 1.], h, 15.5, 3.4, 90.), ring([x - long * 0.10, z - 4. * drop], h * 0.88, 14.6, 2.8, 93.), ring([x - long * 0.23, z - 14. * drop], h * 0.86, 14.6, 2.4, 96.), ring([x - long * 0.38, z - 29. * drop], h * 1.14, 16.4, 2.3, 96.), ring([x - long * 0.62, z - 50. * drop], h * 1.68, 18.6, 2.3, 94.), ring([x - long * 0.86, z - 65. * drop], h * 2.16, 19.8, 2.4, 91.), ring([e, z - 70. * drop], h * 2.38, 20.2, 2.4, 90.)];
                // Out of what it is let into it comes a hair narrower than that is.
                let k = if self.apart { let mut k = k; k[0] = ring([x + 2., z], h - 0.9, 12.6, 2.6, 90.); k[1] = ring([x - 14., z - 1. * drop], h * 0.90, 12.9, 2.5, 92.); k } else { k };
                // A shotgun's goes on into the scallops of its body.
                let own = g.kind == "shotgun" && !self.apart;
                let k = if own { [half_grip(x, z), k[3..].to_vec()].concat() } else { k.to_vec() };
                let rings: Vec<Ring> = own.then(|| Ring { at: [x + 22., 0., z], ..k[0] }).into_iter().chain(through(&k, if self.fine.seg > 1 { 6 } else { 3 })).collect();
                let body = self.loft(&rings, [0., 0.]);
                // The grip is cut off flat below, and shod with steel.
                let foot = |b: &Bench, low: f64, high: f64| b.block([x - 110., -40., z + low], [x - 48., 40., z + high], 0.);
                let body = if own {
                    let shoe: Vec<Ring> = through(&half_grip(x, z), if self.fine.seg > 1 { 6 } else { 3 }).into_iter().map(|r| r.out(0.5)).collect();
                    let shoe = keep(self.loft(&shoe, [0., 0.]), foot(self, -84.2, -81.6));
                    self.rubbed("gun", "Steel", 0.4, shoe);
                    cut(body, vec![foot(self, -110., -81.8)])
                } else { body };
                self.rubbed("gun", if g.grip == "polymer" { "Wood" } else { g.hand() }, 0.6, body);
                let last = rings[rings.len() - 1];
                let at = |d: f64, o: f64| Ring { at: [last.at[0] - d, 0., last.at[2]], ..last.out(o) };
                let line = self.loft(&[at(-0.4, 0.5), at(2.6, 0.5)], [0., 0.]);
                self.add("gun", "Steel", line);
                let pad = self.loft(&[at(2.6, 0.2), at(8., 0.4), at(15., -0.6)], [0., 4.]);
                let pad = cut(pad, (0..7).map(|i| self.block([e - 30., -40., last.at[2] - last.long + 12. + i as f64 * last.long * 0.27], [e - 17.4, 40., last.at[2] - last.long + 14.6 + i as f64 * last.long * 0.27], 0.)).collect());
                self.rubbed("gun", "Rubber", 0.5, pad);
            }
            "skeleton" => {
                // Milled out of one plate, its cheek rest and its pad on it.
                let top = z + h * 0.55;
                let outer = [[x + 1., top, 2.], [e + 4., top - 3., 4.], [e + 4., z - 100., 6.], [e + 24., z - 103., 8.], [e + 70., z - 62., 22.], [x - 40., z - h - 9., 18.], [x + 1., z - h, 3.]];
                let hole = [[x - 34., top - 15., 5.], [e + 26., top - 18., 6.], [e + 26., z - 80., 6.], [e + 64., z - 48., 14.], [x - 48., z - h + 3., 8.]];
                let web = self.mill(&outer, &[hole.to_vec()], [-10.5, 10.5], 2.2);
                let thin = [1., -1.].iter().map(|s| { let l = [[x - 20., z - h + 2., 5.], [x - 20., top - 5., 3.], [e + 12., top - 8., 3.], [e + 12., top - 12.4, 2.], [x - 30., top - 10.4, 3.]]; self.mill(&l, &[], if *s > 0. { [8.6, 14.] } else { [-14., -8.6] }, 0.) }).collect();
                let web = if self.apart {
                    let plain = self.plain();
                    // A slot for a strap by its toe; one long hollow, round at its ends.
                    let slot = plain.mill(&rect(e + 11., z - 74., e + 16.4, z - 44., 2.6), &[], [-30., 30.], 0.);
                    let deep = [[9.2, 20.], [-20., -9.2]].map(|y| plain.mill(&[[x - 40., z - h - 1., 3.], [e + 62., z - 53., 3.], [e + 66., z - 59., 3.], [x - 40., z - h - 6.6, 3.]], &[], y, 0.));
                    // What sets the height of the cheek's rest.
                    if g.kind != "scifi" {
                        for s in [1., -1.] {
                            let to = if s > 0. { To::Left } else { To::Right };
                            let wheel = self.knurl([e + 60., s * 10., top - 7.4], to, 6.8, 5., 11, 0.9);
                            self.rubbed("gun", "Gear", 0.6, wheel);
                            let cap = self.prism([e + 60., s * 14.6, top - 7.4], to, 3.6, 1.6, 12);
                            self.rubbed("gun", "Bright", 0.4, cap);
                        }
                    }
                    cut(web, [vec![slot], deep.to_vec()].concat())
                } else { cut(web, thin) };
                self.rubbed("gun", hard, 0.4, web);
                let rest = self.loft(&through(&[ring([e + 34., top + 1.], 6., 13., 3.4, 90.), ring([e + 80., top + 3.4], 8.4, 15.4, 3., 90.), ring([x - 92., top + 1.], 6., 12.6, 3.4, 90.)], 3), [3., 3.]);
                self.rubbed("gun", "Rubber", 0.7, rest);
                if !self.apart { for d in [46., 74.] { self.screw("gun", [e + d, 15., top - 1.5], To::Left, 3.4, true, 0.); self.screw("gun", [e + d, -15., top - 1.5], To::Right, 3.4, true, 0.) } }
                self.pad(e + 4., z - 106., top + 6., 14.);
            }
            _ => {
                // A tube with a stock that slides on it.
                let tube = self.turned(&[[0., x - long * 0.62], [13., x - long * 0.62], [14.4, x - long * 0.62 + 2.], [14.4, x - 10.], [17.2, x - 9.], [17.2, x - 1.], [14., x + 1.], [0., x + 1.]], [0., 0., z], To::Ahead);
                self.rubbed("gun", "Steel", 0.4, tube);
                let nut: Vec<Shape> = (0..4).map(|i| swung(self.block([x - 12., -2.4, z + 15.4], [x - 4., 2.4, z + 20.], 0.), [0., 0., z], 0, 45. + i as f64 * 90.)).collect();
                let ring_ = cut(self.turned(&[[13., x - 9.6], [18.6, x - 9.6], [18.6, x - 2.4], [13., x - 2.4], [13., x - 9.6]], [0., 0., z], To::Ahead), nut);
                // On another's body the tube's own shoulder lies flat on the collar there.
                if !self.apart { self.add("gun", "Steel", ring_) }
                let a = x - long * 0.26;
                let outer = [[a, z + 19., 6.], [e + 4., z + 13., 5.], [e + 4., z - 112., 5.], [e + 20., z - 115., 8.], [e + 46., z - 66., 22.], [a - 24., z - 28., 12.], [a, z - 22., 5.]];
                let hole = [[e + 24., z - 26., 5.], [e + 24., z - 87., 6.], [e + 49., z - 46., 12.], [a - 58., z - 25.5, 4.]];
                // How far it is out to each side.
                let w = if self.apart { 16. } else { 18.6 };
                let body = self.mill(&outer, &[hole.to_vec()], [-w, w], 2.6);
                let mut tools: Vec<Shape> = Vec::new();
                for s in [1., -1.] {
                    let y = |d: f64| if s > 0. { [w - d, 30.] } else { [-30., -w + d] };
                    // Drawn in toward its foot, with a long hollow along the tube.
                    tools.push(self.mill(&[[a + 4., z - 19., 0.], [e - 4., z - 25., 0.], [e - 4., z - 140., 0.], [a + 4., z - 140., 0.]], &[], y(5.6), 0.));
                    tools.push(self.plain().mill(&[[a - 12., z + 8., 4.], [e + 46., z + 8., 4.], [e + 46., z - 6., 4.], [a - 12., z - 6., 4.]], &[], y(1.8), 0.));
                    // Ribs where a cheek and a shoulder have it, and a hole for a strap's pin.
                    if !self.apart { for i in 0..4 { let x = e + 12. + i as f64 * 7.; tools.push(self.mill(&[[x, z + 6.4, 0.], [x + 2.4, z + 6.4, 0.], [x + 2.4, z - 4.4, 0.], [x, z - 4.4, 0.]], &[], y(2.8), 0.)) } }
                    for i in 0..4 { let v = z - 44. - i as f64 * 10.; tools.push(self.mill(&[[e + 6., v, 0.], [e + 20., v, 0.], [e + 20., v - 2.6, 0.], [e + 6., v - 2.6, 0.]], &[], y(7.), 0.)) }
                    tools.push(self.turned_by(&[[0., 0.], [4.6, 0.], [4.6, 20.], [0., 20.]], [e + 60., s * 12.6, z + 1.], if s > 0. { To::Left } else { To::Right }, if self.fine.seg > 1 { 32 } else { 14 }));
                    tools.push(self.flat(&[[e + 60., s * 20., 0.], [a + 4., s * 15.4, 0.], [a + 4., s * 40., 0.], [e + 60., s * 40., 0.]], &[], [z - 60., z + 60.], 0.));
                }
                if self.apart {
                    // A soft strip for the cheek, let in along its top.
                    let cheek = self.plain().mill(&[[a - 8., z + 16., 0.], [e + 22., z + 11., 0.], [e + 22., z + 15.6, 3.], [e + 34., z + 19.4, 8.], [a - 30., z + 22.4, 8.], [a - 8., z + 20.6, 2.]], &[], [-11.4, 11.4], 1.7);
                    self.rubbed("gun", "Rubber", 0.6, cheek);
                }
                self.rubbed("gun", hard, 0.45, cut(body, tools));
                let lever = self.mill(&[[a - 6., z - 24., 2.], [a - 44., z - 26., 2.], [a - 40., z - 35., 4.], [a - 12., z - 31., 5.]], &[], [-7., 7.], 1.2);
                self.rubbed("gun", hard, 0.6, lever);
                self.pad(e + 4., z - 112., z + 12., w - 2.1);
            }
        }
        // Where a strap is fixed under it.
        match g.stock.as_str() {
            "none" => [x - 13., 0., z - 12.],
            "wire" => [e + 40., 0., z - 28.],
            "classic" => [x - long * 0.62, 0., z - 50. * drop - h * 1.68 - 1.],
            "skeleton" => [e + 15., 0., z - 102.],
            _ => [e + 13., 0., z - 114.],
        }
    }

    /// Rubber for the shoulder, grooved.
    fn pad(&mut self, x: f64, low: f64, high: f64, half: f64) {
        let pad = self.plain().drawn(&rect(-half, low, half, high, half * 0.42), &[], [x - 13., x + 0.6], 3.);
        let n = ((high - low - 16.) / 17.).floor() as usize;
        let cuts = (0..n).map(|i| self.block([x - 20., -60., low + 12. + i as f64 * 17.], [x - 10.6, 60., low + 18. + i as f64 * 17.], 0.)).collect();
        self.rubbed("gun", "Rubber", 0.5, cut(pad, cuts));
    }

    /// A pistol grip under a receiver, its scales on it.
    pub(super) fn handle(&mut self, g: &Gun, top: P, lean: f64, long: f64) -> Vec<Ring> {
        let rings = self.grip_rings(top, lean, long, [21., 13.6], 2.9);
        let body = self.loft(&rings, [0., 3.]);
        let mat = if g.grip == "rubber" { "Polymer" } else { g.hand() };
        self.rubbed("gun", mat, if g.grip == "wood" || g.grip == "ivory" { 0.8 } else { 0.5 }, body);
        if g.grip != "wood" && g.grip != "ivory" {
            let (s, c) = lean.to_radians().sin_cos();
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
            let body = self.plain().turned(&[[0., x], [r * 0.9, x], [r * 1.06, x + 1.4], [r * 1.06, x + 7.], [r, x + 8.], [r, e - 1.6], [r - 1.4, e], [bore + 1.6, e], [bore + 0.8, e - 1.2], [bore + 0.8, x + 6.], [0., x + 6.]], at, To::Ahead);
            let t = (0..5).map(|i| swung(self.plain().flat(&[[x + 15.4, -1.5, 0.], [e - 7.4, -1.5, 0.], [e - 6., 0., 0.], [e - 7.4, 1.5, 0.], [x + 15.4, 1.5, 0.], [x + 14., 0., 0.]], &[], [z + bore * 0.4, z + r + 4.], 0.), at, 0, i as f64 * 60. - 120.)).collect();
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
    ];
    // Panels milled a little into its sides.
    for y in [[15.1, 30.], [-30., -15.1]] { t.push(b.mill(&[[20., -5., 2.], [84., -5., 2.], [84., 5., 2.], [30., 5., 4.]], &[], y, 0.)) }
    b.rubbed("gun", "Steel", 0.35, cut(up, t));
    if b.apart {
        b.rail("gun", "Steel", [3., 182.], [0., RAIL - 1.], To::Up);
        b.of = "barrel";
        b.rail("gun", "Steel", [200., fore - 4.], [0., RAIL - 1.], To::Up);
        b.of = "body";
    } else { b.rail("gun", "Steel", [3., fore - 4.], [0., RAIL - 1.], To::Up) }
    // The lump that throws cases ahead, the plug of the closing help.
    let lump = b.mill(&[[84., -7., 0.], [99., -7., 0.], [99., 8.4, 1.], [94., 8.4, 2.]], &[], [-20.6, -14.], 1.4);
    b.rubbed("gun", "Steel", 0.3, lump);
    // The port's lid, folded down flat against the side, on its long pin.
    let lid = b.mill(&rect(102., -12.6, 160., -7.6, 1.2), &[], [-16.8, -14.6], 0.4);
    b.rubbed("gun", "Gear", 0.3, lid);
    let hinge = b.turned_by(&[[0., 0.], [1.3, 0.], [1.3, 64.], [0., 64.]], [99., -16.4, -7.2], To::Ahead, 10);
    b.add("gun", "Gear", hinge);
    let help = b.plain().turned(&[[0., 0.], [6.4, 0.], [6.4, 13.], [5.2, 14.4], [0., 14.4]], [62., -14.6, 3.4], To::Back);
    b.rubbed("gun", "Steel", 0.6, swung(help, [62., -14.6, 3.4], 2, -20.));
    // ---- the bolt, seen through the port, with its handle on the left
    b.joint("bolt", "gun", [130., 0., 0.]);
    let bolt = b.plain().turned(&[[0., 98.], [11.6, 98.], [12.4, 99.], [12.4, 164.], [0., 164.]], [0., 0., 1.], To::Ahead);
    let bolt = cut(bolt, vec![b.block([112., -14., 9.5], [150., 14., 20.], 0.), b.turned_by(&[[0., 140.], [3.2, 140.], [3.2, 156.], [0., 156.]], [0., -12.6, 2.], To::Ahead, 8), b.turned_by(&[[12.7, 104.], [11.6, 104.8], [11.6, 107.2], [12.7, 108.], [20., 108.], [20., 104.], [12.7, 104.]], [0., 0., 1.], To::Ahead, 20)]);
    b.rubbed("bolt", "Bright", 0.6, bolt);
    let knob = b.turned(&[[0., 0.], [3., 0.], [3., 14.], [6.6, 15.], [7., 17.], [5.8, 21.], [7., 25.], [7., 30.], [5.6, 32.], [0., 32.]], [168., 6., 5.], To::Left);
    b.rubbed("bolt", "Gear", 0.8, knob);
    // ---- lower receiver, with the well and the bow
    let flat = [[1., -12.4, 1.], [186., -12.4, 1.], [186., -24., 3.], [181., -31., 4.], [24., -31., 8.], [8., -27., 6.], [1., -22., 3.]];
    let low = b.mill(if b.apart { &flat } else { &[[1., -12.4, 1.], [186., -12.4, 1.], [186., -22., 3.], [181., -30., 4.], [177.6, -60., 3.], [111., -65., 3.], [113., -40., 8.], [105., -31., 6.], [24., -31., 8.], [8., -27., 6.], [1., -22., 3.]] }, &[], [-12.6, 12.6], 1.7);
    // The well grows out of it, wider only where the magazine goes in.
    let thick = b.mill(&[[116., -25., 9.], [177., -21., 9.], [179.4, -56., 6.], [178., -61.6, 2.], [111.4, -66.6, 2.], [112.6, -50., 9.]], &[], [-13.4, 13.4], 1.4);
    let mut t = Vec::new();
    for s in [1., -1.] {
        let y = |d: f64| if s > 0. { [13.4 - d, 30.] } else { [-30., -13.4 + d] };
        // One long shield let into each side; grooves up the front edge for a hand.
        t.push(b.mill(&[[122., -30.6, 4.], [160., -28.2, 4.], [156.6, -53.4, 4.], [119.6, -56.2, 4.]], &[], y(1.2), 0.));
        for i in 0..5 { let z = -28.6 - i as f64 * 5.6; t.push(b.mill(&[[166.4, z, 0.], [190., z + 1.6, 0.], [190., z - 0.8, 0.], [166.4, z - 2.4, 0.]], &[], y(1.1), 0.)) }
        // The mouth is drafted out a little all round.
        t.push(b.drawn(&[[s * 13.5, -70., 0.], [s * 30., -70., 0.], [s * 30., -57., 0.]], &[], [100., 190.], 0.));
    }
    let path = |d: f64| { let f = d / 430.; let (s, c) = f64::sin_cos(f); ring([143. + 430. * (1. - c), -26. - 430. * s], 29.5, 10.6, 5., f.to_degrees() + 1.) };
    let hole: Vec<Ring> = [20., 50.].map(|d| path(d).out(0.7)).to_vec();
    t.push(b.loft(&hole, [0., 0.]));
    b.rubbed("gun", "Steel", 0.35, if b.apart { low } else { cut(join(low, vec![thick]), t) });
    b.of = "";
    b.guard("gun", "Steel", &[[116., -29., 0.], [114.6, -58., 6.], [106., -63.5, 8.], [66., -63.5, 9.], [52., -50., 4.], [50., -29., 0.]], &[[110., -35., 4.], [109.4, -54., 6.], [103., -58.6, 7.], [69., -58.6, 7.], [58.5, -48., 5.], [58., -35., 4.]], 6.4);
    b.of = "body";
    b.trigger("gun", [82., -31.], 22., false);
    b.pins("gun", 12.6, &[[14., -19., 3.2], [175., -17.4, 3.], [84., -23.5, 1.9], [66., -23.5, 1.9]]);
    for s in [1., -1.] {
    let sel = b.turned(&[[0., 0.], [5.4, 0.], [5.4, 2.4], [4.6, 3.2], [0., 3.2]], [44., 12.4 * s, -21.], if s > 0. { To::Left } else { To::Right });
    let bar = b.mill(&[[42., -18.4, 2.], [60., -17.8, 2.], [61., -22., 2.], [42., -23.6, 2.]], &[], if s > 0. { [14.6, 18.] } else { [-18., -14.6] }, 0.9);
    let bar = cut(bar, (0..3).map(|i| b.block([52. + i as f64 * 2.6, if s > 0. { 17.2 } else { -19. }, -26.], [53.2 + i as f64 * 2.6, if s > 0. { 19. } else { -17.2 }, -14.], 0.)).collect());
    b.rubbed("gun", "Gear", 0.8, sel);
    b.rubbed("gun", "Gear", 0.8, bar);
    }
    // The button that lets the magazine go, in a fence so nothing presses it by chance.
    let fence = b.mill(&[[95., -14.6, 3.], [112., -14.6, 3.], [112., -29.6, 4.], [101., -29.6, 4.], [95., -24., 3.]], &[vec![[97.6, -17., 2.], [109.4, -17., 2.], [109.4, -27., 3.], [102.4, -27., 3.], [97.6, -22.8, 2.]]], [-15.2, -12.], 0.6);
    b.rubbed("gun", "Steel", 0.5, fence);
    let press = b.turned(&[[0., 0.], [4.2, 0.], [4.2, 3.], [3.4, 3.8], [2.4, 3.2], [0., 3.]], [103.8, -12.4, -21.6], To::Right);
    b.rubbed("gun", "Bright", 0.8, press);
    // On its other side what holds the bolt open, ridged for a thumb.
    let catch = b.mill(&[[96., -14., 2.], [110., -14., 2.], [109., -20., 1.], [104., -28., 2.], [98., -28., 2.], [100., -20., 1.]], &[], [12., 15.4], 0.9);
    b.rubbed("gun", "Gear", 0.7, catch);
    b.of = "";
    b.handle(g, [44., -26.], 21., 98.);
    // ---- the barrel in its hand guard
    b.of = "barrel";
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
        let tube = b.drawn(&sec, &[(0..8).map(|i| { let (s, c) = ((i as f64 + 0.5) / 8. * std::f64::consts::TAU).sin_cos(); [14. * c, 14. * s - 1., 0.] }).collect()], [189., fore], 1.2);
        let n = ((fore - 215.) / 38.).floor().max(1.) as usize;
        let step = (fore - 212.) / n as f64;
        let mut t = Vec::new();
        for i in 0..n {
            let x = 204. + i as f64 * step;
            t.push(b.plain().mill(&rect(x, -8., x + step - 9., 1.4, 4.7), &[], [-50., 50.], 0.));
            let e = x + step - 9.;
            // Seldom seen, so its ends are plain slants.
            t.push(b.flat(&[[x + 4., -4.6, 0.], [e - 4., -4.6, 0.], [e, 0., 0.], [e - 4., 4.6, 0.], [x + 4., 4.6, 0.], [x, 0., 0.]], &[], [-60., -8.], 0.));
        }
        // Its nose cut back below.
        t.push(b.mill(&[[fore - 14., -24., 0.], [fore + 3., -24., 0.], [fore + 3., -6., 0.]], &[], [-50., 50.], 0.));
        b.rubbed("gun", "Polymer", 0.5, cut(tube, t));
        for x in [196.] { for s in [1., -1.] { b.screw("gun", [x, s * 18.6, -3.], if s > 0. { To::Left } else { To::Right }, 3., true, 0.) } }
    }
    // Gas block and its pipe, the front post on a foot, the back sight folded up.
    // A collar right up to the guard, a neck on it that the pipe goes into, two screws that clamp it from below.
    let collar = b.turned(&[[7., fore - 3.], [13.2, fore - 3.], [13.8, fore - 2.2], [13.8, fore + 1.6], [12.6, fore + 2.6], [12.6, fore + 21.], [11.4, fore + 22.4], [7., fore + 22.4], [7., fore - 3.]], [0.; 3], To::Ahead);
    b.rubbed("gun", "Steel", 0.4, collar);
    let neck = b.mill(&[[fore - 2.6, 4., 0.], [fore + 21., 4., 0.], [fore + 21., 11., 2.], [fore + 11., 17.4, 4.], [fore - 2.6, 17.4, 0.]], &[], [-6.2, 6.2], 1.4);
    b.rubbed("gun", "Steel", 0.5, neck);
    let under = b.mill(&[[fore + 3., -4., 0.], [fore + 20., -4., 0.], [fore + 18.6, -16.4, 2.], [fore + 4.4, -16.4, 2.]], &[], [-5.4, 5.4], 1.2);
    b.rubbed("gun", "Steel", 0.4, under);
    for x in [fore + 8., fore + 15.] { b.screw("gun", [x, -5.2, -12.2], To::Right, 2.1, true, 0.); b.screw("gun", [x, 5.2, -12.2], To::Left, 2.1, true, 0.) }
    b.of = "body";
    if !g.has("scope") && !g.has("reddot") {
        let fore = if b.apart { 190. } else { fore };
        // They stand on posts, so that an eye is a hand's breadth over the stock.
        let top = RAIL + 6.6;
        let foot = b.mill(&[[fore - 30., top - 3., 1.], [fore - 8., top - 3., 1.], [fore - 10., top + 6., 2.], [fore - 26., top + 6., 2.]], &[], [-11.6, 11.6], 1.);
        b.rubbed("gun", "Gear", 0.4, foot);
        let ears = cut(b.mill(&[[fore - 27., top + 4., 0.], [fore - 9., top + 4., 0.], [fore - 13.4, top + 36., 3.], [fore - 21., top + 36., 3.]], &[], [-9., 9.], 1.), vec![b.turned(&[[0., fore - 40.], [6.6, fore - 40.], [6.6, fore], [0., fore]], [0., 0., top + 29.5], To::Ahead), b.block([fore - 40., -4.2, top + 30.], [fore, 4.2, top + 52.], 0.)]);
        b.rubbed("gun", "Gear", 0.5, ears);
        let post = b.turned(&[[0., top + 5.], [1.8, top + 5.], [1.2, top + 29.4], [0., top + 29.4]], [fore - 18., 0., 0.], To::Up);
        b.rubbed("gun", "Bright", 0.4, post);
        let foot = b.mill(&[[10., top - 3., 1.], [34., top - 3., 1.], [32., top + 6., 2.], [12., top + 6., 2.]], &[], [-11.6, 11.6], 1.);
        b.rubbed("gun", "Gear", 0.4, foot);
        let leaf = cut(b.drawn(&[[-9., top + 3., 0.], [9., top + 3., 0.], [8., top + 32., 5.], [4., top + 37., 4.], [-4., top + 37., 4.], [-8., top + 32., 5.]], &[], [17., 23.], 1.), vec![b.turned(&[[0., 0.], [3.6, 0.], [3.6, 60.], [0., 60.]], [0., 0., top + 29.5], To::Ahead)]);
        b.rubbed("gun", "Gear", 0.5, leaf);
        let nut = b.turned(&[[0., 0.], [5., 0.], [5., 4.], [4.4, 4.6], [0., 4.6]], [20., -11.4, top + 2.], To::Right);
        b.rubbed("gun", "Gear", 0.6, nut);
    }
    // ---- the magazine
    b.of = "";
    let long = if g.has("longmag") { 235. } else { 138. };
    let n = if b.fine.seg > 1 { 11 } else { 6 };
    let rings: Vec<Ring> = (0..=n).map(|i| path(4. + (long - 4.) * i as f64 / n as f64)).collect();
    b.magazine("gun", &rings, [4.9, 52.], [8., 2.4, 2.], if wood { "Steel" } else { "Polymer" }, true);
    let back = b.stock(g, 1., -1., 15., 258., 0.62);
    let hold = [30., 0., -66.];
    b.point("grip_main", "gun", hold);
    b.of = "barrel";
    b.point("grip_off", "gun", [(fore + 200.) / 2., 0., -22.]);
    b.point("thumb_off", "gun", [(fore + 200.) / 2. + 34., 23., 4.]);
    b.point("muzzle", "gun", [e, 0., 0.]);
    b.of = "body";
    b.point("eject", "gun", [130., -16., 2.]);
    b.bump([0., -16., -32.], [190., 16., 25.], 0.);
    b.of = "barrel";
    b.bump([190., -19., -22.], [fore, 19., 25.], 0.);
    b.bump([fore, -11., -12.], [e, 11., 16.], 0.);
    b.of = "";
    b.bump([112., -12., -128.], [168., 12., -32.], 12.);
    b.bump([2., -14., -122.], [44., 14., -30.], -21.);
    if g.stock != "none" { b.bump([-265., -18., -116.], [0., 18., 20.], 0.) }
    Mounts { hold, sight: Some(("gun", [[8., 180.], [RAIL + 6.6, 0.]])), muzzle: ("gun", [l, 0.], 8.4), under: Some(("gun", [fore - 74., if wood { -24. } else { -21. }])), side: Some(("gun", [fore - 66., if wood { 18. } else { 18.6 }, -2.])), sling: Some([[fore - 14., 0., -22.], back]) }
}

/// Two barrels side by side that tip down to load, in a round steel body with a wooden stock. The breech is x = 0.
pub fn shotgun(g: &Gun, b: &mut Bench) -> Mounts {
    // Without a stock it is cut short, to be carried under a coat.
    let l = if g.stock == "none" { 100. + 270. * g.length } else { 120. + 430. * g.length };
    const Y: f64 = 11.6;
    let wood = if g.grip == "polymer" { "Polymer" } else { g.hand() };
    b.of = "barrel";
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
    let rib = b.drawn(&[[-3.4, 5., 0.], [3.4, 5., 0.], [2.9, 13.4, 0.7], [-2.9, 13.4, 0.7]], &[], [1., l - 1.5], 0.5);
    let n = if b.fine.seg > 1 { 60 } else { 24 };
    let cuts = (0..n).map(|i| { let x = 8. + (l - 40.) * i as f64 / n as f64; b.block([x, -2., 13.05], [x + (l - 40.) / n as f64 * 0.55, 2., 15.], 0.) }).collect();
    b.rubbed("barrel", "Barrel", if b.apart { 0. } else { 0.2 }, if b.apart { rib } else { cut(rib, cuts) });
    let low = b.drawn(&rect(-4., -11.6, 4., -6., 1.), &[], [200., l - 2.], 0.5);
    b.add("barrel", "Barrel", low);
    let bead = b.turned(&[[0., 0.], [1.1, 0.], [1.1, 1.2], [2.1, 2.], [2.4, 3.2], [1.9, 4.6], [0., 5.4]], [l - 8., 0., 13.], To::Up);
    b.rubbed("barrel", "Brass", 0.6, bead);
    // Flats under the breech, that lie on the bar of the body and leave no gap at its side.
    b.of = if b.apart { "" } else { "barrel" };
    let flats = b.mill(&rect(0.2, -13.2, 30., -3.2, 0.), &[], [-24.5, 24.5], 0.5);
    b.rubbed("barrel", "Bright", 0.3, flats);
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
    b.of = "barrel";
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
    b.of = "body";
    let wrist = g.stock == "classic" && !b.apart;
    // Where it meets a wooden wrist its back is one long bow that the wood swells into.
    let back: Vec<Q> = if wrist { [[-30., -38., 12.], [-63., -30., 1.]].into_iter().chain((1..12).map(|i| { let t = i as f64 / 12.; [-63. + 13. * (t * PI).sin(), -30. + 35.6 * t, 0.] })).chain([[-63., 5.6, 1.]]).collect() } else { vec![[-30., -38., 12.], [-64., -29., 5.], [-64., 4., 4.]] };
    let outline: Vec<Q> = [[32., -13.4, 1.], [32., -28., 8.], [16., -37.5, 10.]].iter().chain(&back).chain(&[[-45., 7.4, 16.], [-22., 10.6, 12.], [-1.2, 10.6, 0.], [-1.2, -13.4, 0.]]).copied().collect();
    // One that takes a magazine goes on ahead of its triggers, as deep there as a round is long (`hull`).
    let body = if b.apart { b.hull() } else { b.mill(&outline, &[], [-24.8, 24.8], if wrist { 1.5 } else { 4.6 }) };
    let body = if b.apart { body } else { keep(body, b.drawn(&[[-24.9, 10.8, 9.], [-25.1, -20., 10.], [-14., -39., 9.], [14., -39., 9.], [25.1, -20., 10.], [24.9, 10.8, 9.]], &[], [-70., 40.], 0.)) };
    // Two round fences carry the barrels' own rounds on behind them.
    let fences = [1., -1.].iter().map(|s| b.turned(&[[0., -24.], [5., -23.2], [9., -19.6], [11.8, -13.4], [13., -6.], [13.2, -1.2], [0., -1.2]], [0., s * Y, 0.], To::Ahead)).collect();
    let body = if b.apart { body } else { join(body, fences) };
    // Drawn in to the wrist behind them, as round as the wood is there.
    let body = if b.apart { body } else { keep(body, b.loft(&[vec![ring([60., -12.], 48., 27., 7., 90.)], through(&[ring([-10., -12.], 40., 26.4, 6., 90.), ring([-34., -12.], 27., 22., 4.4, 90.), ring([-54., -12.], 18.9, 16.8, 3.5, 90.), ring([-68., -12.4], 17.9, 15.7, 3.3, 90.)], 3)].concat(), [0., 0.])) };
    let mut t = Vec::new();
    for s in [1., -1.] {
        // One fine line along the bar that runs ahead under the barrels.
        if !b.apart { t.push(b.mill(&[[40., -15.2, 0.], [2., -15.2, 0.], [-3., -19.4, 3.], [-3., -20.4, 3.], [2., -16.2, 0.], [40., -16.2, 0.]], &[], if s > 0. { [24.2, 40.] } else { [-40., -24.2] }, 0.)) }
    }
    if b.apart {
        // It has a port on its right, and what closes that.
        t.push(b.mill(&rect(30., -11., 78., 4., 4.), &[], [-60., -13.], 0.));
        let shut = b.turned(&[[0., 26.], [11.6, 26.], [12., 27.], [12., 82.], [0., 82.]], [0., -8., -3.5], To::Ahead);
        b.rubbed("gun", "Bright", 0.6, shut);
    } else { t.push(b.block([-0.9, -7.9, -40.], [34., 7.9, 0.], 0.)) }
    b.rubbed("gun", "Bright", 0.4, cut(body, t));
    for s in [1., -1.] {
        let to = if s > 0. { To::Left } else { To::Right };
        let pin = b.turned(&[[0., -1.], [6., -1.], [6., 5.], [5.2, 5.6], [2., 5.6], [1.6, 5.1], [0., 5.1]], [22., s * 17., -28.], to);
        b.rubbed("gun", "Bright", 0.3, pin);
        for (x, y, z, t) in [(-6., 21.6, -25.5, 30.), (12., 21.2, -26., 80.), (-6., 24.2, 1.5, 130.)] { if b.apart && z > 0. { continue } b.screw("gun", [x, s * y, z], to, 2.3, false, t) }
    }
    b.joint("lever", "gun", [-14., 0., 11.]);
    let lever = b.flat(&[[-7., -6.5, 5.], [-7., 6.5, 5.], [-16., 5.6, 4.], [-44., 3.6, 5.], [-60., 6., 4.], [-62., -6., 4.], [-44., -3.6, 5.], [-16., -5.6, 4.]], &[], [10.4, 15.8], 1.4);
    let lever = cut(lever, vec![b.mill(&[[-70., 21., 0.], [-20., 21., 0.], [-20., 15.9, 6.], [-46., 12.4, 14.], [-70., 13.2, 0.]], &[], [-20., 20.], 0.)]);
    b.rubbed("lever", "Steel", 0.8, swung(lever, [-14., 0., 12.], 1, -5.));
    b.screw("lever", [-14., 0., 15.4], To::Up, 3.4, false, 90.);
    let tang = b.flat(&[[-60., -5., 0.], [-60., 5., 0.], [-100., 3.4, 3.], [-106., 0., 1.], [-100., -3.4, 3.]], &[], [-40., 40.], 0.);
    // ---- the stock, with the tang let into its wrist
    b.of = "";
    let back = b.stock(g, -62., -11., 17.5, if g.stock == "classic" { 368. } else { 240. }, 1.);
    if wrist {
        let skin: Vec<Ring> = through(&half_grip(-62., -11.)[..5], 4).into_iter().map(|r| r.out(0.9)).collect();
        let strip = keep(b.loft(&skin, [0., 0.]), tang);
        let strip = cut(strip, vec![b.block([-200., -30., -90.], [0., 30., -22.], 0.)]);
        b.rubbed("gun", "Steel", 0.5, strip);
    }
    // Without a wrist to hold it has a grip under it.
    if !wrist { b.handle(g, [-50., -30.], 17., 98.); }
    b.of = "body";
    let at = if wrist { -80. } else { -52. };
    let slide = b.block([at - 6., -4., if wrist { -4. } else { 5. }], [at + 6., 4., if wrist { 6.4 } else { 13. }], 1.);
    b.rubbed("gun", "Bright", 0.8, cut(slide, (0..3).map(|i| { let (x, z) = (at - 4. + i as f64 * 3.2, if wrist { 5.6 } else { 12.2 }); b.block([x, -6., z], [x + 1.4, 6., z + 3.], 0.) }).collect()));
    let bow: &[Q] = if wrist { &[[12., -35., 2.], [9., -58., 14.], [-9., -68., 16.], [-40., -66., 16.], [-55., -50., 8.], [-64., -35.4, 16.], [-77., -34.4, 60.], [-88., -41.6, 60.], [-96., -50., 1.], [-100., -46., 1.], [-78., -26., 4.], [-60., -25., 1.]] } else { &[[12., -35., 2.], [9., -58., 14.], [-9., -68., 16.], [-40., -66., 16.], [-56., -56., 4.], [-56., -30., 1.]] };
    b.of = "";
    b.guard("gun", "Steel", bow, &[[4., -40., 4.], [2.6, -55., 10.], [-11., -63., 13.], [-38., -61.4, 13.], [-52., -46., 6.], [-48., -40., 3.]], 5.);
    // Two of them, and a hand round the stock's wrist has the rear one, clear of the bow's back with its other fingers.
    let (own, x) = if wrist { (-36., -14.) } else { (-12., -36.) };
    b.of = "body";
    b.trigger("gun", [own, -38.], 20., true);
    let second = swung(b.mill(&[[x - 3., -36., 1.], [x + 3., -36., 1.], [x + 1.6, -47., 8.], [x + 4.6, -56., 1.], [x + 2., -57.4, 1.], [x - 2.4, -48., 8.]], &[], [-2.4, 2.4], 0.7), [x, 0., -38.], 1, 0.);
    b.of = "";
    b.rubbed("gun", "Bright", 0.8, second);
    if wrist { b.lean = 41. }
    let hold = if wrist { [-113., 0., -43.] } else { [-64., 0., -74.] };
    b.point("grip_main", "gun", hold);
    b.of = "barrel";
    b.point("grip_off", "barrel", [end * 0.62, 0., -26.]);
    b.point("thumb_off", "barrel", [end * 0.62 + 34., 24., -4.]);
    b.point("muzzle", "barrel", [l, 0., 0.]);
    b.of = "body";
    if b.apart { b.point("eject", "gun", [54., -24., -3.]) } else { b.point("eject", "barrel", [0., 0., 0.]) }
    b.of = "";
    b.bump([-64., -25., -38.], [36., 25., 16.], 0.);
    b.of = "barrel";
    b.bump([30., -25., -28.], [end, 25., 14.], 0.);
    b.bump([end, -24., -12.], [l, 24., 14.], 0.);
    if g.stock != "none" { b.bump([-430., -20., -112.], [-64., 20., 4.], -6.) }
    Mounts { hold, sight: Some(("barrel", [[24., 110.], [13.2, 0.]])), muzzle: ("barrel", [l, 0.], 11.), under: None, side: None, sling: Some([[end + 60., 0., -11.], back]) }
}

/// Short, of pressed steel over a moulded grip, a straight magazine ahead of the hand. The receiver's back is x = 0.
pub fn smg(g: &Gun, b: &mut Bench) -> Mounts {
    let fore = 206. + 104. * g.length;
    // A can on it goes right up to the jacket.
    let l = fore + if g.has("silencer") { 9. } else { 20. };
    let sec = [[-14.4, -14., 1.], [14.4, -14., 1.], [16., -8., 2.], [16., 7., 9.], [8.6, 17., 5.], [-8.6, 17., 5.], [-16., 7., 9.], [-16., -8., 2.]];
    let up = b.drawn(&sec, &[], [0., 196.], 1.);
    let mut t = vec![b.mill(&rect(92., -3., 130., 9., 3.), &[], [-30., -4.], 0.), b.mill(&rect(110., 3.4, 184., 8., 2.2), &[], [11., 30.], 0.), b.mill(&rect(136., 3.4, 184., 8., 2.2), &[], [-30., -11.], 0.)];
    for s in [1., -1.] {
        // Long hollows pressed into its sides.
        let y = |d: f64| if s > 0. { [16. - d, 30.] } else { [-30., -16. + d] };
        t.push(b.mill(&rect(14., -7., 84., -2.6, 2.1), &[], y(1.), 0.));
        t.push(b.mill(&rect(14., 0.6, 84., 5., 2.1), &[], y(1.2), 0.));
        t.push(b.mill(&rect(138., -8.4, 188., -4.4, 1.9), &[], y(1.), 0.));
    }
    b.rubbed("gun", "Steel", 0.4, cut(up, t));
    b.rail("gun", "Steel", [6., 190.], [0., 16.], To::Up);
    b.joint("bolt", "gun", [110., 0., 0.]);
    let bolt = cut(b.turned(&[[0., 88.], [12.2, 88.], [12.8, 89.], [12.8, 134.], [0., 134.]], [0., 0., 1.6], To::Ahead), vec![b.turned(&[[0., 110.], [3.4, 110.], [3.4, 126.], [0., 126.]], [0., -13., 2.4], To::Ahead)]);
    b.rubbed("bolt", "Bright", 0.6, bolt);
    // Its handle stands out on both sides, in a slot ahead of the port.
    for s in [1., -1.] {
        let knob = b.turned(&[[0., 0.], [3.2, 0.], [3.2, 13.], [6., 14.], [7.4, 17.], [6.4, 20.], [6.4, 22.], [7.4, 26.], [6., 29.], [0., 29.6]], [176., s * 6., 5.7], if s > 0. { To::Left } else { To::Right });
        b.rubbed("bolt", "Gear", 0.8, knob);
    }
    // ---- the lower part, moulded in one with its bow
    let flat = [[1., -12.4, 1.], [193., -12.4, 1.], [193., -26., 4.], [188., -30., 4.], [26., -30., 8.], [1., -24., 6.]];
    let low = b.mill(if b.apart { &flat } else { &[[1., -12.4, 1.], [193., -12.4, 1.], [193., -27., 5.], [176., -33., 5.], [172., -66., 3.], [124., -68., 3.], [122., -38., 8.], [112., -30., 6.], [26., -30., 8.], [1., -24., 6.]] }, &[], [-14.6, 14.6], 2.4);
    let path = |d: f64| { let f = d / 1500.; let (s, c) = f64::sin_cos(f); ring([148. + 1500. * (1. - c), -26. - 1500. * s], 17.4, 9.4, 5., f.to_degrees()) };
    let mut t: Vec<Shape> = if b.apart { Vec::new() } else { vec![b.loft(&[path(20.).out(0.7), path(60.).out(0.7)], [0., 0.])] };
    for s in [1., -1.] {
        let y = |d: f64| if s > 0. { [14.6 - d, 30.] } else { [-30., -14.6 + d] };
        if !b.apart { t.push(b.mill(&[[131., -33.6, 3.], [160., -33.6, 3.], [157., -57.6, 3.], [131.6, -58.4, 3.]], &[], y(1.1), 0.));
        for i in 0..5 { t.push(b.mill(&[[162.6, -36. - i as f64 * 5., 0.], [190., -35. - i as f64 * 5., 0.], [190., -37.4 - i as f64 * 5., 0.], [162.6, -38.4 - i as f64 * 5., 0.]], &[], y(1.2), 0.)) } }
        t.push(b.mill(&[[32., -16.4, 2.], [108., -16.4, 2.], [104., -26., 4.], [36., -26., 4.]], &[], y(0.7), 0.));
    }
    b.rubbed("gun", "Polymer", 0.5, cut(low, t));
    b.of = "";
    b.guard("gun", "Polymer", &[[126., -28., 0.], [126., -60., 6.], [118., -68., 9.], [72., -68., 12.], [54., -52., 6.], [52., -28., 0.]], &[[119., -35., 5.], [119., -56., 8.], [113., -61.6, 8.], [75., -61.6, 11.], [62., -48., 8.], [62., -35., 5.]], 7.);
    b.of = "body";
    b.trigger("gun", [88., -30.], 23., false);
    b.of = "";
    b.handle(g, [47., -26.], 14., 96.);
    b.of = "body";
    for s in [1., -1.] {
        let sel = b.mill(&[[38., -16.6, 3.], [58., -18., 2.2], [58., -23.4, 2.2], [40., -25., 3.4]], &[], if s > 0. { [14., 18.4] } else { [-18.4, -14.] }, 0.9);
        b.rubbed("gun", "Gear", 0.8, cut(sel, (0..3).map(|i| b.block([49. + i as f64 * 2.6, if s > 0. { 17.6 } else { -19.4 }, -30.], [50.2 + i as f64 * 2.6, if s > 0. { 19.4 } else { -17.6 }, -14.], 0.)).collect()));
    }
    b.of = "";
    let lip = b.mill(&[[122.4, -61., 2.], [174.6, -59.4, 2.], [174.2, -67.4, 2.], [122.4, -69.4, 2.]], &[], [-15.8, 15.8], 1.6);
    b.rubbed("gun", "Polymer", 0.6, cut(lip, vec![b.loft(&[path(20.).out(0.7), path(60.).out(0.7)], [0., 0.])]));
    let catch = b.mill(&[[113., -48., 2.], [122., -44., 2.], [123., -58., 2.], [116., -60., 2.]], &[], [-11., 11.], 1.2);
    b.rubbed("gun", "Gear", 0.8, catch);
    b.of = "body";
    b.pins("gun", 14.6, &[[12., -19., 2.8], [184., -20., 2.8], [74., -21., 1.9]]);
    // A plate let in over the well, with two screws.
    for s in [1., -1.] { for x in [132., 164.] { b.screw("gun", [x, s * 14.4, -26.4], if s > 0. { To::Left } else { To::Right }, 2.2, true, 0.) } }
    // ---- a jacket with holes round the barrel, a stop for the hand under it
    b.of = "barrel";
    b.barrel("gun", &Barrel { from: 190., to: l, r: 7.2, bore: 4.6, y: 0., z: 0. }, if g.barrel == "heavy" { "heavy" } else { &g.barrel });
    let jacket = b.turned(&[[11., 195.], [14.6, 195.], [14.6, fore - 1.4], [13.4, fore], [9.6, fore], [9.6, fore - 5.], [11., fore - 5.], [11., 195.]], [0.; 3], To::Ahead);
    let n = ((fore - 212.) / 20.).floor().max(1.) as usize;
    let mut t = Vec::new();
    for i in 0..n { let x = 210. + (fore - 222.) * (i as f64 + 0.5) / n as f64; for a in 0..4 { t.push(swung(b.turned_by(&[[0., 0.], [4.6, 0.], [4.6, 30.], [0., 30.]], [x + if a % 2 == 1 { 6. } else { 0. }, 0., 0.], To::Up, if b.apart { 10 } else { 14 }), [0.; 3], 0, a as f64 * 45. - 67.5)) } }
    b.rubbed("gun", "Steel", 0.5, cut(jacket, t));
    let nut = b.turned(&[[11.2, 194.], [18., 194.], [18.4, 195.], [18.4, 203.], [17.4, 204.], [11.2, 204.], [11.2, 194.]], [0.; 3], To::Ahead);
    let nut = cut(nut, (0..12).map(|i| swung(b.block([197., -1.6, 17.], [201.5, 1.6, 22.], 0.), [0.; 3], 0, 30. * i as f64)).collect());
    b.add("gun", "Steel", nut);
    // A moulded guard for the other hand: flat sides with ribs up them, and a stop at its front that keeps it off the mouth.
    let (x0, x1) = (192., fore - 9.);
    let guard = b.drawn(&[[-12.6, -9., 0.], [12.6, -9., 0.], [15.6, -15., 3.], [14.6, -30., 5.], [9., -35.4, 5.], [-9., -35.4, 5.], [-14.6, -30., 5.], [-15.6, -15., 3.]], &[], [x0, x1 - 8.], 1.4);
    let n = ((x1 - x0 - 34.) / 10.4) as usize;
    let mut t: Vec<Shape> = vec![b.turned(&[[0., 180.], [14.5, 180.], [14.5, l], [0., l]], [0.; 3], To::Ahead)];
    for i in 0..n { let x = x0 + 15. + i as f64 * 10.4; for s in [1., -1.] {
        t.push(b.mill(&[[x, -14.6, 1.], [x + 3.8, -14.6, 1.], [x + 1.6, -30.4, 1.], [x - 2.2, -30.4, 1.]], &[], if s > 0. { [13.4, 30.] } else { [-30., -13.4] }, 0.));
    } }
    b.rubbed("gun", "Polymer", 0.7, cut(guard, t));
    let stop = b.mill(&[[x1 - 18., -10., 0.], [x1, -10., 3.], [x1 + 1., -30., 6.], [x1 - 3., -44.4, 3.], [x1 - 8., -45., 3.], [x1 - 12., -36.4, 7.], [x1 - 18., -34.8, 0.]], &[], [-12.4, 12.4], 3.);
    b.rubbed("gun", "Polymer", 0.7, cut(stop, vec![b.turned(&[[0., 180.], [14.5, 180.], [14.5, l], [0., l]], [0.; 3], To::Ahead)]));
    for s in [1., -1.] { b.screw("gun", [x0 + 7., s * 15.2, -21.], if s > 0. { To::Left } else { To::Right }, 2.6, true, 0.) }
    b.of = "body";
    if !g.has("scope") && !g.has("reddot") { b.sights("gun", [12., 23., 11.], [174., 23., 11.], 19., true) }
    // ---- the magazine
    b.of = "";
    let long = if g.has("longmag") { 250. } else { 172. };
    let rings: Vec<Ring> = [4., 40., long * 0.5, long * 0.8, long].map(path).to_vec();
    b.magazine("gun", &rings, [4.6, 29.], [7., 1.8, 1.8], "Steel", true);
    let back = b.stock(g, 1., -1., 14.5, 238., 0.6);
    let hold = [37., 0., -64.];
    b.point("grip_main", "gun", hold);
    b.of = "barrel";
    b.point("grip_off", "gun", [fore - 64., 0., -30.]);
    b.point("thumb_off", "gun", [fore - 30., 20., -4.]);
    b.point("muzzle", "gun", [l, 0., 0.]);
    b.of = "body";
    b.point("eject", "gun", [111., -17., 3.]);
    b.bump([0., -17., -32.], [196., 17., 24.], 0.);
    b.of = "barrel";
    b.bump([196., -18., -40.], [l, 18., 18.], 0.);
    b.of = "";
    b.bump([128., -11., -206.], [168., 11., -32.], 3.);
    b.bump([12., -14., -122.], [52., 14., -30.], -14.);
    if g.stock != "none" { b.bump([-240., -17., -140.], [0., 17., 6.], 0.) }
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
    // The way its handle goes when it is lifted and drawn: a slot out through the back.
    let slot = swung(b.block([-6., -40., -5.2], [60., -9., 5.2], 0.), [0.; 3], 0, -31.);
    b.rubbed("gun", "Barrel", 0.35, cut(tube, vec![port, way, top, track, slot]));
    // One rail from end to end, a bridge over the port, on feet that are screwed down.
    b.rail("gun", "Gear", [4., 226.], [0., 14.], To::Up);
    let foot = |x: P| b.drawn(&[[-12., 9., 0.], [12., 9., 0.], [10., 15.6, 1.], [-10., 15.6, 1.]], &[], x, 0.6);
    let feet = [foot([4., 50.]), foot([178., 226.])];
    for f in feet { b.add("gun", "Gear", f) }
    // ---- the bolt
    b.joint("bolt", "gun", [40., 0., 0.]);
    let bolt = b.turned(&[[0., -25.], [2.2, -25.], [2.2, -23.], [5., -23.], [6.6, -21.4], [7.8, -17.], [8.6, -11.], [8.8, -6.], [10.2, -4.6], [10.2, -2.], [11.6, -1.], [11.6, 176.], [0., 176.]], [0.; 3], To::Ahead);
    let spiral: Vec<Shape> = (0..5).map(|i| swung(b.turned_by(&[[0., 84.], [2.6, 86.], [2.6, 164.], [0., 166.]], [0., 0., 12.6], To::Ahead, 8), [0.; 3], 0, 72. * i as f64 + 10.)).collect();
    b.rubbed("bolt", "Bright", 0.7, cut(bolt, spiral));
    let arm = b.wire(&super::loft::curve(&[[62., -9., -2.], [62., -18., -5.], [60., -27., -13.], [57., -36., -23.]], if b.fine.seg > 1 { 6 } else { 3 }).iter().map(|p| p.map(f64::from)).collect::<Vec<_>>(), 4.2, false);
    b.rubbed("bolt", "Bright", 0.7, arm);
    let r = 8.6;
    let knob = b.turned(&[[0., -r * 1.1], [r * 0.45, -r], [r * 0.82, -r * 0.62], [r, 0.], [r * 0.9, r * 0.5], [r * 0.6, r * 0.9], [r * 0.5, r * 1.4], [0., r * 1.4]], [0.; 3], To::Left);
    b.rubbed("bolt", "Gear", 0.9, shift(swung(knob, [0.; 3], 0, 40.), [56., -40.4, -27.6]));
    // ---- the barrel
    b.of = "barrel";
    b.barrel("gun", &Barrel { from: if b.apart { 238. } else { 224. }, to: l, r: 11.6, bore: 4.4, y: 0., z: 0. }, if b.apart && g.barrel == "plain" { "fluted" } else { &g.barrel });
    // Thick where it is screwed in, drawn off in a long curve.
    let root = b.turned(&if b.apart { vec![[0., 238.], [17., 238.], [17., 246.], [16., 258.], [14., 276.], [12.6, 296.], [11.7, 322.], [0., 322.]] } else { vec![[0., 226.], [16.4, 226.], [17., 227.], [17., 246.], [16., 258.], [14., 276.], [12.6, 296.], [11.7, 322.], [0., 322.]] }, [0.; 3], To::Ahead);
    b.rubbed("gun", "Barrel", 0.3, root);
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
            // A long hollow with a rib across it, over the magazine.
            t.push(b.mill(&[[92., -13., 4.], [128., -13., 4.], [128., -28., 4.], [92., -28., 4.]], &[], y(1.4), 0.));
            t.push(b.mill(&[[190., -13., 4.], [226., -13., 4.], [226., -27., 4.], [190., -29., 4.]], &[], y(1.4), 0.));
            for x in [236., 78.] { t.push(b.mill(&[[x, 0., 0.], [x + 1.3, 0., 0.], [x + 1.3, -34., 0.], [x, -34., 0.]], &[], y(0.9), 0.)) }
            t.push(b.mill(&[[-20., -30., 0.], [90., -34., 6.], [180., -36., 6.], [240., -32., 0.], [230., -70., 0.], [-20., -70., 0.]], &[], y(3.4), 0.));
        }
        cut(side, t)
    };
    let bed = b.turned(&[[0., -30.], [17.8, -30.], [17.8, 228.], [15.6, 236.], [15.6, fore + 10.], [0., fore + 10.]], [0.; 3], To::Ahead);
    let above = b.block([-30., -40., -3.2], [fore + 10., 40., 40.], 0.);
    let way = b.mill(&[[44., 0., 0.], [48., -22., 5.], [72., -22., 5.], [76., 0., 0.]], &[], [-40., -14.], 0.);
    let path = |d: f64| ring([129. + d * 0.03, -24. - d], 36., 12.6, 5., 1.7);
    let well = b.loft(&[path(20.).out(0.8), path(60.).out(0.8)], [0., 0.]);
    if b.apart {
        // What lies under the barrel goes with it; what is behind that is flat below.
        let wooden = body.clone();
        let ends = |b: &Bench, x: P, l: &[Q]| if wood { cut(wooden.clone(), vec![b.block([-60., -60., -90.], [x[0], 60., 30.], 0.), b.block([x[1], -60., -90.], [fore + 60., 60., 30.], 0.), b.block([-60., -60., -90.], [fore + 60., 60., -45.], 0.)]) } else { b.mill(l, &[], [-21., 21.], 4.) };
        let ahead = ends(b, [246., fore + 50.], &[[246., -6., 3.], [fore, -6., 4.], [fore, -26., 6.], [fore - 22., -38., 6.], [262., -42., 8.], [246., -36., 5.]]);
        let mut t = vec![bed.clone(), above.clone()];
        if !wood { for s in [1., -1.] { for i in 0..4 { let x = 262. + i as f64 * 40.; t.push(b.mill(&rect(x, -26., x + 28., -15., 5.4), &[], if s > 0. { [15., 40.] } else { [-40., -15.] }, 0.)) } } }
        b.rubbed("gun", mat, 0.5, cut(ahead, t));
        b.of = "body";
        let back = ends(b, [-50., 238.], &[[-8., -6., 3.], [238., -6., 3.], [238., -34., 5.], [228., -45., 6.], [20., -45., 8.], [-8., -38., 5.]]);
        let mut t = vec![bed, above, way];
        if !wood { for s in [1., -1.] { let y = if s > 0. { [19.6, 40.] } else { [-40., -19.6] }; for x in [92., 190.] { t.push(b.mill(&[[x, -13., 4.], [x + 36., -13., 4.], [x + 36., -28., 4.], [x, -28., 4.]], &[], y, 0.)) } t.push(b.mill(&[[78., 0., 0.], [79.3, 0., 0.], [79.3, -40., 0.], [78., -40., 0.]], &[], if s > 0. { [20.1, 40.] } else { [-40., -20.1] }, 0.)) } }
        b.rubbed("gun", mat, 0.5, cut(back, t));
    } else { b.rubbed("gun", mat, 0.5, cut(body, vec![bed, above, way, well])) }
    b.of = "";
    b.handle(g, [15., -36.], 13., 98.);
    b.guard("gun", mat, &[[92., -44., 0.], [90., -68., 8.], [80., -76., 9.], [38., -76., 10.], [22., -62., 6.], [20., -44., 0.]], &[[84., -49., 5.], [83., -65., 8.], [76., -70.4, 8.], [41., -70.4, 9.], [30., -58., 7.], [30., -49., 5.]], 6.4);
    b.of = "body";
    b.trigger("gun", [58., -44.], 22., false);
    b.pins("gun", if b.apart { 21. } else { 19.8 }, &[[190., -40., 2.6], [34., -39., 2.6]]);
    if !wood { for s in [1., -1.] {
        let to = if s > 0. { To::Left } else { To::Right };
        for (x, z) in [(58., -16.), (110., -20.5), (208., -20.5), (426., -20.)] { b.of = if x > 400. { "barrel" } else { "body" }; b.screw("gun", [x, s * if b.apart { if x < 100. || x > 400. { 20.8 } else { 19.4 } } else if x < 100. || x > 400. { 22.8 } else { 21.4 }, z], to, 3.6, true, 0.) }
    } }
    b.of = "";
    let catch = b.mill(&[[80., -50., 2.], [92., -50., 2.], [91., -60., 3.], [84., -60., 3.]], &[], [-7., 7.], 1.2);
    b.rubbed("gun", "Gear", 0.8, catch);
    let long = if g.has("longmag") { 112. } else { 62. };
    b.magazine("gun", &[path(4.), path(30.), path(long - 14.), path(long)], [6.2, 66.], [6., 1.6, 1.8], "Gear", true);
    let back = b.stock(g, -6., -34., 15.5, 262., 0.5);
    b.of = "barrel";
    if g.has("bipod") { b.bipod([fore - 34., 0., -37.]) }
    let hold = [7., 0., -76.];
    b.of = "";
    b.point("grip_main", "gun", hold);
    b.of = "barrel";
    b.point("grip_off", "gun", [300., 0., -42.]);
    b.point("thumb_off", "gun", [334., 24., -14.]);
    b.point("muzzle", "gun", [e, 0., 0.]);
    b.of = "body";
    b.point("eject", "gun", [134., -18., 8.]);
    b.of = "";
    b.bump([-8., -24., -52.], [fore, 24., 22.], 0.);
    b.of = "barrel";
    b.bump([fore, -16., -16.], [e, 16., 16.], 0.);
    b.of = "";
    b.bump([-20., -14., -134.], [24., 14., -44.], -13.);
    if g.stock != "none" { b.bump([-270., -18., -124.], [-8., 18., -4.], 0.) }
    Mounts { hold, sight: Some(("gun", [[10., 220.], [21.6, 0.]])), muzzle: ("gun", [l, 0.], 11.6), under: Some(("gun", [330., if wood { -42. } else { -40. }])), side: Some(("gun", [fore - 74., 21., -20.])), sling: Some([[fore - 60., 0., -39.], back]) }
}

/// One that never was: a smooth shell round a lit core, coils ahead, a cell for a magazine. Its back is x = 0.
pub fn scifi(g: &Gun, b: &mut Bench) -> Mounts {
    let fore = 262.;
    let l = fore + 150. * g.length;
    let apart = b.apart;
    let line = |o: f64| -> Vec<Q> { vec![[-60., 22. + o, 10.], [40., 27. + o, 20.], [190., 27. + o, 24.], [fore - 6. + o, 15., 8.], [fore + o, -6., 6.], [fore - 26., -20. - o, 10.], [168., -24. - o, 10.], [150., if apart { -34. } else { -46. } - o, 8.], [88., if apart { -34. } else { -46. } - o, 8.], [74., -30. - o, 10.], [0., -30. - o, 14.], [-60., -18. - o, 8.]] };
    let shell = b.mill(&line(0.), &[], [-20., 20.], if apart { 3. } else { 5.6 });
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
        t.push(b.mill(&[[57.6, 40., 0.], [60., 40., 0.], [48.2, 4., 0.], [57., -13., 0.], [62., -40., 0.], [59.6, -40., 0.], [54.4, -14., 0.], [45.6, 4., 0.]], &[], y(2.6), 0.));
        t.push(b.mill(&[[205.4, 40., 0.], [207.8, 40., 0.], [217.8, 4., 0.], [208.8, -13., 0.], [204., -40., 0.], [201.6, -40., 0.], [206.2, -14., 0.], [215.2, 4., 0.]], &[], y(2.6), 0.));
        t.push(b.mill(&[[58., -11.6, 0.], [207., -11.6, 0.], [207., -13.6, 0.], [58., -13.6, 0.]], &[], y(2.6), 0.));
        // The line of a plate over the light.
        t.push(b.mill(&[[80., 19.6, 0.], [89.4, 13.2, 0.], [174.6, 13.2, 0.], [184., 19.6, 0.], [185., 18.6, 0.], [175., 11.8, 0.], [89., 11.8, 0.], [79., 18.6, 0.]], &[], y(1.0), 0.));
        t.push(b.mill(&[[66., 6., 0.], [196., 6., 0.], [200., 1.6, 0.], [196., -2.8, 0.], [66., -2.8, 0.], [62., 1.6, 0.]], &[], y(2.4), 0.));
        for i in 0..5 { let x = -44. + i as f64 * 15.; t.push(b.plain().mill(&[[x, 9., 1.4], [x + 8., 9., 1.4], [x + 3., -7., 1.4], [x - 5., -7., 1.4]], &[], y(5.), 0.)) }
    }
    b.rubbed("gun", "Polymer", 0.35, cut(shell, t));
    // What is under it shows dark in every gap.
    let under = b.mill(&line(-2.4), &[], [-17.6, 17.6], 0.);
    // Narrow where the shell is drawn in above, so that none of it comes through.
    let under = cut(under, vec![b.block([-80., 10.4, 13.6], [fore + 20., 40., 60.], 0.), b.block([-80., -40., 13.6], [fore + 20., -10.4, 60.], 0.), b.block([fore - 24., -60., -60.], [fore + 20., 60., 60.], 0.)]);
    // Below the light it is all one sees: two hollows and grooves over the well.
    let mut t: Vec<Shape> = Vec::new();
    for s in [1., -1.] {
        let y = |d: f64| if s > 0. { [17.6 - d, 40.] } else { [-40., -17.6 + d] };
        for i in 0..4 { let z = -23. - i as f64 * 5.; t.push(b.mill(&[[128., z, 0.], [150., z, 0.], [148.4, z - 2., 0.], [126.4, z - 2., 0.]], &[], y(1.4), 0.)) }
        t.push(b.mill(&[[82., -18.5, 0.], [118., -18.5, 0.], [113., -40., 0.], [92., -40., 0.]], &[], y(0.9), 0.));
        t.push(b.mill(&[[-52., -15.5, 0.], [44., -15.5, 0.], [50., -20., 0.], [40., -24., 0.], [-52., -17.6, 0.]], &[], y(0.9), 0.));
    }
    let under = cut(under, vec![b.mill(&[[84., 40., 0.], [90., 15., 5.], [178., 15., 5.], [186., 40., 0.]], &[], [-14., 14.], 0.), b.turned(&[[0., fore - 34.], [15., fore - 34.], [15., fore + 10.], [0., fore + 10.]], [0.; 3], To::Ahead)].into_iter().chain(t).collect());
    b.add("gun", "Gear", under);
    for s in [1., -1.] {
        // A dark frame let in round the light.
        let frame = b.mill(&[[67., 5.4, 0.], [195.4, 5.4, 0.], [199., 1.6, 0.], [195.4, -2.2, 0.], [67., -2.2, 0.], [63.4, 1.6, 0.]], &[vec![[70.4, 3.8, 0.], [193., 3.8, 0.], [195.4, 1.6, 0.], [193., -0.6, 0.], [70.4, -0.6, 0.], [68., 1.6, 0.]]], if s > 0. { [17.2, 19.4] } else { [-19.4, -17.2] }, 0.4);
        b.rubbed("gun", "Gear", 0.3, frame);
        let strip = b.mill(&[[70., 3.4, 1.2], [193., 3.4, 1.2], [195., 1.6, 1.], [193., -0.2, 1.2], [70., -0.2, 1.2], [68., 1.6, 1.]], &[], if s > 0. { [17., 18.4] } else { [-18.4, -17.] }, 0.3);
        b.add("gun", "Glow", strip);
        for (x, z) in [(236., -3.), (-49., 12.5), (32., -8.)] { b.screw("gun", [x, s * 19.9, z], if s > 0. { To::Left } else { To::Right }, 2.8, true, 0.) }
        let vent = b.block([-54., s * 12., -8.], [28., s * 15.2, 10.], 0.);
        b.add("gun", "Dark", vent);
    }
    // ---- the lower frame, of metal: a keel, the well, the bow
    let flat = [[-58., -16., 2.], [fore - 30., -15., 2.], [fore - 34., -26., 6.], [172., -40., 6.], [6., -40., 8.], [-58., -25., 5.]];
    let keel = b.mill(&if apart { flat.to_vec() } else { vec![[-58., -16., 2.], [fore - 30., -15., 2.], [fore - 34., -26., 6.], [176., -31., 8.], [158., -53., 6.], [82., -53., 6.], [68., -37., 8.], [6., -37., 8.], [-58., -25., 5.]] }, &[], [-15.6, 15.6], 2.4);
    let path = |d: f64| ring([120. - d * 0.12, -30. - d], 25., 11., 6., -6.8);
    b.rubbed("gun", "Steel", 0.4, if apart { keel } else { cut(keel, vec![b.loft(&[path(10.).out(0.7), path(50.).out(0.7)], [0., 0.])]) });
    b.of = "";
    b.guard("gun", "Steel", &[[92., -34., 0.], [88., -64., 8.], [78., -74., 10.], [30., -74., 12.], [10., -60., 5.], [10., -34., 0.]], &[[81., -42., 5.], [79., -61., 8.], [73., -67.4, 8.], [35., -67.4, 10.], [22., -54., 8.], [22., -42., 5.]], 6.6);
    b.of = "body";
    b.trigger("gun", [54., -38.], 23., false);
    b.of = "";
    b.handle(g, [5., -33.], 15., 98.);
    // What the other hand holds: a rest on under the coils, dark and ribbed, on a neck from the keel.
    b.of = "barrel";
    // On a part of its own it hangs under the coils alone.
    let on = [[258., -14., 2.], [fore + 82., -19.4, 3.], [fore + 92., -25., 6.], [fore + 84., -37., 9.], [284., -41., 12.], [258., -34., 8.]];
    let coarse = b.plain();
    let rest = (if apart { &coarse } else { &*b }).mill(&if apart { on.to_vec() } else { vec![[170., -22., 0.], [fore + 36., -19.4, 3.], [fore + 48., -25., 6.], [fore + 40., -37., 9.], [200., -42., 12.], [176., -40., 8.]] }, &[], [-16.4, 16.4], 4.4);
    let ribs = (0..7).map(|i| { let x = if apart { 278. } else { 200. } + i as f64 * 11.; (if apart { &coarse } else { &*b }).mill(&[[x, -30., 1.], [x + 4.4, -30., 1.], [x + 4.4, -60., 0.], [x, -60., 0.]], &[], [-40., 40.], 0.) }).map(|r| cut(r, vec![b.block([100., -15., -36.], [if apart { 500. } else { 400. }, 15., 0.], if apart { 0. } else { 1. })])).collect();
    b.rubbed("gun", "Polymer", 0.5, cut(rest, ribs));
    let x = fore + if apart { 64. } else { 20. };
    let post = b.block([x, -6., -24.], [x + 11., 6., -13.], 1.);
    b.add("gun", "Gear", post);
    b.of = "body";
    // ---- the core in its bed, a rod of light in a cage that slides
    let core = b.rod([84., 0., 19.], To::Ahead, 5.2, 100., 1.2);
    b.add("gun", "Glow", core);
    b.joint("bolt", "gun", [134., 0., 19.]);
    for i in 0..4 { let x = 100. + i as f64 * 19.; let r = b.turned_by(&[[6., x], [10.2, x], [10.8, x + 0.8], [10.8, x + 6.2], [10.2, x + 7.], [6., x + 7.], [6., x]], [0., 0., 19.], To::Ahead, if b.fine.seg > 1 { 48 } else { 16 }); b.rubbed("bolt", "Bright", 0.4, r) }
    for a in [0., 120., 240.] { let bar = swung(b.rod([98., 0., 28.4], To::Ahead, 1.7, 68., 0.4), [0., 0., 19.], 0, a); b.rubbed("bolt", "Bright", 0.4, bar) }
    // The lid over it stands open a little; it is thrown up to cool.
    b.joint("vent", "gun", [88., 0., 26.]);
    let lid = b.mill(&[[88., 24., 2.], [184., 24., 2.], [180., 31.4, 5.], [96., 31.4, 5.]], &[], [-12.4, 12.4], 1.8);
    let slots = (0..6).map(|i| b.mill(&rect(104. + i as f64 * 12., 10., 111. + i as f64 * 12., 60., 0.), &[], [-8., 8.], 0.)).collect();
    b.rubbed("vent", "Steel", 0.4, cut(lid, slots));
    // ---- coils round the barrel, ever smaller, between three rails
    b.of = "barrel";
    let look = g.barrel.as_str();
    b.barrel("gun", &Barrel { from: if apart { 248. } else { fore - 40. }, to: l + 6., r: 8.4, bore: 4.6, y: 0., z: 0. }, look);
    let n = ((l - fore - 34.) / 17.).floor().max(2.) as usize;
    // So many alike, half hidden: fewer sides than one alone would have.
    let few = if b.fine.seg > 1 { 64 } else { 20 };
    for i in 0..n {
        let x = fore + 6. + i as f64 * (l - fore - 34.) / n as f64;
        let r = 17. - 3.6 * i as f64 / n as f64;
        let coil = b.turned_by(&[[8.4, x], [r - 1.4, x], [r, x + 1.2], [r, x + 6.8], [r - 1.4, x + 8.], [8.4, x + 8.], [8.4, x]], [0.; 3], To::Ahead, few);
        b.rubbed("gun", "Bright", 0.3, coil);
        let lit = b.turned_by(&[[8.55, x + 8.], [r - 3.4, x + 8.], [r - 3.4, x + 11.4], [8.55, x + 11.4], [8.55, x + 8.]], [0.; 3], To::Ahead, few);
        b.add("gun", "Glow", lit);
    }
    for a in if apart { [62., 180., 298.] } else { [0., 125., 235.] } {
        let x = if apart { -5. } else { -20. };
        let rail = b.mill(&[[fore + x, 14.4, 0.], [fore + 4., 16., 4.], [l - 24., 13.4, 4.], [l - 12., 13.4, 0.], [l - 12., 20.4, 0.], [l - 26., 20.4, 4.], [fore + 8., 23., 6.], [fore + x, 20., 0.]], &[], [-5.8, 5.8], 1.6);
        b.rubbed("gun", "Polymer", 0.5, swung(rail, [0.; 3], 0, a));
        // Held by a shoe at each end.
        for (x, z, r) in [(fore + 1., 21.4, 2.4), (l - 31., 20.8, 2.4)] {
            let shoe = b.block([x, -7.2, z - 7.4], [x + 11., 7.2, z + 1.6], 1.2);
            b.rubbed("gun", "Gear", 0.4, swung(shoe, [0.; 3], 0, a));
            if a == 0. { b.screw("gun", [x + 5.5, 0., z + 1.4], To::Up, r, true, 0.) }
        }
    }
    let head = b.turned_by(&[[8.4, l - 24.], [13.6, l - 24.], [14.6, l - 21.], [21.4, l - 19.], [22.4, l - 18.], [22.4, l - 7.], [21.4, l - 6.], [16.2, l - 5.], [13., l + 2.], [9.4, l + 2.], [8.4, l], [8.4, l - 24.]], [0.; 3], To::Ahead, if b.fine.seg > 1 { 80 } else { 24 });
    let head = cut(head, (0..6).map(|i| swung(b.block([l - 16., -2.6, 18.6], [l - 9., 2.6, 30.], 0.), [0.; 3], 0, 60. * i as f64 + 30.)).collect());
    b.rubbed("gun", "Steel", 0.5, head);
    // ---- the cell: a body with a window on each side that is lit
    b.of = "";
    let long = if g.has("longmag") { 118. } else { 70. };
    b.magazine("gun", &[path(2.), path(24.), path(long - 8.), path(long)], [0., 0.], [8., 2., 2.4], "Polymer", false);
    for s in [1., -1.] {
        let c = path(long * 0.5 + 16.).at;
        let k = long * 0.5 - 20.;
        let pane = b.mill(&[[c[0] - 12. + k * 0.12, c[2] + k, 3.], [c[0] + 12. + k * 0.12, c[2] + k, 3.], [c[0] + 12. - k * 0.12, c[2] - k, 3.], [c[0] - 12. - k * 0.12, c[2] - k, 3.]], &[], if s > 0. { [9.6, 11.7] } else { [-11.7, -9.6] }, 0.5);
        b.add("magazine", "Glow", pane);
        for d in [-6., 6.] { let bar = b.block([c[0] - 12.2, s * 10.8, c[2] + d - 1.1], [c[0] + 12.2, s * 12.2, c[2] + d + 1.1], 0.3); b.add("magazine", "Steel", bar) }
    }
    // ---- a way to aim, and what goes to the shoulder
    b.of = "body";
    // The rail lies level on a foot of its own, let into the shell.
    let foot = b.mill(&[[-46., 16., 0.], [78., 16., 0.], [74., 30.2, 2.], [-42., 30.2, 2.]], &[], [-9.4, 9.4], 0.8);
    b.rubbed("gun", "Steel", 0.3, foot);
    b.rail("gun", "Steel", [-42., 74.], [0., 30.], To::Up);
    if !g.has("scope") && !g.has("reddot") {
        // The front one on a saddle let into the shell.
        let seat = b.mill(&[[186., 22., 0.], [219., 17., 0.], [216., 28.6, 3.], [211., 32.4, 2.], [193., 32.4, 2.], [189., 30., 3.]], &[], [-7.4, 7.4], 1.2);
        b.rubbed("gun", "Gear", 0.4, seat);
        b.sights("gun", [-34., 37., 10.], [196., 32.4, 14.6], 18., false)
    }
    b.of = "";
    let back = b.stock(g, -58., 0., 17., 170., 0.6);
    let hold = [-5., 0., -72.];
    b.point("grip_main", "gun", hold);
    b.of = "barrel";
    b.point("grip_off", "gun", [if apart { 296. } else { 240. }, 0., -36.]);
    b.point("thumb_off", "gun", [if apart { 328. } else { 272. }, 20., -10.]);
    b.point("muzzle", "gun", [l + 6., 0., 0.]);
    b.of = "body";
    b.point("eject", "gun", [134., 0., 30.]);
    b.bump([-60., -20., -34.], [fore, 20., 31.], 0.);
    b.of = "barrel";
    b.bump([fore, -20., -20.], [l + 6., 20., 23.], 0.);
    b.of = "";
    b.bump([88., -14., -110.], [140., 14., -40.], -7.);
    b.bump([-44., -14., -130.], [4., 14., -32.], -15.);
    if g.stock != "none" { b.bump([-232., -18., -106.], [-60., 18., 20.], 0.) }
    Mounts { hold, sight: Some(("gun", [[-38., 70.], [37.6, 0.]])), muzzle: ("gun", [l + 6., 0.], 8.4), under: Some(("gun", [if apart { 312. } else { 236. }, -40.])), side: Some(("gun", if apart { [306., 13., 0.] } else { [226., 20., 4.] })), sling: Some([[if apart { fore + 88. } else { fore - 40. }, 0., -25.], back]) }
}
