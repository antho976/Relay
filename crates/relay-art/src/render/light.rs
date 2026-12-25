//! What lights a picture: soft boxes, balls, spots and suns, surfaces that glow, and the world all
//! round (a colour, a sky, a dark studio with windows, or a `.hdr` photograph).
//!
//! A path aims for one of them at each surface, chosen by what each could give that place, and a
//! path that finds a light by itself is weighed against that chance (multiple importance sampling),
//! so a small lamp on matte and a soft box in chrome are both clean.

use super::flame::Flame;
use super::sample::{ball, disc};
use super::lamps::{Cut, Tree};
use super::surface::{cone, frame};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

/// Most lights in a scene, the world and what glows counted.
pub const MOST: usize = 32;

/// What a spot shines through: its shadow makes beams in haze, and a pattern on what they fall on.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Gobo {
    None,
    /// Two panes by three.
    Window,
    Slats,
    Leaves,
    /// Gaps all round, as light comes through cloud or broken stone.
    Rays,
}

impl Gobo {
    pub const NAMES: &'static [&'static str] = &["none", "window", "slats", "leaves", "rays"];

    pub fn named(s: &str) -> Option<Gobo> {
        Some(match s { "none" => Gobo::None, "window" => Gobo::Window, "slats" => Gobo::Slats, "leaves" => Gobo::Leaves, "rays" => Gobo::Rays, _ => return None })
    }

    /// How much gets through at a place of the cone, -1 to 1 across and up.
    fn lets(self, x: f32, y: f32) -> f32 {
        // Open from `a` to `b`, its edges a little soft.
        let gap = |t: f32, a: f32, b: f32| ((t - a) / 0.05).clamp(0., 1.) * ((b - t) / 0.05).clamp(0., 1.);
        match self {
            Gobo::None => 1.,
            Gobo::Window => (gap(x, -0.52, -0.04) + gap(x, 0.04, 0.52)) * (gap(y, -0.78, -0.30) + gap(y, -0.22, 0.26) + gap(y, 0.34, 0.80)),
            Gobo::Slats => { let t = (y * 3.5).rem_euclid(1.); ((t - 0.05) / 0.12).clamp(0., 1.) * ((0.62 - t) / 0.12).clamp(0., 1.) }
            Gobo::Leaves => { let s = (6.3 * x + 2.1 * (4.7 * y + 0.6).sin()).sin() + (8.1 * y + 1.7 * (5.9 * x + 1.3).sin()).sin() + 0.6 * (14. * x + 11. * y).sin(); ((s - 0.25) / 0.35).clamp(0., 1.) }
            Gobo::Rays => { let a = y.atan2(x); let s = (5. * a + 0.7).sin() + 0.8 * (11. * a + 2.1).sin() + 0.6 * (17. * a).sin(); ((s - 0.15) / 0.5).clamp(0., 1.) }
        }
    }
}

#[derive(Debug, Clone)]
pub enum Shape {
    /// Half its width and half its height from the middle, and the way it faces.
    Rect { a: V3, b: V3, n: V3 },
    Disc { r: f32, n: V3 },
    Ball { r: f32 },
    /// A ball that shines in a cone: full inside `inner`, nothing past `outer` (cosines).
    /// Through what it shines ([`Gobo`]) says where in the cone there is light at all.
    Spot { r: f32, n: V3, inner: f32, outer: f32, gobo: Gobo },
    /// So far off that only its way counts, and `at` is that way; `edge` the cosine of its radius.
    Sun { edge: f32 },
    /// What burns, by its own shape. Where it is, it knows itself.
    Fire(std::sync::Arc<Flame>),
}

#[derive(Debug, Clone)]
pub struct Light {
    pub shape: Shape,
    pub at: V3,
    /// How bright it is to look at.
    pub glow: V3,
    /// The camera sees it, not only mirrors.
    pub seen: bool,
    /// It stands for light that something else gives (fire in the air): aimed for, and not met as a light.
    pub ghost: bool,
}

#[inline]
fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

/// Where a light was aimed for.
#[derive(Debug, Clone, Copy)]
pub struct Aim {
    pub way: V3,
    pub far: f32,
    pub glow: V3,
    /// The chance of this way, by angle.
    pub pdf: f32,
    /// No path finds it by itself.
    pub sole: bool,
    /// It is a point within something this deep, all of which a path that comes along the same way finds; 0 where
    /// what is aimed for is a surface, or nothing nearer than the world.
    pub deep: f32,
}

impl Aim {
    /// The chance of having found the same by a way that had `chance` of being gone.
    #[inline]
    pub fn against(&self, chance: f32) -> f32 {
        if self.deep > 0. { chance / self.deep } else { chance }
    }
}

/// The mean of what falls off from a third of the way out ([`Light::face`]), over a disc.
const DISC_FALL: f32 = 0.49083;

/// A place from -1 to 1 as it is, made one that lies as often anywhere as a lamp is bright there.
fn fallen(x: f32) -> f32 {
    let m = x.abs() * 0.675;
    (if m < 0.35 { m } else { 1. - 0.65 * (1. - (m - 0.35) / 0.325).max(0.).sqrt() }).copysign(x)
}

