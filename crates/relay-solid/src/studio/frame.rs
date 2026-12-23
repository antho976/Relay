//! A view of a model, pictured.

use super::fill::{self, Flat, Shade, HIGH, PART, WIDE};
use super::light::{self, smooth, spread};
use super::marks;
use super::model::{light, on, Model, Spot, Stand};
use super::scene::{strip, Bench, Scene};
use crate::{add, cross, dot, mul, share, sub, unit, V3};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::OnceLock;

/// How often a view is drawn over itself before more of it shows nothing new.
pub const ENOUGH: u32 = 24;
/// Half of what the shorter side of a picture sees, as a tangent: a lens of 28 degrees.
const LENS: f32 = 0.249_328;
/// Places a side of what the key light sees, and of what each part of the sky does.
const KEY_SIDE: usize = 1024;
const KEY_QUICK: usize = 768;
const SKY_SIDE: usize = 384;
/// Parts of the sky each drawing looks from, and how many times that is done before one is quick.
const SKY: usize = 8;
const SKY_ROUNDS: usize = 8;
/// Places a side of what is known of the floor before a quick drawing: of the sky it sees, and
/// of all the light on it.
const FLOOR: usize = 96;
pub(super) const LIT: usize = 176;
/// How far the lit floor reaches, in the model's reaches.
pub(super) const POOL: f32 = 2.5;
/// How far off a picture a corner is still kept as it is, in pixels.
const GUARD: f32 = 8000.;
/// Triangles sorted into tiles as one piece of work.
const CHUNKS: usize = 24;
/// A tile's triangle that is one of a cut one's pieces.
pub(super) const CUT: u32 = 1 << 31;
/// Pixels to a place of the light that spills from what glows.
pub(super) const SPILL: usize = 8;

/// Where a model is looked at from.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Eye {
    /// Degrees round it: 0 is its front, 90 its left side as it faces you.
    pub turn: f32,
    /// Degrees up.
    pub tilt: f32,
    /// Metres from what it looks at.
    pub far: f32,
    pub at: V3,
    /// Without depth, as a drawing is.
    pub flat: bool,
}

impl Eye {
    /// One that has the whole of a room in view, in a picture of this shape.
    pub fn fit(low: V3, high: V3, turn: f32, tilt: f32, flat: bool, wide: f32, high_px: f32) -> Eye {
        let at = mul(add(low, high), 0.5);
        let half = mul(sub(high, low), 0.5);
        let mut eye = Eye { turn, tilt, far: 1., at, flat };
        let (across, over, toward) = eye.ways();
        let least = wide.min(high_px).max(1.);
        // What it may fill of each way, as the lens sees it: a little air all round.
        let (sees_x, sees_y) = (LENS * wide / least * 0.86, LENS * high_px / least * 0.86);
        let mut far = 1e-3f32;
        for i in 0..8 {
            let p = [if i & 1 == 0 { half[0] } else { -half[0] }, if i & 2 == 0 { half[1] } else { -half[1] }, if i & 4 == 0 { half[2] } else { -half[2] }];
            let near = if flat { 0. } else { dot(p, toward) };
            far = far.max(near + dot(p, across).abs() / sees_x).max(near + dot(p, over).abs() / sees_y);
        }
        eye.far = if far.is_finite() { far } else { 1. };
        eye
    }

    /// Across the picture, up it, and from what is looked at to the eye.
    pub fn ways(&self) -> (V3, V3, V3) {
        let ((st, ct), (sl, cl)) = (self.turn.to_radians().sin_cos(), self.tilt.to_radians().sin_cos());
        ([ct, 0., -st], [-st * sl, cl, -ct * sl], [st * cl, sl, ct * cl])
    }

