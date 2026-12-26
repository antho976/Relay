//! One path of light, from the eye back to what lit it.
//!
//! At each surface a light is aimed for and a way on is chosen, each weighed by the chance the
//! other had of finding the same light. What is seen through glass is another matter: a shadow ray
//! goes straight on through it, stained by its colour, rather than bent. So a thing in a glass
//! case is lit as cleanly as one outside it, and glass throws a tinted shadow and not a black one;
//! what is lost is light gathered by a lens (`caustics` finds it, slowly).

use super::light::{Found, Odds};
use super::hair::{runs, Hair, Meets, Shown};
use super::sample::{ball, cosine, Sampler};
use super::scene::{Met, Scene, ONCE};
use super::surface::{fresnel, frame, Bounce, Surface};
use super::volume::{Fire, Who};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

#[derive(Debug, Clone, Copy)]
pub struct Rules {
    /// Most surfaces a path meets.
    pub depth: u32,
    pub caustics: bool,
    /// The most light a path brings by way of another surface: what is above is a speck.
    pub clamp: f32,
    /// The world itself is behind the subject, not nothing.
    pub world: bool,
    /// What is behind clear glass, for its stain to show on.
    pub behind: V3,
}

/// What one path found.
#[derive(Debug, Clone, Copy, Default)]
pub struct Seen {
    pub light: V3,
    /// How much of what is behind shows here.
    pub clear: f32,
    /// How much of the subject.
    pub subject: f32,
    /// The light on the shadow floor as it is, and as it would be with nothing in the way.
    pub shade: [f32; 2],
    /// For the cleaning: the surface's colour and the way it faces.
    pub color: V3,
    pub normal: V3,
    /// And how dull it is: its roughness.
    pub dull: f32,
    /// Of a hair the way it goes, as long as it shows there.
    pub hair: V3,
    /// Light the surface itself gives, no brighter than white.
    pub glow: V3,
    /// Light the air sends the eye itself, and how much of what is clear gets through it.
    pub air: V3,
    pub veil: f32,
    /// What the eye met first: its material's place in the scene and one more; 0 is nothing.
    pub of: u32,
}

#[inline]
fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

#[inline]
fn by(a: V3, b: V3) -> V3 {
    [a[0] * b[0], a[1] * b[1], a[2] * b[2]]
}

#[inline]
fn most(c: V3) -> f32 {
    c[0].max(c[1]).max(c[2])
}

/// No brighter than `top`.
fn dimmed(l: V3, top: f32) -> V3 {
    let m = most(l);
    if m > top { mul(l, top / m) } else { l }
}

/// The chance squared over both chances squared.
fn weigh(a: f32, b: f32) -> f32 {
    let (a, b) = (a * a, b * b);
    if a + b > 0. { a / (a + b) } else { 0. }
}

/// What the mesh's colour says at a place.
#[inline]
fn marks4(f: &super::scene::Face, m: &Met) -> [f32; 4] {
    let w = 1. - m.u - m.v;
    std::array::from_fn(|k| (f.color[0][k] as f32 * w + f.color[1][k] as f32 * m.u + f.color[2][k] as f32 * m.v) / 255.)
}

/// Where light that wandered under a surface comes out: the smooth side's way there and the flat's, how wide that flat is, and what is left of the light.
struct Out {
    at: V3,
    n: V3,
    flat: V3,
    wide: f32,
    keep: V3,
}

/// A point moved off its surface, by as little as numbers can tell there (Wächter and Binder 2019).
fn off(p: V3, n: V3) -> V3 {
    std::array::from_fn(|k| {
        let i = (256. * n[k]) as i32;
        let moved = f32::from_bits((p[k].to_bits() as i32).wrapping_add(if p[k] < 0. { -i } else { i }) as u32);
        if p[k].abs() < 1. / 32. { p[k] + n[k] / 65536. } else { moved }
    })
}

/// The glass a path is in, innermost last.
#[derive(Clone, Copy, Default)]
struct Inside {
    mats: [u32; 4],
    n: usize,
}

impl Inside {
    fn put(&mut self, m: u32) {
        if self.n < 4 {
            self.mats[self.n] = m;
            self.n += 1;
        }
    }

    fn take(&mut self, m: u32) {
        if let Some(i) = self.mats[..self.n].iter().rposition(|x| *x == m) {
            self.mats.copy_within(i + 1..self.n, i);
            self.n -= 1;
        }
    }

    fn last(&self) -> Option<u32> {
        self.n.checked_sub(1).map(|i| self.mats[i])
    }
}

/// A matte place a path came by at second hand: its light is worth keeping for others ([`super::pool`]).
pub struct Place {
    pub at: V3,
    pub n: V3,
    lift: V3,
    inside: Inside,
}

/// A path on its way: where it is, where it goes, and what is to be known of how it got there.
#[derive(Clone)]
struct Way {
    o: V3,
    d: V3,
    keep: V3,
    inside: Inside,
    /// The eye's own ray, or one that has only gone through clear things since.
    eye: bool,
    /// It has only gone on through glass, clear or not: past it is what is behind the picture.
    past: bool,
    first: bool,
    told: bool,
    /// Where lights were last aimed for from: the place, the odds, the chance of the way taken.
    last: Option<(V3, Odds, f32)>,
    through: bool,
    least: f32,
    bounced: u32,
    /// How much paths like this one have parted by, and how much more they do a metre on: what is
    /// read of the light others found is no finer than that.
    apart: f32,
    parting: f32,
    /// How far it has come from the eye.
    gone: f32,
    depth: u32,
    /// How often it may still go two ways at clear glass.
    splits: u32,
    /// Clear glass before the eye threw it back.
    glance: bool,
    /// How much the air has let through so far.
    veil: f32,
    /// It comes from a strand of hair, past others: what each of them leaves of it, as a power. What the world lights
    /// it by is counted.
    combed: Option<V3>,
    /// The ray from the middle of the lens to what this one is to show, until it has met something.
    pin: Option<crate::fx::glow::Pin>,
}

impl Way {
    fn eye(o: V3, d: V3) -> Way {
        Way { o, d, keep: [1.; 3], inside: Inside::default(), eye: true, past: true, first: true, told: false, last: None, through: false, least: 0., bounced: 0, apart: 0., parting: 0., depth: 0, splits: SPLITS, glance: false, veil: 1., gone: 0., combed: None, pin: None }
    }
}

/// Clear glass throws back a little of what comes and lets the rest through. Left to chance the little,
/// often a lamp, is a speck; so many borders of glass are gone both ways,
const SPLITS: u32 = 6;
/// the mirrored one this much more often than its share, and counted for as much less.
const OFTEN: f32 = 8.;

/// The chance of a way gone from which on a surface is as good as a mirror to light with a shape.
const CLEAR: f32 = 60.;
/// How much of a fire's own image in clear glass is shown. A picture shows a flame far darker than it is beside all it lights, and what
/// the back of a lamp's glass mirrors of it would stand behind it as a second one.
const GLANCED: f32 = 0.25;

/// Most places one path tells of.
const PLACES: usize = 4;

/// How thick a hair is that is painted on a strip, metres.
const PAINTED: f32 = 45e-6;

/// A surface met, with all that is needed there.
struct Point {
    at: V3,
    /// Its flat side and its smooth one, on the side the ray came from.
    ng: V3,
    ns: V3,
    across: [V3; 2],
    s: Surface,
    emit: V3,
    /// Met from outside.
    front: bool,
    mat: u32,
    /// Where shadows are looked for from: lifted off a coarse mesh's flats to where its smooth side would be.
    lift: V3,
    /// The way that smooth side faces, before a picture bends it: light stops where it does, not flat by flat with
    /// teeth. The flat one's of what is flat, clear, thin, or met from within; `wide` is nothing for those, and the
    /// longest side of the flat of all others.
    nv: V3,
    wide: f32,
    /// How far light wanders under it, in metres: 0 for what is only a surface.
    soft: f32,
}

impl Point {
    #[inline]
    fn near(&self, w: V3) -> V3 {
        [dot(w, self.across[0]), dot(w, self.across[1]), dot(w, self.ns)]
    }

    #[inline]
    fn world(&self, w: V3) -> V3 {
        add(add(mul(self.across[0], w[0]), mul(self.across[1], w[1])), mul(self.ns, w[2]))
    }

    #[inline]
    fn start(&self, way: V3) -> V3 {
        if dot(way, self.ng) >= 0. { off(self.at, self.ng) } else { off(self.at, mul(self.ng, -1.)) }
    }
}

