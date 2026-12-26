//! What a recipe says of a surface, as a number at every place of it: noise, how near an edge or
//! a line is, how much sky it sees, which way it faces, and sums of these. Fields are written
//! down when a recipe runs and worked out here for a few hundred pixels at a time.

use super::noise;
use super::way::{Laid, Way};
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use rayon::prelude::*;
use serde::Serialize;

type P3 = [f64; 3];

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Kind {
    /// One layer, and layers over it down to grain.
    Smooth,
    Fbm,
    /// Sharp crests: creases and veins.
    Ridge,
    /// Round cells: 0 in the middle of one, 1 half way to the next.
    Cells,
    /// 0 on the lines between cells, more inside.
    Cracks,
    Spots,
    /// Streaks along each part.
    Fibres,
    Wood,
    Scratches,
    /// Rubbed by hand: streaks one way for a hand's breadth (`size`), then another.
    Strokes,
    Weave,
    /// 1 where the thread that runs up is on top.
    Warp,
    Knit,
    /// Bricks, planks, tiles: how far in from the joint in metres, and a number for each.
    Bricks,
    Brick,
    /// The round head of each: 1 in its middle, falling off smoothly to 0 at the joint all round, with no ridge.
    Heads,
    /// Leaves that lie over one another: how high, 0 where there is none; and a number for each.
    Leaves,
    Leaf,
    /// Grains of many sizes and tones: 0.5 where there is none, less in a dark one, more in a light.
    Grit,
    /// Crystals grown together: a tone for each.
    Crystals,
    /// Chipped stone: flat faces, each with a slope of its own, meeting in creases.
    Facets,
    /// A log cut lengthways, along each part: its rings, 0 pale to 1 dark; and its knots.
    Rings,
    Knots,
    /// 1 where a part is cut across its longest way.
    End,
    /// Wood that is joined of boards ([`super::planks`]): 1 where two meet, down to 0 four millimetres off; and a number of each board's own.
    Joint,
    Board,
    /// Veins of a stone that was folded while soft: sheets that wander, thicken, thin out and run
    /// into each other. 1 in the middle of one, 0 half way to the next.
    Veins,
}

/// A pattern. What each number does is the kind's own; `size` is always its largest feature's.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Pattern {
    pub kind: Kind,
    pub size: f64,
    /// Longer along x, y and z by so much.
    pub stretch: P3,
    /// Layers of noise; 0 for as many as the pixels can show.
    pub octaves: u32,
    /// Each layer's strength, times the one before.
    pub rough: f64,
    /// How far the place itself is moved about first, in sizes.
    pub warp: f64,
    pub seed: u32,
    /// The share of places that have one; how wide it is; how wild.
    pub share: f64,
    pub wide: f64,
    pub shift: f64,
    /// Drawn by a fine tile ([`super::grain`]), so here only its middle.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub fine: bool,
    /// Wood: how wide the boards are that it is joined of, in metres; 0 for what is not wood.
    #[serde(skip_serializing_if = "no")]
    pub boards: f64,
    /// Which way it runs over the shape.
    #[serde(skip_serializing_if = "Lie::plain")]
    pub laid: Lie,
}

/// Which way a pattern runs: threads, brush strokes and pile go round a band and over a dome as wide as on a flat side.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize)]
pub enum Lie {
    /// Through the model's own x, y and z.
    #[default]
    Model,
    /// Along x the way the piece's own grain runs ([`super::way::turns`]), as its threads do: it stops at the piece's seams.
    Piece,
    /// Along the part's grain through the solid, and on its ends across: no seam is seen, and nothing is pulled wide.
    Combed,
}

impl Lie { fn plain(&self) -> bool { *self == Lie::Model } }