    /// Metres to a pixel at what is looked at.
    pub fn metres(&self, wide: f32, high: f32) -> f32 {
        self.far * LENS * 2. / wide.min(high).max(1.)
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Mode {
    /// As a game lights it.
    #[default]
    Lit,
    /// One grey material: its form and nothing else.
    Clay,
    /// Clay with the edges of its triangles.
    Wire,
    /// Which way each place faces, as a normal map's colours.
    Normals,
    /// A checker laid over it as its pictures are.
    Checker,
    /// Each part its own colour.
    Parts,
    /// Its colours with no light on them.
    Colour,
    /// How rough: black is a mirror.
    Rough,
    /// What is metal, white.
    Metal,
    /// Clay, and its bones over it.
    Bones,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Backdrop {
    #[default]
    Dark,
    Grey,
    Light,
}

impl Backdrop {
    /// As light: at the edges of the picture, in its middle, and a floor with all the light on it.
    fn tones(self) -> (V3, V3, V3) {
        match self {
            Backdrop::Dark => ([0.0048, 0.0048, 0.0048], [0.0165, 0.017, 0.018], [0.052, 0.052, 0.054]),
            Backdrop::Grey => ([0.085, 0.087, 0.09], [0.16, 0.163, 0.168], [0.25, 0.253, 0.258]),
            Backdrop::Light => ([0.52, 0.525, 0.53], [0.74, 0.745, 0.75], [0.84, 0.842, 0.845]),
        }
    }
}

/// What is drawn of a model, and how.
#[derive(Debug, Clone, PartialEq)]
pub struct View {
    pub eye: Eye,
    pub mode: Mode,
    /// Degrees the studio's lamps are turned round the model. A window that turns them with the
    /// eye shows it well lit from every side.
    pub light: f32,
    /// A clip and seconds into it.
    pub pose: Option<(usize, f32)>,
    /// Parts that are not drawn, by their number; those past its end are.
    pub hidden: Vec<bool>,
    /// A part shown as picked, in `accent`.
    pub picked: Option<u16>,
    pub accent: [u8; 3],
    pub floor: bool,
    pub grid: bool,
    /// A person beside it, for its size.
    pub person: bool,
    pub backdrop: Backdrop,
    /// Places followed on the picture.
    pub pins: Vec<Spot>,
    /// How much of the width is drawn, from 0 to 1: the side of a comparison that is in view.
    pub across: [f32; 2],
}

impl View {
    pub fn new(eye: Eye) -> View {
        View { eye, mode: Mode::Lit, light: 0., pose: None, hidden: Vec::new(), picked: None, accent: [255, 255, 255], floor: true, grid: false, person: false, backdrop: Backdrop::Dark, pins: Vec::new(), across: [0., 1.] }
    }
}

/// Where a followed place is on a picture, and whether nothing is in front of it.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Pin {
    pub x: f32,
    pub y: f32,
    pub seen: bool,
}

/// A picture, four bytes a pixel, blue first, as the v5 window's toolkit holds one.
pub struct Seen {
    pub width: u32,
    pub height: u32,
    pub pixels: Vec<u8>,
    /// One for each of the view's; `None` for one behind the eye.
    pub pins: Vec<Option<Pin>>,
}

/// What is under a point of a picture.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Hit {
    pub part: usize,
    pub spot: Spot,
    /// Where that is on the model as its file stands: metres, y up.
    pub at: V3,
}

/// The eye worked out for a picture of one size.
pub(super) struct Aim {
    pub across: V3,
    pub over: V3,
    pub toward: V3,
    pub eye: V3,
    pub middle: [f32; 2],
    /// Pixels to a metre one metre off; without depth, to a metre anywhere.
    pub focal: f32,
    pub flat: bool,
    pub near: f32,
}

impl Aim {
    fn new(eye: &Eye, wide: usize, high: usize, by: [f32; 2]) -> Aim {
        let (across, over, toward) = eye.ways();
        let focal = wide.min(high) as f32 / (2. * LENS);
        Aim {
            across, over, toward,
            eye: add(eye.at, mul(toward, eye.far)),
            middle: [wide as f32 / 2. + by[0], high as f32 / 2. + by[1]],
            focal: if eye.flat { focal / eye.far } else { focal },
            flat: eye.flat,
            near: (eye.far * 0.01).max(1e-4),
        }
    }

    /// Across, up and away from the eye.
    #[inline(always)]
    fn seen(&self, p: V3) -> V3 {
        let off = sub(p, self.eye);
        [dot(off, self.across), dot(off, self.over), -dot(off, self.toward)]
    }

    /// Where that is on the picture, and how near: more is nearer.
    #[inline(always)]
    fn place(&self, v: V3) -> V3 {
        if self.flat {
            return [self.middle[0] + v[0] * self.focal, self.middle[1] - v[1] * self.focal, -v[2]];
        }
        let by = 1. / v[2];
        [self.middle[0] + v[0] * self.focal * by, self.middle[1] - v[1] * self.focal * by, by]
    }

    /// The line of sight through a place of the picture: from where, and which way.
    #[inline(always)]
    pub fn ray(&self, x: f32, y: f32) -> (V3, V3) {
        let (x, y) = ((x - self.middle[0]) / self.focal, (self.middle[1] - y) / self.focal);
        if self.flat {
            return (add(self.eye, add(mul(self.across, x), mul(self.over, y))), mul(self.toward, -1.));
        }
        (self.eye, unit(sub(add(mul(self.across, x), mul(self.over, y)), self.toward)))
    }

    /// How wide a pixel is, this far along a line of sight.
    #[inline(always)]
    pub fn apart(&self, far: f32) -> f32 {
        if self.flat { 1. / self.focal } else { far / self.focal }
    }
}

/// A corner on the picture, in parts of a pixel; what it is past, a bit each.
#[derive(Clone, Copy, Default)]
pub(super) struct Corner {
    pub x: i32,
    pub y: i32,
    pub deep: f32,
    pub past: u32,
}

const BEHIND: u32 = 16;
const FAR_OFF: u32 = 32;

/// The triangles of each tile, of one run of them; and those that had to be cut.
#[derive(Default)]
pub(super) struct Bins {
    pub tiles: Vec<Vec<u32>>,
    pub cut: Vec<Flat>,
}

/// What the key light's shade is of.
#[derive(PartialEq)]
struct Keyed {
    model: u64,
    pose: Option<(usize, u32)>,
    key: [u32; 3],
    hidden: Vec<bool>,
    person: bool,
}

/// Everything held between two pictures. Drop it, and the model, when nobody looks.
#[derive(Default)]
pub struct Studio {
    stand: Stand,
    stood: Option<(u64, Option<(usize, u32)>)>,
    /// The room it takes as it stands.
    low: V3,
    high: V3,
    corners: Vec<Corner>,
    bins: Vec<Bins>,
    key: Shade,
    keyed: Option<Keyed>,
    sky: Vec<Shade>,
    /// How much of the sky each corner sees, and each place of the floor, of what is not hidden.
    open: Vec<f32>,
    floor: Vec<f32>,
    /// The light on the floor round it, as the key light stands.
    lit: Vec<f32>,
    opened: Option<(u64, Vec<bool>)>,
    sum: Vec<[f32; 4]>,
    spill: Vec<V3>,
    passes: u32,
    of: Option<(u64, View, u32, u32)>,
    pins: Vec<Option<Pin>>,
}

impl Studio {
    pub fn new() -> Studio {
        Studio::default()
    }