impl Scene {
    /// The cosine between a way and the way a triangle faces.
    fn slant(&self, m: &Met, d: V3, when: f32) -> f32 {
        let [a, b, c] = self.corners_of(m, when);
        dot(unit(cross(sub(b, a), sub(c, a))), d)
    }

    /// `past`: past all that is hair, whose strips let it by.
    fn hit(&self, o: V3, d: V3, camera: bool, past: bool, r: &mut Sampler) -> Option<Met> {
        let when = r.when;
        if !self.asks {
            return self.first(o, d, f32::MAX, when, |_| true);
        }
        let pick = r.one();
        self.first(o, d, f32::MAX, when, |m| {
            let f = &self.faces[m.tri as usize];
            if camera && !f.seen {
                return false;
            }
            let mat = &self.mats[f.mat as usize];
            if mat.holes == super::material::Holes::None {
                return true;
            }
            let hair = mat.strips.is_some_and(|s| s.kind.is_some());
            if hair && past { return false }
            // Its own chance for each face, so two sheets of leaves do not fail together.
            let a = mat.there_on(uv(f.uv, m), || marks4(f, m), self.breadth(m.t), || self.slant(m, d, when));
            // The eye sees thin cloth and what is behind it: nothing is left to chance.
            if camera && mat.over > 0. && !hair {
                return a > 0.;
            }
            a >= 1. || a > (pick + ((m.tri ^ m.of.wrapping_add(1).wrapping_mul(0x85eb_ca6b)).wrapping_mul(0x9e37_79b9) >> 8) as f32 / 16_777_216.).fract()
        })
    }

    /// The first of the subject's surfaces a camera's ray meets, clear or not: the way it faces, and how far off.
    pub fn front(&self, o: V3, d: V3, r: &mut Sampler) -> Option<(V3, f32)> {
        let m = self.hit(o, d, true, false, r);
        if let Some((h, s)) = self.hair.as_ref().and_then(|h| Some((h, h.first(o, d, 0., m.map_or(f32::MAX, |m| m.t))?))) {
            return Some((h.met(&s, add(o, mul(d, s.t)), d).facing(), s.t));
        }
        let m = m.filter(|m| self.faces[m.tri as usize].subject)?;
        Some((self.point(d, &m, &Inside::default(), 0., r.when, self.breadth(m.t), false).ns, m.t))
    }

    /// How far off the first thing on a camera's ray is.
    pub fn front_of_all(&self, o: V3, d: V3, r: &mut Sampler) -> Option<f32> {
        let far = self.hit(o, d, true, false, r).map(|m| m.t);
        self.hair.as_ref().and_then(|h| h.first(o, d, 0., far.unwrap_or(f32::MAX))).map(|m| m.t).or(far)
    }

    /// What of a light gets from `o` along `d`, and whether glass was on the way that a path would not go straight through.
    pub(super) fn open(&self, o: V3, d: V3, far: f32, caustics: bool, when: f32) -> (V3, bool) {
        let (mut left, glass) = self.unblocked(o, d, far, caustics, false, when);
        if let Some(h) = self.hair.as_ref().filter(|_| most(left) > 0.) {
            left = by(left, h.shade(o, d, far));
        }
        match &self.air {
            Some(a) if most(left) > 0. => (mul(left, a.lets(o, d, far)), glass),
            _ => (left, glass),
        }
    }

    /// `past`: as [`Scene::hit`] has it.
    fn unblocked(&self, o: V3, d: V3, far: f32, caustics: bool, past: bool, when: f32) -> (V3, bool) {
        if let Some(c) = self.catch {
            if d[2] < 0. && o[2] > c.z && (o[2] - c.z) / -d[2] < far {
                return ([0.; 3], false);
            }
        }
        if !self.asks {
            return if self.passes(o, d, far, when, |_| false) { ([1.; 3], false) } else { ([0.; 3], false) };
        }
        let (mut left, mut in_glass, mut glass) = ([1f32; 3], [0f32; 3], false);
        let free = self.passes(o, d, far, when, |m| {
            let f = &self.faces[m.tri as usize];
            let mat = &self.mats[f.mat as usize];
            if past && mat.strips.is_some_and(|s| s.kind.is_some()) { return true }
            let mut lets = [0.; 3];
            if mat.glass > 0. && !caustics {
                glass |= !mat.pane();
                let [a, b, c] = self.corners_of(m, when);
                let c = dot(unit(cross(sub(b, a), sub(c, a))), d);
                let once = fresnel(c, mat.ior);
                let once = if mat.thin { 2. * once / (1. + once) } else { once };
                let color = if mat.color_map.is_some() { mat.read(uv(f.uv, m), [1.; 3], 1.5, 0., f32::MAX).surface.color } else { mat.color };
                lets = color.map(|c| (if mat.thin { c } else { c.sqrt() }) * (1. - once) * mat.glass);
                if !mat.thin {
                    (0..3).for_each(|k| in_glass[k] += mat.absorb[k] * if c < 0. { -m.t } else { m.t });
                }
            }
            let a = mat.there_on(uv(f.uv, m), || marks4(f, m), 0.02, || self.slant(m, d, when));
            (0..3).for_each(|k| left[k] *= 1. - a + a * lets[k]);
            most(left) > 1e-4
        });
        if !free {
            return ([0.; 3], glass);
        }
        (std::array::from_fn(|k| left[k] * (-in_glass[k].max(0.)).exp()), glass)
    }

    /// How wide a point of the picture is so many metres on.
    #[inline]
    fn breadth(&self, on: f32) -> f32 {
        self.pixel[0] + self.pixel[1] * on
    }

