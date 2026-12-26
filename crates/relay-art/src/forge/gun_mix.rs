//! Guns that come apart: a body, a barrel, a magazine, a stock and a grip, any of them of any kind. Where two meet both
//! have the same face, so each fits each: a part stands on its own side of that face and only its tenon goes past it.
//! What a kind's own part is comes from its bench laid out `apart` (gun_short.rs, gun_long.rs); what it has grown into
//! one with something else, or never had, is made here.

use super::gun::Gun;
use super::gun_bench::*;
use super::gun_fit::{self, Mounts};
use super::gun_mark::{lettered, marks, How, Marked};
use super::gun_parts::Barrel;
use crate::recipe::Shape;
use crate::tex::field::Field;
use serde::Serialize;

pub const SLOTS: &[&str] = &["body", "barrel", "magazine", "stock", "grip"];
/// Where each of the others goes on the body, as its sockets are called.
pub const JOINTS: &[&str] = &["", "joint_barrel", "joint_magazine", "joint_stock", "joint_grip"];
/// Goes up when a part is made another way: what was kept of an older one is then not taken for it.
const SHAPES: u32 = 2;

/// Of which kind each part is, in the order of [`SLOTS`], and what is for a hand on it.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Mix {
    shapes: u32,
    pub of: [[String; 2]; 5],
    /// The one part of it that is made; the whole gun when left out.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub part: Option<String>,
}

impl Mix {
    pub fn new(of: [[String; 2]; 5], part: Option<String>) -> Mix { Mix { shapes: SHAPES, of, part } }
    pub fn kind(&self, slot: &str) -> &str { SLOTS.iter().position(|s| *s == slot).map_or("", |i| &self.of[i][0]) }
    /// A number of its own, 2 to 8, from the seed of who has it.
    fn lot(&self, g: &Gun) -> u32 { (g.seed.wrapping_mul(48_271).wrapping_add(20_417) % 90_000 + 3) % 7 + 2 }
    fn wants(&self, slot: &str) -> bool { self.part.as_ref().is_none_or(|p| p == slot) }
}

/// What goes to the shoulder when nothing is said of it: what it is like, how long, how far it falls away.
fn stock(kind: &str) -> (&'static str, f64, f64) {
    match kind { "pistol" => ("wire", 190., 0.6), "revolver" => ("classic", 215., 0.62), "shotgun" => ("classic", 300., 0.8), "smg" => ("wire", 238., 0.6), "sniper" => ("skeleton", 262., 0.5), "flintlock" => ("classic", 330., 0.72), "scifi" => ("skeleton", 200., 0.6), _ => ("fixed", 258., 0.62) }
}
pub fn own_stock(kind: &str) -> &'static str { stock(kind).0 }

/// What can be put on one: each word where the part it goes on has a place for it.
pub fn takes(m: &Mix) -> Vec<&'static str> {
    super::gun::FITS.iter().copied().filter(|w| {
        let slot = match *w { "scope" | "reddot" => "body", "longmag" => "magazine", _ => "barrel" };
        let there = gun_fit::takes(m.kind(slot)).contains(w) || (*w == "longmag" && m.kind(slot) == "shotgun");
        there && if *w == "sling" { m.part.is_none() } else { m.wants(slot) }
    }).collect()
}

/// Where the parts go on a body, (x, z) on its own bench: barrel, magazine, stock, grip; then its trigger's pin and how low
/// it is there.
fn meets(kind: &str) -> ([P; 4], P) {
    match kind {
        "pistol" => ([[186., 0.], [149., -38.], [-44., -33.], [38., -36.]], [80., -28.]),
        "revolver" => ([[134., 0.], [89., 5.], [-82., -30.], [-22., -44.]], [20., -41.]),
        "shotgun" => ([[102., 0.], [57., -49.], [-94., -12.], [-54., -41.]], [-12., -37.5]),
        "smg" => ([[200., 0.], [157., -41.], [-7., -1.], [46., -33.]], [88., -30.]),
        "sniper" => ([[244., 0.], [127., -57.], [-14., -33.], [16., -48.]], [58., -45.]),
        "flintlock" => ([[118., 0.], [75., -38.], [-96., -17.], [-36., -30.]], [6., -26.]),
        "scifi" => ([[270., 0.], [123., -51.], [-66., 0.], [12., -43.]], [54., -40.]),
        _ => ([[194., 0.], [152., -42.], [-7., -1.], [40., -34.]], [82., -31.]),
    }
}

/// Where a barrel's own face is on the bench of its kind, along it.
fn root(kind: &str) -> f64 { match kind { "rifle" => 180., "smg" => 188., "sniper" => 236., "shotgun" => -16., "revolver" => 40., "flintlock" => 30., "scifi" => 246., _ => 0. } }

// ---- the faces: a barrel's and a stock's seen from ahead (y, z, r), a magazine's from above, a grip's as a ring
const AHEAD: [Q; 8] = [[-17., -12., 2.], [-11., -21., 2.], [11., -21., 2.], [17., -12., 2.], [17., 9., 2.], [10.5, 17., 2.], [-10.5, 17., 2.], [-17., 9., 2.]];
fn behind(z: f64) -> Vec<Q> { [[-14., -10.], [-9., -16.], [9., -16.], [14., -10.], [14., 10.], [9., 16.], [-9., 16.], [-14., 10.]].map(|[y, h]| [y, z + h, 2.]).to_vec() }
fn below(x: f64, long: f64, wide: f64, r: f64) -> Vec<Q> { vec![[x - long, -wide, r], [x + long, -wide, r], [x + long, wide, r], [x - long, wide, r]] }
fn under(x: f64, z: f64, out: f64) -> Ring { ring([x, z], 21. + out, 13.4 + out, 3.2, 0.) }