    /// One picture, made fast.
    pub fn quick(&mut self, model: &Model, view: &View, wide: u32, high: u32) -> Seen {
        let (wide, high) = (wide.max(1), high.max(1));
        self.of = None;
        self.passes = 0;
        self.pass(model, view, wide as usize, high as usize, None);
        self.told(model, view, wide as usize, high as usize, 1)
    }

    /// Draws a view once more over itself, from the start when it is another than before. Says
    /// how often that was done: at [`ENOUGH`] it does nothing more.
    pub fn refine(&mut self, model: &Model, view: &View, wide: u32, high: u32) -> u32 {
        let (wide, high) = (wide.max(1), high.max(1));
        if !self.of.as_ref().is_some_and(|(id, of, w, h)| (*id, of, *w, *h) == (model.id, view, wide, high)) {
            self.passes = 0;
            self.of = Some((model.id, view.clone(), wide, high));
        }
        if self.passes < ENOUGH {
            self.pass(model, view, wide as usize, high as usize, Some(self.passes as usize));
            self.passes += 1;
        }
        self.passes
    }

    /// What was refined so far.
    pub fn picture(&self, model: &Model) -> Option<Seen> {
        let (id, view, wide, high) = self.of.as_ref().filter(|_| self.passes > 0)?;
        (*id == model.id).then(|| self.told(model, view, *wide as usize, *high as usize, self.passes))
    }

    /// Makes ready what the first quick picture needs, so that it is as fast as the next: worth
    /// calling once a view is drawn and nobody waits.
    pub fn ready(&mut self, model: &Model, view: &View) {
        if self.opened.as_ref().is_none_or(|(id, hidden)| (*id, hidden) != (model.id, &view.hidden)) {
            self.stand(model, view);
            self.opens(model, view);
        }
    }

    /// What it holds in memory between two pictures.
    pub fn bytes(&self) -> usize {
        self.sum.capacity() * 16 + self.spill.capacity() * 12 + self.corners.capacity() * 16 + self.stand.at.capacity() * 36 + self.key.deep.capacity() * 4
            + self.sky.iter().map(|sky| sky.deep.capacity() * 4).sum::<usize>() + self.bins.iter().flat_map(|bins| &bins.tiles).map(|tile| tile.capacity() * 4 + 24).sum::<usize>()
    }

    /// What is under a point of a picture of a view.
    pub fn pick(&mut self, model: &Model, view: &View, wide: u32, high: u32, x: f32, y: f32) -> Option<Hit> {
        self.stand(model, view);
        let aim = Aim::new(&view.eye, wide.max(1) as usize, high.max(1) as usize, [0.; 2]);
        let (from, way) = aim.ray(x, y);
        let mut best: Option<(f32, u32, V3)> = None;
        for (i, face) in model.faces[..model.person].iter().enumerate() {
            if hides(view, model.part[i]) {
                continue;
            }
            let [a, b, c] = face.map(|i| self.stand.at[i as usize]);
            let (ab, ac) = (sub(b, a), sub(c, a));
            let across = cross(way, ac);
            let det = dot(ab, across);
            // One that is seen only from its front is not in the way from behind.
            if det.abs() < 1e-14 || (det < 0. && !model.looks[usize::from(model.look[i])].open) {
                continue;
            }
            let off = sub(from, a);
            let u = dot(off, across) / det;
            let down = cross(off, ab);
            let v = dot(way, down) / det;
            let far = dot(ac, down) / det;
            if u >= 0. && v >= 0. && u + v <= 1. && (aim.flat || far > aim.near) && best.is_none_or(|(least, ..)| far < least) {
                best = Some((far, i as u32, [1. - u - v, u, v]));
            }
        }
        best.map(|(_, face, by)| {
            let spot = Spot { face, by };
            Hit { part: usize::from(model.part[face as usize]), spot, at: model.place(spot) }
        })
    }

    /// The view's eye moved so that all that is drawn fills a picture of this shape, the way it
    /// looks unchanged.
    pub fn fit(&mut self, model: &Model, view: &View, wide: u32, high: u32) -> Eye {
        self.stand(model, view);
        let (low, up) = (self.low, self.high);
        let (wide, high) = (wide.max(1) as f32, high.max(1) as f32);
        let mut eye = Eye::fit(low, up, view.eye.turn, view.eye.tilt, view.eye.flat, wide, high);
        let step = (model.at.len() / 20_000).max(1);
        let shown: Vec<V3> = model.faces[..if view.person { model.faces.len() } else { model.person }].iter().enumerate()
            .filter(|(i, _)| i % step == 0 && !hides(view, model.part[*i])).flat_map(|(_, face)| *face).map(|i| self.stand.at[i as usize]).filter(|p| p.iter().all(|n| n.is_finite())).collect();
        if shown.is_empty() {
            return eye;
        }
        // Corners stand nearer the middle than their box's: a few looks find how near.
        for _ in 0..4 {
            let aim = Aim::new(&eye, wide as usize, high as usize, [0.; 2]);
            let (mut least, mut most) = ([f32::MAX; 2], [f32::MIN; 2]);
            for p in &shown {
                let v = aim.seen(*p);
                if !eye.flat && v[2] <= aim.near {
                    continue;
                }
                let [x, y, _] = aim.place(v);
                (least, most) = ([least[0].min(x), least[1].min(y)], [most[0].max(x), most[1].max(y)]);
            }
            let metre = eye.metres(wide, high);
            let (across, over, _) = eye.ways();
            let off = [(least[0] + most[0] - wide) / 2. * metre, (least[1] + most[1] - high) / 2. * metre];
            let fills = ((most[0] - least[0]) / wide).max((most[1] - least[1]) / high) / 0.84;
            if !(fills.is_finite() && fills > 0. && off.iter().all(|n| n.is_finite())) {
                break;
            }
            eye.at = sub(add(eye.at, mul(across, off[0])), mul(over, off[1]));
            eye.far = (eye.far * fills).max(1e-4);
        }
        eye
    }