    /// `wide`: how many metres across is what is seen of it at once, looked at straight; `whole`: only a cover's colours on the whole matter.
    #[allow(clippy::too_many_arguments)]
    fn point(&self, d: V3, m: &Met, inside: &Inside, least: f32, when: f32, wide: f32, whole: bool) -> Point {
        let f = &self.faces[m.tri as usize];
        let [a, b, third] = self.corners_of(m, when);
        let mut normal = self.ways_of(m, when);
        let at = add(a, add(mul(sub(b, a), m.u), mul(sub(third, a), m.v)));
        let w = 1. - m.u - m.v;
        let face = unit(cross(sub(b, a), sub(third, a)));
        // Those of a strip of hair say which way that goes, not which way the strip faces.
        if self.mats[f.mat as usize].strips.is_some() { normal = [face; 3] }
        let front = dot(face, d) < 0.;
        let side = if front { 1. } else { -1. };
        let mat = &self.mats[f.mat as usize];
        let ior = if mat.thin {
            mat.ior
        } else if front {
            mat.ior / inside.last().map_or(1., |i| self.mats[i as usize].ior)
        } else {
            let mut rest = *inside;
            rest.take(f.mat);
            rest.last().map_or(1., |i| self.mats[i as usize].ior) / mat.ior
        };
        let uv = uv(f.uv, m);
        let color = std::array::from_fn(|k| (f.color[0][k] as f32 * w + f.color[1][k] as f32 * m.u + f.color[2][k] as f32 * m.v) / 255.);
        // Looked at aslant more of it is seen at once, one way; the many rays of a pixel see to half of that.
        let mut read = mat.read(uv, color, ior, least, 0.6 * wide / dot(face, d).abs().max(0.05).sqrt());
        if let Some(t) = self.tint(m) {
            read.surface.color = by(read.surface.color, t);
        }
        if let Some(w) = &mat.water {
            let top = w.top(uv, color, wide * 0.6);
            read.bump = Some(unit([top.lean[0], top.lean[1], 1.]));
            // Some of it is white and the rest clear: which, where a ray meets it, is left to where that is.
            let pick = ((at[0].to_bits() ^ at[1].to_bits().rotate_left(11) ^ at[2].to_bits().rotate_left(19)).wrapping_mul(0x9e37_79b9) >> 8) as f32 / 16_777_216.;
            if w.falls || pick < top.white {
                read.surface = Surface { over: if w.falls { 0.5 } else { 0. }, alpha: top.rough.max(least), ..Surface::matte(top.color) };
            }
        }
        let mut ns = if f.flat { face } else { unit(std::array::from_fn(|k| normal[0][k] * w + normal[1][k] * m.u + normal[2][k] * m.v)) };
        if let Some(n) = read.bump {
            // The way the picture's u goes along the surface, square to its normal.
            let (e1, e2) = (sub(b, a), sub(third, a));
            let (d1, d2) = ([f.uv[1][0] - f.uv[0][0], f.uv[1][1] - f.uv[0][1]], [f.uv[2][0] - f.uv[0][0], f.uv[2][1] - f.uv[0][1]]);
            let det = d1[0] * d2[1] - d2[0] * d1[1];
            if det.abs() > 1e-20 {
                let s = det.signum();
                let t: V3 = std::array::from_fn(|k| (e1[k] * d2[1] - e2[k] * d1[1]) * s);
                let t = unit(sub(t, mul(ns, dot(t, ns))));
                let bi = mul(cross(ns, t), s);
                ns = unit(add(add(mul(t, n[0]), mul(bi, n[1])), mul(ns, n[2])));
            }
        }
        let (ng, mut ns) = (mul(face, side), mul(ns, side));
        let round = !f.flat && front && read.surface.glass <= 0. && read.surface.over <= 0.;
        let nv = if round { unit(std::array::from_fn(|k| normal[0][k] * w + normal[1][k] * m.u + normal[2][k] * m.v)) } else { ng };
        let flat = if round { len(sub(b, a)).max(len(sub(third, a))).max(len(sub(third, b))) } else { 0. };
        if let Some(c) = &mat.cover {
            let own = if c.follows() {
                let (e1, e2) = (sub(b, a), sub(third, a));
                let (d1, d2) = ([f.uv[1][0] - f.uv[0][0], f.uv[1][1] - f.uv[0][1]], [f.uv[2][0] - f.uv[0][0], f.uv[2][1] - f.uv[0][1]]);
                let det = d1[0] * d2[1] - d2[0] * d1[1];
                let s = det.signum();
                let t: V3 = std::array::from_fn(|k| (e1[k] * d2[1] - e2[k] * d1[1]) * s);
                let t = unit(sub(t, mul(ns, dot(t, ns))));
                (det.abs() > 1e-20).then(|| (uv, [t, mul(cross(ns, t), s)]))
            } else { None };
            // A land with water or paths says so in its B and A; anything else has a full A.
            let a = (f.color[0][3] as f32 * w + f.color[1][3] as f32 * m.u + f.color[2][3] as f32 * m.v) / 255.;
            let land = if f.color.iter().all(|c| c[3] < 140) { [color[2], (a * 2.).min(1.)] } else { [0.; 2] };
            let l = c.lies(at, ns, [color[0], color[1], land[0], land[1], color[2]], wide, whole, own);
            (read.surface.color, ns) = (l.color, l.ns);
            if let Some(t) = self.tint(m) { read.surface.color = by(read.surface.color, t) }
            read.surface.alpha = (l.rough * l.rough).max(least);
        }
        if let (Some(g), true) = (&self.glows, front && read.surface.glass <= 0. && mat.water.is_none()) {
            for c in &g.chars {
                if let Some(m) = c.on(at, ns, mat.stuff(uv), read.surface.color, read.surface.alpha.sqrt(), read.surface.metal, whole) {
                    (read.surface.color, read.surface.metal, read.surface.alpha, ns) = (m.color, m.metal, (m.rough * m.rough).max(least), m.n);
                    read.surface.shine *= m.dull;
                    read.emit = add(read.emit, m.glow);
                }
            }
        }
        // Near an edge the smooth side can face away from the eye, which sees it all the same.
        let v = mul(d, -1.);
        let c = dot(ns, v);
        if c < 0.01 {
            ns = unit(add(ns, mul(v, 0.01 - c)));
        }
        let lift = if f.flat || !front {
            at
        } else {
            // Hanika 2021: up to the planes of its corners, each as near as the point is to it.
            let up = |p: V3, n: V3| {
                let t = dot(sub(at, p), n).min(0.);
                sub(at, mul(n, t))
            };
            let q: [V3; 3] = [up(a, normal[0]), up(b, normal[1]), up(third, normal[2])];
            let up = sub(std::array::from_fn(|k| q[0][k] * w + q[1][k] * m.u + q[2][k] * m.v), at);
            // No further than a round thing's side is from its flat: at a sharp corner it would be in what is beside it.
            let most = 0.1 * len(sub(b, a)).max(len(sub(third, a))).max(len(sub(third, b)));
            add(at, mul(up, (most / len(up).max(1e-9)).min(1.)))
        };
        Point { at, ng, ns, across: frame(ns), s: read.surface, emit: read.emit, front, mat: f.mat, lift, nv, wide: flat, soft: read.soft }
    }

    /// A light aimed for, where it is at a moment.
    #[inline]
    pub(super) fn aim(&self, p: V3, odds: &Odds, pick: f32, u: [f32; 2], when: f32) -> Option<Found> {
        self.lights.aim_at(p, odds, pick, u, |l| { let now = self.corners(l.tri, when); self.shrunk(l.tri, &now).map(|k| (now, k)) })
    }

    /// How bright what was aimed for is there.
    fn glows(&self, f: &Found) -> V3 {
        if let Some((_, tri, [b, c])) = f.on {
            let f = &self.faces[tri as usize];
            let m = &self.mats[f.mat as usize];
            if m.emit_map.is_some() {
                return m.read(uv(f.uv, &Met { t: 0., u: b, v: c, tri, of: ONCE }), [1.; 3], 1.5, 0., f32::MAX).emit;
            }
        }
        f.aim.glow
    }

    /// A strand of hair met: the light it sends on, and the way the path goes on from it; false when it ends there.
    /// Light that has been through others before it is reckoned, unless each is to be met. `on`: it is painted on a strip.
    #[allow(clippy::too_many_arguments)]
    fn strand(&self, hair: &Hair, m: &Meets, mut on: Option<Shown>, t: &mut Way, out: &mut Seen, rules: &Rules, r: &mut Sampler) -> bool {
        let mut m = *m;
        for turn in 0..if hair.exact { 200 } else { 1 } {
            let at = add(t.o, mul(t.d, m.t));
            let s = match on.take() { Some(p) => hair.shown(&p, &m, at, t.d), None => hair.met(&m, at, t.d) };
            if t.first {
                (out.subject, t.first) = (1., false);
            }
            let first = !t.told;
            if first {
                (t.told, out.color, out.normal, out.hair) = (true, by(t.keep, s.color), s.facing(), m.way);
            }
            let far_on = t.bounced > 0;
            let put = |out: &mut Seen, l: V3| out.light = add(out.light, if far_on { dimmed(l, rules.clamp) } else { l });
            if most(s.glow) > 0. {
                put(out, by(t.keep, s.glow));
                if t.eye {
                    out.glow = add(out.glow, by(t.keep, mul(s.glow, 1. / most(s.glow).max(1.))));
                    if first { out.color = add(out.color, by(t.keep, s.glow.map(|g| g.min(1.)))).map(|c| c.min(1.)) }
                }
            }
            let odds = self.lights.odds(at, None);
            let many = |way: V3, far: f32, u: f32| if hair.exact { 0. } else { hair.many(at, way, far, u, m.wide) };
            let start = |way: V3| add(at, mul(way, 2. * m.wide));
            for _ in 0..if t.eye { 2 } else { 1 } {
                let (pick, u, side) = (r.one(), r.two(), r.two());
                let Some(f) = self.aim(at, &odds, pick, u, r.when) else { continue };
                let far = if f.aim.far == f32::MAX { f32::MAX } else { f.aim.far * 0.9998 };
                let answer = s.answer(f.aim.way, many(f.aim.way, far, side[0]), hair.exact, side[1]);
                if most(answer) <= 1e-6 { continue }
                let (mut open, _) = self.unblocked(start(f.aim.way), f.aim.way, far, rules.caustics, true, r.when);
                if hair.exact && hair.first(at, f.aim.way, 2.5 * m.wide, far).is_some() { open = [0.; 3] }
                if let Some(a) = self.air.as_ref().filter(|_| most(open) > 0.) { open = mul(open, a.lets(at, f.aim.way, far)) }
                put(out, by(by(t.keep, answer), mul(by(self.glows(&f), open), if t.eye { 0.5 } else { 1. } / f.aim.pdf)));
            }
            // A world that is the same all round is aimed for by none.
            if let Some(c) = self.lights.world.even.filter(|c| most(*c) > 0. && !hair.exact) {
                let (u, side) = (r.two(), r.two());
                let way = ball(u);
                let answer = s.answer(way, many(way, f32::MAX, side[0]), false, side[1]);
                let open = self.unblocked(start(way), way, f32::MAX, rules.caustics, true, r.when).0;
                put(out, mul(by(by(t.keep, answer), by(c, open)), 4. * std::f32::consts::PI));
            }
            let far_hand = t.bounced > 0 && !hair.exact;
            if far_hand { return false }
            let (pick, u, w) = (r.one(), r.two(), r.one());
            let (way, k) = s.bounce(pick, [u[0], u[1], w]);
            t.keep = by(t.keep, k);
            (t.eye, t.past, t.through) = (false, false, false);
            t.last = Some((at, odds, 0.));
            t.bounced += 1;
            t.least = t.least.max(0.25);
            t.parting = 1.;
            (t.o, t.d) = (add(at, mul(way, 2.5 * m.wide)), way);
            if !hair.exact {
                t.combed = Some(s.leaves());
                return most(t.keep) > 1e-3;
            }
            let go = most(t.keep).clamp(0.02, 0.98);
            if turn > 3 {
                if r.one() >= go { return false }
                t.keep = mul(t.keep, 1. / go);
            }
            let far = self.hit(t.o, t.d, false, true, r).map_or(f32::MAX, |h| h.t);
            let Some(next) = hair.first(t.o, t.d, 0., far) else { return true };
            m = next;
        }
        false
    }