/// What the joints of a kind are of.
fn metal(kind: &str, hand: &str) -> &'static str { match kind { "flintlock" => "Brass", "pistol" if hand == "polymer" => "Polymer", "sniper" | "scifi" => "Gear", _ => "Steel" } }

impl Bench {
    /// What of a body the parts go on: a nut ahead, a lip below with room in it, a block behind and one for the grip, and
    /// the bow round its trigger, which ends on the body and not on the grip.
    fn host(&mut self, kind: &str, hand: &str) {
        let ([ahead, low, back, grip], [tx, u]) = meets(kind);
        let mat = metal(kind, hand);
        let deep = match kind { "sniper" => 16., "scifi" => 24., "revolver" => 10., _ => 12. };
        // Seen only while nothing is in it.
        let hole: Vec<Q> = (0..14).map(|i| { let (s, c) = (i as f64 / 14. * std::f64::consts::TAU).sin_cos(); [11. * c, 11. * s, 0.] }).collect();
        let nut = self.drawn(&AHEAD, &[hole], [ahead[0] - deep, ahead[0]], 1.2);
        self.rubbed("gun", mat, 0.4, nut);
        let lip = self.flat(&below(low[0], 35., 14.6, 5.), &[below(low[0], 31., 11.8, 3.)], [low[1], low[1] + 12.], 0.9);
        self.rubbed("gun", mat, 0.5, lip);
        let dark = self.flat(&below(low[0], 31.2, 12., 3.), &[], [low[1] + 10.4, low[1] + 11.], 0.);
        self.add("gun", "Dark", dark);
        let block = self.drawn(&behind(back[1]), &[vec![[-8.2, back[1] - 9.2, 1.], [8.2, back[1] - 9.2, 1.], [8.2, back[1] + 9.2, 1.], [-8.2, back[1] + 9.2, 1.]]], [back[0], back[0] + 9.], 1.2);
        self.rubbed("gun", mat, 0.4, block);
        let [x, z] = grip;
        // Straight up to where the body is as narrow as it, then in to that at one slant.
        let slant = match kind { "revolver" => 4.4, "pistol" => 2.2, "rifle" => 1.4, "flintlock" => 1., _ => 1. };
        let high = if kind == "flintlock" { 2.4 } else { 4.4 };
        let seat = self.loft(&[under(x, z, -1.), under(x, z + 1., 0.), under(x, z + high, 0.), under(x, z + high + slant * 0.5, -slant), under(x, z + 11., -slant)], [0., 0.]);
        let seat = cut(seat, vec![self.block([x - 15., -8., z - 2.], [x + 15., 8., z + 6.4], 0.)]);
        self.rubbed("gun", mat, 0.4, seat);
        let to = |l: &[Q]| -> Vec<Q> { l.iter().map(|p| [p[0] + tx, p[1] + u, p[2]]).collect() };
        self.guard("gun", mat, &to(&[[33., 3., 2.], [33., -24., 9.], [25., -32.5, 9.], [-10., -32.5, 10.], [-20., -22., 4.9], [-20.6, 3., 2.]]), &to(&[[28., -3., 4.], [28., -21., 7.], [22., -27.6, 7.], [-8., -27.6, 8.], [-15.6, -19., 4.9], [-15.6, -3., 4.]]), 5.8);
        // What some have to have there besides.
        if kind == "pistol" {
            // Its slide goes back over what the stock is on.
            let tang = self.mill(&[[back[0] + 7., -17.6, 1.], [2., -17.6, 1.], [8., -31., 3.], [-10., -33., 8.], [back[0] + 7., -46., 3.]], &[], [-9., 9.], 1.6);
            self.rubbed("gun", mat, 0.4, tang);
        }
        if kind == "revolver" { self.point("eject", "gun", [low[0], -14., -12.]); self.plated() }
        if kind == "flintlock" { self.shod(if hand == "ivory" { "Ivory" } else if hand == "rubber" { "Rubber" } else { "Wood" }, grip) }
    }

    /// A barrel's own side of its joint, and what leads from there to what it is like.
    fn barrel_end(&mut self, kind: &str, hand: &str) {
        let mat = metal(kind, hand);
        let x = root(kind);
        let foot = self.drawn(&AHEAD, &[], [x, x + 9.], 1.2);
        self.rubbed("gun", mat, 0.4, foot);
        let tenon = self.turned_by(&[[0., 0.], [9.6, 0.], [10.6, 1.], [10.6, 9.6], [0., 9.6]], [x - 9., 0., 0.], To::Ahead, 14);
        self.add("gun", "Bright", tenon);
        match kind {
            "revolver" => {
                let neck = self.loft(&through(&[ring([48.4, -2.], 17.6, 15.6, 3.6, 90.), ring([56., -3.4], 17., 11.6, 3., 90.), ring([66., -4.6], 16.4, 7., 2.8, 90.)], 3), [0., 0.]);
                self.rubbed("gun", "Steel", 0.3, neck);
            }
            "shotgun" => {
                // A block that ends on one line all round the barrels, and what goes on from it under them.
                let block = self.loft(&[ring([-8., -2.], 18.4, 16.6, 5., 90.), ring([-6.4, -2.2], 18.4, 17.2, 5., 90.), ring([1.6, -5.4], 20.8, 25.4, 4., 90.), ring([10.6, -5.4], 20.8, 25.4, 4., 90.), ring([11.8, -5.4], 19.8, 24.4, 4., 90.)], [0., 0.]);
                self.rubbed("gun", "Steel", 0.3, block);
                let low = self.loft(&through(&[ring([8., -8.], 19.4, 24.8, 3.2, 90.), ring([20., -8.8], 19.8, 25.3, 2.9, 90.), ring([30., -9.], 19.8, 25.4, 2.8, 90.)], 2), [0., 0.]);
                self.rubbed("gun", "Steel", 0.3, cut(low, vec![self.block([0., -60., -3.4], [60., 60., 60.], 0.)]));
            }
            "scifi" => {
                let throat = self.turned(&[[0., 253.], [16.2, 253.], [16.2, 256.], [13.4, 262.], [13.4, 268.], [0., 268.]], [0.; 3], To::Ahead);
                self.rubbed("gun", "Steel", 0.3, throat);
            }
            _ => {}
        }
    }