impl Light {
    /// Watts spread evenly over it, as Blender counts them.
    pub fn area(at: V3, to: V3, size: [f32; 2], round: bool, watts: V3) -> Light {
        let n = unit(sub(to, at));
        // Its height leans up, whichever way it faces.
        let side = cross(n, [0., 0., 1.]);
        let a = if len(side) < 1e-4 { [1., 0., 0.] } else { unit(side) };
        let b = cross(a, n);
        let (shape, area) = if round {
            let r = size[0] / 2.;
            (Shape::Disc { r, n }, PI * r * r)
        } else {
            (Shape::Rect { a: mul(a, size[0] / 2.), b: mul(b, size[1] / 2.), n }, size[0] * size[1])
        };
        Light { shape, at, glow: mul(watts, 1. / (PI * area)), seen: false, ghost: false }
    }

    pub fn ball(at: V3, r: f32, watts: V3) -> Light {
        Light { shape: Shape::Ball { r }, at, glow: mul(watts, 1. / (4. * PI * PI * r * r)), seen: false, ghost: false }
    }

    pub fn fire(flame: std::sync::Arc<Flame>) -> Light {
        Light { at: [0.; 3], glow: flame.glow, shape: Shape::Fire(flame), seen: false, ghost: true }
    }

    /// `angle` across the whole cone, in degrees; `soft` the share of it that fades.
    pub fn spot(at: V3, to: V3, r: f32, angle: f32, soft: f32, watts: V3) -> Light {
        let half = (angle / 2.).to_radians().clamp(0.01, PI / 2.);
        let inner = half * (1. - soft.clamp(0., 1.));
        Light { shape: Shape::Spot { r, n: unit(sub(to, at)), inner: inner.cos(), outer: half.cos(), gobo: Gobo::None }, at, glow: mul(watts, 1. / (4. * PI * PI * r * r)), seen: false, ghost: false }
    }

    /// A spot with something before it.
    pub fn through(mut self, g: Gobo) -> Light {
        if let Shape::Spot { gobo, .. } = &mut self.shape {
            *gobo = g;
        }
        self
    }

    /// `watts` a square metre, on a surface that faces it.
    pub fn sun(way: V3, degrees: f32, watts: V3) -> Light {
        let edge = (degrees.clamp(0.1, 90.) / 2.).to_radians().cos();
        Light { shape: Shape::Sun { edge }, at: unit(way), glow: mul(watts, 1. / (PI * (1. - edge * edge))), seen: false, ghost: false }
    }

    /// About how much light it can give `p`, whose surface faces `n` (every way when none).
    fn worth(&self, p: V3, n: Option<V3>) -> f32 {
        let l = lum(self.glow);
        if let Shape::Sun { edge } = self.shape {
            let c = n.map_or(1., |n| dot(n, self.at));
            return if c < -(1. - edge * edge).sqrt() { 0. } else { l * PI * (1. - edge * edge) * c.max(0.1) };
        }
        let to = sub(self.at, p);
        let d2 = dot(to, to);
        let d = d2.sqrt().max(1e-9);
        let (area, r, faces) = match &self.shape {
            Shape::Rect { a, b, n } => (4. * len(*a) * len(*b), len(*a).hypot(len(*b)), Some(n)),
            Shape::Disc { r, n } => (PI * r * r, *r, Some(n)),
            Shape::Ball { r } => (PI * r * r, *r, None),
            Shape::Spot { r, n, outer, .. } => {
                let c = -dot(to, *n) / d;
                return if c < outer - r / d { 0. } else { l * PI * r * r / d2.max(r * r) };
            }
            Shape::Fire(f) => return f.worth(p, n),
            Shape::Sun { .. } => (0., 0., None),
        };
        if faces.is_some_and(|f| -dot(to, *f) <= 0.) || n.is_some_and(|n| dot(to, n) < -r) {
            return 0.;
        }
        let slant = faces.map_or(1., |f| (-dot(to, *f) / d).max(0.05));
        l * area * slant / (d2 + r * r) * n.map_or(1., |n| (dot(to, n) / d + r / d).clamp(0.05, 1.))
    }