    /// The hair a strip shows where it was met: it goes the way it is painted, round as the strip is, and which part of its width
    /// was met no picture is fine enough to say.
    fn strip(&self, m: &Met, kind: u32, r: &mut Sampler) -> (Meets, Shown) {
        let (f, t) = (&self.faces[m.tri as usize], self.corners_of(m, r.when));
        let (mat, uv, w) = (&self.mats[f.mat as usize], uv(f.uv, m), 1. - m.u - m.v);
        let read = mat.read(uv, [1.; 3], 1.5, 0., f32::MAX);
        let q = self.ways_of(m, r.when);
        let down = unit(std::array::from_fn(|k| q[0][k] * w + q[1][k] * m.u + q[2][k] * m.v));
        let across = runs(&t, &f.uv).map_or([0.; 3], |[across, _]| across);
        let way = unit(mat.runs(uv, unit(sub(across, mul(down, dot(across, down)))), down));
        (Meets { t: m.t, strand: 0, along: 0., h: (r.one() * 2. - 1.).clamp(-0.999, 0.999), way, wide: PAINTED }, Shown { kind, color: read.surface.color, glow: read.emit })
    }

    /// Light aimed for from a point: what of it goes on towards the eye.
    fn aimed(&self, p: &Point, v: V3, odds: &Odds, rules: &Rules, r: &mut Sampler) -> V3 {
        let n = odds.aims;
        let all = (0..n).fold([0.; 3], |l, _| add(l, self.aimed_once(p, v, odds, rules, r)));
        if n > 1 { mul(all, 1. / n as f32) } else { all }
    }

    fn aimed_once(&self, p: &Point, v: V3, odds: &Odds, rules: &Rules, r: &mut Sampler) -> V3 {
        let (pick, u) = (r.one(), r.two());
        let Some(f) = self.aim(p.at, odds, pick, u, r.when) else { return [0.; 3] };
        let way = f.aim.way;
        let l = p.near(way);
        // Light must be on the side the thing itself is, whatever its picture says.
        let side = dot(way, p.nv);
        if l[2] * side <= 0. {
            return [0.; 3];
        }
        // What comes through rough glass comes from so few ways that aiming all but never finds them:
        // that is left to the path that goes on through it.
        if l[2] < 0. && p.s.over <= 0. {
            return [0.; 3];
        }
        let (answer, chance) = p.s.answer(v, l, self.mats[p.mat as usize].table.as_deref());
        if most(answer) <= 0. {
            return [0.; 3];
        }
        let glow = self.glows(&f);
        // What a picture turns to it goes out with the thing's own last light, not at a line.
        let answer = mul(answer, (2. * side / l[2]).min(1.));
        // Light that comes in under its flat has it out of the way.
        let clear = |o: V3| add(o, mul(p.ng, p.wide * (-dot(way, p.ng)).max(0.)));
        let start = if side > 0. { off(clear(p.lift), p.ng) } else { off(p.at, mul(p.ng, -1.)) };
        let far = if f.aim.far == f32::MAX { f32::MAX } else { f.aim.far * 0.9998 };
        let (open, glass) = self.open(start, way, far, rules.caustics, r.when);
        // What a path finds past glass is not counted, so this has no other to share with.
        // Nor does one find a fire while the air is still being worked out.
        let sole = f.aim.sole || f.aim.deep > 0. && self.glows.is_none() && self.air.as_ref().is_none_or(|a| !a.ready());
        let k = if glass || sole { 1. } else { weigh(f.aim.pdf * odds.aims as f32, f.aim.against(chance)) } / f.aim.pdf;
        by(by(answer, glow), mul(open, k))
    }

    /// The light on the shadow floor at `p`, as it is and with nothing on it.
    fn shaded(&self, p: V3, r: &mut Sampler) -> [f32; 2] {
        let up = [0., 0., 1.];
        let odds = self.lights.odds(p, Some(up));
        let mut out = [0.; 2];
        for _ in 0..2 {
            let (pick, u) = (r.one(), r.two());
            let Some(f) = self.aim(p, &odds, pick, u, r.when) else { continue };
            // What is lit by its own glow is no shadow: only lamps and the world count.
            if f.on.is_some() || f.aim.way[2] <= 0. {
                continue;
            }
            let k = lum(f.aim.glow) * f.aim.way[2] / f.aim.pdf;
            let far = if f.aim.far == f32::MAX { f32::MAX } else { f.aim.far * 0.9998 };
            out[1] += k;
            out[0] += k * lum(self.open(off(p, up), f.aim.way, far, false, r.when).0);
        }
        if let Some(c) = self.lights.world.even.filter(|c| most(*c) > 0.) {
            let k = 2. * lum(c) * std::f32::consts::PI;
            out[1] += k;
            out[0] += k * lum(self.open(off(p, up), cosine(r.two()), f32::MAX, false, r.when).0);
        }
        out
    }

    pub fn path(&self, o: V3, d: V3, rules: &Rules, r: &mut Sampler) -> Seen {
        let mut out = Seen::default();
        self.go(Way::eye(o, d), &mut out, rules, r, &mut None);
        out
    }

    /// The same through a lens, for a place of the picture whose ray from the middle of it is `pin`.
    pub fn path_by(&self, o: V3, d: V3, pin: (V3, V3), rules: &Rules, r: &mut Sampler) -> Seen {
        let mut out = Seen::default();
        self.go(Way { pin: Some(pin), ..Way::eye(o, d) }, &mut out, rules, r, &mut None);
        out
    }

    /// A path from the eye that tells of the matte places it came by.
    pub fn scout(&self, o: V3, d: V3, rules: &Rules, r: &mut Sampler, places: &mut Vec<Place>) {
        self.go(Way { splits: 0, ..Way::eye(o, d) }, &mut Seen::default(), rules, r, &mut Some(places));
    }

    /// What a place in the air sees one way: how far off it is, and the light that comes from there.
    /// And whether that is the front of it, or nothing.
    pub(super) fn around(&self, p: V3, d: V3, odds: &Odds, rules: &Rules, r: &mut Sampler) -> (f32, V3, bool) {
        let met = self.hit(p, d, false, false, r);
        let front = met.as_ref().is_none_or(|m| { let [a, b, c] = self.corners_of(m, r.when); dot(cross(sub(b, a), sub(c, a)), d) < 0. });
        let far = met.map_or(f32::MAX, |h| h.t);
        let far = self.catch.filter(|c| d[2] < 0. && p[2] > c.z).map_or(far, |c| far.min((c.z - p[2]) / d[2]));
        let mut out = Seen::default();
        let way = Way { eye: false, past: false, first: false, told: true, last: Some((p, *odds, 0.25 * std::f32::consts::FRAC_1_PI)), least: 0.25, bounced: 1, parting: 1., splits: 0, ..Way::eye(p, d) };
        self.go(way, &mut out, rules, r, &mut None);
        (far, dimmed(out.light, rules.clamp), front)
    }