    /// A pistol's: the end of a slide that stays where it is, and what looks out of it.
    fn nose(&mut self, g: &Gun) -> Mounts {
        let e = 20. + 58. * g.length;
        let side = [[-12.8, -20., 3.], [12.8, -20., 3.], [12.8, 5.2, 1.5], [9.9, 11.6, 2.], [7.4, 13.6, 1.5], [-7.4, 13.6, 1.5], [-9.9, 11.6, 2.], [-12.8, 5.2, 1.5]];
        let whole = self.drawn(&side, &[], [7., e], 1.2);
        let mut t = vec![
            self.mill(&[[e - 14., 14.4, 0.], [e + 2., 14.4, 0.], [e + 2., 7.5, 0.]], &[], [-20., 20.], 0.),
            self.mill(&[[e - 12., -21., 0.], [e + 2., -21., 0.], [e + 2., -10., 0.]], &[], [-20., 20.], 0.),
            self.turned(&[[0., e - 5.], [8.6, e - 5.], [8.6, e + 2.], [0., e + 2.]], [0.; 3], To::Ahead),
        ];
        for s in [-1., 1.] { t.push(self.mill(&[[18., -16.6, 0.6], [e + 2., -16.6, 0.], [e + 2., -13.4, 0.], [18., -13.4, 0.6]], &[], if s > 0. { [10.2, 20.] } else { [-20., -10.2] }, 0.)) }
        t.extend(self.ridges([16., e - 26.], [-7., 9.6], 12.8, 6.6, 4.6, 0.9));
        self.rubbed("gun", "Steel", 0.4, cut(whole, t));
        let look = if g.has("silencer") { "plain" } else { g.barrel.as_str() };
        let l = e + if look == "plain" { 9. } else { 34. };
        self.barrel("gun", &Barrel { from: 8., to: l, r: 7.4, bore: 4.6, y: 0., z: 0. }, look);
        self.point("muzzle", "gun", [l, 0., 0.]);
        self.bump([0., -13., -21.], [l, 13., 14.], 0.);
        Mounts { hold: [0.; 3], sight: None, muzzle: ("gun", [l, 0.], 7.4), under: None, side: Some(("gun", [e - 26., 0., -20.4])), sling: None }
    }

    /// A magazine's own side of its joint: what goes up into the body, and a flange that shuts the lip round it.
    fn mouth(&mut self, mat: &'static str) {
        let neck = self.flat(&below(0., 30.6, 11.4, 3.), &[], [-1.4, 2.], 0.8);
        self.rubbed("magazine", mat, 0.4, neck);
        let flange = self.flat(&below(0., 33.8, 13.8, 5.), &[], [-4.2, 0.], 1.1);
        self.rubbed("magazine", mat, 0.5, flange);
    }