    fn aim(&self, p: V3, u: [f32; 2]) -> Option<Aim> {
        let onto = |q: V3, n: V3, area: f32| {
            let to = sub(q, p);
            let d2 = dot(to, to);
            let far = d2.sqrt();
            let way = mul(to, 1. / far.max(1e-12));
            let c = -dot(way, n);
            let face = self.face(sub(q, self.at));
            (c > 1e-5 && face > 1e-4).then(|| Aim { way, far, glow: mul(self.glow, face), pdf: d2 / (c * area) * if matches!(self.shape, Shape::Rect { .. }) { face } else { 1. }, sole: self.ghost, deep: 0. })
        };
        match &self.shape {
            Shape::Rect { a, b, n } => {
                // More often where it is brighter, so that what it lights is no noisier for that.
                let u = u.map(|u| u * 2. - 1.).map(|x| if self.seen { x } else { fallen(x) });
                onto(add(self.at, add(mul(*a, u[0]), mul(*b, u[1]))), *n, 4. * len(*a) * len(*b))
            }
            Shape::Disc { r, n } => {
                let ([a, b], [x, y]) = (frame(*n), disc(u));
                onto(add(self.at, add(mul(a, x * r), mul(b, y * r))), *n, PI * r * r)
            }
            Shape::Ball { r } | Shape::Spot { r, .. } => {
                let to = sub(self.at, p);
                let d = len(to);
                if d <= *r {
                    return None;
                }
                let z = mul(to, 1. / d);
                // From afar the edge's cosine is 1 as near as numbers go: work from its sine.
                let sin2 = (r / d) * (r / d);
                let down = 1. - (1. - sin2).max(0.).sqrt();
                let down = if sin2 < 1e-4 { sin2 / 2. } else { down };
                let w = cone(1. - down, u);
                let [a, b] = frame(z);
                let way = unit(add(add(mul(a, w[0]), mul(b, w[1])), mul(z, w[2])));
                let far = self.meet(p, way).unwrap_or(d);
                Some(Aim { way, far, glow: mul(self.glow, self.beam(way)), pdf: 1. / (TAU * down).max(1e-12), sole: self.ghost, deep: 0. })
            }
            Shape::Sun { edge } => {
                let (w, [a, b]) = (cone(*edge, u), frame(self.at));
                Some(Aim { way: unit(add(add(mul(a, w[0]), mul(b, w[1])), mul(self.at, w[2]))), far: f32::MAX, glow: self.glow, pdf: 1. / (TAU * (1. - edge)).max(1e-12), sole: false, deep: 0. })
            }
            Shape::Fire(f) => f.aim(p, u),
        }
    }

    /// How much of a spot's light goes along `way` (away from the place lit).
    fn beam(&self, way: V3) -> f32 {
        let Shape::Spot { n, inner, outer, gobo, .. } = &self.shape else { return 1. };
        let c = -dot(way, *n);
        let t = ((c - outer) / (inner - outer).max(1e-4)).clamp(0., 1.);
        let t = t * t * (3. - 2. * t);
        if *gobo == Gobo::None || t <= 0. {
            return t;
        }
        let side = cross(*n, [0., 0., 1.]);
        let a = if len(side) < 1e-4 { [1., 0., 0.] } else { unit(side) };
        let wide = c.max(1e-4) * (1. - outer * outer).max(1e-6).sqrt() / outer.max(1e-4);
        t * gobo.lets(-dot(way, a) / wide, -dot(way, cross(a, *n)) / wide)
    }

    /// How bright a place `q` from its middle is over how bright it is on the whole. A lamp that is only seen in mirrors is a photographer's: its
    /// cloth is brightest before the bulb and falls off to its frame, and what shines shows it with no hard edge.
    fn face(&self, q: V3) -> f32 {
        if self.seen { return 1. }
        let fall = |x: f32| ((1. - x.abs()) / 0.65).clamp(0., 1.);
        match &self.shape {
            Shape::Rect { a, b, .. } => fall(dot(q, *a) / dot(*a, *a)) * fall(dot(q, *b) / dot(*b, *b)) / (0.675 * 0.675),
            Shape::Disc { r, .. } => fall(len(q) / r) / DISC_FALL,
            _ => 1.,
        }
    }

    /// How far along `way` it is met.
    fn meet(&self, p: V3, way: V3) -> Option<f32> {
        let flat = |n: &V3| {
            let c = dot(way, *n);
            if c > -1e-6 {
                return None;
            }
            let t = dot(sub(self.at, p), *n) / c;
            (t > 0.).then(|| (t, sub(add(p, mul(way, t)), self.at)))
        };
        match &self.shape {
            Shape::Rect { a, b, n } => flat(n).filter(|(_, q)| dot(*q, *a).abs() <= dot(*a, *a) && dot(*q, *b).abs() <= dot(*b, *b)).map(|x| x.0),
            Shape::Disc { r, n } => flat(n).filter(|(_, q)| dot(*q, *q) <= r * r).map(|x| x.0),
            Shape::Ball { r } | Shape::Spot { r, .. } => {
                let to = sub(self.at, p);
                let b = dot(to, way);
                let off = sub(to, mul(way, b));
                let h = r * r - dot(off, off);
                (h >= 0. && b > h.sqrt()).then(|| b - h.sqrt())
            }
            Shape::Sun { edge } => (dot(way, self.at) >= *edge).then_some(f32::MAX),
            Shape::Fire(_) => None,
        }
    }

    fn chance(&self, p: V3, way: V3, far: f32) -> f32 {
        let flat = |n: &V3, area: f32| far * far / (-dot(way, *n) * area).max(1e-12);
        match &self.shape {
            Shape::Rect { a, b, n } => flat(n, 4. * len(*a) * len(*b)) * self.face(sub(add(p, mul(way, far)), self.at)),
            Shape::Disc { r, n } => flat(n, PI * r * r),
            Shape::Ball { r } | Shape::Spot { r, .. } => {
                let to = sub(self.at, p);
                let sin2 = (r * r / dot(to, to)).min(1.);
                let down = if sin2 < 1e-4 { sin2 / 2. } else { 1. - (1. - sin2).sqrt() };
                1. / (TAU * down).max(1e-12)
            }
            Shape::Sun { edge } => 1. / (TAU * (1. - edge)).max(1e-12),
            Shape::Fire(_) => 0.,
        }
    }
}

// ------------------------------------------------------------------ the world