    /// The room the model takes at a view's time: what an eye is fitted to.
    pub fn room(&mut self, model: &Model, view: &View) -> (V3, V3) {
        self.stand(model, view);
        (self.low, self.high)
    }

    fn stand(&mut self, model: &Model, view: &View) {
        let pose = view.pose.filter(|(clip, _)| *clip < model.clips().len()).map(|(clip, time)| (clip, time.to_bits()));
        if self.stood == Some((model.id, pose)) {
            return;
        }
        model.stand(pose.map(|(clip, time)| (clip, f32::from_bits(time))), &mut self.stand);
        self.stood = Some((model.id, pose));
        (self.low, self.high) = (model.low, model.high);
        if pose.is_some() {
            let own = model.faces[model.person].iter().min().copied().unwrap_or(0) as usize;
            (self.low, self.high) = self.stand.at[..own].iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(low, high), p| (std::array::from_fn(|k| low[k].min(p[k])), std::array::from_fn(|k| high[k].max(p[k]))));
        }
    }

    /// The ball everything that is drawn is in.
    fn ball(&self, model: &Model, view: &View) -> (V3, f32) {
        let (mut low, mut high) = (self.low, self.high);
        if view.person {
            for i in model.faces[model.person..].iter().flatten() {
                let p = model.at[*i as usize];
                (low, high) = (std::array::from_fn(|k| low[k].min(p[k])), std::array::from_fn(|k| high[k].max(p[k])));
            }
        }
        let half = mul(sub(high, low), 0.5);
        (add(low, half), dot(half, half).sqrt().max(1e-4))
    }

    /// Draws everything once: over what is there when it is one of several (`round`).
    fn pass(&mut self, model: &Model, view: &View, wide: usize, high: usize, round: Option<usize>) {
        self.stand(model, view);
        let studio = light::Studio::get();
        let turned = view.light.to_radians().sin_cos();
        let (middle, reach) = self.ball(model, view);
        // Each round looks from a little beside, and its lamp is another place of the soft box.
        let (mut by, mut key) = ([0.; 2], turn(studio.key, turned));
        if let Some(round) = round {
            let [x, y] = spread(round);
            by = [(x - 0.5) * 0.62, (y - 0.5) * 0.62];
            let ([u, v], (side, over)) = (spread(round * 7 + 3), light::beside(key));
            key = unit(add(key, add(mul(side, (u - 0.5) * 0.17), mul(over, (v - 0.5) * 0.15))));
        }
        self.lamps(model, view, key, middle, reach, round);
        let floor = self.low[1].min(if view.person { model.low[1] } else { f32::MAX });
        if round.is_none() && view.floor {
            self.floored(middle, reach, floor);
        }
        let aim = Aim::new(&view.eye, wide, high, by);

        // Every corner on the picture.
        self.corners.resize(model.at.len(), Corner::default());
        let (at, chunk) = (&self.stand.at, model.at.len().div_ceil(crate::threads()).max(4096));
        share(self.corners.chunks_mut(chunk).zip(at.chunks(chunk)).collect(), || (), |_, (corners, at)| {
            for (corner, p) in corners.iter_mut().zip(at) {
                *corner = placed(&aim, aim.seen(*p), wide as f32, high as f32);
            }
        });

        // Which triangles are in which tile.
        let (across, down) = (wide.div_ceil(WIDE), high.div_ceil(HIGH));
        self.bins.resize_with(CHUNKS, Bins::default);
        let many = if view.person { model.faces.len() } else { model.person };
        let each = many.div_ceil(CHUNKS).max(1);
        let corners = &self.corners;
        share(self.bins.iter_mut().enumerate().collect(), || (), |_, (chunk, bins)| {
            bins.tiles.resize_with(across * down, Vec::new);
            bins.tiles.iter_mut().for_each(Vec::clear);
            bins.cut.clear();
            for i in (chunk * each).min(many)..((chunk + 1) * each).min(many) {
                if hides(view, model.part[i]) {
                    continue;
                }
                let face = model.faces[i];
                let [a, b, c] = face.map(|i| corners[i as usize]);
                if a.past & b.past & c.past != 0 {
                    continue;
                }
                let open = model.looks[usize::from(model.look[i])].open;
                if (a.past | b.past | c.past) & (BEHIND | FAR_OFF) != 0 {
                    for flat in pieces(&aim, face.map(|i| aim.seen(at[i as usize])), i as u32) {
                        bins.put(&flat, open, across, down, None);
                    }
                    continue;
                }
                let flat = Flat { at: [[a.x, a.y], [b.x, b.y], [c.x, c.y]], deep: [a.deep, b.deep, c.deep], face: i as u32 };
                bins.put(&flat, open, across, down, Some(i as u32));
            }
        });

        // The picture, a row of tiles at a time.
        self.sum.resize(wide * high, [0.; 4]);
        let (spill_wide, spills) = (wide.div_ceil(SPILL), model.looks.iter().any(|look| look.glow != [0.; 3]) && view.mode == Mode::Lit);
        self.spill.resize(if spills { spill_wide * high.div_ceil(SPILL) } else { 0 }, [0.; 3]);
        let places: Vec<Option<V3>> = view.pins.iter().map(|spot| {
            let v = aim.seen(on(&self.stand.at, *model.faces.get(spot.face as usize)?, spot.by));
            (aim.flat || v[2] > aim.near).then(|| aim.place(v))
        }).collect();
        let seen: Vec<AtomicBool> = view.pins.iter().map(|spot| AtomicBool::new(!model.part.get(spot.face as usize).is_some_and(|part| hides(view, *part)))).collect();
        let (edge, centre, lit) = view.backdrop.tones();
        let scene = Scene {
            model, view, aim: &aim, studio, turned, key, wide, high, across,
            stand: &self.stand, corners: &self.corners, bins: &self.bins, lamp: &self.key, sky: if round.is_some() { &self.sky } else { &[] }, open: if round.is_some() { &[] } else { &self.open }, ground: &self.lit,
            step: reach / self.key.side as f32 * 2., sky_step: reach / SKY_SIDE as f32 * 2.,
            floor: (view.floor || view.grid) && aim.eye[1] > floor + reach * 1e-3 && aim.toward[1] > -0.02,
            floor_at: floor, middle: [middle[0], middle[2]], reach, lines: super::grid_step(model, view.person), edge, centre, lit,
            first: round.is_none_or(|round| round == 0), turn: round.unwrap_or(0), pins: &places, seen: &seen,
        };
        let mut spill = self.spill.chunks_mut((spill_wide * HIGH / SPILL).max(1));
        share(self.sum.chunks_mut(wide * HIGH).enumerate().map(|(row, sum)| (row, sum, spill.next().unwrap_or_default())).collect(), Bench::new, |bench, (row, sum, spill)| strip(&scene, bench, row, sum, spill));
        self.pins = places.iter().zip(&seen).map(|(place, seen)| place.map(|[x, y, _]| Pin { x: x - by[0], y: y - by[1], seen: seen.load(Ordering::Relaxed) })).collect();
    }