    /// What feeds it. Where a kind has nothing that comes out as one, it has here: a cylinder in a cradle, a box of shells,
    /// a flask.
    fn feed(&mut self, g: &Gun) {
        let long = |usual: f64, more: f64| if g.has("longmag") { more } else { usual };
        const TOP: f64 = 2.4;
        let n = if self.fine.seg > 1 { 11 } else { 6 };
        let low;
        match g.kind.as_str() {
            "revolver" => {
                self.joint("magazine", "gun", [0.; 3]);
                self.mouth("Steel");
                self.cylinder(-25.4);
                low = 47.;
            }
            "shotgun" => {
                self.joint("magazine", "gun", [0.; 3]);
                self.mouth("Steel");
                low = long(66., 126.);
                let body = self.loft(&[ring([0., 0.], 30., 12.6, 6., 0.), ring([0., -low], 30., 12.6, 6., 0.)], [0., 0.]);
                let count = ((low - 6.) / 20.) as usize;
                // Open at its sides, so one sees what is left.
                let t = (0..count).flat_map(|i| { let z = -15. - i as f64 * 20.; [[8., 40.], [-40., -8.]].map(|y| self.plain().mill(&rect(-25., z - 7.6, 25., z + 7.6, 4.), &[], y, 0.)) }).collect();
                self.rubbed("magazine", "Steel", 0.1, cut(body, t));
                let foot = self.loft(&[ring([0., -low + 0.4], 31., 13.6, 6., 0.), ring([0., -low - 7.], 31.8, 14.4, 6., 0.)], [0.6, 1.4]);
                self.rubbed("magazine", "Polymer", 0.5, foot);
                let side = if self.fine.seg > 1 { 40 } else if self.fine.off > 0.2 { 10 } else { 16 };
                for z in std::iter::once(-3.6).chain((0..count).map(|i| -15. - i as f64 * 20.)) {
                    // Its rim, its brass, the hull and how that is folded in ahead.
                    let base = self.turned_by(&[[0., -24.], [10.5, -24.], [11., -23.4], [11., -22.], [9.7, -21.2], [9.7, -10.6], [0., -10.6]], [0., 0., z], To::Ahead, side);
                    self.add("magazine", "Brass", base);
                    let side = if z > -10. { 10 } else { side };
                    let hull = self.turned_by(&[[0., -11.], [9.5, -11.], [9.5, 15.6], [9., 16.6], [9.5, 17.6], [9.5, 20.4], [8.2, 22.], [6., 22.], [0., 20.4]], [0., 0., z], To::Ahead, side);
                    self.add("magazine", "Shell", hull);
                }
            }
            "flintlock" => {
                self.joint("magazine", "gun", [0.; 3]);
                self.mouth("Brass");
                low = 98.;
                self.flask();
            }
            kind => {
                low = match kind { "pistol" => long(92., 154.), "smg" => long(156., 236.), "sniper" => long(56., 104.), "scifi" => long(70., 116.), _ => long(126., 222.) };
                let bent = |by: f64, d: f64, l: f64, w: f64| { let f = d / by; let (s, c) = f64::sin_cos(f); ring([by * (1. - c), TOP - by * s], l, w, 5., f.to_degrees()) };
                let at = |d: f64| match kind {
                    "pistol" => ring([-d * 0.1, TOP - d], 17.8, 9.1, 5., -5.7),
                    "smg" => bent(1500., d, 17.4, 9.4),
                    "sniper" => ring([d * 0.03, TOP - d], 30., 11.4, 5., 1.7),
                    "scifi" => ring([-d * 0.12, TOP - d], 25., 11., 6., -6.8),
                    _ => bent(430., d, 29.5, 10.6),
                };
                let rings: Vec<Ring> = match kind { "rifle" => (0..=n).map(|i| at(low * i as f64 / n as f64)).collect(), _ => [0., 9., low * 0.5, low - 8., low].map(at).to_vec() };
                let wood = matches!(g.grip.as_str(), "wood" | "ivory");
                let (round, foot, mat, ribs): (P, Q, _, _) = match kind { "pistol" => ([4.6, 29.], [6.5, 5.4, 2.6], "Steel", true), "smg" => ([4.6, 29.], [7., 1.8, 1.8], "Steel", true), "sniper" => ([5.2, 55.], [6., 1.6, 1.8], "Gear", true), "scifi" => ([0., 0.], [8., 2., 2.4], "Polymer", false), _ => ([4.9, 52.], [8., 2.4, 2.], if wood { "Steel" } else { "Polymer" }, true) };
                self.magazine("gun", &rings, round, foot, mat, ribs);
                if let Some(j) = self.joints.last_mut() { j.at = [0.; 3] }
                self.mouth(mat);
                match kind {
                    "pistol" => self.funnel(mat, &[ring([-0.6, -9.5], 26., 11.4, 6., -2.), ring([-1.7, -16.], 19.2, 10.4, 5., -5.7)]),
                    "smg" => self.funnel(mat, &[ring([0., -9.5], 26., 11.6, 6., 0.), ring([0.1, -16.], 18.8, 10.7, 5., 0.7)]),
                    _ => {}
                }
                if kind == "scifi" {
                    // A window on each side with lit cells in it.
                    let (c, k) = (at(low * 0.5 + 6.).at, low * 0.5 - 14.);
                    self.window(c, k, 0.12);
                }
            }
        }
        let half = match g.kind.as_str() { "pistol" => 20., "smg" => 20., "scifi" => 27., "flintlock" => 28., _ => 33. };
        let ahead = match g.kind.as_str() { "rifle" => low * low / 1720., "scifi" => -low * 0.06, _ => 0. };
        self.bump([ahead - half, -14., -low - 6.], [ahead + half, 14., 2.], if g.kind == "rifle" { low / 7.5 / 2. } else { 0. });
    }

    /// Six chambers on a pin between two plates, `axis` under the joint.
    fn cylinder(&mut self, axis: f64) {
        // A round plate behind the shells with a neck up to the flange, a narrow arm ahead.
        let back = self.turned(&[[0., -32.6], [15., -32.6], [18.6, -30.6], [19.8, -28.], [19.8, -24.8], [19., -24.], [0., -24.]], [0., 0., axis], To::Ahead);
        self.rubbed("magazine", "Steel", 0.4, back);
        let neck = self.block([-32.4, -11., axis + 4.], [-24.2, 11., -3.], 1.4);
        self.rubbed("magazine", "Steel", 0.3, neck);
        let arm = self.drawn(&[[-11., -2.6, 1.], [11., -2.6, 1.], [10., -12., 6.], [8.4, axis, 7.], [5.6, axis - 8.4, 6.], [-5.6, axis - 8.4, 6.], [-8.4, axis, 7.], [-10., -12., 6.]], &[], [25.6, 32.8], 1.2);
        self.rubbed("magazine", "Steel", 0.4, arm);
        let pin = self.turned(&[[0., -30.], [3.4, -30.], [3.4, 32.4], [5.2, 32.4], [5.2, 33.2], [4.4, 34.], [0., 34.]], [0., 0., axis], To::Ahead);
        self.rubbed("magazine", "Bright", 0.7, pin);
        self.joint("cylinder", "magazine", [0., 0., axis]);
        let round = |i: usize, r: f64, off: f64| { let (s, c) = (60. * i as f64 + off).to_radians().sin_cos(); [0., s * r, axis + c * r] };
        let drum = self.turned_by(&[[0., -20.8], [19.6, -20.8], [20.5, -19.9], [20.5, -13.2], [20., -12.6], [20., 23.4], [19.2, 24.8], [0., 24.8]], [0., 0., axis], To::Ahead, self.sides(20.5).max(36).next_multiple_of(12));
        let (few, round_) = if self.fine.seg > 1 { (28, 32) } else { (10, 10) };
        let mut t: Vec<Shape> = (0..6).map(|i| self.turned_by(&[[0., -24.], [4.5, -24.], [4.5, 28.], [0., 28.]], round(i, 13.6, 0.), To::Ahead, few)).collect();
        t.extend((0..6).map(|i| self.turned_by(&[[0., -4.], [2.6, -3.4], [4.6, -1.4], [5.6, 1.6], [5.6, 32.], [0., 32.]], round(i, 23.0, 30.), To::Ahead, round_)));
        self.rubbed("cylinder", "Bright", 0.5, cut(drum, t));
        for i in 0..6 {
            let case = self.turned_by(&[[0., -22.6], [5.3, -22.6], [5.6, -22.3], [5.6, -21.4], [4.4, -21.2], [4.4, 12.], [4.2, 14.], [2.9, 17.], [0., 18.4]], round(i, 13.6, 0.), To::Ahead, few);
            self.add("cylinder", "Brass", case);
        }
    }