    /// The light that falls on a matte place, by one path from it: as bright as a white thing looks there.
    pub fn falls(&self, p: &Place, rules: &Rules, r: &mut Sampler) -> V3 {
        let pt = Point { at: p.at, ng: p.n, ns: p.n, across: frame(p.n), s: Surface::matte([1.; 3]), emit: [0.; 3], front: true, mat: 0, lift: p.lift, nv: p.n, wide: 0., soft: 0. };
        let odds = self.lights.odds(p.at, Some(p.n));
        let aimed = self.aimed(&pt, [0., 0., 1.], &odds, rules, r);
        let w = cosine(r.two());
        let mut out = Seen { light: dimmed(aimed, rules.clamp), ..Default::default() };
        let way = Way { inside: p.inside, eye: false, past: false, first: false, told: true, last: Some((p.at, odds, w[2] * std::f32::consts::FRAC_1_PI)), least: 0.25, bounced: 1, parting: 1., splits: 0, ..Way::eye(off(p.at, p.n), pt.world(w)) };
        self.go(way, &mut out, rules, r, &mut None);
        out.light
    }

    fn go(&self, t: Way, out: &mut Seen, rules: &Rules, r: &mut Sampler, places: &mut Option<&mut Vec<Place>>) {
        let mut past = None;
        self.going(t, out, rules, r, places, &mut past);
        if let Some((s, a)) = past {
            let s: Box<Seen> = s;
            (out.light, out.air, out.color, out.glow) = (add(out.light, s.light), add(out.air, s.air), add(out.color, s.color), add(out.glow, s.glow));
            out.normal = add(mul(out.normal, a), mul(s.normal, 1. - a));
            out.dull = out.dull * a + s.dull * (1. - a);
            out.hair = if len(s.hair) > 0. { mul(s.hair, 1. - a) } else { mul(out.hair, a) };
            (out.clear, out.veil, out.shade) = (out.clear + s.clear, out.veil + s.veil, [out.shade[0] + s.shade[0], out.shade[1] + s.shade[1]]);
        }
    }

    /// Adds what the light with a shape on a path's way gives it; how much of what is behind that lets through.
    #[inline(never)]
    fn glowing(&self, g: &crate::fx::Glows, t: &mut Way, far: f32, out: &mut Seen, rules: &Rules, when: f32) -> f32 {
        let (o, d, pin) = (t.o, t.d, t.pin.take());
        let through = |x: f32| self.air.as_ref().map_or(1., |a| a.lets(o, d, x));
        let dim: Option<crate::fx::glow::Dim> = self.air.is_some().then_some(&through);
        let (l, lets) = match &t.last {
            None => g.along(o, d, far, when, pin, dim),
            Some(_) if t.through => if rules.caustics { g.along(o, d, far, when, None, dim) } else { ([0.; 3], 1.) },
            // What is all but a mirror shows it as it is; the rest, as much of it as was not aimed for.
            Some((_, odds, pdf)) if *pdf > CLEAR => {
                let coarse = g.share(o, d, far, odds, *pdf, None);
                if coarse == [0.; 3] { ([0.; 3], 1.) } else { g.along(o, d, far, when, None, dim) }
            }
            Some((_, odds, pdf)) => (g.share(o, d, far, odds, *pdf, dim), 1.),
        };
        let l = mul(by(t.keep, l), if t.glance && t.last.is_none() { GLANCED } else { 1. });
        if t.eye {
            out.air = add(out.air, l);
        } else {
            out.light = add(out.light, if t.bounced > 1 || (t.bounced == 1 && t.through) { dimmed(l, rules.clamp) } else { l });
        }
        lets
    }