/// Light from every way, as a map: rows from straight up to straight down, columns round from -Y.
pub struct World {
    wide: usize,
    high: usize,
    px: Vec<V3>,
    /// Running sums of brightness along each row, and of the rows.
    rows: Vec<f32>,
    cols: Vec<f32>,
    mean: f32,
    turn: f32,
    pub even: Option<V3>,
}

/// A soft window in the world: the way it is, how far it is full and where it ends (degrees), its light.
#[derive(Debug, Clone)]
pub struct Window {
    pub way: V3,
    pub full: f32,
    pub end: f32,
    pub glow: V3,
}

/// A sky drawn from few numbers.
#[derive(Debug, Clone, Default)]
pub struct Sky {
    pub top: V3,
    pub horizon: V3,
    pub ground: V3,
    /// How the horizon's colour gives way to the top's: 1 evenly, less sooner.
    pub fall: f32,
    pub windows: Vec<Window>,
}

impl Sky {
    fn at(&self, d: V3) -> V3 {
        let t = d[2].abs().powf(self.fall.max(0.05));
        let to = if d[2] >= 0. { self.top } else { self.ground };
        // Below the horizon its glow is gone soon: a floor is lit, not lit up.
        let t = if d[2] >= 0. { t } else { (-d[2] * 6.).min(1.).powf(0.7) };
        let mut c: V3 = std::array::from_fn(|k| self.horizon[k] + (to[k] - self.horizon[k]) * t);
        for w in &self.windows {
            let a = dot(d, w.way).clamp(-1., 1.).acos().to_degrees();
            let t = ((w.end - a) / (w.end - w.full).max(1e-3)).clamp(0., 1.);
            let t = t * t * (3. - 2. * t);
            (0..3).for_each(|k| c[k] += w.glow[k] * t);
        }
        c
    }
}

pub(super) fn way_of(u: f32, v: f32) -> V3 {
    let ((sp, cp), (st, ct)) = ((u * TAU).sin_cos(), (v * PI).sin_cos());
    [-sp * st, -cp * st, ct]
}

impl World {
    pub fn even(c: V3) -> World {
        World { even: Some(c), ..World::of(1, 1, vec![c]) }
    }

    pub fn sky(s: &Sky) -> World {
        const W: usize = 512;
        if s.windows.is_empty() && s.top == s.horizon && s.top == s.ground {
            return World::even(s.top);
        }
        World::of(W, W / 2, (0..W * W / 2).map(|i| s.at(way_of(((i % W) as f32 + 0.5) / W as f32, ((i / W) as f32 + 0.5) / (W / 2) as f32))).collect())
    }

    /// A map whose middle column is straight ahead (+Y), as photographs of the world are.
    pub fn of(wide: usize, high: usize, px: Vec<V3>) -> World {
        let (mut rows, mut cols) = (Vec::with_capacity(wide * high), Vec::with_capacity(high));
        let (mut sum, mut all, mut area) = (0f64, 0f64, 0f64);
        let mean_of: f64 = px.iter().map(|p| lum(*p) as f64).sum::<f64>() / px.len().max(1) as f64;
        for y in 0..high {
            let slant = ((y as f32 + 0.5) / high as f32 * PI).sin() as f64;
            let mut row = 0f64;
            for x in 0..wide {
                let l = lum(px[y * wide + x]) as f64;
                all += l * slant;
                area += slant;
                // A little for the dark: what lies between two points is lit by both.
                row += l + mean_of * 0.02 + 1e-9;
                rows.push(row as f32);
            }
            let r = &mut rows[y * wide..];
            r.iter_mut().for_each(|x| *x /= row as f32);
            sum += row * slant;
            cols.push(sum as f32);
        }
        cols.iter_mut().for_each(|x| *x /= sum as f32);
        World { wide, high, px, rows, cols, mean: (all / area.max(1e-9)) as f32, turn: 0., even: None }
    }

    /// Its size, its light and the running sums over that, how bright it is and how far it is turned.
    #[cfg(feature = "gpu")]
    #[allow(clippy::type_complexity)]
    pub(super) fn parts(&self) -> ([usize; 2], &[V3], &[f32], &[f32], f32, f32) {
        ([self.wide, self.high], &self.px, &self.rows, &self.cols, self.mean, self.turn)
    }

    /// Turned round Z, and its light made `by` as much.
    pub fn turned(mut self, degrees: f32, by: f32) -> World {
        self.turn = degrees / 360.;
        self.px.iter_mut().for_each(|p| *p = mul(*p, by));
        self.mean *= by;
        self.even = self.even.map(|e| mul(e, by));
        self
    }

    fn place(&self, d: V3) -> [f32; 2] {
        let u = (-d[0]).atan2(-d[1]) / TAU + self.turn;
        [u - u.floor(), d[2].clamp(-1., 1.).acos() / PI]
    }

    pub fn see(&self, d: V3) -> V3 {
        if let Some(c) = self.even {
            return c;
        }
        let [u, v] = self.place(d);
        let (x, y) = (u * self.wide as f32 - 0.5, (v * self.high as f32 - 0.5).clamp(0., self.high as f32 - 1.));
        let (i, j) = (x.floor(), y as usize);
        let (fx, fy) = (x - i, y - j as f32);
        let col = |i: i64| i.rem_euclid(self.wide as i64) as usize;
        let (x0, x1, y1) = (col(i as i64), col(i as i64 + 1), (j + 1).min(self.high - 1));
        let p = |x: usize, y: usize| self.px[y * self.wide + x];
        let (a, b, c, d) = (p(x0, j), p(x1, j), p(x0, y1), p(x1, y1));
        std::array::from_fn(|k| (a[k] * (1. - fx) + b[k] * fx) * (1. - fy) + (c[k] * (1. - fx) + d[k] * fx) * fy)
    }