    /// What goes to the shoulder, behind its joint.
    fn shoulder(&mut self, g: &Gun) -> Q {
        let (_, long, drop) = stock(&g.kind);
        let bare = g.stock == "none";
        let mat = metal(&g.kind, &g.grip);
        let foot = self.drawn(&behind(0.), &[], [-8., 0.], 1.2);
        self.rubbed("gun", mat, 0.4, foot);
        let tenon = self.block([-1., -7.8, -8.8], [7.4, 7.8, 8.8], 1.);
        self.add("gun", "Bright", tenon);
        let back = self.stock(g, if bare { -4. } else { -7.4 }, 0., if bare { 13. } else { 15. }, long, drop);
        if g.kind == "scifi" && g.stock == "skeleton" {
            // Light along it, in the hollow under the cheek.
            for y in [[8.2, 9.6], [-9.6, -8.2]] { let lit = self.mill(&[[-34., 0.6, 1.], [-long + 14., -2.0, 1.], [-long + 14., -4.0, 1.], [-38., -1.6, 1.]], &[], y, 0.3); self.add("gun", "Glow", lit) }
        }
        if !bare { self.bump([-long - 8., -18., -110.], [0., 18., 16.], 0.) }
        back
    }

    /// What the hand closes on, under its joint.
    fn hand(&mut self, g: &Gun) {
        let mat = metal(&g.kind, &g.grip);
        // A collar with a bead below, that every wood and every shell ends in on one line.
        let foot = self.loft(&[under(0., 0., -1.2), under(0., -1.2, 0.), under(0., -4.4, 0.), under(0., -5., 1.), under(0., -8.2, 0.9)], [0., 0.]);
        self.rubbed("gun", mat, 0.4, foot);
        let tenon = self.block([-14.6, -7.6, -1.], [14.6, 7.6, 6.], 1.);
        self.add("gun", "Bright", tenon);
        let fine = self.fine.seg > 1;
        // Down along it as it leans: `d` from its top, `a` ahead of its middle.
        let set = |lean: f64, d: f64, a: f64| { let (s, c) = lean.to_radians().sin_cos(); [-s * d + c * a, -3. - c * d - s * a] };
        let lean = match g.kind.as_str() {
            "pistol" => {
                const LEAN: f64 = 17.5;
                let rings = self.grip_rings([0., -3.], LEAN, 92., [22.6, 13.8], 2.8);
                let body = self.loft(&rings, [0., 0.]);
                let ribs = (0..8).map(|i| { let p = set(LEAN, 26. + i as f64 * 5.6, -22.6); swung(self.block([p[0] - 9., -9.5, p[1] - 0.8], [p[0] + 1., 9.5, p[1] + 0.8], 0.), [p[0], 0., p[1]], 1, LEAN) }).collect();
                let hard = if g.grip == "polymer" { "Polymer" } else { "Steel" };
                self.rubbed("gun", hard, 0.6, cut(body, ribs));
                let end = rings[rings.len() - 1];
                let at = |k: f64, o: f64| { let (s, c) = LEAN.to_radians().sin_cos(); Ring { at: [end.at[0] + s * k, 0., end.at[2] + c * k], ..end.out(o) } };
                let shoe = self.loft(&[at(3., 0.8), at(-3.4, 1.2)], [0.8, 1.2]);
                self.rubbed("gun", "Gear", 0.5, shoe);
                let q = |d: f64, a: f64, r: f64| { let p = set(LEAN, d, a); [p[0], p[1], r] };
                self.scales("gun", g, &rings, if g.grip == "polymer" { 0.6 } else { 1.7 }, &[q(16., -11., 5.), q(12., 16., 6.), q(26., 18., 8.), q(84., 17., 5.), q(84., -15., 5.), q(46., -17.5, 14.)]);
                if g.grip != "polymer" { for s in [1., -1.] { let p = set(LEAN, 56., 0.); self.screw("gun", [p[0], 16.2 * s, p[1]], if s > 0. { To::Left } else { To::Right }, 3.2, false, 25.) } }
                LEAN
            }
            "revolver" => {
                let k = [ring([0., -4.], 20.4, 12.2, 2.8, -4.), ring([-4., -16.], 17.2, 12.4, 2.4, -12.), ring([-11., -38.], 17.2, 15., 2.2, -17.), ring([-19.5, -62.], 19.8, 16.4, 2.2, -17.), ring([-28., -86.], 24., 15.8, 2.3, -14.)];
                let rings = through(&k, if fine { 6 } else { 3 });
                let wood = self.loft(&rings, [0., 2.6]);
                self.rubbed("gun", g.hand(), 0.8, wood);
                let strap: Vec<Ring> = rings.iter().map(|r| Ring { wide: 5., long: r.long + 1.5, square: 7., ..*r }).collect();
                let strap = self.loft(&strap, [0., 2.6]);
                self.rubbed("gun", "Steel", 0.7, strap);
                for s in [1., -1.] { self.screw("gun", [-17., s * 15.6, -55.], if s > 0. { To::Left } else { To::Right }, 2.8, false, 35.) }
                17.
            }
            "flintlock" => {
                let k = [ring([0., -4.], 20.4, 12.6, 2.6, -4.), ring([-5., -17.], 16.6, 12.2, 2.3, -14.), ring([-15., -41.], 15.8, 12.6, 2.2, -20.), ring([-24., -65.], 16.8, 13.6, 2.2, -18.), ring([-31., -84.], 20., 15.8, 2.2, -13.), ring([-34., -96.], 21., 17., 2.2, -10.)];
                let rings = through(&k, if fine { 7 } else { 4 });
                let wood = self.loft(&rings, [0., 1.]);
                self.rubbed("gun", g.hand(), 0.8, wood);
                let end = rings[rings.len() - 1];
                let mut cap = vec![Ring { at: [end.at[0] + 1., 0., end.at[2] + 6.], ..end.out(0.6) }];
                let n = if fine { 12 } else { 6 };
                for i in 0..n { let (s, c) = (i as f64 / n as f64 * 80f64.to_radians()).sin_cos(); let e = end.out(1.3); cap.push(Ring { at: [end.at[0] - 0.4 - 2. * s, 0., end.at[2] - 0.5 - 10. * s], long: e.long * c, wide: e.wide * c, ..e }) }
                let cap = self.loft(&cap, [0.7, 0.4]);
                self.rubbed("gun", "Brass", 0.7, cap);
                19.
            }
            "shotgun" => {
                const LEAN: f64 = 19.;
                let at = |d: f64, l: f64, w: f64, k: f64| { let p = set(LEAN, d, 0.); ring(p, l, w, 2.5, -LEAN * k) };
                let k = [at(0., 20.4, 12.4, 0.3), at(12., 17., 12.6, 0.8), at(36., 17.6, 14.6, 1.), at(64., 19.4, 15.2, 1.), at(90., 23.6, 15.8, 0.9)];
                let rings = through(&k, if fine { 6 } else { 3 });
                let wood = self.loft(&rings, [0., 0.]);
                self.rubbed("gun", g.hand(), 0.8, wood);
                let end = rings[rings.len() - 1];
                let on = |d: f64, o: f64| Ring { at: [end.at[0] - 0.3 * d, 0., end.at[2] - d], ..end.out(o) };
                let shoe = self.loft(&[on(-0.4, 0.6), on(3.4, 0.4)], [0.5, 1.6]);
                self.rubbed("gun", "Steel", 0.5, shoe);
                LEAN
            }
            kind => {
                let lean = match kind { "smg" => 14., "sniper" => 13., "scifi" => 15., _ => 21. };
                let rings = self.handle(g, [0., -3.], lean, 95.);
                let at = |d: f64, o: P| { let i = ((d / 95. * (rings.len() - 1) as f64) as usize).min(rings.len() - 1); let p = set(lean, d, 0.); Ring { at: [p[0], 0., p[1]], long: rings[i].long + o[0], wide: rings[i].wide + o[1], ..rings[i] } };
                if kind == "sniper" {
                    // A shelf for the edge of the palm.
                    let shelf = self.loft(&[at(84., [1., 1.]), at(89., [5., 6.4]), at(95., [6., 8.])], [0.6, 2.4]);
                    self.rubbed("gun", "Gear", 0.6, shelf);
                }
                if kind == "scifi" {
                    let lit = self.loft(&[at(86., [0.9, 0.9]), at(88.4, [0.9, 0.9])], [0., 0.]);
                    self.add("gun", "Glow", lit);
                    let shoe = self.loft(&[at(88.4, [1.6, 1.6]), at(97., [2., 2.])], [0.6, 2.]);
                    self.rubbed("gun", "Gear", 0.5, shoe);
                }
                lean
            }
        };
        self.lean = lean;
        let p = set(lean, 31.6, 0.);
        self.point("grip_main", "gun", [p[0] + 1., 0., p[1]]);
        self.bump([p[0] - 22., -14., -96.], [p[0] + 20., 14., -2.], -lean);
    }