    /// What the lamps see: the key light, and for one of several rounds some of the sky.
    fn lamps(&mut self, model: &Model, view: &View, key: V3, middle: V3, reach: f32, round: Option<usize>) {
        let shown = |i: usize| if i >= model.person { view.person } else { !hides(view, model.part[i]) };
        // What is seen through throws no shadow.
        let casts = |i: usize| shown(i) && !model.looks[usize::from(model.look[i])].clear;
        if round.is_none() && self.opened.as_ref().is_none_or(|(id, hidden)| (*id, hidden) != (model.id, &view.hidden)) {
            self.opens(model, view);
        }
        let of = Keyed { model: model.id, pose: self.stood.and_then(|(_, pose)| pose), key: key.map(f32::to_bits), hidden: view.hidden.clone(), person: view.person };
        if self.keyed.as_ref() != Some(&of) || round.is_some() {
            let side = if round.is_none() { KEY_QUICK } else { KEY_SIDE };
            self.key.aim(key, middle, reach, side);
            self.keyed = round.is_none().then_some(of);
            if round.is_none() {
                self.key.deep.resize(side * side, f32::MAX);
                let at = lights(&self.key, &self.stand.at);
                share(self.key.deep.chunks_mut(side * 64).enumerate().collect(), || (), |_, (i, rows)| { rows.fill(f32::MAX); shaded(rows, side, i * 64, &at, model, &casts) });
            }
        }
        if let Some(round) = round {
            self.sky.resize_with(SKY, Shade::default);
            for (sky, way) in self.sky.iter_mut().zip(ways(round)) {
                sky.aim(way, middle, reach, SKY_SIDE);
            }
            let at = &self.stand.at;
            share(std::iter::once(&mut self.key).chain(&mut self.sky).collect(), Vec::new, |held, map: &mut Shade| seen_from(map, at, held, model, &casts));
        }
    }

    /// How much of the sky each corner sees as the file stands, and the floor round it: what a
    /// quick picture is shaded with, for which there is no time to look.
    fn opens(&mut self, model: &Model, view: &View) {
        let half = mul(sub(model.high, model.low), 0.5);
        let (middle, reach) = (add(model.low, half), dot(half, half).sqrt().max(1e-4));
        let casts = |i: usize| i < model.person && !hides(view, model.part[i]) && !model.looks[usize::from(model.look[i])].clear;
        self.sky.resize_with(SKY, Shade::default);
        let many = model.at.len();
        let mut found = vec![[0f32; 2]; many + FLOOR * FLOOR];
        let step = reach / SKY_SIDE as f32 * 2.;
        for round in 0..SKY_ROUNDS {
            for (sky, way) in self.sky.iter_mut().zip(ways(round)) {
                sky.aim(way, middle, reach, SKY_SIDE);
            }
            share(self.sky.iter_mut().collect(), Vec::new, |held, map: &mut Shade| seen_from(map, &model.at, held, model, &casts));
            let sky = &self.sky;
            share(found.chunks_mut(4096).enumerate().collect(), || (), |_, (chunk, found)| {
                for (i, found) in found.iter_mut().enumerate() {
                    let i = chunk * 4096 + i;
                    let (p, n) = if i < many { (model.at[i], model.facing[i]) } else { (floor_place(i - many, FLOOR, middle, reach, model.low[1]), [0., 1., 0.]) };
                    for sky in sky {
                        let faces = dot(n, sky.ways[2]);
                        if faces > 0.02 {
                            found[0] += faces * sky.lit(add(p, mul(n, step * 1.6)), step * 1.2);
                            found[1] += faces;
                        }
                    }
                }
            });
        }
        let share_of = |found: &[f32; 2]| if found[1] > 0. { found[0] / found[1] } else { 1. };
        self.open = found[..many].iter().map(share_of).collect();
        self.floor = found[many..].iter().map(share_of).collect();
        // Between corners that are far apart what a corner sees says little of the middle.
        let mut wide = vec![0f32; many];
        for face in &model.faces {
            let [a, b, c] = face.map(|i| model.at[i as usize]);
            let most = [sub(b, a), sub(c, b), sub(a, c)].map(|e| dot(e, e)).into_iter().fold(0., f32::max);
            face.iter().for_each(|i| wide[*i as usize] = wide[*i as usize].max(most));
        }
        for (open, wide) in self.open.iter_mut().zip(wide) {
            let trust = 1. - smooth((wide.sqrt() / reach - 0.10) / 0.35);
            *open = 1. + (*open - 1.) * trust;
        }
        self.opened = Some((model.id, view.hidden.clone()));
    }