    fn aim(&self, u: [f32; 2]) -> Aim {
        if let Some(c) = self.even {
            return Aim { way: ball(u), far: f32::MAX, glow: c, pdf: 1. / (4. * PI), sole: false, deep: 0. };
        }
        let find = |sums: &[f32], u: f32| {
            let i = sums.partition_point(|s| *s <= u).min(sums.len() - 1);
            let low = if i == 0 { 0. } else { sums[i - 1] };
            (i, ((u - low) / (sums[i] - low).max(1e-12)).clamp(0., 0.9999), sums[i] - low)
        };
        let (y, fy, py) = find(&self.cols, u[1]);
        let (x, fx, px) = find(&self.rows[y * self.wide..(y + 1) * self.wide], u[0]);
        let v = (y as f32 + fy) / self.high as f32;
        let way = way_of((x as f32 + fx) / self.wide as f32 - self.turn, v);
        Aim { way, far: f32::MAX, glow: self.see(way), pdf: self.by_angle(px * py, v), sole: false, deep: 0. }
    }

    fn by_angle(&self, p: f32, v: f32) -> f32 {
        p * (self.wide * self.high) as f32 / (2. * PI * PI * (v * PI).sin().max(1e-5))
    }

    fn chance(&self, d: V3) -> f32 {
        if self.even.is_some() {
            return 1. / (4. * PI);
        }
        let [u, v] = self.place(d);
        let (x, y) = (((u * self.wide as f32) as usize).min(self.wide - 1), ((v * self.high as f32) as usize).min(self.high - 1));
        let of = |s: &[f32], i: usize| s[i] - if i == 0 { 0. } else { s[i - 1] };
        self.by_angle(of(&self.cols, y) * of(&self.rows[y * self.wide..(y + 1) * self.wide], x), v)
    }

    /// A photograph of all that is round a place: `.hdr` or `.exr`.
    pub fn read(bytes: &[u8]) -> Result<World, String> {
        if super::exr::is(bytes) {
            return super::exr::read(bytes).map(|(w, h, px)| World::of(w, h, px));
        }
        World::read_hdr(bytes)
    }

    /// A Radiance `.hdr` photograph.
    pub fn read_hdr(bytes: &[u8]) -> Result<World, String> {
        let bad = || "not a Radiance .hdr picture, or cut short".to_string();
        if !bytes.starts_with(b"#?") {
            return Err(bad());
        }
        let mut at = 0;
        let mut line = || -> Option<&[u8]> {
            let rest = bytes.get(at..)?;
            let n = rest.iter().position(|b| *b == b'\n')?;
            at += n + 1;
            Some(&rest[..n])
        };
        while !line().ok_or_else(bad)?.is_empty() {}
        let size = String::from_utf8_lossy(line().ok_or_else(bad)?).to_string();
        let w: Vec<&str> = size.split_whitespace().collect();
        let (["-Y", h, "+X", w], true) = (&w[..], true) else { return Err(format!("a .hdr laid out as {size:?}; only -Y h +X w is read")) };
        let (high, wide): (usize, usize) = (h.parse().map_err(|_| bad())?, w.parse().map_err(|_| bad())?);
        if wide * high == 0 || wide * high > 1 << 27 {
            return Err(format!("a .hdr of {wide} by {high}"));
        }
        let mut b = bytes[at..].iter().copied();
        let mut next = || b.next().ok_or_else(bad);
        // Kept at up to 4096 across: a larger one is averaged down as it is read.
        let less = wide.div_ceil(4096);
        let (w, h) = (wide / less, high / less);
        let mut px = vec![[0f32; 3]; w * h];
        let mut row = vec![[0u8; 4]; wide];
        for y in 0..high {
            let head = [next()?, next()?, next()?, next()?];
            if head[0] == 2 && head[1] == 2 && head[2] < 128 && (head[2] as usize) << 8 | head[3] as usize == wide {
                for k in 0..4 {
                    let mut x = 0;
                    while x < wide {
                        let n = next()? as usize;
                        let (n, same) = if n > 128 { (n - 128, Some(next()?)) } else { (n, None) };
                        if n == 0 || x + n > wide {
                            return Err(bad());
                        }
                        for p in &mut row[x..x + n] {
                            p[k] = match same { Some(v) => v, None => next()? };
                        }
                        x += n;
                    }
                }
            } else {
                row[0] = head;
                for p in &mut row[1..] {
                    *p = [next()?, next()?, next()?, next()?];
                }
            }
            if y / less >= h {
                continue;
            }
            for (x, p) in row.iter().enumerate().take(w * less) {
                let s = if p[3] == 0 { 0. } else { f32::powi(2., p[3] as i32 - 136) } / (less * less) as f32;
                let o = &mut px[y / less * w + x / less];
                (0..3).for_each(|k| o[k] += (p[k] as f32 + 0.5) * s);
            }
        }
        // Its middle column is ahead; here the first column is -Y, straight at the camera's back.
        Ok(World::of(w, h, px))
    }
}