    /// What of a gun with no sights of its own height one looks over, and from where.
    fn look(&mut self, g: &Gun) {
        let (bone, at) = match g.kind.as_str() { "pistol" => ("slide", [-150., 28.]), "revolver" => ("gun", [-150., 28.6]), "shotgun" => ("gun", [-200., 27.6]), "flintlock" => ("gun", [-190., 28.]), "sniper" => ("gun", [-60., 32.]), "smg" => ("gun", [-70., 33.]), "scifi" => ("gun", [-150., 46.]), _ => ("gun", [-80., 59.]) };
        if g.has("scope") || g.has("reddot") { return }
        self.point("aim", bone, [at[0], 0., at[1]]);
        match g.kind.as_str() {
            "revolver" => self.sights("gun", [0., 18.2, 11.], [98., 18.2, 11.], 13., true),
            "shotgun" => self.sights("gun", [2., 10.2, 18.], [70., 10.2, 18.], 17., true),
            "flintlock" => { self.peep(-52., 0., 28.); self.post("gun", [84., 11., 17.6], false) }
            "sniper" => self.sights("gun", [10., 21.2, 11.4], [200., 21.2, 11.4], 19., true),
            _ => {}
        }
    }
}

impl Gun {
    /// The gun one of its parts is of, as that part's kind has it.
    pub fn donor(&self, slot: &str) -> Gun {
        let Some(m) = &self.mix else { return self.clone() };
        let i = SLOTS.iter().position(|s| *s == slot).unwrap_or(0);
        let mut fit = self.fit.clone();
        // A sniper's legs are on its barrel, whoever has that.
        if slot != "barrel" { fit.retain(|f| f != "bipod") }
        Gun { kind: m.of[i][0].clone(), grip: m.of[i][1].clone(), fit, stock: if slot == "stock" { self.stock.clone() } else { "classic".into() }, only: None, mix: None, ..self.clone() }
    }
}

