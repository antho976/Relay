//! A vehicle as it is put together: its moving parts, each with the place it turns about, and on each what it is made
//! of, stuff by stuff.

use super::shell::{Frame, Lay, Shell, P};
use std::sync::OnceLock;

/// What its parts are of.
#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Debug)]
pub enum M { Paint, Trim, Second, Metal, Steel, Rubber, Cabin, Seat, Glass, Lamp, Red, Amber, Wood, Deck, Sail, Rope, Glow, Plate, /** Glass a wiper goes over. */ Clear, /** What is written on something: of another's stuff, but it keeps its shape. */ Ink }

pub const NAMES: [(M, &str); 20] = [(M::Paint, "Paint"), (M::Trim, "Trim"), (M::Second, "Second"), (M::Metal, "Metal"), (M::Steel, "Steel"), (M::Rubber, "Rubber"), (M::Cabin, "Cabin"), (M::Seat, "Seat"), (M::Glass, "Pane"), (M::Lamp, "Lamp"), (M::Red, "RedLamp"), (M::Amber, "AmberLamp"), (M::Wood, "Wood"), (M::Deck, "Deck"), (M::Sail, "Sail"), (M::Rope, "Rope"), (M::Glow, "Glow"), (M::Plate, "Plate"), (M::Clear, "Wiped"), (M::Ink, "Ink")];

impl M { pub fn name(self) -> &'static str { NAMES.iter().find(|n| n.0 == self).expect("named").1 } }

#[derive(Clone, Debug, PartialEq)]
pub struct Bone { pub name: String, pub parent: String, pub at: P, /** What it turns about, as the model lies. */ pub about: P }

/// Something for a game to hold on to: a seat, a hand, a lamp, a pipe's mouth. `rot` degrees about x, y, z.
#[derive(Clone, Debug, PartialEq)]
pub struct Point { pub name: String, pub bone: String, pub at: P, pub rot: P }

/// What makes a rig one a game can take.
#[derive(Clone)]
pub struct Fit {
    /// How far, in metres, its surface may stand from what was drawn for triangles to go.
    pub off: f64,
    /// How many triangles that leaves, with the inner sides.
    pub left: usize,
    /// Of each part, the faces it has left whose back is seen, and how far behind them their other side lies; then the same
    /// of what that leaves.
    pub open: Vec<(f64, Vec<Vec<u32>>)>,
    /// Of each part, its pieces in the heaps they are thinned by.
    pub heaps: Vec<Vec<super::Heap>>,
    /// How strictly no little thing is dropped: 1 wholly, 0 not at all.
    pub keep: f64,
}

#[derive(Clone)]
pub struct Rig {
    pub bones: Vec<Bone>,
    pub parts: Vec<(String, M, Shell)>,
    pub points: Vec<Point>,
    /// How coarse it is made: 1 as it is meant, 2 with points twice as far apart.
    pub coarse: f64,
    /// How many triangles it may have.
    pub want: f64,
    /// How strictly it keeps its little things then: 1 with as many triangles as it has unless told, 0 with four tenths of that.
    pub keep: f64,
    /// Worked out when it is first asked for: bones, clips and paint do without.
    fit: OnceLock<Fit>,
    /// What each wiper goes over: whose it is, where it turns (x along the blade as it lies, z out of the glass), from and to how
    /// far from there, through how many degrees.
    pub wipes: Vec<(String, Frame, f64, f64, f64)>,
    /// What of it gives in the wind: the name of a shape it takes, and what draws it there: where, how far round, how far.
    pub pulls: Vec<(String, P, f64, P)>,
}

fn right(n: &str) -> String { n.strip_suffix("_l").map_or_else(|| n.to_string(), |s| format!("{s}_r")) }

impl Rig {
    pub fn new(coarse: f64) -> Rig { Rig { bones: Vec::new(), parts: Vec::new(), points: Vec::new(), coarse, want: f64::MAX, keep: 1., fit: OnceLock::new(), wipes: Vec::new(), pulls: Vec::new() } }
    pub fn bone(&mut self, name: &str, parent: &str, at: P, about: P) { self.bones.push(Bone { name: name.into(), parent: parent.into(), at, about }) }
    /// Every piece there is something of, with its bone and its stuff: the parts, then the inner sides of those that have one.
    pub fn pieces(&self) -> Vec<(usize, &str, M)> {
        let (n, fit) = (self.parts.len(), self.fit());
        let of = |i: usize| (i, self.parts[i % n].0.as_str(), self.parts[i % n].1);
        (0..n).filter(|i| !self.parts[*i].2.t.is_empty()).chain((n..2 * n).filter(|i| fit.open.iter().any(|o| !o.1[i - n].is_empty()))).map(of).collect()
    }
    pub fn point(&mut self, name: &str, bone: &str, at: P, rot: P) { self.points.push(Point { name: name.into(), bone: bone.into(), at, rot }) }
    pub fn on(&mut self, bone: &str, m: M) -> &mut Shell {
        let i = self.parts.iter().position(|p| p.0 == bone && p.1 == m).unwrap_or_else(|| { self.parts.push((bone.into(), m, Shell::default())); self.parts.len() - 1 });
        &mut self.parts[i].2
    }
    /// How many sides something round gets, a multiple of `k`.
    pub fn sides(&self, n: usize, k: usize) -> usize { ((n as f64 / self.coarse / k as f64).round() as usize).max(if k > 1 { 1 } else { 5 }) * k }
    pub fn step(&self, s: f64) -> f64 { s * self.coarse }
    pub fn lay(&self, step: f64) -> Lay { Lay { step: step * self.coarse, ..Lay::default() } }

    /// All of another, moved.
    pub fn put(&mut self, o: &Rig, f: &Frame, s: P) {
        for b in &o.bones { self.bones.push(Bone { at: f.of([b.at[0] * s[0], b.at[1] * s[1], b.at[2] * s[2]]), ..b.clone() }) }
        for (b, m, k) in &o.parts { let k = k.put(f, s); self.on(b, *m).add(&k) }
        for p in &o.points { self.points.push(Point { at: f.of([p.at[0] * s[0], p.at[1] * s[1], p.at[2] * s[2]]), ..p.clone() }) }
    }
    /// What is on the left, made by `f`, and its mirror image on the right: `_l` in a name becomes `_r`.
    pub fn pair(&mut self, f: impl FnOnce(&mut Rig)) {
        let mut one = Rig::new(self.coarse);
        f(&mut one);
        for b in &one.bones { self.bones.push(b.clone()); self.bones.push(Bone { name: right(&b.name), parent: right(&b.parent), at: [-b.at[0], b.at[1], b.at[2]], about: [b.about[0], -b.about[1], -b.about[2]] }) }
        for (b, m, k) in &one.parts { self.on(b, *m).add(k); let k = k.other_side(); self.on(&right(b), *m).add(&k) }
        for p in &one.points { self.points.push(p.clone()); self.points.push(Point { name: right(&p.name), bone: right(&p.bone), at: [-p.at[0], p.at[1], p.at[2]], rot: [p.rot[0], -p.rot[1], -p.rot[2]] }) }
    }
    pub fn at(&self, bone: &str) -> P { self.bones.iter().find(|b| b.name == bone).map_or([0.; 3], |b| b.at) }
    /// How many it has in the end.
    pub fn count(&self) -> usize { self.fit().left }
    pub fn fit(&self) -> &Fit { self.fit.get_or_init(|| super::fitted(self)) }
    pub fn tris(&self) -> usize { self.parts.iter().map(|p| p.2.t.len()).sum() }
}