    /// Lights the floor round the model, softer the further what shades it is from it.
    fn floored(&mut self, middle: V3, reach: f32, low: f32) {
        self.lit.resize(LIT * LIT, 1.);
        let (lamp, sky, step) = (&self.key, &self.floor, reach / self.key.side as f32 * 2.);
        let wide = reach * POOL * 2. / LIT as f32;
        share(self.lit.chunks_mut(LIT * 8).enumerate().collect(), || (), |_, (chunk, lit)| {
            for (i, lit) in lit.iter_mut().enumerate() {
                let p = floor_place(chunk * LIT * 8 + i, LIT, middle, reach, low);
                let on = [p[0], low + step, p[2]];
                // How far off what is in the lamp's way is says how wide its shade's edge is.
                let far = lamp.off(on).clamp(0., reach);
                let blur = (far * 0.09).max(wide * 0.5);
                let mut free = 0.;
                for k in 0..12 {
                    let (out, turn) = (((k as f32 + 0.5) / 12.).sqrt() * blur, k as f32 * 2.399_963_2);
                    free += lamp.lit([on[0] + out * turn.cos(), on[1], on[2] + out * turn.sin()], step);
                }
                *lit = floor_light(free / 12., grid_at(sky, FLOOR, reach, p[0] - middle[0], p[2] - middle[2]));
            }
        });
    }