/// What is written on one in parts: what its body's own kind has on what is of the body, what its barrel's has on that.
pub fn written(g: &Gun, m: &Mix, b: &Bench, from: Q) -> Vec<Marked> {
    let at = |w: &Marked| match &w.on { Field::Stamp { at, .. } => *at, _ => [0.; 3] };
    let mut out = Vec::new();
    let ends = meets(m.kind("body")).0;
    if m.wants("body") {
        let [_, y, z] = place([ends[0][0] - 2., 0., ends[1][1]], from);
        out.extend(marks(&g.donor("body"), b, from).into_iter().filter(|w| at(w)[1] > y && at(w)[2] > z));
    }
    if m.wants("barrel") {
        let own = g.donor("barrel");
        let to = if m.part.is_none() { ends[0][0] } else { 0. };
        let by = to - root(&own.kind);
        // Told from the end of the barrel on its own bench.
        let mut far = Bench::new("low");
        if let Some(p) = b.points.iter().find(|p| p.name == "mount_muzzle") { far.point("muzzle", "gun", [p.at[0] - by, 0., 0.]) }
        let y = place([to + 10., 0., 0.], from)[1];
        // The end of a pistol's slide is too short for its words: a letter and a number on that.
        if own.kind == "pistol" { for s in [1., -1.] { out.push(lettered("Steel", &format!("P{}-C", m.lot(g)), [to + 66., 12.8 * s, -2.], 3.4, from)) } } else {
            out.extend(marks(&own, &far, [from[0] - by, from[1], from[2]]).into_iter().filter(|w| at(w)[1] < y && at(w)[2] > from[2].mul_add(-MM, -0.03)));
        }
    }
    if m.wants("body") && m.kind("body") == "revolver" {
        out.push(lettered("Bright", "SIXFOLD", [24., 10.5, 1.], 5., from));
        out.push(lettered("Bright", &format!("PATTERN {}", m.lot(g)), [24., 10.5, -8.], 3.2, from));
        out.push(lettered("Bright", &format!("NO {}", 10_000 + g.seed.wrapping_mul(48_271).wrapping_add(20_417) % 90_000), [24., -10.5, 0.], 4., from));
    }
    // Small holes that tell how full one is.
    if m.wants("magazine") && matches!(m.kind("magazine"), "pistol" | "smg") {
        let top = b.joints.iter().find(|j| j.name == "magazine").map_or([0.; 3], |j| j.at);
        let (n, step, lean, wide) = if m.kind("magazine") == "pistol" { (4, 15., 0.1, 9.1) } else { (6, 20., 0., 9.4) };
        for s in [1., -1.] { for i in 0..n {
            let d = 28. + i as f64 * step;
            let x = if lean > 0. { 0.6 - d * lean } else { 0.4 + d * d / 3000. };
            let at = place([top[0] + x, wide * s, top[2] - d], from);
            out.push(Marked { mat: "Steel", how: How::Hole, on: Field::Stamp { at, up: [0., 0., 1.], dir: Some([-s, 0., 0.]), size: [0.0040; 2], loops: Vec::new(), ring: 0., soft: 0.0002, deep: 0.004 } });
        } }
    }
    out
}