// ------------------------------------------------------------------ all of them

/// A triangle that glows, in its group.
#[derive(Debug, Clone, Copy)]
pub struct Lit {
    pub tri: u32,
    pub corners: [V3; 3],
    pub area: f32,
}

/// The glowing triangles of one material on one thing, aimed for together, each by its size.
pub struct Group {
    pub glow: V3,
    pub tris: std::sync::Arc<Vec<Lit>>,
    sums: std::sync::Arc<Vec<f32>>,
    pub area: f32,
    mid: V3,
    reach: f32,
    /// How large its triangles are, as a share of `area`, and where they are when it is on one of many: from the thing's own space.
    size: f32,
    at: Option<[[f32; 4]; 3]>,
}

impl Group {
    pub fn new(glow: V3, tris: Vec<Lit>) -> Group {
        let mut area = 0.;
        let mut mid = [0.; 3];
        let sums = tris.iter().map(|t| {
            area += t.area;
            mid = add(mid, mul(add(add(t.corners[0], t.corners[1]), t.corners[2]), t.area / 3.));
            area
        }).collect();
        let mid = mul(mid, 1. / area.max(1e-20));
        let reach = tris.iter().flat_map(|t| t.corners).map(|c| len(sub(c, mid))).fold(0., f32::max);
        Group { glow, tris: tris.into(), sums: std::sync::Arc::new(sums), area, mid, reach, size: 1., at: None }
    }

    /// The same on one of many that stands so.
    pub fn put(&self, at: [[f32; 4]; 3]) -> Group {
        let point = |p: V3| -> V3 { std::array::from_fn(|r| at[r][0] * p[0] + at[r][1] * p[1] + at[r][2] * p[2] + at[r][3]) };
        let [a, b, c]: [V3; 3] = std::array::from_fn(|k| std::array::from_fn(|r| at[r][k]));
        let much = dot(a, cross(b, c)).abs().cbrt();
        Group { glow: self.glow, tris: self.tris.clone(), sums: self.sums.clone(), area: self.area * much * much, mid: point(self.mid), reach: self.reach * much, size: 1. / (much * much).max(1e-20), at: Some(at) }
    }

    /// Its glowing triangles go about: as far as any corner `at` gives for one ever gets, it may light what is there.
    pub(super) fn reaches(&mut self, at: impl Fn(&Lit) -> Vec<V3>) {
        self.reach = self.tris.iter().flat_map(at).map(|c| len(sub(c, self.mid))).fold(self.reach, f32::max);
    }

    /// The running sums of its triangles' sizes, its middle, and how far it reaches.
    #[cfg(feature = "gpu")]
    pub(super) fn parts(&self) -> (&[f32], V3, f32) {
        (&self.sums[..], self.mid, self.reach)
    }

    /// How much light it gives altogether.
    pub fn power(&self) -> f32 {
        lum(self.glow) * self.area
    }
}

pub struct Lights {
    pub list: Vec<Light>,
    pub groups: Vec<Group>,
    pub world: std::sync::Arc<World>,
    tree: Tree,
    /// Of each of the copies, where its lamps begin in `of`, and which of `groups` each is.
    first: Vec<u32>,
    of: Vec<u32>,
}

/// The chance of each light being aimed for from one place: `list`, then what it looks at of the lamps, then the world.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Odds {
    of: [f32; MOST],
    cut: Cut,
    n: Option<V3>,
    /// How many times it is aimed from there.
    pub aims: u32,
}

impl std::ops::Index<usize> for Odds {
    type Output = f32;
    fn index(&self, i: usize) -> &f32 { &self.of[i] }
}

/// A light aimed for: the triangle it is on, when it is a surface that glows.
pub struct Found {
    pub aim: Aim,
    pub on: Option<(usize, u32, [f32; 2])>,
}

impl Lights {
    /// `twins`: of each of the copies, which lamps are its own, as places in `groups`; past the room there is none are.
    pub fn new(list: Vec<Light>, groups: Vec<Group>, world: std::sync::Arc<World>, first: Vec<u32>, of: Vec<u32>) -> Lights {
        let tree = Tree::new(&groups.iter().map(|g| (g.mid, g.reach, g.power())).collect::<Vec<_>>());
        Lights { list, groups, world, tree, first, of }
    }

    /// Which lamp a face is of: its own number, or on one of many that number among those of its thing.
    #[inline]
    pub fn lamp(&self, group: u32, copy: u32) -> u32 {
        if copy == u32::MAX || group == u32::MAX { return group }
        match self.first.get(copy as usize) { Some(f) if *f != u32::MAX => self.of[(*f + group) as usize], _ => u32::MAX }
    }

    pub fn bytes(&self) -> usize { self.tree.bytes() + self.groups.len() * std::mem::size_of::<Group>() + (self.first.len() + self.of.len()) * 4 }

    /// Whether there are so many lamps that a place cannot look at each.
    pub fn many(&self) -> bool { self.groups.len() + self.list.len() + 1 > MOST }