    /// The picture as bytes: what was summed over `rounds`, with what lies over it.
    fn told(&self, model: &Model, view: &View, wide: usize, high: usize, rounds: u32) -> Seen {
        let mut pixels = vec![0u8; wide * high * 4];
        let over = 1. / rounds as f32;
        let spill = spilled(&self.spill, wide.div_ceil(SPILL), over);
        let accent = view.accent.map(|n| light(f32::from(n) / 255.));
        // The rows a picked part is on: only round those is there an edge to draw.
        let picked = view.picked.and_then(|_| { let on = |row: &[[f32; 4]]| row.iter().any(|p| p[3] > 0.); let rows = self.sum.chunks(wide); Some((rows.clone().position(on)?, rows.clone().rposition(on)?)) });
        let sum = &self.sum[..wide * high];
        share(pixels.chunks_mut(wide * 4 * HIGH).enumerate().collect(), || (), |_, (strip, pixels)| {
            let table = table();
            for (row, pixels) in pixels.chunks_mut(wide * 4).enumerate() {
                let y = strip * HIGH + row;
                let held = &sum[y * wide..(y + 1) * wide];
                let edged = picked.is_some_and(|(from, until)| y + 3 > from && y < until + 3);
                // Between two of the 256 steps, some places take the one and some the other.
                let grain = &GRAIN[y & 7];
                let step = |n: f32, x: usize| ((u32::from(table[((n.clamp(0., 1.).sqrt() * 4095. + 0.5) as usize) & 4095]) + grain[x & 7]) >> 8) as u8;
                if spill.is_empty() && !edged {
                    for (x, (out, held)) in pixels.as_chunks_mut::<4>().0.iter_mut().zip(held).enumerate() {
                        *out = [step(held[2] * over, x), step(held[1] * over, x), step(held[0] * over, x), 255];
                    }
                    continue;
                }
                for (x, (out, held)) in pixels.as_chunks_mut::<4>().0.iter_mut().zip(held).enumerate() {
                    let mut color = [held[0] * over, held[1] * over, held[2] * over];
                    if !spill.is_empty() {
                        let more = spill_at(&spill, wide.div_ceil(SPILL), x, y);
                        // Laid over as light on film: never past white.
                        color = std::array::from_fn(|k| color[k] + more[k] * (1. - color[k]).max(0.));
                    }
                    if edged {
                        const ROUND: [(i32, i32); 12] = [(-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (-1, 1), (1, 1), (-2, 0), (2, 0), (0, -2), (0, 2)];
                        let near = ROUND.iter().map(|(dx, dy)| { let (x, y) = (x as i32 + dx, y as i32 + dy); if x < 0 || y < 0 || x >= wide as i32 || y >= high as i32 { 0. } else { sum[y as usize * wide + x as usize][3] } }).fold(0., f32::max);
                        let line = ((near - held[3]) * over).clamp(0., 1.);
                        color = std::array::from_fn(|k| color[k] + (accent[k] - color[k]) * line);
                    }
                    *out = [step(color[2], x), step(color[1], x), step(color[0], x), 255];
                }
            }
        });
        if view.mode == Mode::Bones {
            let aim = Aim::new(&view.eye, wide, high, [0.; 2]);
            let joints: Vec<marks::Seen> = model.joints.iter().zip(&self.stand.joints).map(|(joint, p)| {
                let v = aim.seen(*p);
                marks::Seen { at: (aim.flat || v[2] > aim.near).then(|| { let [x, y, _] = aim.place(v); [x, y] }).filter(|p| p.iter().all(|n| n.is_finite())), parent: joint.parent }
            }).collect();
            marks::bones(&mut pixels, wide, high, &joints, view.accent.map(|n| f32::from(n) / 255.));
        }
        Seen { width: wide as u32, height: high as u32, pixels, pins: self.pins.clone() }
    }
}

pub(super) fn hides(view: &View, part: u16) -> bool {
    view.hidden.get(usize::from(part)).copied().unwrap_or(false)
}

/// Turned round the upright axis.
#[inline(always)]
pub(super) fn turn([x, y, z]: V3, (sin, cos): (f32, f32)) -> V3 {
    [x * cos + z * sin, y, z * cos - x * sin]
}

/// Ways spread over the whole ball, others each round.
fn ways(round: usize) -> [V3; SKY] {
    std::array::from_fn(|i| {
        let (at, many) = (round + i * ENOUGH as usize, ENOUGH as usize * SKY);
        let up = 1. - 2. * (at as f32 + 0.5) / many as f32;
        let turn = at as f32 * 2.399_963_2;
        let flat = (1. - up * up).max(0.).sqrt();
        // One that lies along an axis sees whole walls on their edge.
        unit([flat * turn.cos() + 0.013, up + 0.007, flat * turn.sin() - 0.011])
    })
}

fn floor_place(i: usize, side: usize, middle: V3, reach: f32, low: f32) -> V3 {
    let on = |n: usize| ((n as f32 + 0.5) / side as f32 * 2. - 1.) * reach * POOL;
    [middle[0] + on(i % side), low, middle[2] + on(i / side)]
}

/// The light on a floor, of the lamp's and of the sky's.
#[inline(always)]
pub(super) fn floor_light(lit: f32, open: f32) -> f32 {
    (0.56 * lit + 0.44 * open) * (0.35 + 0.65 * open)
}

/// What a square of the floor holds this far from its middle, between four places.
#[inline(always)]
pub(super) fn grid_at(held: &[f32], side: usize, reach: f32, x: f32, z: f32) -> f32 {
    if held.len() < side * side {
        return 1.;
    }
    let on = |n: f32| ((n / (reach * POOL) * 0.5 + 0.5) * side as f32 - 0.5).clamp(0., side as f32 - 1.001);
    let (u, v) = (on(x), on(z));
    let (left, top) = (u as usize, v as usize);
    let (fx, fy) = (u - left as f32, v - top as f32);
    let (upper, lower) = (&held[top * side + left..][..2], &held[(top + 1) * side + left..][..2]);
    (upper[0] * (1. - fx) + upper[1] * fx) * (1. - fy) + (lower[0] * (1. - fx) + lower[1] * fx) * fy
}

/// Corners as a light sees them, several at a time.
fn lights(map: &Shade, at: &[V3]) -> Vec<V3> {
    let mut out = vec![[0f32; 3]; at.len()];
    let chunk = at.len().div_ceil(crate::threads()).max(4096);
    share(out.chunks_mut(chunk).zip(at.chunks(chunk)).collect(), || (), |_, (out, at)| out.iter_mut().zip(at).for_each(|(out, p)| *out = map.place(*p)));
    out
}

/// The whole of what one light sees, on one thread.
fn seen_from(map: &mut Shade, at: &[V3], held: &mut Vec<V3>, model: &Model, casts: &(impl Fn(usize) -> bool + Sync)) {
    held.clear();
    held.extend(at.iter().map(|p| map.place(*p)));
    map.deep.clear();
    map.deep.resize(map.side * map.side, f32::MAX);
    shaded(&mut map.deep, map.side, 0, held, model, casts);
}

fn shaded(rows: &mut [f32], side: usize, top: usize, at: &[V3], model: &Model, casts: &impl Fn(usize) -> bool) {
    fill::shade(rows, side, top, at, model.faces.iter().enumerate().filter(|(i, _)| casts(*i)).map(|(_, face)| *face));
}

#[inline(always)]
fn placed(aim: &Aim, v: V3, wide: f32, high: f32) -> Corner {
    // One that is no number is nowhere.
    if !aim.flat && (v[2] < aim.near || v[2].is_nan()) {
        // On which side of the picture it is, is not known of one behind the eye.
        return Corner { past: BEHIND, ..Corner::default() };
    }
    let [x, y, deep] = aim.place(v);
    let past = u32::from(x < 0.) | u32::from(x > wide) << 1 | u32::from(y < 0.) << 2 | u32::from(y > high) << 3 | if !(x.abs() < GUARD && y.abs() < GUARD) { FAR_OFF } else { 0 };
    let part = |n: f32| (n * PART as f32 + if n < 0. { -0.5 } else { 0.5 }) as i32;
    Corner { x: part(x.clamp(-GUARD, GUARD)), y: part(y.clamp(-GUARD, GUARD)), deep, past }
}

/// What is in front of the eye and near the picture of a triangle that is not all of it.
fn pieces(aim: &Aim, corners: [V3; 3], face: u32) -> impl Iterator<Item = Flat> {
    let wide = (GUARD * 0.9) / aim.focal;
    let sides: [&dyn Fn(V3) -> f32; 5] = [
        &|v| if aim.flat { 1. } else { v[2] - aim.near * 1.001 },
        &|v| wide * if aim.flat { 1. } else { v[2] } - v[0],
        &|v| wide * if aim.flat { 1. } else { v[2] } + v[0],
        &|v| wide * if aim.flat { 1. } else { v[2] } - v[1],
        &|v| wide * if aim.flat { 1. } else { v[2] } + v[1],
    ];
    let mut held = corners.to_vec();
    for side in sides {
        let from = std::mem::take(&mut held);
        for i in 0..from.len() {
            let (a, b) = (from[i], from[(i + 1) % from.len()]);
            let (da, db) = (side(a), side(b));
            if da >= 0. {
                held.push(a);
            }
            if (da >= 0.) != (db >= 0.) {
                held.push(add(a, mul(sub(b, a), da / (da - db))));
            }
        }
        if held.len() < 3 {
            break;
        }
    }
    let on: Vec<V3> = if held.len() < 3 { Vec::new() } else { held.into_iter().map(|v| aim.place(v)).collect() };
    let part = |n: f32| (n.clamp(-GUARD, GUARD) * PART as f32).round() as i32;
    (1..on.len().saturating_sub(1)).map(move |i| { let three = [on[0], on[i], on[i + 1]]; Flat { at: three.map(|p| [part(p[0]), part(p[1])]), deep: three.map(|p| p[2]), face } })
}

impl Bins {
    /// Puts a triangle in the tiles it is on, unless it is seen from behind and has no back.
    /// `whole`: its number when it is one as it stands, none for a piece of one.
    #[inline(always)]
    fn put(&mut self, flat: &Flat, open: bool, across: usize, down: usize, whole: Option<u32>) {
        let [a, b, c] = flat.at;
        let area = i64::from(b[0] - a[0]) * i64::from(c[1] - a[1]) - i64::from(c[0] - a[0]) * i64::from(b[1] - a[1]);
        // The picture's rows go down, so what turns to the left turns to the right here.
        if area == 0 || (area > 0 && !open) {
            return;
        }
        let low = [a[0].min(b[0]).min(c[0]), a[1].min(b[1]).min(c[1])];
        let high = [a[0].max(b[0]).max(c[0]), a[1].max(b[1]).max(c[1])];
        // A sliver between two samples of every pixel is on none.
        const TILE: [i32; 2] = [WIDE as i32 * PART, HIGH as i32 * PART];
        let on = |n: i32, side: i32, most: usize| n.div_euclid(side).clamp(0, most as i32 - 1) as usize;
        if high[0] < 0 || high[1] < 0 || low[0] >= across as i32 * TILE[0] || low[1] >= down as i32 * TILE[1] {
            return;
        }
        let id = whole.unwrap_or_else(|| { self.cut.push(*flat); CUT | (self.cut.len() - 1) as u32 });
        for y in on(low[1], TILE[1], down)..=on(high[1], TILE[1], down) {
            for x in on(low[0], TILE[0], across)..=on(high[0], TILE[0], across) {
                self.tiles[y * across + x].push(id);
            }
        }
    }
}

/// Light, by its square root, as the 256 steps of a screen, each in 256 parts.
fn table() -> &'static [u16; 4096] {
    static MADE: OnceLock<Box<[u16; 4096]>> = OnceLock::new();
    MADE.get_or_init(|| Box::new(std::array::from_fn(|i| {
        let n = (i as f32 / 4095.).powi(2);
        ((if n <= 0.003_130_8 { n * 12.92 } else { 1.055 * n.powf(1. / 2.4) - 0.055 }) * 255. * 256.).min(255. * 256.) as u16
    })))
}