/// All of a gun in parts on one bench, or the one part it is; and what stands at the model's origin: where the hand closes
/// on the grip, or the joint a part goes on by. That of a body is its grip's.
pub fn bench(g: &Gun, m: &Mix) -> (Bench, Q) {
    let mut out = Bench::new(&g.detail);
    out.apart = true;
    let alone = m.part.as_deref();
    let base: &'static str = SLOTS.iter().find(|s| alone == Some(**s) && **s != "body").copied().unwrap_or("gun");
    out.joint(base, "", [0.; 3]);
    let body = g.donor("body");
    let (at, [tx, u]) = meets(&body.kind);
    let mut mounts = Mounts { hold: [0.; 3], sight: None, muzzle: ("", [0.; 2], 0.), under: None, side: None, sling: None };
    let mut strap = [None; 2];
    for (i, slot) in SLOTS.iter().copied().enumerate() {
        if !m.wants(slot) { continue }
        let own = g.donor(slot);
        let mut b = Bench { apart: true, ..Bench::new(&g.detail) };
        // From its own bench to that of the body, or to its joint.
        let mut by = [0.; 3];
        match slot {
            "body" => {
                let k = own.on_bench(&mut b);
                b.of = "body";
                b.host(&own.kind, &own.grip);
                b.look(&own);
                if !own.has("scope") && !own.has("reddot") { b.point("thumb_off", "gun", [tx - 14., 12.6, u + 5.]) }
                b.bump([at[2][0], -16., u - 2.], [at[0][0], 16., 18.], 0.);
                mounts.sight = match own.kind.as_str() { "revolver" => Some(("gun", [[0., 110.], [18.5, 0.]])), "shotgun" => Some(("gun", [[4., 84.], [10.6, 0.]])), _ => k.sight };
                for (n, [x, z]) in JOINTS[1..].iter().zip(at) { b.point(n, "gun", [x, 0., z]) }
            }
            "barrel" => {
                let k = if own.kind == "pistol" { b.of = slot; b.nose(&own) } else { own.on_bench(&mut b) };
                b.of = slot;
                b.barrel_end(&own.kind, &own.grip);
                by[0] = -root(&own.kind);
                let to = |x: f64| x + by[0] + if alone.is_none() { at[0][0] } else { 0. };
                mounts.muzzle = ("gun", [to(k.muzzle.1[0]), k.muzzle.1[1]], k.muzzle.2);
                mounts.under = k.under.map(|(_, [x, z])| ("gun", [to(x), z]));
                mounts.side = k.side.map(|(_, [x, y, z])| ("gun", [to(x), y, z]));
                strap[0] = k.sling.map(|[[x, y, z], _]| [to(x), y, z]);
            }
            "magazine" => { b.of = slot; b.feed(&own) }
            "stock" => {
                b.of = slot;
                let [x, y, z] = b.shoulder(&own);
                strap[1] = Some(if alone.is_none() { [x + at[2][0], y, z + at[2][1]] } else { [x, y, z] });
            }
            _ => { b.of = slot; b.hand(&own); out.lean = b.lean }
        }
        if i > 0 && alone.is_none() { by[0] += at[i - 1][0]; by[2] += at[i - 1][1] }
        let to = |p: Q| -> Q { std::array::from_fn(|k| p[k] + by[k]) };
        let hand = own.hand();
        // What turned or slid on another's body stands still on this one's barrel.
        let still = |n: &'static str| if n == "gun" || (slot == "barrel" && n != "bipod") { base } else if n == base { "" } else { n };
        let named = |n: &'static str| match still(n) { "" => base, n => n };
        out.pieces.extend(b.pieces.into_iter().filter(|p| p.of == slot).map(|p| Piece { bone: named(p.bone), mat: if slot == "grip" && p.used >= 0.8 && p.mat == hand { "Grip" } else { p.mat }, shape: if by == [0.; 3] { p.shape } else { shift(p.shape, by) }, ..p }));
        out.joints.extend(b.joints.into_iter().filter(|j| j.of == slot && j.name != base && still(j.name) == j.name).map(|j| Joint { parent: named(j.parent), at: to(j.at), ..j }));
        out.points.extend(b.points.into_iter().filter(|p| p.of == slot).map(|p| Point { bone: named(p.bone), at: to(p.at), ..p }));
        let boxes = b.boxes.into_iter().zip(b.boxed).filter(|x| x.1 == slot);
        for ((c, size, lean), of) in boxes { out.boxes.push((to(c), size, lean)); out.boxed.push(of) }
    }
    if let [Some(a), Some(c)] = strap { if alone.is_none() { mounts.sling = Some([a, c]) } }
    let hold = out.points.iter().find(|p| p.name == "grip_main").map_or([0.; 3], |p| p.at);
    // Two hands on what is short: the other is round the first.
    let two = out.points.iter().any(|p| p.name == "grip_off");
    if m.wants("grip") && !two { out.point("grip_off", base, [hold[0] + 2., 12., hold[2] - 6.]) }
    if two || alone.is_some() { let has = out.points.iter().filter(|p| p.name == "thumb_off").count(); if has > 1 || alone == Some("body") { out.points.retain(|p| p.name != "thumb_off" || p.of != "body") } }
    // What goes on it, each by the part it goes on.
    if mounts.muzzle.0.is_empty() { mounts.muzzle.0 = "none" } else { mounts.muzzle.0 = base }
    for x in [&mut mounts.under].into_iter().flatten() { x.0 = base }
    if let Some(s) = &mut mounts.side { s.0 = base }
    out.of = "body";
    gun_fit::points(&mounts, &mut out);
    out.points.retain(|p| p.bone != "none");
    let kept = |of: Gun, words: &[&str]| Gun { fit: of.fit.iter().filter(|f| words.contains(&f.as_str())).cloned().collect(), ..of };
    if m.wants("body") { gun_fit::fit(&kept(body, &["scope", "reddot"]), &mounts, &mut out) }
    let aimed = out.points.iter().any(|p| p.name == "aim");
    out.of = "barrel";
    if m.wants("barrel") { gun_fit::fit(&kept(g.donor("barrel"), &["silencer", "foregrip", "torch", "bipod", "sling"]), &mounts, &mut out) }
    if !aimed { out.points.retain(|p| p.name != "aim") }
    let from = match alone { None => hold, Some("body") => [at[3][0], 0., at[3][1]], _ => [0.; 3] };
    // What was fixed to the gun is fixed to what stands for it here.
    if base != "gun" {
        for p in out.pieces.iter_mut().filter(|p| p.bone == "gun") { p.bone = base }
        for j in out.joints.iter_mut().filter(|j| j.parent == "gun") { j.parent = base }
        for p in out.points.iter_mut().filter(|p| p.bone == "gun") { p.bone = base }
    }
    out.joints[0].at = from;
    (out, from)
}