fn no(x: &f64) -> bool {
    *x == 0.
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum LineIs {
    /// Metres from it, either side.
    Off,
    /// The same, less than 0 on its left.
    Side,
    /// Metres along it.
    Along,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum How {
    Add,
    Sub,
    Mul,
    Min,
    Max,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Field {
    Num(f64),
    Noise(Pattern),
    /// Rays sent out or in, up to so many metres: shade, worn edges, corners that hold dirt, thickness.
    Ao(f64),
    Edge(f64),
    Cavity(f64),
    Thin(f64),
    /// What a hand or a holster so large would meet first: 1 on a corner that stands out of the whole thing, 0 on a flat
    /// side, in a recess and at the lip of a slot narrower than that.
    Proud(f64),
    /// How near another stuff of metal lies: 1 at it, 0 from `r` metres off. `of`: which of the model's materials those are,
    /// filled in when it is painted.
    Beside { r: f64, of: Vec<u32> },
    /// 1 on an edge of the shape that stands out, 0 from so many metres off it, measured to the edge itself ([`super::rim`]);
    /// and the same of one that lies in.
    Rim(f64),
    Crease(f64),
    /// How far the height painted so far stands over, or lies under, what is `wide` round it: 1 at `by`.
    Raised { wide: f64, by: f64 },
    Sunk { wide: f64, by: f64 },
    /// Metres along x, y or z.
    Axis(u8),
    /// Metres across and up the flat piece.
    Flat(u8),
    /// 1 facing that way, -1 away.
    Facing(P3),
    /// 0 at a, 1 at b.
    Toward(P3, P3),
    /// How many of its radii a place is from a point.
    Ball { at: P3, r: P3 },
    /// Metres outside a box; under 0 inside.
    Room(P3, P3),
    Line { points: Way, is: LineIs },
    /// Thread sewn beside a line: how high it stands, 0 to 1.
    Stitch { points: Way, long: f64, gap: f64, wide: f64, off: f64 },
    /// Something of a face that was made by `human()`.
    Face { of: Box<crate::rig::human::head::Face>, is: super::skin::FaceIs },
    /// Stubble on such a face, each hair for itself: how much of a pixel is hair.
    Hairs { of: Box<crate::rig::human::head::Face>, much: f64, long: f64, seed: u32 },
    /// And of one made from the cage, by where a place is on the usual head.
    Visage(Box<super::visage::Visage>),
    /// What a figure's skin has at a place (`hide::Marks`), once it is made; nothing before.
    Hide { of: Option<std::sync::Arc<crate::hide::marks::Marks>>, is: crate::hide::marks::Is },
    /// Something of a beast that was made by `beast()`.
    Pelt { of: super::hide::Beast, is: super::hide::HideIs },
    /// Metres in from the edge of the underwear of a body made by `human()`, less than 0 off it.
    Under { of: Box<super::skin::Under> },
    /// 1 at any of these points, falling to 0 at `r` metres.
    Near { points: Vec<P3>, r: f64 },
    /// A flat shape laid on the surface at a point: 1 inside. Loops of points, or a disc for none.
    Stamp { at: P3, up: P3, dir: Option<P3>, size: [f64; 2], loops: Vec<Vec<[f64; 2]>>, ring: f64, soft: f64, deep: f64 },
    /// Bands, medallions and filigree fitted to what they are on.
    Ornament { of: Box<super::orn::Set>, is: super::orn::Is },
    /// Seams, hems and their thread, told by the cloth itself ([`super::sewn`]).
    Sewn { kind: super::sewn::Kind, is: super::sewn::Is },
    /// A number for each part, 0 to 1.
    Part,
    /// How high a scanned ground stands, in metres, or how rough it is, so many times its true size ([`super::scan`]).
    Scan { of: &'static str, is: super::scan::Is, scale: f64 },
    /// How far up its part a place is: 0 at the foot, 1 at the top.
    Tall,
    /// What the shape was marked with where it was worked (`broken`, `edge`, `low`, `run`): the
    /// mesh's own number at each point, layer `mark:<name>`, 0 to 1; 0 on a shape with no such mark.
    Mark(String),
    Op { how: How, of: Vec<Field> },
    /// 0 at a, 1 at b, smoothly; a may be the larger.
    Step { of: Box<Field>, a: f64, b: f64 },
    Curve { of: Box<Field>, points: Vec<[f64; 2]> },
    /// A sine of that many metres, 0 to 1.
    Wave { of: Box<Field>, period: f64 },
    Pow { of: Box<Field>, by: f64 },
}

impl std::ops::Add for Field {
    type Output = Field;
    fn add(self, o: Field) -> Field {
        Field::Op { how: How::Add, of: vec![self, o] }
    }
}

impl std::ops::Sub for Field {
    type Output = Field;
    fn sub(self, o: Field) -> Field {
        Field::Op { how: How::Sub, of: vec![self, o] }
    }
}

impl std::ops::Mul for Field {
    type Output = Field;
    fn mul(self, o: Field) -> Field {
        Field::Op { how: How::Mul, of: vec![self, o] }
    }
}

impl std::ops::Mul<f64> for Field {
    type Output = Field;
    fn mul(self, o: f64) -> Field {
        self * Field::Num(o)
    }
}

impl Pattern {
    pub fn new(kind: Kind, size: f64) -> Pattern {
        Pattern { kind, size, stretch: [1.; 3], octaves: 5, rough: 0.5, warp: 0., seed: 1, share: 0.5, wide: 0., shift: 0., fine: false, boards: 0., laid: Lie::Model }
    }
}

impl Field {
    pub fn noise(kind: Kind, size: f64, seed: u32) -> Field {
        Field::Noise(Pattern { seed, ..Pattern::new(kind, size) })
    }

    pub fn mark(name: &str) -> Field {
        Field::Mark(name.into())
    }

    pub fn step(self, a: f64, b: f64) -> Field {
        Field::Step { of: Box::new(self), a, b }
    }

    /// Straight between points (x, y).
    pub fn curve(self, points: &[[f64; 2]]) -> Field {
        Field::Curve { of: Box::new(self), points: points.to_vec() }
    }

    pub fn pow(self, by: f64) -> Field {
        Field::Pow { of: Box::new(self), by }
    }

    pub fn max(self, o: Field) -> Field {
        Field::Op { how: How::Max, of: vec![self, o] }
    }

    /// No more than that.
    pub fn most(self, x: f64) -> Field {
        Field::Op { how: How::Min, of: vec![self, Field::Num(x)] }
    }

    pub fn turned(self) -> Field {
        Field::Num(1.) - self
    }

    /// Every pattern in it, to be changed.
    pub fn patterns(&mut self, f: &mut dyn FnMut(&mut Pattern)) {
        match self {
            Field::Noise(p) => f(p),
            Field::Op { of, .. } => of.iter_mut().for_each(|x| x.patterns(f)),
            Field::Step { of, .. } | Field::Curve { of, .. } | Field::Wave { of, .. } | Field::Pow { of, .. } => of.patterns(f),
            _ => {}
        }
    }

    /// The same where hands, feet and straps rub as `by` says, over what the shape itself is marked with.
    pub fn used(&mut self, by: &Field) {
        match self {
            Field::Mark(n) if n == "use" => *self = Field::mark("use").max(by.clone()),
            Field::Op { of, .. } => of.iter_mut().for_each(|x| x.used(by)),
            Field::Step { of, .. } | Field::Curve { of, .. } | Field::Wave { of, .. } | Field::Pow { of, .. } => of.used(by),
            _ => {}
        }
    }

    /// Which of the model's materials are metal, told to every [`Field::Beside`] in it.
    pub fn beside(&mut self, metal: &[u32]) {
        match self {
            Field::Beside { of, .. } => *of = metal.to_vec(),
            Field::Op { of, .. } => of.iter_mut().for_each(|x| x.beside(metal)),
            Field::Step { of, .. } | Field::Curve { of, .. } | Field::Wave { of, .. } | Field::Pow { of, .. } => of.beside(metal),
            _ => {}
        }
    }

    /// Every field in it, itself too.
    pub fn each<'a>(&'a self, f: &mut dyn FnMut(&'a Field)) {
        f(self);
        match self {
            Field::Op { of, .. } => of.iter().for_each(|x| x.each(f)),
            Field::Step { of, .. } | Field::Curve { of, .. } | Field::Wave { of, .. } | Field::Pow { of, .. } => of.each(f),
            _ => {}
        }
    }
}

/// How a part lies: where it is, and its longest way first.
#[derive(Debug, Clone, Copy)]
pub struct Frame {
    pub at: V3,
    pub axes: [V3; 3],
    pub seed: u32,
    /// How high its foot and its top are.
    pub ends: [f32; 2],
}

/// A picture smaller than the one painted, for what changes slowly.
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Small {
    pub side: usize,
    pub v: Vec<f32>,
}

impl Small {
    /// Between its four nearest pixels, at a place of the picture (0 to 1, down).
    pub fn at(&self, u: f32, v: f32) -> f32 {
        let n = self.side as f32;
        let (x, y) = ((u * n - 0.5).clamp(0., n - 1.), (v * n - 0.5).clamp(0., n - 1.));
        let (i, j) = (x as usize, y as usize);
        let (i1, j1) = ((i + 1).min(self.side - 1), (j + 1).min(self.side - 1));
        let (fx, fy) = (x - i as f32, y - j as f32);
        let g = |i: usize, j: usize| self.v[j * self.side + i];
        (g(i, j) * (1. - fx) + g(i1, j) * fx) * (1. - fy) + (g(i, j1) * (1. - fx) + g(i1, j1) * fx) * fy
    }
}

/// What was found out by rays: the field it answers, and its picture.
pub type Probes = Vec<(Field, Small)>;

/// A pattern's numbers kept from one painting of a layout to the next, batch by batch: a recipe
/// edit that keeps the layout (a colour, a roughness, a layer's mix) then works no noise out again.
/// Batches are cut from a row the same way every time, so a batch is known by its first pixel.
pub struct Worked {
    side: usize,
    rows: Vec<std::sync::Mutex<Row>>,
}

/// One row's batches: each by its first pixel, with its numbers.
type Row = Vec<(u32, Box<[f32]>)>;

impl Worked {
    pub fn new(side: usize) -> Worked {
        Worked { side, rows: (0..side).map(|_| std::sync::Mutex::default()).collect() }
    }

    fn row(&self, b: &Batch) -> Option<std::sync::MutexGuard<'_, Row>> {
        let first = *b.at.first()?;
        self.rows.get(first as usize / self.side.max(1)).map(|r| r.lock().unwrap_or_else(|e| e.into_inner()))
    }

    /// These places' numbers, when they were worked out before.
    fn get(&self, b: &Batch, out: &mut [f32]) -> bool {
        let Some(row) = self.row(b) else { return false };
        match row.iter().find(|(at, v)| *at == b.at[0] && v.len() == out.len()) {
            Some((_, v)) => { out.copy_from_slice(v); true }
            None => false,
        }
    }

    fn put(&self, b: &Batch, v: &[f32]) {
        if let Some(mut row) = self.row(b) {
            if !row.iter().any(|(at, w)| *at == b.at[0] && w.len() == v.len()) {
                row.push((b.at[0], v.into()));
            }
        }
    }

    pub fn bytes(&self) -> usize {
        self.rows.iter().map(|r| r.lock().unwrap_or_else(|e| e.into_inner()).iter().map(|(_, v)| v.len() * 4 + 24).sum::<usize>()).sum::<usize>() + self.rows.len() * 48
    }
}

/// What every place painted shares.
#[derive(Default)]
pub struct Scene {
    /// Patterns worked out on this layout before, and kept for the next painting.
    pub worked: Vec<(Pattern, std::sync::Arc<Worked>)>,
    pub probes: Probes,
    pub lines: Vec<Laid>,
    pub frames: Vec<Frame>,
    /// Stamps put on the surface: the field, its middle, and its ways across, up and out.
    pub stamps: Vec<(Field, V3, [V3; 3])>,
    /// Ornament drawn for this model.
    pub sets: Vec<(super::orn::Set, super::orn::Found)>,
    /// Where its cloth was sewn, when a coat asks.
    pub seams: Option<super::sewn::Seams>,
    /// Its edges, when a coat asks.
    pub rims: Option<super::rim::Rims>,
    /// A beast's locks and scales, by which of the two it is.
    pub strewn: Vec<(super::hide::Beast, u8, crate::rig::beast::strewn::Strewn)>,
    /// And its short hair, baked.
    pub naps: Vec<(super::hide::Beast, crate::rig::beast::nap::Nap)>,
    /// The shape's marks: each point's number, by name.
    pub marks: Vec<(String, Vec<f32>)>,
    /// Painted height over what is round it, by how wide that is.
    pub relief: Vec<(f64, Relief)>,
    /// How the grain lies on each piece of the layout, when a pattern goes along it.
    pub turns: Vec<[f32; 4]>,
    /// How a carpenter would have made each thing, when a coat is wood.
    pub planks: std::sync::Arc<super::planks::Planks>,
    /// How a mason would lay each part, when a coat has bricks.
    pub courses: Vec<super::courses::Courses>,
    /// A tile's side in metres, when the picture is to repeat.
    pub tile: Option<f32>,
}

/// Heights over what is round them, in steps of a 32,767th of the largest: a hair's breadth in half the room, so that a large
/// picture's are kept for its next painting.
#[derive(Default)]
pub struct Relief { by: f32, v: Vec<i16> }

impl Relief {
    pub fn new(over: &[f32]) -> Relief {
        let by = over.par_iter().map(|x| x.abs()).reduce(|| 0., f32::max) / i16::MAX as f32;
        Relief { by, v: over.par_iter().map(|x| if by > 0. { (x / by).round() as i16 } else { 0 }).collect() }
    }

    pub fn at(&self, i: usize) -> f32 { self.v[i] as f32 * self.by }

    pub fn bytes(&self) -> usize { self.v.len() * 2 }
}

/// What some marks say at each place of a batch, by which marks they are.
type Hidden = (*const crate::hide::marks::Marks, Vec<[f32; crate::hide::marks::SAYS]>);

type Net = ((*const crate::hide::marks::Marks, usize), Vec<f32>);

/// Some places of the surface next to each other, of one material.
#[derive(Default)]
pub struct Batch {
    /// Metres a pixel here.
    pub px: f32,
    /// Of which material.
    pub mat: u32,
    /// How the grain of the piece they are on is turned: [`super::way::turns`].
    pub turn: Option<[f32; 4]>,
    pub p: Vec<V3>,
    pub n: Vec<V3>,
    pub flat: Vec<[f32; 2]>,
    /// In the picture, 0 to 1, down.
    pub uv: Vec<[f32; 2]>,
    pub part: Vec<u32>,
    /// The three points round each place and its share of each; only filled when a mark is asked for.
    pub of: Vec<([u32; 3], V3)>,
    /// The flat piece each place is on and where on it ([`super::orn::Sheets`]); empty when nothing asks.
    pub lay: Vec<(u32, [f32; 2])>,
    /// The piece of cloth each place is on and where on it; empty when nothing asks.
    pub sewn: Vec<(u32, [f32; 2])>,
    /// The piece of wood each is of; empty when nothing asks.
    pub wood: Vec<u32>,
    /// And where in its board, for boards so wide: every grain of the wood asks.
    planed: std::cell::RefCell<Vec<Planed>>,
    /// How near each is to a seam, a hem and an edge.
    seamed: std::cell::OnceCell<Vec<super::sewn::Near>>,
    rims: std::cell::OnceCell<Vec<super::rim::Near>>,
    /// Which pixel.
    pub at: Vec<u32>,
    /// Patterns already worked out here.
    had: std::cell::RefCell<Vec<(Pattern, Vec<f32>)>>,
    /// And how far off each line they are: a seam's puckers, thread and shade all ask.
    lines: std::cell::RefCell<Vec<Option<Vec<[f32; 3]>>>>,
    /// And what the skin has at each: all its coats ask.
    hide: std::cell::RefCell<Vec<Hidden>>,
    /// And the nets of folds in it, by which.
    nets: std::cell::RefCell<Vec<Net>>,
    /// Where on a beast they are, and the locks and scales there.
    pub(super) hides: std::cell::RefCell<Vec<(u8, Vec<[f32; 4]>)>>,
}

impl Batch {
    pub fn clear(&mut self) {
        self.p.clear();
        self.n.clear();
        self.flat.clear();
        self.uv.clear();
        self.part.clear();
        self.of.clear();
        self.lay.clear();
        self.sewn.clear();
        self.wood.clear();
        self.planed.get_mut().clear();
        self.nets.get_mut().clear();
        self.seamed.take();
        self.rims.take();
        self.at.clear();
        self.had.get_mut().clear();
        self.lines.get_mut().clear();
        self.hide.get_mut().clear();
        self.hides.get_mut().clear();
    }
}

impl Scene {
    /// Off a line, along it and its side at each place; false when there is no such line.
    pub(super) fn line(&self, points: &Way, b: &Batch, mut each: impl FnMut(usize, f32, f32, f32)) -> bool {
        let Some(k) = self.lines.iter().position(|l| l.is(points)) else { return false };
        let mut had = b.lines.borrow_mut();
        had.resize_with(self.lines.len(), || None);
        had[k].get_or_insert_with(|| self.lines[k].at(b)).iter().enumerate().for_each(|(i, [off, along, side])| each(i, *off, *along, *side));
        true
    }
}

fn smoothstep(t: f32) -> f32 {
    let t = t.clamp(0., 1.);
    t * t * (3. - 2. * t)
}

/// Where a batch's places are in boards so wide.
type Planed = (f64, std::rc::Rc<Vec<super::planks::At>>);

impl Batch {
    fn planed(&self, w: f64, s: &Scene) -> Option<std::rc::Rc<Vec<super::planks::At>>> {
        if s.tile.is_none() && (self.wood.is_empty() || s.planks.all.is_empty()) { return None }
        if let Some((_, had)) = self.planed.borrow().iter().find(|x| x.0 == w) { return Some(had.clone()) }
        let none = super::planks::At { off: f32::MAX, ..Default::default() };
        let all: Vec<super::planks::At> = (0..self.p.len()).map(|i| match s.tile {
            Some(t) => super::planks::on_sheet(self.p[i], t, w, 0x0b0a),
            None => s.planks.all.get(self.wood[i] as usize).map_or(none, |k| k.at(self.p[i], self.n[i], w)),
        }).collect();
        let all = std::rc::Rc::new(all);
        self.planed.borrow_mut().push((w, all.clone()));
        Some(all)
    }
}

impl Pattern {
    /// The finest thing in it, in metres: finer than two pixels and it cannot be painted.
    pub fn finest(&self) -> f64 {
        match self.kind {
            Kind::Bricks | Kind::Brick | Kind::Heads => self.size,
            Kind::Scratches => self.wide,
            Kind::Strokes => self.size / noise::STREAKS as f64,
            Kind::End | Kind::Joint | Kind::Board => f64::MAX,
            _ => self.size,
        }
    }

    /// Whether it is [`noise::rich`]: every layer the pixels can show, rougher, or warped.
    fn rich(&self) -> bool {
        self.octaves == 0 || self.rough != 0.5 || self.warp > 0.
    }

    /// The same numbers on every processor; sooner on one that works eight at a time.
    fn run(&self, b: &Batch, s: &Scene, out: &mut [f32]) {
        #[cfg(target_arch = "x86_64")]
        if std::arch::is_x86_feature_detected!("avx2") {
            #[target_feature(enable = "avx2")]
            fn wide(p: &Pattern, b: &Batch, s: &Scene, out: &mut [f32]) {
                p.work(b, s, out)
            }
            // SAFETY: the processor was just asked whether it has it.
            return unsafe { wide(self, b, s, out) };
        }
        self.work(b, s, out)
    }

    #[inline(always)]
    /// Strokes along the part's long way, and on an end or a pole, which that way comes out of, along its next one: there the first
    /// would leave dots. Each is a noise in the solid, so nothing is pulled wide and no seam of the layout is seen.
    fn combed(&self, b: &Batch, s: &Scene, rich: noise::Rich, out: &mut [f32]) {
        let (size, long) = (self.size as f32, self.stretch[0] as f32);
        let (mut places, mut whose): (Vec<V3>, Vec<(u32, f32)>) = Default::default();
        for (i, out) in out.iter_mut().enumerate() {
            *out = 0.;
            let f = s.frames.get(b.part[i] as usize).copied().unwrap_or(Frame { at: [0.; 3], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], seed: 0, ends: [0., 1.] });
            let d = sub(b.p[i], f.at);
            let p = f.axes.map(|a| dot(d, a) / size);
            let end = smoothstep((dot(b.n[i], f.axes[0]).abs() - 0.72) / 0.22);
            let all = end.hypot(1. - end);
            let from = |k: i32| noise::unit(noise::hash(f.seed as i32, k, 17, self.seed)) * 61.;
            if end < 0.98 { places.push([p[0] / long + from(1), p[1] + from(2), p[2] + from(3)]); whose.push((i as u32, (1. - end) / all)) }
            if end > 0.02 { places.push([p[1] / long + from(4), p[0] + from(5), p[2] + from(6)]); whose.push((i as u32, end / all)) }
        }
        let mut got = vec![0f32; places.len()];
        noise::rich(|i| places[i], rich, [0; 3], &mut got);
        for ((i, w), x) in whose.iter().zip(&got) { out[*i as usize] += w * x }
        out.iter_mut().for_each(|x| *x = (0.5 + 0.16 * *x).clamp(0., 1.));
    }

    fn work(&self, b: &Batch, s: &Scene, out: &mut [f32]) {
        if self.fine {
            let over = self.octaves.max(1) as f32;
            return out.fill(match self.kind { Kind::Weave => 0.6, Kind::Warp => over / (over + 1.), Kind::Knit | Kind::Cells => 0.55, Kind::Cracks => 0.25, _ => 0.5 });
        }
        let size = self.size as f32;
        let seed = self.seed;
        // A pattern finer than the picture can show is its own middle: anything else would shimmer.
        let shown = |size: f32| smoothstep((size / b.px.max(1e-9) - 2.) / 2.);
        let (st, tile) = (self.stretch.map(|x| x as f32), s.tile);
        // On a tile the size gives way a little, so that a whole number fit.
        let fit = |size: f32, st: f32| match tile {
            Some(t) => { let n = (t / (size * st)).round().max(1.); (n / t, n as i32) }
            None => (1. / (size * st), 0),
        };
        let f = [0, 1, 2].map(|k| fit(size, st[k]));
        let (by, wrap) = (f.map(|f| f.0), [f[0].1, f[1].1, 0]);
        let octaves = (0..self.octaves.max(1)).take_while(|i| size / (1 << i) as f32 > 2. * b.px).count() as u32;
        // Wood is joined of boards, and each has its own; bark goes along the piece it is on.
        let planed = if self.boards > 0. { b.planed(self.boards, s) } else { None };
        // Along the grain of its piece and across it, each piece from another place of the noise.
        let turn = if self.laid == Lie::Piece && tile.is_none() && planed.is_none() { Some(b.turn.unwrap_or([1., 0., 0., 0.])) } else { None };
        let lies = |i: usize| -> Option<V3> { turn.map(|[c, s, x, y]| { let f = b.flat[i]; [f[0] * c + f[1] * s + x, f[1] * c - f[0] * s + y, 0.] }) };
        let place = |i: usize| -> V3 { let p = match &planed { Some(w) if tile.is_none() => w[i].p, _ => lies(i).unwrap_or(b.p[i]) }; std::array::from_fn(|k| p[k] * by[k]) };
        // In the part's own ways, its long one first, and each part from another place of the noise.
        let own = |i: usize| -> (V3, u32) {
            let f = s.frames.get(b.part[i] as usize).copied().unwrap_or(Frame { at: [0.; 3], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], seed: 0, ends: [0., 1.] });
            let d = sub(b.p[i], f.at);
            (f.axes.map(|a| dot(d, a)), f.seed)
        };
        let own = |i: usize| -> (V3, u32) { match &planed { Some(w) => (w[i].p, w[i].seed), None => lies(i).map_or_else(|| own(i), |p| (p, 0)) } };
        let n = b.p.len();
        let rich = noise::Rich { octaves: if self.octaves == 0 { noise::MOST } else { self.octaves }, gain: self.rough as f32, warp: self.warp as f32, seed, px: b.px / size };
        // Half lies over .5, a sixth over .66, one in forty over .82.
        let even = |x: f32| (0.5 + 0.16 * x).clamp(0., 1.);
        // Any other pattern is warped by where it is looked up.
        let bent: Option<Vec<V3>> = (self.warp > 0. && matches!(self.kind, Kind::Cells | Kind::Cracks | Kind::Spots | Kind::Grit | Kind::Crystals | Kind::Facets)).then(|| rich.places(place, n, wrap));
        let at = |i: usize| bent.as_ref().map_or_else(|| place(i), |b| b[i]);
        match self.kind {
            Kind::Fbm if self.laid == Lie::Combed && tile.is_none() && planed.is_none() => self.combed(b, s, rich, out),
            Kind::Smooth | Kind::Fbm if self.rich() => {
                noise::rich(place, if self.kind == Kind::Smooth { noise::Rich { octaves: 1, ..rich } } else { rich }, wrap, out);
                out.iter_mut().for_each(|x| *x = even(*x));
            }
            Kind::Ridge if self.rich() => {
                noise::rich(place, rich, wrap, out);
                out.iter_mut().for_each(|x| *x = (1. - 0.5 * x.abs()).max(0.));
            }
            Kind::Grit => { let (share, px) = (self.share as f32, b.px / size); (0..n).for_each(|i| out[i] = noise::grit(at(i), share, px, seed, wrap)) }
            Kind::Crystals => { let (k, px) = (shown(size), b.px / size); (0..n).for_each(|i| out[i] = 0.5 + (noise::crystals(at(i), px, seed, wrap) - 0.5) * k) }
            Kind::Facets => { let k = shown(size); (0..n).for_each(|i| out[i] = 0.5 + (noise::facets(at(i), seed, wrap) - 0.5) * k) }
            Kind::Smooth | Kind::Fbm | Kind::Ridge | Kind::Fibres if octaves == 0 && !self.rich() => out.fill(0.5),
            Kind::Smooth => (0..n).for_each(|i| out[i] = 0.5 + 0.62 * noise::smooth(place(i), seed, wrap)),
            Kind::Fbm | Kind::Ridge => {
                noise::fbm(place, octaves, seed, wrap, out);
                let ridge = self.kind == Kind::Ridge;
                out.iter_mut().for_each(|x| *x = if ridge { 1. - 2. * x.abs() } else { 0.5 + 0.5 * *x }.clamp(0., 1.));
            }
            Kind::Cells | Kind::Cracks | Kind::Spots => {
                let k = shown(size);
                for (i, out) in out.iter_mut().enumerate() {
                    let v = match self.kind {
                        Kind::Spots => noise::spots(at(i), self.share as f32, seed, wrap),
                        Kind::Cells => noise::cells(at(i), seed, wrap).0,
                        _ => { let (a, b, _) = noise::cells(at(i), seed, wrap); (b - a).min(1.) }
                    };
                    let mean = match self.kind { Kind::Spots => 0.12 * self.share as f32, Kind::Cells => 0.55, _ => 0.25 };
                    *out = mean + (v - mean) * k;
                }
            }
            Kind::Fibres => {
                let long = self.stretch[0].max(1.) as f32;
                let ((along, turns), (across, rows)) = (fit(size, long), fit(size, 1.));
                let mut from = 0;
                // The parts lie in runs, and each has a noise of its own.
                while from < n {
                    let to = match &planed { Some(w) => (from..n).find(|i| w[*i].seed != w[from].seed), None => (from..n).find(|i| b.part[*i] != b.part[from]) }.unwrap_or(n);
                    // On a sheet every board begins at another place of the one noise, which comes round.
                    let shift = if planed.is_some() && tile.is_some() { noise::unit(noise::hash(own(from).1 as i32, 3, 1, 9)) * 31. } else { 0. };
                    let seed = if shift > 0. { seed } else { seed ^ own(from).1 };
                    let at = |i: usize| if shift > 0. { let p = own(from + i).0; [p[0] * along + shift, p[1] * across + shift * 3., 0.] } else if tile.is_some() { [b.p[from + i][0] * along, b.p[from + i][1] * across, 0.] } else { let p = own(from + i).0; [p[0] / (size * long), p[1] / size, p[2] / size] };
                    let wrap = if tile.is_some() { [turns, rows, 0] } else { [0; 3] };
                    if self.rich() { noise::rich(at, noise::Rich { seed, ..rich }, wrap, &mut out[from..to]) } else { noise::fbm(at, octaves, seed, wrap, &mut out[from..to]) }
                    from = to;
                }
                out.iter_mut().for_each(|x| *x = if self.rich() { even(*x) } else { (0.5 + 0.5 * *x).clamp(0., 1.) });
            }
            Kind::Wood => (0..n).for_each(|i| { let (p, own) = own(i); let k = shown(size); out[i] = 0.2 + (noise::wood(p, size, self.share as f32 * 2., seed ^ own) - 0.2) * k }),
            Kind::Rings | Kind::Knots => {
                let (k, wild, knots) = (shown(size), self.share as f32 * 2., self.wide as f32);
                for (i, out) in out.iter_mut().enumerate() {
                    let (dark, knot) = match (tile, &planed) {
                        (Some(t), Some(w)) if w[i].off < f32::MAX => (noise::sheet(w[i].p, size, wild, seed ^ w[i].seed, t), 0.),
                        (Some(t), _) => noise::log(b.p[i], size, wild, knots, seed, t),
                        _ => { let (p, own) = own(i); noise::log(p, size, wild, knots, seed ^ own, 0.) }
                    };
                    *out = if self.kind == Kind::Knots { knot } else { 0.22 + (dark - 0.22) * k };
                }
            }
            Kind::Joint => match &planed {
                Some(w) => { let (r, k) = (0.004f32.max(b.px * 2.5), (0.004 / (b.px * 2.5).max(1e-9)).min(1.)); (0..n).for_each(|i| out[i] = (1. - w[i].off / r).max(0.) * k) }
                None => out.fill(0.),
            },
            Kind::Board => match &planed {
                Some(w) => (0..n).for_each(|i| out[i] = noise::unit(noise::hash(w[i].seed as i32, 3, 7, 0x51))),
                None => Field::Part.run(b, s, out),
            },
            Kind::End if !b.wood.is_empty() && !s.planks.all.is_empty() => (0..n).for_each(|i| out[i] = s.planks.all.get(b.wood[i] as usize).map_or(0., |w| w.end(b.p[i], b.n[i]))),
            Kind::End => (0..n).for_each(|i| out[i] = if tile.is_some() { 0. } else { s.frames.get(b.part[i] as usize).map_or(0., |f| smoothstep((dot(b.n[i], f.axes[0]).abs() - 0.6) / 0.25)) }),
            Kind::Scratches => {
                (0..n).for_each(|i| out[i] = noise::scratches([b.flat[i][0] * by[0], b.flat[i][1] * by[1]], self.wide as f32 * by[0], b.px * by[0], self.share as f32, seed, wrap));
            }
            Kind::Strokes => {
                // Each finer lot fades out as the pixels get too large for it.
                let (mut layers, mut by, mut wide) = ([0f32; 6], 1f32, size / noise::STREAKS);
                for l in layers.iter_mut().take(if self.octaves == 0 { 6 } else { self.octaves as usize }) {
                    *l = by * shown(wide);
                    (by, wide) = (by * self.rough as f32, wide / 2.1);
                }
                let used = layers.iter().take_while(|x| **x > 0.).count();
                let whole = layers.iter().map(|x| x * x).sum::<f32>().sqrt().max(1e-6);
                noise::strokes(|i| (place(i), b.n[i]), &layers[..used], seed, wrap, out);
                out.iter_mut().for_each(|x| *x = even(*x / whole * 3.2 * layers[0]));
            }
            Kind::Leaves | Kind::Leaf => {
                let tone = self.kind == Kind::Leaf;
                (0..n).for_each(|i| { let (h, id) = noise::fallen([b.flat[i][0] * by[0], b.flat[i][1] * by[1]], self.wide as f32, self.share as f32, seed, wrap); out[i] = if tone { id } else { h } });
            }
            Kind::Weave | Kind::Warp => {
                // Of few pixels a thread it beats with them, as lines across the cloth: its fine tile has those threads.
                let (k, over) = (smoothstep((size / b.px.max(1e-9) - 5.) / 4.), self.octaves.max(1) as i32);
                for (o, flat) in out.iter_mut().zip(&b.flat).take(n) {
                    let (h, up) = noise::weave([flat[0] * by[0], flat[1] * by[1]], over);
                    let (v, mean) = if self.kind == Kind::Weave { (h, 0.6) } else { (f32::from(up), over as f32 / (over + 1) as f32) };
                    *o = mean + (v - mean) * k;
                }
            }
            Kind::Knit => { let k = shown(size); (0..n).for_each(|i| out[i] = 0.55 + (noise::knit([b.flat[i][0] * by[0], b.flat[i][1] * by[1]]) - 0.55) * k) }
            Kind::Veins => {
                // On a tile all of it repeats with the cells, so there the slower noises go as fast as they.
                let (slow, slower) = if tile.is_some() { (1., 1.) } else { (0.6, 0.38) };
                // Where it is among the sheets, how far off them it was pushed, and how thick they are there.
                let mut push = vec![0f32; n];
                noise::rich(|i| place(i).map(|x| x * slower), noise::Rich { warp: 0.25, px: rich.px * slower, ..rich }, wrap, &mut push);
                let mut thick = vec![0f32; n];
                noise::rich(|i| place(i).map(|x| x * slow), noise::Rich { octaves: 3, gain: 0.5, warp: 0., seed: seed ^ 0x51, px: rich.px * slow }, wrap, &mut thick);
                let wild = (self.warp as f32).max(0.15);
                (0..n).for_each(|i| out[i] = noise::veins(place(i), push[i] * wild, thick[i], seed, tile.is_some()));
            }
            Kind::Bricks | Kind::Brick | Kind::Heads => {
                // `size` is a row's height; `stretch` x how many of those a brick is long.
                let ((down, rows), (along, _)) = (fit(size, 1.), fit(size, st[0]));
                let cols = if tile.is_some() { fit(size, st[0]).1 } else { 0 };
                for (i, o) in out.iter_mut().enumerate() {
                    let flat = match s.courses.get(b.part[i] as usize).filter(|_| tile.is_none()) { Some(c) => c.at(b.p[i], b.n[i], 1. / along, 1. / down), None => b.flat[i] };
                    let (d, id) = noise::bricks([flat[0] * down, flat[1] * down], down / along, self.shift as f32, seed, [cols, rows, 0]);
                    *o = match self.kind { Kind::Bricks => d / down, Kind::Heads => noise::head([flat[0] * down, flat[1] * down], down / along, self.shift as f32, seed, rows), _ => noise::unit(id) };
                }
            }
        }
    }
}

impl Field {
    /// How much work it is, roughly: noise by its layers, and what is only looked up next to nothing.
    fn dear(&self, s: &Scene) -> u32 {
        match self {
            Field::Num(_) => 0,
            Field::Mark(name) => u32::from(s.marks.iter().any(|(n, _)| n == name)),
            Field::Noise(p) => match p.kind {
                Kind::Smooth => 2,
                Kind::Fbm | Kind::Ridge if p.octaves > 0 => p.octaves + 1,
                Kind::Fbm | Kind::Ridge => 8,
                _ => 12,
            },
            Field::Op { of, .. } => of.iter().map(|f| f.dear(s)).sum(),
            Field::Step { of, .. } | Field::Curve { of, .. } | Field::Wave { of, .. } | Field::Pow { of, .. } => of.dear(s),
            Field::Ornament { .. } | Field::Sewn { .. } | Field::Hide { .. } | Field::Pelt { .. } | Field::Visage(_) | Field::Face { .. } | Field::Hairs { .. } => 12,
            _ => 1,
        }
    }

    /// Its number at every place of a batch.
    pub fn run(&self, b: &Batch, s: &Scene, out: &mut [f32]) {
        let n = b.p.len();
        let v3 = |p: &P3| p.map(|x| x as f32);
        match self {
            Field::Num(x) => out.fill(*x as f32),
            Field::Noise(p) => {
                // Coats of one stuff share their patterns: worked out once for these places.
                let had = b.had.borrow().iter().find(|(q, _)| q == p).map(|(_, v)| out.copy_from_slice(v)).is_some();
                if !had {
                    // And kept from the last painting of this layout.
                    let kept = s.worked.iter().find(|(q, _)| q == p).map(|(_, w)| w);
                    if !kept.is_some_and(|w| w.get(b, out)) {
                        p.run(b, s, out);
                        if let Some(w) = kept {
                            w.put(b, out);
                        }
                    }
                    b.had.borrow_mut().push((p.clone(), out.to_vec()));
                }
            }
            Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_) | Field::Proud(_) | Field::Beside { .. } => match s.probes.iter().find(|(f, _)| f == self) {
                Some((_, p)) => (0..n).for_each(|i| out[i] = p.at(b.uv[i][0], b.uv[i][1])),
                None => out.fill(if matches!(self, Field::Ao(_)) { 1. } else { 0. }),
            },
            Field::Scan { of, is, scale } => match super::scan::Laid::new(of, *scale, s.tile, b.px) {
                Some(l) => (0..n).for_each(|i| out[i] = l.read(*is, b.p[i], b.n[i])),
                None => out.fill(0.),
            },
            Field::Rim(r) | Field::Crease(r) => match &s.rims {
                Some(all) => super::rim::run(*r, matches!(self, Field::Crease(_)), b.rims.get_or_init(|| all.of(&b.p, &b.n)), out),
                None => out.fill(0.),
            },
            Field::Raised { wide, by } | Field::Sunk { wide, by } => {
                let up = if matches!(self, Field::Raised { .. }) { 1. } else { -1. };
                match s.relief.iter().find(|(w, _)| w == wide) {
                    Some((_, r)) => (0..n).for_each(|i| out[i] = (up * r.at(b.at[i] as usize) / *by as f32).clamp(0., 1.)),
                    None => out.fill(0.),
                }
            }
            Field::Axis(k) => (0..n).for_each(|i| out[i] = b.p[i][*k as usize]),
            Field::Flat(k) => (0..n).for_each(|i| out[i] = b.flat[i][*k as usize]),
            Field::Facing(d) => { let d = unit(v3(d)); (0..n).for_each(|i| out[i] = dot(b.n[i], d)) }
            Field::Toward(p, q) => {
                let (p, e) = (v3(p), sub(v3(q), v3(p)));
                let l = dot(e, e).max(1e-12);
                (0..n).for_each(|i| out[i] = (dot(sub(b.p[i], p), e) / l).clamp(0., 1.));
            }
            Field::Ball { at, r } => {
                let (at, r) = (v3(at), v3(r));
                (0..n).for_each(|i| out[i] = len(std::array::from_fn(|k| (b.p[i][k] - at[k]) / r[k])));
            }
            Field::Visage(v) => v.run(b, s, out),
            Field::Face { of, is } => (0..n).for_each(|i| out[i] = is.at(of, b.p[i])),
            Field::Hairs { of, much, long, seed } => (0..n).for_each(|i| out[i] = super::skin::stubble(of, *much as f32, *long as f32, *seed, b.p[i], b.n[i], b.px)),
            Field::Hide { of, is } => {
                use crate::hide::marks::{Is, SAYS};
                let Some(m) = of else { out.fill(0.); return };
                if let Some(k) = is.here() {
                    let get = |v: u32| m.skin.get(v as usize).map_or(0., |x| x.is[k]);
                    let much = |i: usize| { let (v, w) = &b.of[i]; (0..3).map(|j| get(v[j]) * w[j]).sum::<f32>() };
                    let Some([apart, long, wide]) = is.net() else { out.iter_mut().enumerate().for_each(|(i, o)| *o = much(i)); return };
                    // Several coats ask for each.
                    if let Some((_, had)) = b.nets.borrow().iter().find(|x| x.0 == (std::sync::Arc::as_ptr(m), k)) { return out.copy_from_slice(had) }
                    let apart = apart * m.s;
                    let shown = smoothstep((apart / b.px.max(1e-9) - 2.) / 2.);
                    if shown <= 0. || b.of.is_empty() || m.skin.is_empty() { out.fill(0.); return }
                    // A line is no thinner than the pixels can hold.
                    let wide = wide.max(1.5 * b.px / apart).min(0.6);
                    let on: Vec<f32> = (0..n).map(much).collect();
                    let way = |i: usize| {
                        let (v, w) = &b.of[i];
                        let first = m.skin.get(v[0] as usize).map_or([0.; 3], |h| h.way);
                        let sum = (0..3).fold([0f32; 3], |s, j| { let d = m.skin.get(v[j] as usize).map_or([0.; 3], |h| h.way); add(s, mul(d, if dot(d, first) < 0. { -w[j] } else { w[j] })) });
                        crate::hide::marks::flat(sum, b.n[i])
                    };
                    noise::furrows(|i| on[i] > 0.004, |i| (mul(b.p[i], 1. / apart), b.n[i], way(i)), [long, wide], 0x51e + k as u32, out);
                    out.iter_mut().zip(on).for_each(|(o, k)| *o *= k * shown);
                    b.nets.borrow_mut().push(((std::sync::Arc::as_ptr(m), k), out.to_vec()));
                    return;
                }
                if *is == Is::Sunk {
                    // As deep as they are large.
                    let mut one = vec![0f32; n];
                    out.fill(0.);
                    for (net, deep) in [(Is::Folded, 0.085), (Is::Netted, 0.050)] {
                        Field::Hide { of: of.clone(), is: net }.run(b, s, &mut one);
                        let deep = deep * net.net().map_or(0., |x| x[0]) * m.s;
                        out.iter_mut().zip(&one).for_each(|(o, x)| *o += x * deep);
                    }
                    return;
                }
                if !m.charts.is_empty() || *is == Is::Drawn {
                    let far = |v: &[u32; 3], w: &[f32; 3]| m.charts.iter().map(|c| (c, c.within(v, w))).max_by(|a, b| a.1.total_cmp(&b.1));
                    out.iter_mut().zip(&b.of).for_each(|(o, (v, w))| *o = match (far(v, w), is) { (Some((_, d)), Is::Drawn) => d, (Some((c, d)), Is::Ink) => c.cover(d, b.px), (None, Is::Drawn) => -1., _ => 0. });
                    return;
                }
                let mut had = b.hide.borrow_mut();
                let at = std::sync::Arc::as_ptr(m);
                let i = had.iter().position(|h| h.0 == at).unwrap_or_else(|| {
                    let mut v = vec![[0f32; SAYS]; n];
                    m.run(&b.p, &b.n, b.px, &mut v);
                    had.push((at, v));
                    had.len() - 1
                });
                out.iter_mut().zip(&had[i].1).for_each(|(o, v)| *o = v[*is as usize]);
            }
            Field::Pelt { of, is } => is.run(of, b, s, out),
            Field::Under { of } => (0..n).for_each(|i| out[i] = of.at(b.p[i])),
            Field::Near { points, r } => {
                let by = 1. / (*r * *r) as f32;
                // Of a batch near no point at all nothing is asked.
                let mid = mul(b.p.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / n.max(1) as f32);
                let round = b.p.iter().map(|p| len(sub(*p, mid))).fold(0., f32::max) + *r as f32;
                let some: Vec<V3> = points.iter().map(v3).filter(|p| len(sub(*p, mid)) < round).collect();
                (0..n).for_each(|i| out[i] = some.iter().map(|p| { let d = sub(b.p[i], *p); (1. - dot(d, d) * by).max(0.) }).fold(0., f32::max).powi(2));
            }
            Field::Room(p, q) => {
                let (p, q) = (v3(p), v3(q));
                (0..n).for_each(|i| {
                    let d: V3 = std::array::from_fn(|k| (b.p[i][k] - (p[k] + q[k]) / 2.).abs() - (q[k] - p[k]).abs() / 2.);
                    out[i] = len(d.map(|x| x.max(0.))) + d[0].max(d[1]).max(d[2]).min(0.);
                });
            }
            Field::Line { points, is } => {
                if !s.line(points, b, |i, off, along, side| out[i] = match is { LineIs::Off => off, LineIs::Side => off * side, LineIs::Along => along }) {
                    out.fill(1.);
                }
            }
            Field::Stitch { points, long, gap, wide, off } => {
                let (long, gap, off) = (*long as f32, *gap as f32, *off as f32);
                let thick = (*wide as f32 / 2.).max(b.px * 0.8);
                let on = s.line(points, b, |i, d, along, side| {
                    let y = d * side - off;
                    if y.abs() >= thick {
                        out[i] = 0.;
                        return;
                    }
                    // A bar with round ends.
                    let u = along.rem_euclid(long + gap) - long / 2.;
                    let x = (u.abs() - (long / 2. - thick)).max(0.);
                    out[i] = (1. - (x * x + y * y) / (thick * thick)).max(0.).sqrt();
                });
                if !on {
                    out.fill(0.);
                }
            }
            Field::Stamp { size, loops, ring, soft, deep, .. } => match s.stamps.iter().find(|(f, ..)| f == self) {
                None => out.fill(0.),
                Some((_, at, [x, y, z])) => {
                    let (w, h) = (size[0] as f32 / 2., size[1] as f32 / 2.);
                    let soft = (*soft as f32).max(b.px);
                    for (i, o) in out.iter_mut().enumerate().take(n) {
                        let d = sub(b.p[i], *at);
                        let q = [dot(d, *x) / w, dot(d, *y) / h];
                        *o = if dot(d, *z).abs() > *deep as f32 || dot(b.n[i], *z) < 0.1 || q[0].abs() > 1.3 || q[1].abs() > 1.3 {
                            0.
                        } else {
                            let out_by = if loops.is_empty() { (q[0].hypot(q[1]) - 1.) * w.min(h) } else { outside([q[0] * w, q[1] * h], loops, [w, h]) };
                            let out_by = if *ring > 0. { (out_by + *ring as f32 / 2.).abs() - *ring as f32 / 2. } else { out_by };
                            smoothstep(0.5 - out_by / soft)
                        };
                    }
                }
            },
            Field::Ornament { of, is } => super::orn::run(of, *is, b, s, out),
            Field::Sewn { kind, is } => match &s.seams {
                Some(all) if !b.sewn.is_empty() => super::sewn::run(*kind, *is, b, b.seamed.get_or_init(|| all.of(b)), out),
                _ => super::sewn::none(*is, out),
            },
            Field::Tall => (0..n).for_each(|i| out[i] = s.frames.get(b.part[i] as usize).map_or(0.5, |f| ((b.p[i][2] - f.ends[0]) / (f.ends[1] - f.ends[0]).max(1e-6)).clamp(0., 1.))),
            Field::Part => (0..n).for_each(|i| out[i] = noise::unit(noise::hash(b.part[i] as i32, 3, 7, s.frames.get(b.part[i] as usize).map_or(0, |f| f.seed)))),
            Field::Mark(name) => {
                out.fill(0.);
                if let Some((_, v)) = s.marks.iter().find(|(n, _)| n == name) {
                    out.iter_mut().zip(&b.of).for_each(|(o, (c, k))| *o = (0..3).map(|i| v[c[i] as usize] * k[i]).sum::<f32>().clamp(0., 1.));
                }
            }
            Field::Op { how, of } => {
                // Of two multiplied the cheaper goes first: where it is nothing the other is not worked out, and the product is the same.
                let swap = *how == How::Mul && of.len() == 2 && of[1].dear(s) * 2 < of[0].dear(s);
                if of.is_empty() { return out.fill(0.) }
                let at = |i: usize| &of[if swap { 1 - i } else { i }];
                at(0).run(b, s, out);
                let mut two = vec![0.; n];
                for f in (1..of.len()).map(at) {
                    // Nothing times anything is nothing: a mark the shape does not have costs no noise.
                    if *how == How::Mul && out.iter().all(|x| *x == 0.) {
                        break;
                    }
                    // A number needs no row of its own.
                    if let Field::Num(x) = f {
                        two.fill(*x as f32);
                    } else {
                        f.run(b, s, &mut two);
                    }
                    let each = out.iter_mut().zip(&two);
                    match how {
                        How::Add => each.for_each(|(a, b)| *a += b),
                        How::Sub => each.for_each(|(a, b)| *a -= b),
                        How::Mul => each.for_each(|(a, b)| *a *= b),
                        How::Min => each.for_each(|(a, b)| *a = a.min(*b)),
                        How::Max => each.for_each(|(a, b)| *a = a.max(*b)),
                    }
                }
            }
            Field::Step { of, a, b: to } => {
                of.run(b, s, out);
                let (a, by) = (*a as f32, 1. / ((to - a) as f32));
                out.iter_mut().for_each(|x| *x = smoothstep((*x - a) * by));
            }
            Field::Curve { of, points } => {
                of.run(b, s, out);
                let p: Vec<[f32; 2]> = points.iter().map(|p| p.map(|x| x as f32)).collect();
                out.iter_mut().for_each(|x| {
                    let k = p.iter().position(|q| q[0] >= *x);
                    *x = match k {
                        Some(0) => p[0][1],
                        None => p[p.len() - 1][1],
                        Some(k) => { let (a, b) = (p[k - 1], p[k]); a[1] + (b[1] - a[1]) * (*x - a[0]) / (b[0] - a[0]).max(1e-9) }
                    };
                });
            }
            Field::Wave { of, period } => {
                of.run(b, s, out);
                let by = std::f32::consts::TAU / *period as f32;
                out.iter_mut().for_each(|x| *x = 0.5 + 0.5 * (*x * by).sin());
            }
            Field::Pow { of, by } => {
                of.run(b, s, out);
                let by = *by as f32;
                out.iter_mut().for_each(|x| *x = x.max(0.).powf(by));
            }
        }
    }
}