    pub fn odds(&self, p: V3, n: Option<V3>) -> Odds {
        let mut o = Odds { of: [0.; MOST], cut: ([u32::MAX; MOST], 0), n, aims: 1 };
        let lamps = self.list.len();
        for (o, l) in o.of.iter_mut().zip(&self.list) {
            *o = l.worth(p, n);
        }
        let room = MOST - lamps - 1;
        if self.groups.len() <= room {
            for (i, o) in o.of[lamps..].iter_mut().take(self.groups.len()).enumerate() { *o = self.tree.worth(i, p, n) }
            (0..self.groups.len()).for_each(|i| o.cut.0[i] = i as u32);
            o.cut.1 = self.groups.len();
        } else {
            o.cut = self.tree.cut(p, n, &mut o.of[lamps..MOST - 1]);
        }
        let count = lamps + o.cut.1 + 1;
        // An even world is found as well by any way light goes on as by aiming for it.
        o.of[count - 1] = if self.world.even.is_some() { 0. } else { self.world.mean * PI };
        let sum: f32 = o.of[..count].iter().sum();
        if sum > 0. {
            // None that could give anything is left to chance alone.
            let floor = sum * 0.02;
            let mut all = 0.;
            for x in o.of[..count].iter_mut().filter(|x| **x > 0.) {
                *x = x.max(floor);
                all += *x;
            }
            o.of[..count].iter_mut().for_each(|x| *x /= all);
        }
        o
    }

    pub fn aim(&self, p: V3, odds: &Odds, pick: f32, u: [f32; 2]) -> Option<Found> {
        self.aim_at(p, odds, pick, u, |_| None)
    }

    /// The same, `now` saying where a glowing triangle is that goes about, and how large it was over how large it is.
    #[inline]
    pub(super) fn aim_at(&self, p: V3, odds: &Odds, mut pick: f32, u: [f32; 2], now: impl Fn(&Lit) -> Option<([V3; 3], f32)>) -> Option<Found> {
        let count = self.list.len() + odds.cut.1 + 1;
        let mut i = count;
        for (k, o) in odds.of[..count].iter().enumerate() {
            if *o > 0. {
                i = k;
                if pick < *o {
                    break;
                }
                pick -= o;
            }
        }
        if i == count {
            return None;
        }
        let by = odds[i];
        if i == count - 1 {
            let mut a = self.world.aim(u);
            a.pdf *= by;
            return (a.pdf > 0.).then_some(Found { aim: a, on: None });
        }
        if let Some(l) = self.list.get(i) {
            let mut a = l.aim(p, u)?;
            a.pdf *= by;
            return Some(Found { aim: a, on: None });
        }
        let (gi, down) = self.tree.down(odds.cut.0[i - self.list.len()], p, odds.n, (pick / by).clamp(0., 0.999_999));
        let by = by * down;
        let g = &self.groups[gi];
        // The triangle and the place on it from the same pair, by what is left of the first number.
        let x = u[0] * g.area * g.size;
        let k = g.sums.partition_point(|s| *s <= x).min(g.tris.len() - 1);
        let t = &g.tris[k];
        let left = ((x - (g.sums[k] - t.area)) / t.area.max(1e-20)).clamp(0., 0.99999);
        let r = left.sqrt();
        let (b, c) = (r * (1. - u[1]), r * u[1]);
        let ([p0, p1, p2], less) = match &g.at {
            Some(m) => (t.corners.map(|p| std::array::from_fn(|r| m[r][0] * p[0] + m[r][1] * p[1] + m[r][2] * p[2] + m[r][3])), 1.),
            None => now(t).unwrap_or((t.corners, 1.)),
        };
        let q = add(p0, add(mul(sub(p1, p0), b), mul(sub(p2, p0), c)));
        let to = sub(q, p);
        let d2 = dot(to, to);
        let far = d2.sqrt();
        let way = mul(to, 1. / far.max(1e-12));
        let cos = dot(way, unit(cross(sub(p1, p0), sub(p2, p0)))).abs();
        (cos > 1e-5).then(|| Found { aim: Aim { way, far, glow: g.glow, pdf: by * d2 / (cos * g.area) * less, sole: false, deep: 0. }, on: Some((gi, t.tri, [b, c])) })
    }

    /// The chance of having been aimed from `p` at a triangle of lamp `g`, met `far` along a way slanted `cos` to it.
    pub fn group_chance(&self, odds: &Odds, p: V3, g: usize, far: f32, cos: f32) -> f32 {
        let Some((k, by)) = self.tree.up(g, &odds.cut, p, odds.n) else { return 0. };
        odds.of[self.list.len() + k] * by * far * far / (cos.abs() * self.groups[g].area).max(1e-12)
    }

    pub fn world_chance(&self, odds: &Odds, way: V3) -> f32 {
        odds.of[self.list.len() + odds.cut.1] * self.world.chance(way)
    }

