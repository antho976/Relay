//! One path of light, from the eye back to what lit it.
//!
//! At each surface a light is aimed for and a way on is chosen, each weighed by the chance the
//! other had of finding the same light. What is seen through glass is another matter: a shadow ray
//! goes straight on through it, stained by its colour, rather than bent. So a thing in a glass
//! case is lit as cleanly as one outside it, and glass throws a tinted shadow and not a black one;
//! what is lost is light gathered by a lens (`caustics` finds it, slowly).

use super::light::Odds;
use super::sample::{ball, cosine, Sampler};
use super::scene::Scene;
use super::surface::{fresnel, frame, Surface};
use relay_mesh::bvh::Met;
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
    /// Light the surface itself gives, no brighter than white.
    pub glow: V3,
}

fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

fn by(a: V3, b: V3) -> V3 {
    [a[0] * b[0], a[1] * b[1], a[2] * b[2]]
}

fn most(c: V3) -> f32 {
    c[0].max(c[1]).max(c[2])
}

/// The chance squared over both chances squared.
fn weigh(a: f32, b: f32) -> f32 {
    let (a, b) = (a * a, b * b);
    if a + b > 0. { a / (a + b) } else { 0. }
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
}

impl Point {
    fn near(&self, w: V3) -> V3 {
        [dot(w, self.across[0]), dot(w, self.across[1]), dot(w, self.ns)]
    }

    fn world(&self, w: V3) -> V3 {
        add(add(mul(self.across[0], w[0]), mul(self.across[1], w[1])), mul(self.ns, w[2]))
    }

    fn start(&self, way: V3) -> V3 {
        if dot(way, self.ng) >= 0. { off(self.at, self.ng) } else { off(self.at, mul(self.ng, -1.)) }
    }
}

impl Scene {
    fn hit(&self, o: V3, d: V3, camera: bool, r: &mut Sampler) -> Option<Met> {
        if !self.asks {
            return self.tree.first(o, d, f32::MAX, |_| true);
        }
        let pick = r.one();
        self.tree.first(o, d, f32::MAX, |m| {
            let f = &self.faces[m.tri as usize];
            if camera && !f.seen {
                return false;
            }
            let mat = &self.mats[f.mat as usize];
            if mat.holes == super::material::Holes::None {
                return true;
            }
            // Its own chance for each face, so two sheets of leaves do not fail together.
            let a = mat.there(uv(f.uv, m));
            a >= 1. || a > (pick + (m.tri.wrapping_mul(0x9e37_79b9) >> 8) as f32 / 16_777_216.).fract()
        })
    }

    /// What of a light gets from `o` along `d`, and whether glass was on the way.
    fn open(&self, o: V3, d: V3, far: f32, caustics: bool) -> (V3, bool) {
        if let Some(c) = self.catch {
            if d[2] < 0. && o[2] > c.z && (o[2] - c.z) / -d[2] < far {
                return ([0.; 3], false);
            }
        }
        if !self.asks {
            return if self.tree.passes(o, d, far, |_| false) { ([1.; 3], false) } else { ([0.; 3], false) };
        }
        let (mut left, mut in_glass, mut glass) = ([1f32; 3], [0f32; 3], false);
        let free = self.tree.passes(o, d, far, |m| {
            let f = &self.faces[m.tri as usize];
            let mat = &self.mats[f.mat as usize];
            let mut lets = [0.; 3];
            if mat.glass > 0. && !caustics {
                glass = true;
                let [a, b, c] = self.tris[m.tri as usize];
                let c = dot(unit(cross(sub(b, a), sub(c, a))), d);
                let once = fresnel(c, mat.ior);
                let once = if mat.thin { 2. * once / (1. + once) } else { once };
                let color = if mat.color_map.is_some() { mat.read(uv(f.uv, m), [1.; 3], 1.5, 0.).surface.color } else { mat.color };
                lets = color.map(|c| (if mat.thin { c } else { c.sqrt() }) * (1. - once) * mat.glass);
                if !mat.thin {
                    (0..3).for_each(|k| in_glass[k] += mat.absorb[k] * if c < 0. { -m.t } else { m.t });
                }
            }
            let a = mat.there(uv(f.uv, m));
            (0..3).for_each(|k| left[k] *= 1. - a + a * lets[k]);
            most(left) > 1e-4
        });
        if !free {
            return ([0.; 3], glass);
        }
        (std::array::from_fn(|k| left[k] * (-in_glass[k].max(0.)).exp()), glass)
    }