/// Which places round up first, so that a slow fade has no steps in it.
const GRAIN: [[u32; 8]; 8] = {
    let mut out = [[0; 8]; 8];
    let mut i = 0;
    while i < 64 {
        let (x, y) = (i % 8, i / 8);
        let (a, b) = (x ^ y, y);
        let n = (a & 1) << 5 | (b & 1) << 4 | (a & 2) << 2 | (b & 2) << 1 | (a & 4) >> 1 | (b & 4) >> 2;
        out[y][x] = (n * 4) as u32;
        i += 1;
    }
    out
};

/// The light that glows, spread to the places round it.
fn spilled(from: &[V3], wide: usize, over: f32) -> Vec<V3> {
    if from.iter().all(|n| *n == [0.; 3]) {
        return Vec::new();
    }
    let high = from.len() / wide;
    let spread = |sigma: f32| -> Vec<V3> {
        let reach = (sigma * 2.6).ceil() as i32;
        let by: Vec<f32> = (-reach..=reach).map(|i| (-(i * i) as f32 / (2. * sigma * sigma)).exp()).collect();
        let all: f32 = by.iter().sum();
        let pass = |from: &[V3], step: i32, side: usize, along: &dyn Fn(usize) -> usize| -> Vec<V3> {
            (0..from.len()).map(|i| {
                let here = along(i) as i32;
                by.iter().zip(-reach..).filter(|(_, d)| (0..side as i32).contains(&(here + d))).fold([0.; 3], |sum, (by, d)| add(sum, mul(from[(i as i32 + d * step) as usize], by / all)))
            }).collect()
        };
        let across = pass(from, 1, wide, &|i| i % wide);
        pass(&across, wide as i32, high, &|i| i / wide)
    };
    let (near, far) = (spread(1.4), spread(5.));
    near.iter().zip(&far).map(|(near, far)| mul(add(mul(*near, 0.55), mul(*far, 0.45)), 0.42 * over)).collect()
}

#[inline(always)]
fn spill_at(held: &[V3], wide: usize, x: usize, y: usize) -> V3 {
    let high = held.len() / wide;
    let on = |n: usize, side: usize| { let at = ((n as f32 + 0.5) / SPILL as f32 - 0.5).clamp(0., side as f32 - 1.); let low = (at as usize).min(side.saturating_sub(2)); (low, (low + 1).min(side - 1), at - low as f32) };
    let ((x0, x1, fx), (y0, y1, fy)) = (on(x, wide), on(y, high));
    let (upper, lower) = (add(mul(held[y0 * wide + x0], 1. - fx), mul(held[y0 * wide + x1], fx)), add(mul(held[y1 * wide + x0], 1. - fx), mul(held[y1 * wide + x1], fx)));
    add(mul(upper, 1. - fy), mul(lower, fy))
}