    /// Each lamp met on the way before `far`: its light, and the chance of having aimed for it there.
    pub fn met(&self, p: V3, way: V3, far: f32, camera: bool, odds: Option<&Odds>, mut each: impl FnMut(V3, f32)) {
        for (i, l) in self.list.iter().enumerate() {
            if camera && !l.seen || l.ghost {
                continue;
            }
            // The sun is behind everything there is.
            if let Some(t) = l.meet(p, way).filter(|t| *t < far || far == f32::MAX) {
                each(mul(l.glow, l.beam(way) * if matches!(l.shape, Shape::Rect { .. } | Shape::Disc { .. }) { l.face(sub(add(p, mul(way, t)), l.at)) } else { 1. }), odds.map_or(0., |o| o[i] * l.chance(p, way, t)));
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::render::sample::Sampler;

    fn all(list: Vec<Light>, groups: Vec<Group>, world: World) -> Lights {
        Lights::new(list, groups, world.into(), Vec::new(), Vec::new())
    }

    /// The light on a flat place at `p` facing up, by aiming, and by looking every way evenly.
    fn lit(l: &Lights, p: V3) -> [f32; 2] {
        let odds = l.odds(p, Some([0., 0., 1.]));
        let n = 1 << 15;
        let (mut a, mut b) = (0f64, 0f64);
        for i in 0..n {
            let mut r = Sampler::new(1, 2, 3, i);
            if let Some(f) = l.aim(p, &odds, r.one(), r.two()) {
                a += (lum(f.aim.glow) * f.aim.way[2].max(0.) / f.aim.pdf) as f64;
            }
            let w = super::super::sample::cosine(r.two());
            let mut s = lum(l.world.see(w));
            l.met(p, w, f32::MAX, false, Some(&odds), |g, _| s += lum(g));
            b += (s * PI) as f64;
        }
        [a, b].map(|x| (x / n as f64) as f32)
    }

    #[test]
    fn aiming_for_a_light_gives_what_looking_for_it_does() {
        let dark = || World::even([0.; 3]);
        let sky = Sky { top: [0.1, 0.2, 0.6], horizon: [0.9, 0.7, 0.5], ground: [0.1; 3], fall: 0.6, windows: vec![Window { way: unit([1., -1., 1.]), full: 8., end: 20., glow: [6.; 3] }] };
        let w = [100.; 3];
        for (what, l) in [
            ("box", all(vec![Light::area([1., 0.5, 2.], [0.; 3], [1.5, 0.8], false, w)], vec![], dark())),
            ("disc", all(vec![Light::area([-1., 0.5, 2.], [0.; 3], [1.5, 0.], true, w)], vec![], dark())),
            ("ball", all(vec![Light::ball([0.5, 0.5, 1.5], 0.4, w)], vec![], dark())),
            ("spot", all(vec![Light::spot([0.5, 0.5, 1.5], [0.; 3], 0.3, 60., 0.5, w)], vec![], dark())),
            ("sun", all(vec![Light::sun([0.4, 0.1, 1.], 20., [3.; 3])], vec![], dark())),
            ("sky", all(vec![], vec![], World::sky(&sky).turned(40., 1.5))),
            ("two and a sky", all(vec![Light::ball([0.5, 0.5, 1.5], 0.4, w), Light::area([1., 0.5, 2.], [0.; 3], [1.5, 0.8], false, w)], vec![], World::sky(&sky))),
        ] {
            let [a, b] = lit(&l, [0.1, -0.1, 0.]);
            assert!(a > 0. && (a / b - 1.).abs() < 0.03, "{what}: {a} aimed, {b} looked");
        }
        // A sun of 3 watts a square metre gives 3 to what faces it.
        let l = all(vec![Light::sun([0., 0., 1.], 0.5, [3.; 3])], vec![], dark());
        assert!((lit(&l, [0.; 3])[0] - 3.).abs() < 0.01);
    }

    #[test]
    fn a_glowing_surface_is_aimed_for_as_a_light() {
        let t = |a: V3, b: V3, c: V3, tri| Lit { tri, corners: [a, b, c], area: len(cross(sub(b, a), sub(c, a))) / 2. };
        let (a, b, c, d) = ([-1., -0.5, 2.], [1., -0.5, 2.], [1., 0.5, 2.], [-1., 0.5, 2.]);
        let g = Group::new([5.; 3], vec![t(a, c, b, 0), t(a, d, c, 1)]);
        // One that is seen is as bright all over, as such a surface is.
        let boxed = Light { seen: true, ..Light::area([0., 0., 2.], [0.; 3], [2., 1.], false, [5. * PI * 2.; 3]) };
        let [x, _] = lit(&all(vec![], vec![g], World::even([0.; 3])), [0.2, 0., 0.]);
        let [y, _] = lit(&all(vec![boxed], vec![], World::even([0.; 3])), [0.2, 0., 0.]);
        assert!((x / y - 1.).abs() < 0.01, "{x} {y}");
    }

    #[test]
    fn a_photograph_of_the_world_is_read() {
        // Four by two, one row packed and one plain: the upper row bright, its third column red.
        let mut f = b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 8\n".to_vec();
        f.extend([2, 2, 0, 8]);
        f.extend([136, 128, 136, 128, 136, 128, 136, 129]);
        f.extend([[10u8, 0, 0, 128]; 8].concat());
        let w = World::read_hdr(&f).unwrap();
        assert_eq!((w.wide, w.high), (8, 2));
        let (up, down) = (w.see([0.3, 0.2, 0.9]), w.see([0.3, 0.2, -0.9]));
        assert!((up[0] - 1.).abs() < 0.02 && (up[1] - 1.).abs() < 0.02, "{up:?}");
        assert!(down[0] > down[1] * 5., "{down:?}");
        assert!(World::read_hdr(&f[..f.len() - 9]).is_err() && World::read_hdr(b"\x89PNG").is_err());
    }
}