    /// `past`: what the eye sees through the first thin cloth on its way, and how much of the cloth it sees.
    fn going(&self, mut t: Way, out: &mut Seen, rules: &Rules, r: &mut Sampler, places: &mut Option<&mut Vec<Place>>, past: &mut Option<(Box<Seen>, f32)>) {
        for depth in t.depth..rules.depth {
            t.depth = depth + 1;
            let (o, d) = (t.o, t.d);
            let hit = self.hit(o, d, t.eye, t.combed.is_some(), r);
            if depth == 0 && t.eye { out.of = hit.map_or(0, |h| self.faces[h.tri as usize].mat + 1) }
            let far = hit.map_or(f32::MAX, |h| h.t);
            if let Some((color, per, m)) = t.inside.last().and_then(|m| { let m = &self.mats[m as usize]; m.water.as_ref().and_then(|w| w.murk).map(|(c, p)| (c, p, m)) }) {
                let go = -(1. - r.one()).max(1e-7).ln() / per;
                if go < far {
                    // Met by what is in the water: as a matte thing that lies there, open to above.
                    t.keep = std::array::from_fn(|k| t.keep[k] * (-m.absorb[k] * go).exp() * color[k]);
                    let up = [0., 0., 1.];
                    let p = add(o, mul(d, go));
                    let pt = Point { at: p, ng: up, ns: up, across: frame(up), s: Surface::matte([1.; 3]), emit: [0.; 3], front: true, mat: 0, lift: p, nv: up, wide: 0., soft: 0. };
                    if !t.told { t.told = true; out.color = t.keep; out.normal = up }
                    let odds = self.lights.odds(p, Some(up));
                    t.bounced += 1;
                    let l = by(t.keep, self.aimed(&pt, pt.near(mul(d, -1.)), &odds, rules, r));
                    out.light = add(out.light, dimmed(l, rules.clamp));
                    let w = cosine(r.two());
                    (t.o, t.d) = (p, pt.world(w));
                    t.last = Some((p, odds, w[2] * std::f32::consts::FRAC_1_PI));
                    (t.eye, t.past, t.through, t.least, t.parting) = (false, false, false, 0.25, 1.);
                    continue;
                }
            }
            // Glass takes its colour from how far light went in it.
            if let Some(m) = t.inside.last().map(|m| &self.mats[m as usize]) {
                if far < f32::MAX && m.absorb != [0.; 3] {
                    t.keep = std::array::from_fn(|k| t.keep[k] * (-m.absorb[k] * far).exp());
                }
            }
            let floor = self.catch.filter(|c| d[2] < 0. && o[2] > c.z && (c.z - o[2]) / d[2] < far);
            let far = floor.map_or(far, |c| (c.z - o[2]) / d[2]);
            // Hair before all that. What comes from a hair goes past the others, with what they leave of it.
            let strand = match (&self.hair, t.combed.take()) {
                (Some(h), Some(k)) => {
                    let n = h.many(o, d, far, r.one(), 0.);
                    t.keep = std::array::from_fn(|i| t.keep[i] * (n * k[i]).exp());
                    None
                }
                (Some(h), None) => h.first(o, d, 0., far).map(|m| (h, m)),
                _ => None,
            };
            let far = strand.as_ref().map_or(far, |s| s.1.t);
            let floor = floor.filter(|_| strand.is_none());
            t.apart += t.parting * far;
            t.gone += far;
            if let Some(w) = self.wide.as_ref().filter(|_| t.eye && t.inside.n == 0) {
                let (lets, light) = w.along(o, d, far);
                out.air = add(out.air, by(t.keep, light));
                t.keep = mul(t.keep, lets);
                t.veil *= lets;
            }
            let hides = self.glows.as_ref().filter(|_| t.inside.n == 0).map_or(1., |g| self.glowing(g, &mut t, far, out, rules, r.when));
            if let Some(air) = self.air.as_ref().filter(|a| a.ready() && t.inside.n == 0) {
                let who = match &t.last {
                    _ if t.eye => Who::Eye,
                    None => Who::Path(Fire::All),
                    Some(_) if t.through => Who::Path(if rules.caustics { Fire::All } else { Fire::None }),
                    Some((_, odds, pdf)) => Who::Path(Fire::Share(odds, *pdf)),
                };
                let way = air.along(o, d, far, who, r.one());
                if way.fire != [0.; 3] {
                    let l = by(t.keep, way.fire);
                    out.light = add(out.light, if t.bounced > 1 || (t.bounced == 1 && t.through) { dimmed(l, rules.clamp) } else { l });
                }
                let l = by(t.keep, way.light);
                if t.eye {
                    out.air = add(out.air, l);
                } else {
                    out.light = add(out.light, dimmed(l, rules.clamp));
                }
                t.keep = mul(t.keep, way.lets);
                t.veil *= way.lets;
            }
            if hides < 1. {
                t.keep = mul(t.keep, hides);
                t.veil *= hides;
            }
            // Light met on the way: all of it where none was aimed for, its share where some was.
            let mut found = [0f32; 3];
            let share = |chance: f32| match &t.last {
                None => 1.,
                Some(_) if t.through => if rules.caustics { 1. } else { 0. },
                Some((_, o, pdf)) => weigh(*pdf, chance * o.aims as f32),
            };
            if !t.eye || self.lights.list.iter().any(|l| l.seen) {
                let odds = t.last.as_ref().filter(|_| !t.through);
                self.lights.met(o, d, far, t.eye, odds.map(|l| &l.1), |g, c| {
                    let w = share(c);
                    (0..3).for_each(|k| found[k] += g[k] * w);
                });
            }
            let lit = |out: &mut Seen, l: V3| {
                let mut l = by(t.keep, l);
                if t.bounced > 1 || (t.bounced == 1 && t.through) {
                    l = dimmed(l, rules.clamp);
                }
                out.light = add(out.light, l);
            };
            lit(out, found);
            if let Some((h, m)) = strand {
                if !self.strand(h, &m, None, &mut t, out, rules, r) {
                    return;
                }
                if h.exact { continue }
                // What a dark hair gets by way of something bright beside it is little: one path in many with much of it is a speck.
                return self.go(t, out, &Rules { clamp: rules.clamp * 0.1, ..*rules }, r, places);
            }
            if let Some(c) = floor {
                let p = add(o, mul(d, far));
                if t.eye || (t.past && !rules.world) {
                    let s = self.shaded(p, r);
                    let w = lum(t.keep);
                    out.shade = [out.shade[0] + s[0] * w, out.shade[1] + s[1] * w];
                    self.behind(out, t.keep, t.veil, d, rules, !t.told);
                    return;
                }
                // To the rest it is a grey floor.
                let mut pt = Point { at: p, ng: [0., 0., 1.], ns: [0., 0., 1.], across: [[1., 0., 0.], [0., 1., 0.]], s: Surface::matte([c.color; 3]), emit: [0.; 3], front: true, mat: 0, lift: p, nv: [0., 0., 1.], wide: 0., soft: 0. };
                pt.s.alpha = 1.;
                if let Some(l) = self.known(&pt, &t, r, places) {
                    out.light = add(out.light, mul(by(t.keep, l), c.color));
                    return;
                }
                let odds = self.lights.odds(p, Some([0., 0., 1.]));
                t.bounced += 1;
                let l = by(t.keep, self.aimed(&pt, pt.near(mul(d, -1.)), &odds, rules, r));
                out.light = add(out.light, dimmed(l, rules.clamp));
                let w = cosine(r.two());
                t.keep = mul(t.keep, c.color);
                (t.o, t.d) = (off(p, [0., 0., 1.]), w);
                t.last = Some((p, odds, w[2] * std::f32::consts::FRAC_1_PI));
                (t.through, t.least, t.parting) = (false, 0.25, 1.);
                continue;
            }
            let Some(h) = hit else {
                if t.eye || (t.past && !rules.world) {
                    self.behind(out, t.keep, t.veil, d, rules, !t.told);
                } else {
                    let w = match &t.last {
                        // An even world is aimed for by none, so all that find it bring it, past glass too, but
                        // for hair, which has it already.
                        Some((_, _, pdf)) if self.lights.world.even.is_some() && *pdf <= 0. && self.hair.as_ref().is_some_and(|h| !h.exact) => 0.,
                        Some(_) if self.lights.world.even.is_some() => 1.,
                        Some((_, odds, _)) if !t.through => share(self.lights.world_chance(odds, d)),
                        _ => share(0.),
                    };
                    lit(out, mul(self.lights.world.see(d), w));
                }
                return;
            };
            let face = &self.faces[h.tri as usize];
            if t.first {
                out.subject = face.subject as u32 as f32;
                t.first = false;
            }
            // A strip of hair is lit as the hair it shows.
            if let Some((hair, kind)) = self.hair.as_ref().zip(self.mats[face.mat as usize].strips.and_then(|s| s.kind)) {
                let (m, on) = self.strip(&h, kind, r);
                if !self.strand(hair, &m, Some(on), &mut t, out, rules, r) { return }
                return self.go(t, out, &Rules { clamp: rules.clamp * 0.1, ..*rules }, r, places);
            }
            let mut p = self.point(d, &h, &t.inside, t.least, r.when, self.breadth(t.gone) + t.apart, t.bounced > 0);
            // How much of what the eye meets here is this.
            let mut shows = 1.;
            if t.eye && self.mats[face.mat as usize].over > 0. {
                let a = self.mats[face.mat as usize].there_on(uv(face.uv, &h), || marks4(face, &h), self.breadth(h.t), || self.slant(&h, d, r.when));
                if a < 1. {
                    let mut s = Box::new(Seen::default());
                    self.go(Way { o: p.start(d), keep: mul(t.keep, 1. - a), ..t.clone() }, &mut s, rules, &mut r.aside(2), places);
                    *past = Some((s, a));
                    shows = a;
                }
            }
            let v = p.near(mul(d, -1.));
            if most(p.emit) > 0. {
                let lamp = self.lights.lamp(face.group, h.of);
                let w = match &t.last {
                    Some((from, odds, _)) if !t.through && lamp != u32::MAX => {
                        let to = sub(p.at, *from);
                        share(self.lights.group_chance(odds, *from, lamp as usize, len(to), dot(d, p.ng)) * self.shrunk(h.tri, &self.corners(h.tri, r.when)).unwrap_or(1.))
                    }
                    // One no path aims for is found by all that come.
                    _ if lamp == u32::MAX => 1.,
                    _ => share(0.),
                };
                lit(out, mul(p.emit, w * shows));
                if t.eye {
                    let g = by(t.keep, mul(p.emit, shows / most(p.emit).max(1.)));
                    out.glow = add(out.glow, g);
                }
            }
            if shows < 1. {
                // From here on it is a cloth seen: what is behind it is the other path's.
                t.keep = mul(t.keep, shows);
                t.past = false;
            }
            // Glass the eye looks through: nothing is aimed for, so what is behind it is as it is bent.
            let clear = p.s.glass > 0. && (p.s.alpha < 0.1 || t.through || (t.last.is_some() && !rules.caustics));
            if !t.told && !(clear && p.s.glass > 0.5) {
                t.told = true;
                let c = if most(p.emit) > 0. { p.emit.map(|e| e.min(1.)) } else { add(mul(p.s.color, 1. - p.s.coat * 0.04), [p.s.shine; 3]).map(|c| c.min(1.)) };
                out.color = by(t.keep, c);
                (out.normal, out.dull) = (p.ns, p.s.alpha.sqrt());
            }
            let mat = &self.mats[p.mat as usize];
            // What falls on its matte part is known already, from others that came here: only its shine goes on.
            if !t.eye && p.front && p.soft <= 0. && mat.over <= 0. {
                let (matte, rest) = p.s.halves(v[2]);
                if most(matte) > 0. {
                    if let Some(l) = self.known(&p, &t, r, places) {
                        out.light = add(out.light, by(t.keep, by(l, matte)));
                        let go = rest.clamp(0.05, 1.);
                        if rest <= 0. || r.one() >= go {
                            return;
                        }
                        t.keep = mul(t.keep, 1. / go);
                        p.s.bare = true;
                    }
                }
            }
            // Clear glass near the eye: what is behind it always, and what it mirrors far more often than it does.
            if t.splits > 0 && t.parting <= 0. && p.s.glass >= 1. && p.s.alpha < super::surface::MIRROR && p.s.coat <= 0. {
                let f = p.s.split(v[2]);
                t.splits -= 1;
                if f < 1. {
                    let mut r = r.aside(1);
                    let often = (most(t.keep) * f * OFTEN).min(1.);
                    if r.one() < often {
                        if let Some(b) = p.s.bounce(v, 0.5, [0.; 2], 0., None) {
                            let mut back = Way { keep: mul(t.keep, f / often), told: true, glance: true, ..t.clone() };
                            if self.sent(&mut back, &p, b, None, clear) {
                                self.go(back, out, rules, &mut r, places);
                            }
                        }
                    }
                    let Some(b) = p.s.bounce(v, 0.5, [0.; 2], 1., None) else { return };
                    t.keep = mul(t.keep, 1. - f);
                    self.sent(&mut t, &p, b, None, clear);
                    continue;
                }
            }
            // Under a soft surface light wanders before it comes out again: its matte part is lit where that is, and only its shine here.
            let under = (p.soft > 0. && p.s.glass <= 0.).then(|| p.s.halves(v[2])).filter(|(matte, _)| most(*matte) > 0.).map(|(matte, rest)| {
                p.s.bare = true;
                (matte, if rest > 0. { (most(matte) / (most(matte) + rest)).clamp(0.1, 0.9) } else { 1. })
            });
            // Nor from inside glass, where every light is through a border that bends its way.
            let aims = !p.s.is_mirror() && !((clear || !p.front) && p.s.glass >= 1.);
            let mut odds = aims.then(|| self.lights.odds(p.at, if p.s.glass > 0. || p.s.over > 0. { None } else { Some(p.nv) }));
            // In a street of lamps some are behind walls: what the eye sees looks for more than one.
            if let Some(o) = odds.as_mut().filter(|_| t.bounced == 0 && self.lights.many()) { o.aims = 4 }
            if let Some(o) = &odds {
                let l = by(t.keep, self.aimed(&p, v, o, rules, r));
                out.light = add(out.light, if t.bounced > 0 { dimmed(l, rules.clamp) } else { l });
            }
            let (mut pick, u, side) = (r.one(), r.two(), r.one());
            let mut wanders = None;
            if let Some((matte, often)) = under {
                if pick < often {
                    wanders = Some(mul(matte, 1. / often));
                } else {
                    pick = (pick - often) / (1. - often);
                    t.keep = mul(t.keep, 1. / (1. - often));
                }
            }
            let goes = match wanders {
                Some(matte) => self.under(&mut t, &p, matte, out, rules, r),
                None => {
                    let Some(b) = p.s.bounce(v, pick, u, side, mat.table.as_deref()) else { return };
                    self.sent(&mut t, &p, b, odds, clear)
                }
            };
            if !goes {
                return;
            }
            if depth > 3 {
                let go = most(t.keep).clamp(0.02, 0.95);
                if r.one() >= go {
                    return;
                }
                t.keep = mul(t.keep, 1. / go);
            }
        }
    }