    fn point(&self, d: V3, m: &Met, inside: &Inside, least: f32) -> Point {
        let f = &self.faces[m.tri as usize];
        let [a, b, third] = self.tris[m.tri as usize];
        let at = add(a, add(mul(sub(b, a), m.u), mul(sub(third, a), m.v)));
        let w = 1. - m.u - m.v;
        let face = unit(cross(sub(b, a), sub(third, a)));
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
        let read = mat.read(uv, color, ior, least);
        let mut ns = if f.flat { face } else { unit(std::array::from_fn(|k| f.normal[0][k] * w + f.normal[1][k] * m.u + f.normal[2][k] * m.v)) };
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
            let q: [V3; 3] = [up(a, f.normal[0]), up(b, f.normal[1]), up(third, f.normal[2])];
            std::array::from_fn(|k| q[0][k] * w + q[1][k] * m.u + q[2][k] * m.v)
        };
        Point { at, ng, ns, across: frame(ns), s: read.surface, emit: read.emit, front, mat: f.mat, lift }
    }

    /// Light aimed for from a point: what of it goes on towards the eye.
    fn aimed(&self, p: &Point, v: V3, odds: &Odds, rules: &Rules, r: &mut Sampler) -> V3 {
        let (pick, u) = (r.one(), r.two());
        let Some(f) = self.lights.aim(p.at, odds, pick, u) else { return [0.; 3] };
        let way = f.aim.way;
        let l = p.near(way);
        // Light must be on the same side of the flat face as of the smooth one.
        if l[2] * dot(way, p.ng) <= 0. {
            return [0.; 3];
        }
        // What comes through rough glass comes from so few ways that aiming all but never finds them:
        // that is left to the path that goes on through it.
        if l[2] < 0. {
            return [0.; 3];
        }
        let (answer, chance) = p.s.answer(v, l, self.mats[p.mat as usize].table.as_deref());
        if most(answer) <= 0. {
            return [0.; 3];
        }
        let mut glow = f.aim.glow;
        if let Some((_, tri, [b, c])) = f.on {
            let f = &self.faces[tri as usize];
            let m = &self.mats[f.mat as usize];
            if m.emit_map.is_some() {
                glow = m.read(uv(f.uv, &Met { t: 0., u: b, v: c, tri }), [1.; 3], 1.5, 0.).emit;
            }
        }
        let start = if dot(way, p.ng) > 0. { off(p.lift, p.ng) } else { off(p.at, mul(p.ng, -1.)) };
        let far = if f.aim.far == f32::MAX { f32::MAX } else { f.aim.far * 0.9998 };
        let (open, glass) = self.open(start, way, far, rules.caustics);
        // What a path finds past glass is not counted, so this has no other to share with.
        let k = if glass { 1. } else { weigh(f.aim.pdf, chance) } / f.aim.pdf;
        by(by(answer, glow), mul(open, k))
    }

    /// The light on the shadow floor at `p`, as it is and with nothing on it.
    fn shaded(&self, p: V3, r: &mut Sampler) -> [f32; 2] {
        let up = [0., 0., 1.];
        let odds = self.lights.odds(p, Some(up));
        let mut out = [0.; 2];
        for _ in 0..2 {
            let (pick, u) = (r.one(), r.two());
            let Some(f) = self.lights.aim(p, &odds, pick, u) else { continue };
            // What is lit by its own glow is no shadow: only lamps and the world count.
            if f.on.is_some() || f.aim.way[2] <= 0. {
                continue;
            }
            let k = lum(f.aim.glow) * f.aim.way[2] / f.aim.pdf;
            let far = if f.aim.far == f32::MAX { f32::MAX } else { f.aim.far * 0.9998 };
            out[1] += k;
            out[0] += k * lum(self.open(off(p, up), f.aim.way, far, false).0);
        }
        out
    }

    pub fn path(&self, mut o: V3, mut d: V3, rules: &Rules, r: &mut Sampler) -> Seen {
        let mut out = Seen::default();
        let mut keep = [1f32; 3];
        let mut inside = Inside::default();
        // The eye's own ray, or one that has only gone through clear things since.
        let mut eye = true;
        // It has only gone on through glass, clear or not: past it is what is behind the picture.
        let mut past = true;
        let mut first = true;
        let mut told = false;
        // Where lights were last aimed for from: the place, the odds, the chance of the way taken.
        let mut last: Option<(V3, Odds, f32)> = None;
        let mut through = false;
        let mut least = 0f32;
        let mut bounced = 0;
        for depth in 0..rules.depth {
            let hit = self.hit(o, d, eye, r);
            let far = hit.map_or(f32::MAX, |h| h.t);
            // Glass takes its colour from how far light went in it.
            if let Some(m) = inside.last().map(|m| &self.mats[m as usize]) {
                if far < f32::MAX && m.absorb != [0.; 3] {
                    keep = std::array::from_fn(|k| keep[k] * (-m.absorb[k] * far).exp());
                }
            }
            let floor = self.catch.filter(|c| d[2] < 0. && o[2] > c.z && (c.z - o[2]) / d[2] < far);
            let far = floor.map_or(far, |c| (c.z - o[2]) / d[2]);
            // Light met on the way: all of it where none was aimed for, its share where some was.
            let mut found = [0f32; 3];
            let share = |chance: f32| match &last {
                None => 1.,
                Some(_) if through => if rules.caustics { 1. } else { 0. },
                Some((_, _, pdf)) => weigh(*pdf, chance),
            };
            if !eye || self.lights.list.iter().any(|l| l.seen) {
                let odds = last.as_ref().filter(|_| !through);
                self.lights.met(o, d, far, eye, odds.map(|l| &l.1), |g, c| {
                    let w = share(c);
                    (0..3).for_each(|k| found[k] += g[k] * w);
                });
            }
            let lit = |out: &mut Seen, keep: V3, l: V3| {
                let mut l = by(keep, l);
                if bounced > 1 || (bounced == 1 && through) {
                    let m = most(l);
                    if m > rules.clamp {
                        l = mul(l, rules.clamp / m);
                    }
                }
                out.light = add(out.light, l);
            };
            lit(&mut out, keep, found);
            if let Some(c) = floor {
                let p = add(o, mul(d, far));
                if eye || (past && !rules.world) {
                    let s = self.shaded(p, r);
                    let w = lum(keep);
                    out.shade = [out.shade[0] + s[0] * w, out.shade[1] + s[1] * w];
                    self.behind(&mut out, keep, d, rules, !told);
                    return out;
                }
                // To the rest it is a grey floor.
                let odds = self.lights.odds(p, Some([0., 0., 1.]));
                let mut pt = Point { at: p, ng: [0., 0., 1.], ns: [0., 0., 1.], across: [[1., 0., 0.], [0., 1., 0.]], s: Surface::matte([c.color; 3]), emit: [0.; 3], front: true, mat: 0, lift: p };
                pt.s.alpha = 1.;
                let v = pt.near(mul(d, -1.));
                let l = self.aimed(&pt, v, &odds, rules, r);
                bounced += 1;
                let mut l = by(keep, l);
                let m = most(l);
                if m > rules.clamp {
                    l = mul(l, rules.clamp / m);
                }
                out.light = add(out.light, l);
                let w = cosine(r.two());
                keep = mul(keep, c.color);
                (o, d) = (off(p, [0., 0., 1.]), w);
                last = Some((p, odds, w[2] * std::f32::consts::FRAC_1_PI));
                (through, least) = (false, 0.25);
                continue;
            }
            let Some(h) = hit else {
                if eye || (past && !rules.world) {
                    self.behind(&mut out, keep, d, rules, !told);
                } else {
                    let w = match &last {
                        Some((_, odds, _)) if !through => share(self.lights.world_chance(odds, d)),
                        _ => share(0.),
                    };
                    lit(&mut out, keep, mul(self.lights.world.see(d), w));
                }
                return out;
            };
            let p = self.point(d, &h, &inside, least);
            let face = &self.faces[h.tri as usize];
            if first {
                out.subject = face.subject as u32 as f32;
                first = false;
            }
            let v = p.near(mul(d, -1.));
            if most(p.emit) > 0. {
                let w = match &last {
                    Some((from, odds, _)) if !through && face.group != u32::MAX => {
                        let to = sub(p.at, *from);
                        share(self.lights.group_chance(odds, face.group as usize, len(to), dot(d, p.ng)))
                    }
                    // One no path aims for is found by all that come.
                    _ if face.group == u32::MAX => 1.,
                    _ => share(0.),
                };
                lit(&mut out, keep, mul(p.emit, w));
                if eye {
                    let g = by(keep, mul(p.emit, 1. / most(p.emit).max(1.)));
                    out.glow = add(out.glow, g);
                }
            }
            // Glass the eye looks through: nothing is aimed for, so what is behind it is as it is bent.
            let clear = p.s.glass > 0. && (p.s.alpha < 0.1 || through || (last.is_some() && !rules.caustics));
            if !told && !(clear && p.s.glass > 0.5) {
                told = true;
                let c = if most(p.emit) > 0. { p.emit.map(|e| e.min(1.)) } else { add(mul(p.s.color, 1. - p.s.coat * 0.04), [p.s.shine; 3]).map(|c| c.min(1.)) };
                out.color = by(keep, c);
                out.normal = p.ns;
            }
            let mat = &self.mats[p.mat as usize];
            // Nor from inside glass, where every light is through a border that bends its way.
            let aims = !p.s.is_mirror() && !((clear || !p.front) && p.s.glass >= 1.);
            let mut odds = None;
            if aims {
                let o = self.lights.odds(p.at, if p.s.glass > 0. { None } else { Some(p.ng) });
                let l = self.aimed(&p, v, &o, rules, r);
                let mut l = by(keep, l);
                if bounced > 0 {
                    let m = most(l);
                    if m > rules.clamp {
                        l = mul(l, rules.clamp / m);
                    }
                }
                out.light = add(out.light, l);
                odds = Some(o);
            }
            let (pick, u, side) = (r.one(), r.two(), r.one());
            let Some(b) = p.s.bounce(v, pick, u, side, mat.table.as_deref()) else { return out };
            let mut way = p.world(b.way);
            // A smooth side can send light into a flat face it should leave by: it leaves it all the same.
            let slant = dot(way, p.ng);
            let on = b.way[2] > 0.;
            let mut pdf = b.pdf;
            if on != (slant > 0.) {
                way = unit(sub(way, mul(p.ng, 2. * slant)));
                pdf = 0.;
            }
            keep = by(keep, b.keep);
            past &= b.glass && !on;
            if !on && !p.s.thin {
                if p.front { inside.put(p.mat) } else { inside.take(p.mat) }
            }
            // Under a soft surface light wanders before it comes out again.
            if mat.soft > 0. && on && !b.glass && b.alpha >= 1. {
                match self.wander(&p, p.s.color, mat.soft, r) {
                    None => return out,
                    Some((q, n, k)) => {
                        // Its colour was in the bounce; what comes out has it from the way it went.
                        keep = std::array::from_fn(|i| keep[i] / p.s.color[i].max(1e-4) * k[i]);
                        let across = frame(n);
                        let pt = Point { at: q, ng: n, ns: n, across, s: Surface::matte([1.; 3]), emit: [0.; 3], front: true, mat: p.mat, lift: q };
                        let odds = self.lights.odds(q, Some(n));
                        let l = self.aimed(&pt, [0., 0., 1.], &odds, rules, r);
                        out.light = add(out.light, by(keep, l));
                        let w = cosine(r.two());
                        (o, d) = (off(q, n), pt.world(w));
                        last = Some((q, odds, w[2] * std::f32::consts::FRAC_1_PI));
                        (eye, through, least, bounced) = (false, false, 0.25, bounced + 1);
                        continue;
                    }
                }
            }
            if b.glass && clear {
                // Still the same look, or the same aim, gone on through it.
                through = last.is_some();
                if on {
                    eye = false;
                }
                eye &= !on;
            } else {
                eye = false;
                through = pdf <= 0. && last.is_some() && !aims;
                match odds {
                    Some(o) if pdf > 0. && on => last = Some((p.at, o, pdf)),
                    // A mirror's way: nothing else could have found what is there.
                    _ => {
                        last = None;
                        through = false;
                    }
                }
                bounced += 1;
                // A shine seen in a matte thing is blurred: sharp, it would be a speck.
                least = least.max(if b.alpha >= 1. { 0.12 } else { b.alpha * 0.5 });
            }
            if depth > 3 {
                let go = most(keep).clamp(0.02, 0.95);
                if r.one() >= go {
                    return out;
                }
                keep = mul(keep, 1. / go);
            }
            o = p.start(way);
            d = way;
        }
        out
    }

    /// The eye's ray that met nothing: what is behind shows, stained by any glass on the way.
    fn behind(&self, out: &mut Seen, keep: V3, d: V3, rules: &Rules, plain: bool) {
        if rules.world {
            out.light = add(out.light, by(keep, self.lights.world.see(d)));
        } else {
            // One number says how much shows, for all colours: the rest of the stain is drawn on,
            // as it would look on what is said to be behind.
            let least = keep[0].min(keep[1]).min(keep[2]);
            out.clear += least;
            out.light = add(out.light, by(sub(keep, [least; 3]), rules.behind));
        }
        if plain {
            out.color = add(out.color, keep);
        }
    }

    /// Light under a surface: it goes in, is thrown about by what is there, and comes out somewhere
    /// near. How far it goes and how much is left are made so that an even light gives back `color`
    /// (Kulla and Conty 2017).
    fn wander(&self, p: &Point, color: V3, soft: f32, r: &mut Sampler) -> Option<(V3, V3, V3)> {
        let c = color.map(|c| c.clamp(0.002, 0.995));
        let left = c.map(|a| 1. - (-5.09406 * a + 2.61188 * a * a - 4.31805 * a * a * a).exp());
        // Red goes further than blue in skin and wax: each colour as far as it is bright.
        let far = c.map(|a| soft * (0.25 + 0.75 * a) / (1.9 - a + 3.5 * (a - 0.8) * (a - 0.8)));
        let mut keep = [1f32; 3];
        let mut d = p.world(mul(cosine(r.two()), -1.));
        let mut o = off(p.at, mul(p.ng, -1.));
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
            let hit = self.tree.first(o, d, t, |m| self.faces[m.tri as usize].mat == p.mat);
            let gone = hit.map_or(t, |h| h.t);
            let e: V3 = std::array::from_fn(|i| (-gone / far[i]).exp());
            if let Some(h) = hit {
                let all: f32 = (0..3).map(|i| odds[i] * e[i]).sum();
                keep = std::array::from_fn(|i| keep[i] * e[i] / all.max(1e-9));
                let f = &self.faces[h.tri as usize];
                let [a, b, c] = self.tris[h.tri as usize];
                let at = add(a, add(mul(sub(b, a), h.u), mul(sub(c, a), h.v)));
                let w = 1. - h.u - h.v;
                let mut n = unit(std::array::from_fn(|i| f.normal[0][i] * w + f.normal[1][i] * h.u + f.normal[2][i] * h.v));
                if dot(n, d) < 0. {
                    n = mul(n, -1.);
                }
                return Some((at, n, keep));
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