/// How far outside flat loops a place is, under 0 inside; a loop in a loop is a hole.
fn outside(p: [f32; 2], loops: &[Vec<[f64; 2]>], by: [f32; 2]) -> f32 {
    let (mut d, mut within) = (f32::MAX, false);
    for l in loops {
        for i in 0..l.len() {
            let (a, b) = (l[i], l[(i + 1) % l.len()]);
            let (a, b) = ([a[0] as f32 * by[0], a[1] as f32 * by[1]], [b[0] as f32 * by[0], b[1] as f32 * by[1]]);
            let (e, w) = ([b[0] - a[0], b[1] - a[1]], [p[0] - a[0], p[1] - a[1]]);
            let t = ((w[0] * e[0] + w[1] * e[1]) / (e[0] * e[0] + e[1] * e[1]).max(1e-12)).clamp(0., 1.);
            d = d.min((w[0] - e[0] * t).hypot(w[1] - e[1] * t));
            if (a[1] > p[1]) != (b[1] > p[1]) && p[0] < (b[0] - a[0]) * (p[1] - a[1]) / (b[1] - a[1]) + a[0] {
                within = !within;
            }
        }
    }
    if within { -d } else { d }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_processor_gets_the_same_bytes() {
        let place = |i: usize| [i as f32 * 0.0137, (i * i % 97) as f32 * 0.011, i as f32 * -0.003];
        let n = 61;
        let b = Batch { px: 0.001, p: (0..n).map(place).collect(), n: vec![[0., 0., 1.]; n], flat: (0..n).map(|i| [place(i)[0], place(i)[1]]).collect(), part: vec![0; n], at: (0..n as u32).collect(), ..Default::default() };
        for tile in [None, Some(1.)] {
            let s = Scene { tile, frames: vec![Frame { at: [0.; 3], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], seed: 5, ends: [0., 1.] }], ..Default::default() };
            for kind in [Kind::Smooth, Kind::Fbm, Kind::Ridge, Kind::Cells, Kind::Cracks, Kind::Spots, Kind::Grit, Kind::Crystals, Kind::Facets, Kind::Fibres, Kind::Wood, Kind::Rings, Kind::Knots, Kind::Joint, Kind::Board, Kind::Scratches, Kind::Strokes] {
                for (octaves, rough, warp) in [(5, 0.5, 0.), (0, 0.7, 0.5)] {
                    let p = Pattern { octaves, rough, warp, wide: 0.4, boards: 0.15, ..Pattern::new(kind, 0.05) };
                    let (mut plain, mut wide) = (vec![0.; n], vec![0.; n]);
                    p.work(&b, &s, &mut plain);
                    p.run(&b, &s, &mut wide);
                    assert!(plain.iter().zip(&wide).all(|(a, b)| a.to_bits() == b.to_bits()), "{kind:?} {tile:?}");
                    assert!(plain.iter().all(|x| (-0.01..=1.01).contains(x)), "{kind:?}: {plain:?}");
                }
            }
        }
    }

    #[test]
    fn a_product_is_the_same_whichever_is_worked_out_first() {
        let n = 61;
        let b = Batch { px: 0.001, p: (0..n).map(|i| [i as f32 * 0.0137, i as f32 * 0.011, 0.]).collect(), n: vec![[0., 0., 1.]; n], part: vec![0; n], at: (0..n as u32).collect(), ..Default::default() };
        let s = Scene { frames: vec![Frame { at: [0.; 3], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], seed: 5, ends: [0., 1.] }], ..Default::default() };
        let (dear, cheap) = (Field::Noise(Pattern { octaves: 0, ..Pattern::new(Kind::Fbm, 0.05) }), Field::Axis(0).step(0.3, 0.5));
        assert!(cheap.dear(&s) < dear.dear(&s));
        let of = |f: Field| { b.had.borrow_mut().clear(); let mut out = vec![0.; n]; f.run(&b, &s, &mut out); (out, b.had.borrow().len()) };
        let ((one, _), (two, _)) = (of(dear.clone() * cheap.clone()), of(cheap * dear.clone()));
        let (d, _) = of(dear.clone());
        assert!(one == two && (0..n).all(|i| one[i] == d[i] * smoothstep((b.p[i][0] - 0.3) / (0.5f64 - 0.3) as f32)), "{one:?}");
        // And where the cheap one is nothing the dear one is not worked out.
        assert_eq!(of(dear * Field::mark("broken")).1, 0);
    }

    /// Chips and pile are as wide on a ball as on a slab: on a ball a pattern through the model's own ways runs out in streaks.
    #[test]
    fn strokes_are_as_wide_round_a_ball() {
        let f = Field::Noise(Pattern { octaves: 1, rough: 0.5, stretch: [6., 1., 1.], laid: Lie::Combed, ..Pattern::new(Kind::Fbm, 0.01) });
        let s = Scene { frames: vec![Frame { at: [0.; 3], axes: [[0., 0., 1.], [1., 0., 0.], [0., 1., 0.]], seed: 3, ends: [0., 1.] }], ..Default::default() };
        // How much it changes over a step of 2 mm, along the grain and across it, at every height of a ball of 0.1 m.
        let change = |tilt: f32| -> [f32; 2] {
            let (mut p, mut n): (Vec<V3>, Vec<V3>) = Default::default();
            let at = |up: f32, round: f32| -> V3 { let ((s, c), (t, d)) = (up.sin_cos(), round.sin_cos()); [c * d, c * t, s] };
            for i in 0..300 { let r = i as f32 * 0.021; for q in [at(tilt, r), at(tilt + 0.02, r), at(tilt, r + 0.02 / tilt.cos())] { p.push(q.map(|x| x * 0.1)); n.push(q) } }
            let k = p.len();
            let b = Batch { px: 1e-4, part: vec![0; k], uv: vec![[0.; 2]; k], flat: vec![[0.; 2]; k], p, n, ..Default::default() };
            let mut out = vec![0f32; k];
            f.run(&b, &s, &mut out);
            [1, 2].map(|a| (out.chunks(3).map(|c| (c[a] - c[0]).powi(2)).sum::<f32>() / 300.).sqrt())
        };
        let (low, high, top) = (change(0.1), change(0.7), change(1.35));
        // On a side that leans by a the way up it also goes sin a through the strands: at 0.7 that is 0.64 of a step across at the least, and
        // so a stroke is at best half as long again as it is wide there. What must hold is that it is still one, and as wide.
        for (what, [along, across], by) in [("its middle", low, 1.8), ("its shoulder", high, 1.15)] {
            assert!(across > along * by, "at {what} it changes by {along} along the grain and {across} across it");
        }
        assert!((0.6..1.7).contains(&(high[1] / low[1])), "{low:?} at its middle, {high:?} on its shoulder");
        assert!(top[0].max(top[1]) < low[1] * 1.3 && top[0].max(top[1]) > low[1] * 0.4, "{low:?} at its middle, {top:?} on its top");
    }
}