    /// Sends a path on from a point the way it bounced; false when it ends there.
    fn sent(&self, t: &mut Way, p: &Point, b: Bounce, odds: Option<Odds>, clear: bool) -> bool {
        let mut way = p.world(b.way);
        // A smooth side can send light into a flat face it should leave by: it leaves it all the same.
        let slant = dot(way, p.ng);
        let on = b.way[2] > 0.;
        let mut pdf = b.pdf;
        // On what is smooth over its flats, lights are found by aiming alone where the two do not agree.
        let round = on && p.wide > 0.;
        if round && (slant <= 0. || dot(way, p.nv) <= 0.) { pdf = pdf.min(1e-6) }
        if on != (slant > 0.) {
            way = unit(sub(way, mul(p.ng, 2. * slant)));
            if !round { pdf = 0. }
        }
        t.keep = by(t.keep, b.keep);
        t.past &= b.glass && !on;
        if !on && !p.s.thin && b.glass {
            if p.front { t.inside.put(p.mat) } else { t.inside.take(p.mat) }
        }
        if b.glass && clear {
            // Still the same look, or the same aim, gone on through it. Past a flat pane that finds what aiming does, and they share it.
            if on || !self.mats[p.mat as usize].pane() { t.through = t.last.is_some() }
            t.eye &= !on;
        } else {
            (t.eye, t.through) = (false, false);
            // A mirror's way: nothing else could have found what is there.
            t.last = odds.filter(|_| pdf > 0. && (on || !b.glass)).map(|o| (p.at, o, pdf));
            t.bounced += 1;
            // A shine seen in a matte thing is blurred: sharp, it would be a speck.
            t.least = t.least.max(if b.alpha >= 1. { 0.12 } else { b.alpha * 0.5 });
            t.parting = t.parting.max(b.alpha);
        }
        (t.o, t.d) = (p.start(way), way);
        true
    }

    /// Sends a path on under a soft surface, from where it comes out again; false when it does not. `matte`: what
    /// its matte part gives back.
    fn under(&self, t: &mut Way, p: &Point, matte: V3, out: &mut Seen, rules: &Rules, r: &mut Sampler) -> bool {
        let Some(Out { at: q, n, flat, wide, keep: k }) = self.wander(p, p.s.color, p.soft, r) else { return false };
        // The lines of a face and a palm are in its picture: near where it went in it comes out leaning as they do there.
        // What went under does not come out square to the wall of a crease: less of a steep lean than of a slight one.
        let lean = sub(p.ns, p.nv);
        let leant = unit(add(n, mul(lean, (-len(sub(q, p.at)) / p.soft).exp() / (1. + len(lean)))));
        let n = if dot(leant, n) > 0.1 { leant } else { n };
        // Its colour is in what it gives back; what comes out has it from the way it went.
        t.keep = std::array::from_fn(|i| t.keep[i] * matte[i] / p.s.color[i].max(1e-4) * k[i]);
        t.past = false;
        // It starts off the face it came out of, by that one's own way: by a smooth side that leans it would start under it.
        let pt = Point { at: q, ng: flat, ns: n, across: frame(n), s: Surface::matte([1.; 3]), emit: [0.; 3], front: true, mat: p.mat, lift: q, nv: n, wide, soft: 0. };
        let odds = self.lights.odds(q, Some(n));
        out.light = add(out.light, by(t.keep, self.aimed(&pt, [0., 0., 1.], &odds, rules, r)));
        let w = cosine(r.two());
        let way = pt.world(w);
        let slant = dot(way, flat);
        (t.o, t.d) = (off(q, flat), if slant > 0. { way } else { sub(way, mul(flat, 2. * slant)) });
        // What smooth sides send into the flat finds lights by aiming alone, as in `sent`.
        t.last = Some((q, odds, if slant > 0. { w[2] * std::f32::consts::FRAC_1_PI } else { 1e-6 }));
        (t.eye, t.through, t.least, t.bounced, t.parting) = (false, false, 0.25, t.bounced + 1, 1.);
        true
    }

    /// The light others found to fall on a matte place, when the pool has it and this path is not so
    /// near that a patch of it would show; tells of the place where places are asked for.
    fn known(&self, p: &Point, t: &Way, r: &mut Sampler, places: &mut Option<&mut Vec<Place>>) -> Option<V3> {
        let pool = self.pool.as_ref()?;
        if t.apart < pool.wide(p.at) * 1.5 {
            return None;
        }
        if let Some(l) = places.as_mut().filter(|l| l.len() < PLACES) {
            l.push(Place { at: p.at, n: p.ns, lift: p.lift, inside: t.inside });
        }
        pool.at(p.at, p.ns, &p.across, r.two())
    }

    /// The eye's ray that met nothing: what is behind shows, stained by any glass on the way.
    fn behind(&self, out: &mut Seen, keep: V3, veil: f32, d: V3, rules: &Rules, plain: bool) {
        if rules.world {
            out.light = add(out.light, by(keep, self.plate.as_ref().and_then(|p| p.see(d)).unwrap_or_else(|| self.lights.world.see(d))));
        } else {
            // One number says how much shows, for all colours: the rest of the stain is drawn on,
            // as it would look on what is said to be behind.
            let least = keep[0].min(keep[1]).min(keep[2]);
            out.clear += least / veil.max(1e-4);
            out.veil += least;
            out.light = add(out.light, by(sub(keep, [least; 3]), rules.behind));
        }
        if plain {
            out.color = add(out.color, keep);
        }
    }

    /// Light under a surface: it goes in, is thrown about by what is there, and comes out somewhere
    /// near. How far it goes and how much is left are made so that an even light gives back `color`
    /// (Kulla and Conty 2017).
    fn wander(&self, p: &Point, color: V3, soft: f32, r: &mut Sampler) -> Option<Out> {
        let c = color.map(|c| c.clamp(0.002, 0.995));
        let left = c.map(|a| 1. - (-5.09406 * a + 2.61188 * a * a - 4.31805 * a * a * a).exp());
        // Red goes further than blue in skin and wax: each colour as far as it is bright.
        let far = c.map(|a| soft * (0.25 + 0.75 * a) / (1.9 - a + 3.5 * (a - 0.8) * (a - 0.8)));
        let mut keep = [1f32; 3];
        let mut d = p.world(mul(cosine(r.two()), -1.));
        // By the wall of a crease in its picture some ways in lead out of the skin itself: a walk that began so would be lost.
        let up = dot(d, p.ng);
        if up > 0. { d = sub(d, mul(p.ng, 2. * up)) }
        let mut o = off(p.at, mul(p.ng, -1.));
        // How many more sheets of its own it is under than the one it came by.
        let mut more = 0u32;
        for step in 0..96 {
            let u = r.two();
            // One colour chooses how far; the others are weighed against it.
            let sum = keep[0] + keep[1] + keep[2];
            let mut pick = r.one() * sum;
            let mut k = 2;
            for (i, x) in keep.iter().enumerate() {
                if pick < *x {
                    k = i;
                    break;
                }
                pick -= x;
            }
            let odds = keep.map(|x| x / sum);
            let t = -(1. - u[0]).max(1e-7).ln() * far[k];
            // Out through its own skin, or from inside through that of another stuff light goes about in: a head and the body it sits on
            // are one flesh, and no line is where they meet.
            let hit = self.first(o, d, t, r.when, |m| {
                let k = self.faces[m.tri as usize].mat;
                k == p.mat || self.mats[k as usize].soft > 0. && { let [a, b, c] = self.corners_of(m, r.when); dot(cross(sub(b, a), sub(c, a)), d) > 0. }
            });
            let gone = hit.map_or(t, |h| h.t);
            let e: V3 = std::array::from_fn(|i| (-gone / far[i]).exp());
            if let Some(h) = hit {
                let all: f32 = (0..3).map(|i| odds[i] * e[i]).sum();
                keep = std::array::from_fn(|i| keep[i] * e[i] / all.max(1e-9));
                let [a, b, c] = self.corners_of(&h, r.when);
                let face = cross(sub(b, a), sub(c, a));
                let at = add(a, add(mul(sub(b, a), h.u), mul(sub(c, a), h.v)));
                let f = &self.faces[h.tri as usize];
                // A bent arm's skin lies within itself: in through a second sheet, and out through it again, is not out of the arm.
                let goes = (dot(face, d) > 0.) == p.front;
                if f.mat == p.mat && (!goes || more > 0) {
                    more = if goes { more - 1 } else { more + 1 };
                    let on = unit(face);
                    o = off(at, if dot(on, d) < 0. { mul(on, -1.) } else { on });
                    continue;
                }
                if f.mat != p.mat {
                    // It has the color of where it comes out.
                    let m = &self.mats[f.mat as usize];
                    let own = if m.color_map.is_some() { m.read(uv(f.uv, &h), [1.; 3], 1.5, 0., f32::MAX).surface.color } else { m.color };
                    keep = std::array::from_fn(|i| keep[i] * (own[i] / color[i].clamp(0.002, 0.995)).min(8.));
                }
                let normal = self.ways_of(&h, r.when);
                let w = 1. - h.u - h.v;
                let mut n = unit(std::array::from_fn(|i| normal[0][i] * w + normal[1][i] * h.u + normal[2][i] * h.v));
                // Out is the way it goes through the face, whatever its smooth side leans to: a bent elbow's leans far.
                if (dot(face, d) < 0.) != (dot(face, n) < 0.) {
                    n = mul(n, -1.);
                }
                let out = unit(face);
                let wide = len(sub(b, a)).max(len(sub(c, a))).max(len(sub(c, b)));
                return Some(Out { at, n, flat: if dot(out, d) < 0. { mul(out, -1.) } else { out }, wide, keep });
            }
            let all: f32 = (0..3).map(|i| odds[i] * e[i] / far[i]).sum();
            keep = std::array::from_fn(|i| keep[i] * left[i] * e[i] / far[i] / all.max(1e-9));
            if step > 8 {
                let go = most(keep).clamp(0.05, 1.);
                if r.one() >= go {
                    return None;
                }
                keep = mul(keep, 1. / go);
            }
            o = add(o, mul(d, t));
            d = ball(r.two());
        }
        None
    }
}

fn uv(t: [[f32; 2]; 3], m: &Met) -> [f32; 2] {
    let w = 1. - m.u - m.v;
    [t[0][0] * w + t[1][0] * m.u + t[2][0] * m.v, t[0][1] * w + t[1][1] * m.u + t[2][1] * m.v]
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::fluid::Cloud;
    use crate::render::light::World;
    use crate::render::scene::Scene;
    use crate::render::volume::{Air, Puff};

    /// A flame leaning over, thin above, with nothing burning in the middle of it, a metre high.
    fn flame() -> Air {
        let (n, step) = ([40usize, 40, 72], 1. / 72.);
        let place = |i: usize| -> V3 { [((i % n[0]) as f32 - 19.5) * step, ((i / n[0] % n[1]) as f32 - 19.5) * step, ((i / (n[0] * n[1])) as f32 + 0.5) * step] };
        let some: Vec<[f32; 2]> = (0..n.iter().product()).map(|i| {
            let p = place(i);
            let r = (p[0] - 0.12 * p[2] * p[2]).hypot(p[1]) / (0.13 * (1. - p[2]).max(0.) + 0.01);
            let hole = len(sub(p, [0.02, 0., 0.3])) / 0.05;
            let t = (1. - r * r).max(0.) * (hole - 0.5).clamp(0., 1.);
            [t, (1. - 0.5 * r).clamp(0., 1.)]
        }).collect();
        let cloud = Cloud { n, lo: [-20. * step, -20. * step, 0.], step, thick: some.iter().map(|s| s[0]).collect(), heat: some.iter().map(|s| s[1]).collect(), ..Default::default() }.blocked();
        Air::new(None, vec![Puff { cloud: cloud.into(), at: [0.; 3], size: 1., thick: 6., color: [0.2; 3], ahead: 0.3, fire: [[1., 0.8, 0.4], [1., 0.3, 0.05]], glow: 3. }], 1.).unlit()
    }

    /// The light of a fire on what is by it, in it and far from it, aimed for and met by chance, is what is found
    /// by looking every way; and it is found with far less noise.
    #[test]
    fn fire_lights_a_place_by_its_own_shape() {
        let (mut lights, mut air) = (Vec::new(), flame());
        air.lamps(&mut lights, 26);
        assert_eq!(lights.len(), 1);
        // Something far below, for there to be a scene.
        let far = relay_mesh::Mesh::from_triangles(vec![[0., 0., -900.], [1., 0., -900.], [0., 1., -900.]], &[[0, 1, 2]]);
        let mats = [crate::render::material::Material::default().ready()];
        let mut scene = Scene::new(&[crate::render::scene::Thing { mesh: &far, mats: &mats, xf: relay_mesh::math::Xf::IDENTITY, seen: true, subject: true, many: &[] }], lights, World::even([0.; 3]).into(), None);
        scene.air = Some(Box::new(air));
        let rules = Rules { depth: 1, caustics: false, clamp: 1e9, world: false, behind: [0.; 3] };
        for (what, at, n) in [("a wall a hand off", [-0.2, 0., 0.4], [1., 0., 0.]), ("a wall that touches it", [-0.1, 0., 0.25], [1., 0., 0.]), ("the floor", [0.3, 0.1, 0.], [0., 0., 1.]), ("in it", [0.01, 0.02, 0.15], [0., 0., 1.]), ("far off", [2., 1.5, 0.2], unit([-1., -0.6, 0.2])), ("aslant", [-0.5, 0., 0.5], unit([0.1, 1., 0.]))] {
            let p = Place { at, n, lift: at, inside: Inside::default() };
            let run = |far: bool, many: u32| {
                let (mut sum, mut square) = (0f64, 0f64);
                for i in 0..many {
                    let mut r = Sampler::new(5 + (i >> 14), 6, 7, i);
                    let l = if far {
                        let [a, b] = frame(n);
                        let w = cosine(r.two());
                        let d = add(add(mul(a, w[0]), mul(b, w[1])), mul(n, w[2]));
                        lum(scene.air.as_ref().unwrap().along(off(at, n), d, f32::MAX, Who::Eye, r.one()).light)
                    } else { lum(scene.falls(&p, &rules, &mut r)) } as f64;
                    (sum, square) = (sum + l, square + l * l);
                }
                let mean = sum / many as f64;
                (mean, (square / many as f64 - mean * mean).max(0.).sqrt() / mean)
            };
            let ((a, spread), (b, blind)) = (run(false, 1 << 13), run(true, 1 << 18));
            println!("{what}: {a:.4} aimed, {b:.4} looked; a sample is {spread:.2} off, and {blind:.2} by looking");
            assert!((a / b - 1.).abs() < 0.04, "{what}: {a} aimed, {b} looked");
        }
    }
}
