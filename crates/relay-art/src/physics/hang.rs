//! Chains, ropes and what hangs on them: put on a figure at rest, then swung through each of its
//! clips against its body. Bones are put in, one a few links, and keyed; a loop still closes.

use super::flesh::{limbs, Limb};
use super::m::*;
use super::shape::{Convex, Ground};
use super::thing::{Made, Thing};
use super::world::{Body, Heft, Joint, World, FREE};
use crate::engine::Built;
use crate::recipe::{AssetRecipe, Collide, Done, Part, RecipeError, Shape, Span, Spot, Uv};
use crate::rig::math::Trs;
use crate::rig::swing::{Chain, Said};
use crate::rig::{globals, hang_on, Clip, Figure, Hang, HANGS};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::Xf;
use relay_mesh::Mesh;
use serde::Serialize;
use std::sync::Arc;

/// `f.chain(...)`: what it is made of, where it hangs and what hangs on it.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Hung {
    pub name: String,
    pub at: Spot,
    /// Its other end, for one held at both.
    pub to: Option<Spot>,
    /// Round the neck, lying on the body.
    pub worn: bool,
    pub long: Option<f64>,
    pub of: Links,
    pub mat: String,
    pub strands: u32,
    /// How far from the middle of the load each strand holds it.
    pub spread: Option<f64>,
    pub load: Option<String>,
    pub load_at: Option<V>,
    pub made: Made,
    pub bones: Option<u32>,
    /// How freely it swings, 1 as such things do.
    pub swing: f64,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Links {
    /// Links this long.
    Ring(f64),
    /// A rope this thick, its radius.
    Rope(f64),
    /// An asset again and again: a bead, a link of one's own.
    Asset(String),
}

pub fn asks(h: &[Hung]) -> Vec<&String> {
    h.iter().flat_map(|h| h.load.iter().chain(match &h.of { Links::Asset(a) => Some(a), _ => None })).collect()
}

/// How far one link is from the next, by the length of a link: they lie in each other by two wires.
const PITCH: f64 = 0.62;
const WIRE: f64 = 0.1;

impl Hung {
    /// Its own links, or a rope laid straight down: an asset like any other.
    pub fn own(&self, long: f64) -> Option<AssetRecipe> {
        let (pts, r, seg, closed) = match self.of {
            Links::Asset(_) => return None,
            Links::Ring(l) => {
                let r = l * WIRE;
                let (round, half) = (l * 0.35 - r, l / 2. - r);
                let n = if l < 0.03 { 3 } else { 5 };
                let arc = |a0: f64, z: f64| (0..=n).map(move |i| { let a = a0 + std::f64::consts::PI * i as f64 / n as f64; [round * a.cos(), 0., z + round * a.sin()] });
                (arc(0., half - round).chain(arc(std::f64::consts::PI, round - half)).collect::<Vec<_>>(), r, if l < 0.03 { 6 } else { 8 }, true)
            }
            Links::Rope(r) => {
                let n = (long / 0.015).ceil().clamp(8., 200.) as usize;
                ((0..=n).map(|i| [0., 0., -long * i as f64 / n as f64]).collect(), r, 8, false)
            }
        };
        let shape = Shape::Tube { radii: vec![r; pts.len()], pts, seg, cap: true, closed };
        let part = Part { shape, mat: self.mat.clone(), inside: None, xf: Xf::IDENTITY, grain: 0, uv: Uv::Kept, uvscale: 1., wear_all: 0., offset: false, span: self.span.clone() };
        Some(AssetRecipe { name: format!("{}_link", self.name), parts: vec![part], hulls: Vec::new(), stuffs: Vec::new(), scenic: false, used: Vec::new(), done: Some(Done { collide: Collide::Hull, ao: 0., sharp: 50., lods: Vec::new(), shatter: None, tris: None, full: false }), texture: None, span: self.span.clone() })
    }
}

/// What hangs on a figure, for the figure and its sparser versions.
#[derive(Clone, Default)]
pub struct Hanged {
    pub joints: Vec<crate::rig::Joint>,
    /// The new joints' poses: a clip, a frame.
    pub clips: Vec<Vec<Vec<Trs>>>,
    /// What is worth saying of a clip.
    notes: Vec<Vec<String>>,
    looks: Vec<Look>,
    pub chains: Vec<Chain>,
    pub said: Vec<Said>,
}

/// Faces put on it, the material and pictures they came with, and the bones they hang on by their
/// place among the new ones.
#[derive(Clone)]
pub(super) struct Look { pub mesh: Mesh, pub hangs: Vec<Hang>, pub built: Arc<Built> }

impl Hanged {
    pub fn onto(&self, f: &mut Figure) {
        let first = f.joints.len();
        f.joints.extend(self.joints.iter().cloned());
        for (c, notes) in f.clips.iter_mut().zip(&self.notes) { c.physics.notes.extend(notes.iter().cloned()) }
        for (c, own) in f.clips.iter_mut().zip(&self.clips) { c.frames.iter_mut().zip(own).for_each(|(f, o)| f.extend(o)) }
        for l in &self.looks {
            let hangs = l.hangs.iter().map(|h| h.map(|(j, w)| if w > 0. { (j + first as u16, w) } else { (0, 0.) })).collect();
            super::bake::put_on(f, l.mesh.clone(), &l.built.finished.mats, hangs, l.built.finished.maps.as_ref(), &l.built.finished.name, &l.built.stuffs);
        }
        f.chains.extend(self.chains.iter().cloned());
        f.swung.extend(self.said.iter().cloned());
    }
}

/// How bones go through a clip: between its frames, and on past its ends when it loops.
struct Way { frames: Vec<Vec<Pose>>, looped: bool, lap: Pose }

fn pose(t: &Trs) -> Pose { Pose::new(wide(t.t), qnorm(t.r.map(f64::from))) }

impl Way {
    fn new(f: &Figure, c: &Clip, bones: &[usize]) -> Way {
        let mut root = Vec::new();
        let frames: Vec<Vec<Pose>> = c.frames.iter().map(|p| { let g = globals(&f.joints, p); root.push(pose(&g[0])); bones.iter().map(|b| pose(&g[*b])).collect() }).collect();
        let n = root.len();
        // A lap ends so far on from where it began, when the root goes with it.
        let lap = if c.looped && n > 1 { root[n - 1].then(&root[0].undo()) } else { Pose::HERE };
        Way { frames, looped: c.looped && n > 2, lap }
    }

    fn laps(&self, n: i64) -> Pose {
        let one = if n < 0 { self.lap.undo() } else { self.lap };
        (0..n.abs()).fold(Pose::HERE, |p, _| p.then(&one))
    }

    fn frame(&self, i: i64, b: usize) -> Pose {
        let last = self.frames.len() as i64 - 1;
        if !self.looped { return self.frames[i.clamp(0, last) as usize][b] }
        let p = self.frames[i.rem_euclid(last) as usize][b];
        match i.div_euclid(last) { 0 => p, n => self.laps(n).then(&p) }
    }

    /// At a time in frames, smooth through them.
    fn at(&self, t: f64, b: usize) -> Pose {
        let i = t.floor();
        let u = t - i;
        let p: [Pose; 4] = std::array::from_fn(|k| self.frame(i as i64 + k as i64 - 1, b));
        if u < 1e-9 { return p[1] }
        let w = [((2. - u) * u - 1.) * u / 2., ((3. * u - 5.) * u * u + 2.) / 2., ((4. - 3. * u) * u + 1.) * u / 2., (u - 1.) * u * u / 2.];
        let x = (0..4).fold(O, |s, k| mad(s, p[k].x, w[k]));
        let mut q = [0.; 4];
        for k in 0..4 {
            let s = if (0..4).map(|c| p[k].q[c] * p[1].q[c]).sum::<f64>() < 0. { -w[k] } else { w[k] };
            for c in 0..4 { q[c] += p[k].q[c] * s }
        }
        Pose::new(x, qnorm(q))
    }
}

/// Sent from where it is to where it is next in one step.
fn send(b: &mut Body, from: &Pose, to: &Pose, dt: f64) {
    b.at = *from;
    b.v = mul(sub(to.x, from.x), 1. / dt);
    b.w = mul(log(qmul(to.q, qinv(from.q))), 1. / dt);
}

/// A chain as bodies, at rest on the figure at rest.
#[derive(Clone)]
struct Rig {
    w: World,
    /// What holds it: a body, and a bone's place in the way with where on it.
    holds: Vec<(usize, usize, V)>,
    limbs: Vec<(usize, usize)>,
    strands: Vec<Vec<usize>>,
    /// The load, with its own origin from its middle.
    load: Option<(usize, V)>,
    /// How long each strand's bodies are.
    step: f64,
    bones: Vec<usize>,
    /// The bone it is all seen from, when it lies on the body, and the skin it lies on.
    seen: Option<usize>,
    skin: Option<Arc<Bvh>>,
    thick: f64,
    /// How much of its speed past the body's own goes in a second, and which bone says the body's.
    held: f64,
    body: usize,
    /// How it lay at rest, and how long it is.
    lay: Vec<Pose>,
    /// The way off the skin there.
    off: Vec<V>,
    long: f64,
}

/// How high a triangle is over a place on the floor, if it is there.
fn over(t: [V; 3], at: [f64; 2]) -> Option<f64> {
    let side = |a: V, b: V| (b[0] - a[0]) * (at[1] - a[1]) - (b[1] - a[1]) * (at[0] - a[0]);
    let k = [side(t[1], t[2]), side(t[2], t[0]), side(t[0], t[1])];
    let all = k[0] + k[1] + k[2];
    (all.abs() > 1e-14 && k.iter().all(|x| x / all >= -1e-9)).then(|| (0..3).map(|i| k[i] / all * t[i][2]).sum())
}

/// What a load is held by, in its own space, a place a strand.
fn grips(h: &Hung, b: &Built) -> Vec<V> {
    let m = &b.finished.mesh;
    let p: Vec<V> = m.positions.iter().map(|p| wide(*p)).collect();
    let (lo, hi) = super::shape::bounds(p.iter().copied());
    let c = h.load_at.unwrap_or([(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., hi[2]]);
    let n = h.strands.max(1) as usize;
    if n < 2 { return vec![c] }
    let wide_ = p.iter().map(|q| (q[0] - c[0]).hypot(q[1] - c[1])).fold(0., f64::max);
    let r = h.spread.unwrap_or(wide_ * 0.85);
    (0..n).map(|k| {
        let a = -std::f64::consts::FRAC_PI_2 + std::f64::consts::TAU * k as f64 / n as f64;
        let at = [c[0] + r * a.cos(), c[1] + r * a.sin()];
        // On its top there, or, where there is a hole, as high as what is near.
        let z = h.load_at.map(|c| c[2]).unwrap_or_else(|| {
            let top = m.tris().filter_map(|t| over(t.map(|v| p[v as usize]), at)).fold(f64::MIN, f64::max);
            if top > f64::MIN { top } else { p.iter().filter(|q| (q[0] - at[0]).hypot(q[1] - at[1]) < wide_ * 0.25).map(|q| q[2]).fold(f64::MIN, f64::max) }
        });
        [at[0], at[1], if z > f64::MIN { z } else { hi[2] }]
    }).collect()
}

fn spot(f: &Figure, rest: &[Trs], s: &Spot, what: &str) -> Result<(usize, V), String> {
    match s {
        // On the outermost of what is worn there, a wire's width off it.
        Spot::On(n) if crate::rig::mount::is(s) => {
            let bone = n.split(['+', ':', '@']).next().unwrap_or(n);
            let (at, out) = crate::rig::mount::point(&crate::rig::mount::bones(f, rest), &Bvh::of(&f.mesh), n)?;
            Ok((f.joint(bone).ok_or(format!("{what}: no bone {bone}"))?, wide(relay_mesh::math::add(at, relay_mesh::math::mul(out, 0.003)))))
        }
        Spot::On(n) => {
            let bone = n.split('+').next().unwrap_or(n);
            let at = crate::rig::motion::place(f, rest, rest, n)?;
            Ok((f.joint(bone).ok_or(format!("{what}: no bone {bone}"))?, wide(at)))
        }
        // The bone the skin nearest it hangs on most.
        Spot::At(p) => {
            let near = (0..f.skin.len()).min_by(|a, b| len(sub(wide(f.mesh.positions[*a]), *p)).total_cmp(&len(sub(wide(f.mesh.positions[*b]), *p))));
            Ok((near.map_or(0, |v| f.skin[v][0].0 as usize), *p))
        }
    }
}

/// Places a step apart from one end to the other, hanging down between them.
fn slung(a: V, b: V, n: usize, step: f64) -> Vec<V> {
    let d = sub(b, a);
    let far = len(d);
    let long = step * n as f64;
    if far >= long * 0.999 { return (0..=n).map(|i| lerp(a, b, i as f64 / n as f64)).collect() }
    // On a round arc whose corners are a step apart: how far each turns from the last.
    let (mut lo, mut hi) = (1e-6, std::f64::consts::TAU / n as f64);
    for _ in 0..60 {
        let t = (lo + hi) / 2.;
        if step * (n as f64 * t / 2.).sin() / (t / 2.).sin() > far { lo = t } else { hi = t }
    }
    let t = (lo + hi) / 2.;
    let along = if far > 1e-6 { unit(d) } else { [1., 0., 0.] };
    let down = { let g = mad([0., 0., -1.], along, along[2]); if len(g) > 1e-3 { unit(g) } else { aside(along) } };
    let mut out = vec![a];
    for i in 0..n {
        let k = t * (i as f64 + 0.5 - n as f64 / 2.);
        let last = *out.last().expect("one");
        out.push(mad(mad(last, along, step * k.cos()), down, -step * k.sin()));
    }
    out
}

impl Rig {
    #[allow(clippy::too_many_arguments)]
    fn new(h: &Hung, f: &Figure, rest: &[Trs], flesh: &[Limb], pitch: f64, links: usize, link: &Built, load: Option<&Arc<Built>>) -> Result<Rig, String> {
        let (bone, at) = spot(f, rest, &h.at, "at")?;
        let to = h.to.as_ref().map(|t| spot(f, rest, t, "to")).transpose()?;
        let strands = if h.worn || to.is_some() { 1 } else { h.strands.max(1) as usize };
        let most = h.bones.map_or(match (h.worn, strands) { (true, _) => 24, (_, 1) => 16, (_, 2) => 12, _ => 9 }, |b| (b as usize / strands).max(1)).max(if h.worn { 8 } else { 1 });
        let n = links.min(most).max(1);
        let long = pitch * links as f64;
        let step = long / n as f64;
        let mut w = World::default();
        (w.floor, w.sleeps, w.loud) = (None, false, f64::INFINITY);
        let seg = segment(&h.of, link, links, n, step);
        let thick = seg("", O, [0., 0., step]).shapes[0].r;
        let mut bones = vec![bone];
        let mut holds = vec![(w.add(Body::fixed("hold", Vec::new(), pose(&rest[bone]))), 0, pose(&rest[bone]).undo().point(at))];
        let (mut seen, mut skin) = (None, None);
        let mut limbs = Vec::new();
        if h.worn {
            // It lies on the skin itself, seen from the chest under it.
            let chest = flesh.iter().filter(|l| l.plain.starts_with("spine")).map(|l| *l.bones.iter().filter(|b| crate::rig::moved::plain(&f.joints[**b].name).starts_with("spine")).max().unwrap_or(&l.bone)).max().unwrap_or(bone);
            let of: Vec<bool> = f.joints.iter().map(|j| { let p = crate::rig::moved::plain(&j.name); ["spine", "neck", "clavicle", "upperarm", "pelvis"].iter().any(|k| p.starts_with(k)) }).collect();
            let here = pose(&rest[chest]).undo();
            let swing = f.mesh.u32s("swing");
            let tris: Vec<[V; 3]> = (0..f.mesh.faces()).filter(|t| swing.is_none_or(|s| s[*t] == 0)).map(|t| f.mesh.face_verts(t)).filter(|t| t.iter().all(|v| of[f.skin[*v as usize][0].0 as usize])).map(|t| [0, 1, 2].map(|k| here.point(wide(f.mesh.positions[t[k] as usize])))).collect();
            if !tris.is_empty() {
                w.ground.push((Arc::new(Ground::new(&tris)), 0.45, 0.));
                skin = Some(Arc::new(Bvh::new(tris.iter().map(|t| t.map(thin)).collect())));
            }
            seen = Some(chest);
            bones = vec![chest];
            holds.clear();
        } else {
            // What it hangs in, a fist or a belt's own hip, it passes through near there; all else it meets.
            for l in flesh {
                let p = pose(&rest[l.bone]);
                let mut b = Body::fixed(&l.plain, vec![l.shape.clone()], p);
                b.friction = 0.35;
                bones.push(l.bone);
                limbs.push((w.add(b), bones.len() - 1));
            }
        }
        let mut made: Vec<Vec<usize>> = Vec::new();
        let grip = load.map(|b| grips(h, b)).unwrap_or_default();
        let mut ends: Vec<Vec<V>> = Vec::new();
        let mut hung = None;
        if h.worn {
            let see = pose(&rest[bones[0]]).undo();
            let r = step / (2. * (std::f64::consts::PI / n as f64).sin());
            // Round the neck at half its height, first link in front.
            let ring: Vec<V> = (0..=n).map(|i| { let a = -std::f64::consts::FRAC_PI_2 + std::f64::consts::TAU * (i % n) as f64 / n as f64; add(at, [r * a.cos(), r * a.sin(), 0.02]) }).collect();
            ends.push(ring.iter().map(|p| see.point(*p)).collect());
        } else if let Some((b2, p2)) = to {
            if len(sub(p2, at)) > long * 1.001 { return Err(format!("its ends are {:.2} m apart and it is {long:.2} m long: long={:.2} reaches", len(sub(p2, at)), len(sub(p2, at)) * 1.1)) }
            bones.push(b2);
            holds.push((w.add(Body::fixed("hold", Vec::new(), pose(&rest[b2]))), bones.len() - 1, pose(&rest[b2]).undo().point(p2)));
            ends.push(slung(at, p2, n, step));
        } else {
            let mid = if grip.is_empty() { O } else { mul(grip.iter().fold(O, |s, g| add(s, *g)), 1. / grip.len() as f64) };
            for k in 0..strands {
                let out = grip.get(k).map_or(O, |g| sub(*g, mid));
                let flat = out[0].hypot(out[1]);
                if flat >= long { return Err(format!("its strands are {long:.2} m long and must reach {flat:.2} m out: long={:.2}", flat * 2.5)) }
                let end = add(at, [out[0], out[1], -(long * long - flat * flat).sqrt()]);
                ends.push((0..=n).map(|i| lerp(at, end, i as f64 / n as f64)).collect());
            }
        }
        for p in &ends { made.push((0..n).map(|i| w.add(seg("link", p[i], p[i + 1]))).collect()) }
        let half = step / 2.;
        let bend = [[-1.3, 1.3], [-1.3, 1.3], [-0.5, 0.5]];
        let join = |w: &World, a: usize, b: usize, pa: V, pb: V, ang: [[f64; 2]; 3]| {
            let mut j = Joint::at(w, a, b, Pose::HERE);
            // Its frame is each body's own: straight on when it hangs straight.
            (j.fa, j.fb) = (Pose::new(pa, STILL), Pose::new(pb, STILL));
            j.ang(ang)
        };
        // A joint from what turns otherwise than the chain has no limits.
        let free = |w: &World, a: usize, b: usize, pa: V, pb: V| join(w, a, b, pa, pb, [FREE; 3]);
        let mut more: Vec<Joint> = Vec::new();
        for s in &made {
            if let Some(h) = holds.first() { more.push(free(&w, h.0, s[0], h.2, [0., 0., half])) }
            for k in 1..n { more.push(join(&w, s[k - 1], s[k], [0., 0., -half], [0., 0., half], bend)) }
        }
        if h.worn { let s = &made[0]; more.push(join(&w, s[n - 1], s[0], [0., 0., -half], [0., 0., half], bend)) }
        if let (Some(hold), Some(_)) = (holds.get(1), to) { more.push(free(&w, hold.0, made[0][n - 1], hold.2, [0., 0., -half])) }
        if let Some(b) = load {
            let t = Thing::of(b, &h.made);
            let c = t.heft.at;
            let mean = mul(grip.iter().fold(O, |s, g| add(s, *g)), 1. / grip.len() as f64);
            // From the middle of its strands' ends, or in front where it is worn, or midway.
            let at = if h.worn { ends[0][0] } else if to.is_some() { ends[0][n / 2] } else { mul(ends.iter().fold(O, |s, e| add(s, e[n])), 1. / ends.len() as f64) };
            let q = if h.worn { qinv(pose(&rest[bones[0]]).q) } else { STILL };
            let mut body = t.body("load", Pose::new(sub(at, turn(q, mean)), q));
            (body.damp, body.group) = (0.3, 1);
            let i = w.add(body);
            if h.worn { more.push(free(&w, made[0][0], i, [0., 0., half], sub(mean, c))) }
            else if to.is_some() { more.push(free(&w, made[0][(n / 2).min(n - 1)], i, [0., 0., half], sub(mean, c))) }
            else {
                for (s, g) in made.iter().zip(&grip) {
                    let mut j = free(&w, s[n - 1], i, [0., 0., -half], sub(*g, c));
                    // It turns with its chain, a little behind.
                    if strands == 1 { j = j.ang([FREE, FREE, [-0.8, 0.8]]) }
                    more.push(j);
                    // However heavy it is, it hangs no farther than the chain is long.
                    let hold = holds[0];
                    more.push(free(&w, hold.0, i, hold.2, sub(*g, c)).rope(0., long * 1.005));
                }
            }
            hung = Some((i, mul(c, -1.)));
        }
        w.joints = more;
        // Swung by a walk's own beat it would go round and round: a hand gives, and so does this.
        let far = long + load.and_then(|b| b.finished.mesh.bounds()).map_or(0., |(a, b)| (b[2] - a[2]) as f64 / 2.);
        let held = 0.45 / h.swing.max(0.05) * (9.81 / far.max(0.02)).sqrt();
        bones.push(flesh.first().map_or(0, |l| l.bone));
        let body = bones.len() - 1;
        // It leaves a fist, or what else holds it, without being pushed out of it.
        for (hold, _, p) in holds.clone() {
            let world = w.bodies[hold].at.point(p);
            for &(i, k) in &limbs {
                let l = flesh.iter().find(|l| l.bone == bones[k]).expect("a limb");
                if !l.shape.holds(w.bodies[i].at.undo().point(world), 0.015 + l.shape.r) { continue }
                let near = (0.09 / step).ceil() as usize + 1;
                for s in &made { for (m, link) in s.iter().enumerate() { if m < near || hold != holds[0].0 && m + near >= n { w.pass(i, *link) } } }
                // A hand holds what hangs from it clear of itself.
                if ["hand", "lowerarm"].iter().any(|k| l.plain.starts_with(k)) { for s in &made { s.iter().for_each(|x| w.pass(i, *x)) } if let Some((x, _)) = hung { w.pass(i, x) } }
            }
        }
        Ok(Rig { w, holds, limbs, strands: made, load: hung, step, bones, seen, skin, thick, held, body, lay: Vec::new(), off: Vec::new(), long })
    }

    /// Everything that moves, by body.
    fn all(&self) -> impl Iterator<Item = usize> + '_ { self.strands.iter().flatten().copied().chain(self.load.map(|l| l.0)) }

    /// Where the bones it puts in stand: each at its upper end, the load at its own origin.
    fn now(&self) -> Vec<Pose> {
        let half = self.step / 2.;
        self.strands.iter().flatten().map(|b| { let p = self.w.bodies[*b].at; Pose::new(p.point([0., 0., half]), p.q) })
            .chain(self.load.map(|(b, o)| { let p = self.w.bodies[b].at; Pose::new(p.point(o), p.q) })).collect()
    }

    /// Left to hang in one pose.
    fn calm(&mut self, seconds: f64) {
        let was: Vec<f64> = self.w.bodies.iter().map(|b| b.damp).collect();
        for b in self.w.bodies.iter_mut() { (b.damp, b.v, b.w) = (b.damp.max(5.), O, O) }
        let steps = (seconds / self.w.dt) as usize;
        for i in 0..steps {
            self.w.step();
            self.out();
            if i > 30 && self.all().all(|b| len(self.w.bodies[b].v) < 0.008) { break }
        }
        self.w.bodies.iter_mut().zip(was).for_each(|(b, d)| b.damp = d);
    }

    /// One step, everything that holds it or that it meets sent on its way from one time to the next, in frames.
    fn step(&mut self, way: &Way, from: f64, to: f64) {
        let dt = self.w.dt;
        if self.seen.is_none() {
            for (b, k) in self.holds.iter().map(|h| (h.0, h.1)).chain(self.limbs.iter().copied()) { send(&mut self.w.bodies[b], &way.at(from, k), &way.at(to, k), dt) }
            let own = mul(sub(way.at(to, self.body).x, way.at(from, self.body).x), 1. / dt);
            for b in self.all().collect::<Vec<_>>() {
                let o = &self.w.bodies[b];
                self.w.force.push((b, mul(sub(o.v, own), -self.held * o.mass), O));
            }
            self.w.step();
            return;
        }
        // Seen from the chest, all that moves with it stands still, and what the chest does pulls the other way.
        let (h, per) = (0.5, (to - from) / dt);
        let t = (from + to) / 2.;
        let p: [Pose; 3] = std::array::from_fn(|k| way.at(t + (k as f64 - 1.) * h, 0));
        let k = per / h;
        // What a blow or a landing does to it in one frame would tear it through the skin.
        let most = |v: V, most: f64| { let l = len(v); if l > most { mul(v, most / l) } else { v } };
        let gone = most(mul(add(sub(p[2].x, p[1].x), sub(p[0].x, p[1].x)), k * k), 25.);
        let turn_ = |a: &Pose, b: &Pose| mul(log(qmul(b.q, qinv(a.q))), k);
        let (w0, w1) = (turn_(&p[0], &p[1]), turn_(&p[1], &p[2]));
        let own = |v: V| turn(qinv(p[1].q), v);
        let (w, a) = (own(most(mul(add(w0, w1), 0.5), 7.)), own(most(mul(sub(w1, w0), k), 50.)));
        self.w.gravity = own(sub([0., 0., -9.81], gone));
        for b in self.all().collect::<Vec<_>>() {
            let o = &self.w.bodies[b];
            let r = o.at.x;
            let pull = add(add(cross(w, cross(w, r)), mul(cross(w, o.v), 2.)), cross(a, r));
            self.w.force.push((b, mul(add(pull, mul(o.v, self.held)), -o.mass), O));
        }
        self.w.step();
        self.out();
        // However it is thrown it stays on: each link so far at most from where it lay, those at the
        // nape hardly, those in front as far as they swing out when one bends down.
        let (n, load) = (self.strands[0].len(), self.load.map(|l| l.0));
        for (i, b) in self.all().collect::<Vec<_>>().into_iter().enumerate() {
            let front = if Some(b) == load { 1. } else { (1. + (std::f64::consts::TAU * (i as f64 + 0.5) / n as f64).cos()) / 2. };
            let most = self.long * (0.06 + 0.36 * front);
            let (lay, o) = (self.lay[i], &mut self.w.bodies[b]);
            let d = sub(o.at.x, lay.x);
            let l = len(d);
            // Nor does it go through the body to its other side, or over a shoulder.
            let off = self.off.get(i).copied().unwrap_or(O);
            let deep = dot(d, off) + 0.05 * self.long;
            if deep < 0. {
                o.at.x = mad(o.at.x, off, -deep);
                let v = dot(o.v, off);
                if v < 0. { o.v = mad(o.v, off, -v) }
                continue;
            }
            if !l.is_finite() { (o.at, o.v, o.w) = (lay, O, O); continue }
            if l > most {
                let u = mul(d, 1. / l);
                o.at.x = mad(lay.x, u, most);
                let v = dot(o.v, u);
                if v > 0. { o.v = mad(o.v, u, -v) }
            }
        }
    }

    /// What was pulled through the skin all the same is put back on it: so thin a chain has little to stop it.
    fn out(&mut self) {
        let Some(skin) = self.skin.clone() else { return };
        let load = self.load.map(|l| l.0);
        for b in self.all().collect::<Vec<_>>() {
            let o = &mut self.w.bodies[b];
            let r = if Some(b) == load { o.shapes.iter().map(|s| { let d = sub(s.hi, s.lo); d[0].min(d[1]).min(d[2]) / 2. }).fold(0., f64::max) } else { self.thick };
            let Some((_, q, t)) = skin.nearest(thin(o.at.x), 0.05) else { continue };
            let [a, b, c] = skin.triangles()[t as usize].map(wide);
            let n = unit(cross(sub(b, a), sub(c, a)));
            let up = dot(sub(o.at.x, wide(q)), n);
            if up < r * 0.6 {
                o.at.x = mad(o.at.x, n, r - up);
                let v = dot(o.v, n);
                if v < 0. { o.v = mad(o.v, n, -v) }
            }
        }
    }
}

fn rigid(j: usize) -> Hang { let mut h = [(0u16, 0f32); HANGS]; h[0] = (j as u16, 1.); h }

/// One strand's faces where its `bones` stand, `step` apart: its links each on the bone it is of,
/// a rope bent as they are. `off`: the first bone's number.
fn dressed(of: &Links, link: &Arc<Built>, links: usize, one: f64, bones: &[Pose], step: f64, off: usize) -> Look {
    let n = bones.len();
    if let Links::Rope(_) = of {
        // Laid straight, then bent, each point by the two nearest.
        let m = &link.finished.mesh;
        let hangs: Vec<Hang> = m.positions.iter().map(|p| {
            let d = (-(p[2] as f64) / step - 0.5).clamp(0., n as f64 - 1.);
            let (k, u) = (d.floor().min(n as f64 - 1.), d.fract());
            let u = u * u * (3. - 2. * u);
            hang_on([(k, 1. - u), (k + 1., u)].into_iter().filter(|x| x.0 < n as f64).map(|(k, w)| (k as u16, w as f32)).collect(), 4)
        }).collect();
        let flat = Figure { joints: (0..n).map(|k| crate::rig::Joint { name: String::new(), parent: None, rest: Trs::at([0., 0., (-step * k as f64) as f32]) }).collect(), mesh: m.clone(), skin: hangs.clone(), ..Default::default() };
        let to: Vec<Trs> = bones.iter().map(trs).collect();
        return Look { mesh: flat.posed_mesh(&to, &[]), hangs: hangs.into_iter().map(|h| h.map(|(j, w)| if w > 0. { (j + off as u16, w) } else { (0, 0.) })).collect(), built: link.clone() };
    }
    let (mut mesh, mut hangs) = (Mesh::new(), Vec::new());
    let (lo, hi) = link.finished.mesh.bounds().map_or((O, O), |(a, b)| (wide(a), wide(b)));
    let quarter = matches!(of, Links::Ring(_));
    for i in 0..links {
        let d = (i as f64 + 0.5) * one;
        let k = ((d / step) as usize).min(n - 1);
        let c = mul(add(lo, hi), -0.5);
        let spin = if quarter && i % 2 == 1 { exp([0., 0., std::f64::consts::FRAC_PI_2]) } else { STILL };
        let at = bones[k].then(&Pose::new([0., 0., k as f64 * step - d], spin)).then(&Pose::new([if quarter { c[0] } else { 0. }, if quarter { c[1] } else { 0. }, c[2]], STILL));
        let mut m = link.finished.mesh.clone();
        m.transform(&at.xf());
        hangs.extend(std::iter::repeat_n(rigid(off + k), m.vertices()));
        mesh.append(&m);
    }
    Look { mesh, hangs, built: link.clone() }
}

/// A chain or a rope between two places of a sim: its links as bodies from `a` to `b`, `long` in all.
pub(super) struct Slung { pub bodies: Vec<Body>, pub step: f64, pub look: Look }

/// The upper end of a link, where its bone is.
pub(super) fn top(at: &Pose, step: f64) -> Pose { Pose::new(at.point([0., 0., step / 2.]), at.q) }

pub(super) fn between_two(of: &Links, link: &Arc<Built>, a: V, b: V, long: f64) -> Result<Slung, String> {
    let one = pitch(of, Some(link), long);
    let links = (long / one).round().max(1.);
    if links > 600. { return Err(format!("a rope() of {links} links of {:.1} mm: longer links, or thick= for a rope", one * 1e3)) }
    let links = links as usize;
    let one = long / links as f64;
    let n = links.min(14);
    let step = long / n as f64;
    let made = segment(of, link, links, n, step);
    let bodies: Vec<Body> = slung(a, b, n, step).windows(2).map(|p| made("link", p[0], p[1])).collect();
    let bones: Vec<Pose> = bodies.iter().map(|b| top(&b.at, step)).collect();
    Ok(Slung { look: dressed(of, link, links, one, &bones, step, 0), bodies, step })
}

/// How far one link is from the next, or how finely a rope is cut.
fn pitch(of: &Links, link: Option<&Built>, long: f64) -> f64 {
    match of {
        Links::Ring(l) => l * PITCH,
        Links::Rope(r) => (r * 3.).max(long / 60.),
        Links::Asset(_) => link.and_then(|b| b.finished.mesh.bounds()).map_or(0.01, |(a, b)| ((b[2] - a[2]) as f64).max(1e-3)),
    }
}

/// How thick a strand is, and what makes a body of a stretch of it.
fn segment(of: &Links, link: &Built, links: usize, n: usize, step: f64) -> impl Fn(&str, V, V) -> Body {
    let l = Thing::of(link, &Made::default());
    let (thick, each) = match of { Links::Rope(r) => (*r, l.heft.mass / n as f64), _ => (((l.hi[0] - l.lo[0]).min(l.hi[1] - l.lo[1]) / 2.).max((l.hi[0] - l.lo[0]).max(l.hi[1] - l.lo[1]) * 0.3), l.heft.mass * links as f64 / n as f64) };
    let thick = thick.min(step * 0.49);
    move |name, a, b| {
        let r = (step / 2. - thick).max(0.);
        let i = each * (step * step / 12. + thick * thick / 4.);
        // A thing so thin about its own length would spin at nothing: held to be a little thicker.
        let own = each * thick.max(step * 0.15).powi(2) * 0.5;
        let heft = Heft { mass: each.max(1e-5), at: O, inertia: [[i.max(own), 0., 0.], [0., i.max(own), 0.], [0., 0., own]] };
        let mut b_ = Body::new(name, vec![Convex::capsule([0., 0., -r], [0., 0., r], thick)], &heft, Pose::new(lerp(a, b, 0.5), between([0., 0., 1.], unit(sub(a, b)))));
        (b_.friction, b_.bounce, b_.damp, b_.group) = (l.stuff.friction, 0.05, 0.3, 1);
        b_
    }
}

/// One thing that hangs, made ready: its bodies at rest and its links.
struct Ready { rig: Rig, rest: Vec<Pose>, look: Vec<Look>, links: usize }

fn ready(h: &Hung, f: &Figure, rest: &[Trs], flesh: &[Limb], own: &dyn Fn(&AssetRecipe) -> Result<Arc<Built>, RecipeError>, built: &dyn Fn(&str) -> Option<Arc<Built>>) -> Result<Ready, RecipeError> {
    let wrong = |message: String, fix: &str| RecipeError { at: h.span.clone(), message: format!("{}: {message}", h.name), fix: Some(fix.into()) };
    let find = |n: &String| built(n).ok_or_else(|| wrong(format!("no asset {n:?} in the recipe"), "give it an asset that ends with .done()"));
    let load = h.load.as_ref().map(find).transpose()?;
    let far = || -> Result<f64, String> { let (a, b) = (spot(f, rest, &h.at, "at")?.1, h.to.as_ref().map(|t| spot(f, rest, t, "to")).transpose()?); Ok(b.map_or(0., |b| len(sub(b.1, a)))) };
    let far = far().map_err(|m| wrong(m, "a bone of the figure, or one with an offset: \"hand_l+0,0,-0.05\""))?;
    let tall = f.mesh.bounds().map_or(1.8, |(a, b)| (b[2] - a[2]) as f64).max(0.05);
    let long = h.long.unwrap_or(if h.worn { tall * 0.33 } else if h.to.is_some() { (far * 1.2).max(0.02) } else { tall * 0.22 });
    let mut link = match &h.of { Links::Asset(a) => Some(find(a)?), _ => None };
    let one = pitch(&h.of, link.as_deref(), long);
    let links = (long / one).round().max(1.);
    if links > 600. { return Err(wrong(format!("{links} links of {:.1} mm", one * 1e3), "longer links (link=.02) or a rope (rope=.004)")) }
    let links = links as usize;
    // A rope is as long as was asked; links as many as come nearest.
    let one = if matches!(h.of, Links::Rope(_)) { long / links as f64 } else { one };
    let long = one * links as f64;
    if link.is_none() { if let Some(r) = h.own(long) { link = Some(own(&r)?) } }
    let link = link.expect("a link");
    if h.worn {
        let neck = flesh.iter().find(|l| l.plain.starts_with("neck")).map_or(tall * 0.033, |l| l.shape.r.max(tall * 0.025));
        if long < neck * std::f64::consts::TAU * 1.12 { return Err(wrong(format!("{:.0} cm does not go round this neck", long * 100.), &format!("long={:.2}", neck * 8.5))) }
    }
    let mut rig = Rig::new(h, f, rest, flesh, one, links, &link, load.as_ref()).map_err(|m| wrong(m, "see art_spec(\"physics\")"))?;
    rig.calm(2.5);
    rig.lay = rig.all().map(|b| rig.w.bodies[b].at).collect();
    if let Some(skin) = rig.skin.clone() {
        rig.off = rig.lay.iter().map(|p| skin.nearest(thin(p.x), 1.).map_or(O, |(_, _, t)| { let [a, b, c] = skin.triangles()[t as usize].map(wide); unit(cross(sub(b, a), sub(c, a))) })).collect();
    }
    let bones = rig.now();
    // ---- its links where they hang, each on the bone it is of
    let n = rig.strands[0].len();
    let see = rig.seen.map_or(Pose::HERE, |b| pose(&rest[b]));
    let mut look: Vec<Look> = (0..rig.strands.len()).map(|s| dressed(&h.of, &link, links, one, &bones[s * n..(s + 1) * n].iter().map(|p| see.then(p)).collect::<Vec<_>>(), rig.step, s * n)).collect();
    if let Some(b) = &load {
        let mut m = b.finished.mesh.clone();
        m.transform(&see.then(bones.last().expect("a load")).xf());
        look.push(Look { hangs: vec![rigid(bones.len() - 1); m.vertices()], mesh: m, built: b.clone() });
    }
    Ok(Ready { rest: bones.iter().map(|p| see.then(p)).collect(), rig, look, links })
}

fn trs(p: &Pose) -> Trs { Trs { t: thin(p.x), r: p.q.map(|x| x as f32), s: [1.; 3] } }

/// Its bones through one clip, in the figure's space, and how far from closing a loop was.
fn swing(r: &Ready, f: &Figure, c: &Clip, rest: &[Trs]) -> (Vec<Vec<Pose>>, f64) {
    let mut out = swung(r, f, c, rest, 1.4);
    if !c.looped || r.rig.load.is_none() || r.rig.seen.is_some() || r.rig.strands.len() > 1 { return out }
    // Swung by an arm in step with its own sway, a load goes higher with each lap, till it would fly over the hand: who walks with one stills it.
    let mut high = flies(r, f, c, &out.0).1;
    for held in [2.2, 3.4] {
        if high <= FLIES { break }
        let calmer = swung(r, f, c, rest, held);
        let to = flies(r, f, c, &calmer.0).1;
        if to < high { (high, out) = (to, calmer) }
    }
    out
}

/// So many degrees from hanging a load is flying, in a clip that goes round.
const FLIES: f64 = 75.;

/// How far from hanging what is carried flies up at most, against where it is held, in degrees, and in which frame.
fn flies(r: &Ready, f: &Figure, c: &Clip, poses: &[Vec<Pose>]) -> (usize, f64) {
    let (holder, hold) = (r.rig.bones[r.rig.holds[0].1], r.rig.holds[0].2);
    poses.iter().zip(&c.frames).enumerate().map(|(i, (p, frame))| {
        let d = sub(p.last().expect("a load").x, pose(&globals(&f.joints, frame)[holder]).point(hold));
        (i, (-d[2] / len(d).max(1e-9)).clamp(-1., 1.).acos().to_degrees())
    }).fold((0, 0.), |a, b| if b.1 > a.1 { b } else { a })
}

/// The same with the sway of what is carried `held` back so much, where the clip goes round.
fn swung(r: &Ready, f: &Figure, c: &Clip, rest: &[Trs], held: f64) -> (Vec<Vec<Pose>>, f64) {
    let way = Way::new(f, c, &r.rig.bones);
    let mut rig = r.rig.clone();
    let n = way.frames.len();
    let every = (120. / c.fps as f64).ceil().max(1.) as usize;
    rig.w.dt = 1. / (c.fps as f64 * every as f64);
    if rig.seen.is_none() {
        // A flail drags on the floor, and what a body falls over is there for its chains too.
        (rig.w.floor, rig.w.floor_is) = (c.stage.floor.map(f64::from), (0.5, 0.05));
        for t in &c.stage.things { rig.w.ground.push((Arc::new(Ground::new(&t.mesh.tris().map(|q| q.map(|v| wide(t.mesh.positions[v as usize]))).collect::<Vec<_>>())), 0.5, 0.05)) }
        // Carried to where the clip has what holds it, then left to hang there.
        let first = way.at(0., 0);
        let was = pose(&rest[rig.bones[0]]);
        let hold = rig.holds[0].2;
        // Round with the body, not with the hand.
        let root = pose(&globals(&f.joints, &c.frames[0])[0]).q;
        let about = log(qmul(root, qinv(pose(&rest[0]).q)));
        let spin = exp([0., 0., about[2]]);
        let (from, to) = (was.point(hold), first.point(hold));
        for b in rig.all().collect::<Vec<_>>() {
            let o = &mut rig.w.bodies[b];
            o.at = Pose::new(add(to, turn(spin, sub(o.at.x, from))), qmul(spin, o.at.q));
        }
        for (b, k) in rig.holds.iter().map(|h| (h.0, h.1)).chain(rig.limbs.iter().copied()).collect::<Vec<_>>() { rig.w.bodies[b].at = way.at(0., k) }
        rig.calm(if way.looped { 0.6 } else { 2. });
    }
    let frames = |rig: &mut Rig, from: i64, count: usize| -> Vec<Vec<Pose>> {
        let mut out = Vec::with_capacity(count);
        for i in 0..count {
            let f0 = from as f64 + i as f64;
            // Where it is is said from the start of its own lap.
            let base = way.laps(if way.looped { from.div_euclid(n as i64 - 1) } else { 0 }).undo();
            out.push(rig.now().iter().map(|p| if rig.seen.is_some() { *p } else { base.then(p) }).collect());
            if i + 1 < count { for s in 0..every { rig.step(&way, f0 + s as f64 / every as f64, f0 + (s + 1) as f64 / every as f64) } }
        }
        out
    };
    if way.looped { rig.held *= held }
    let mut closes = 0.;
    let mut out = if !way.looped {
        frames(&mut rig, 0, n)
    } else {
        // Round and round until a lap ends as it began, then the last bit led into the lap before's.
        let one = n - 1;
        let least = (1.5 * c.fps as f64 / one as f64).ceil().max(2.) as i64;
        let most = (if rig.seen.is_some() { 3.5 } else { 6. } * c.fps as f64 / one as f64).ceil().clamp(least as f64, 60.) as i64;
        let mut last: Vec<Vec<Pose>> = Vec::new();
        let mut lap = 0;
        loop {
            let this = frames(&mut rig, lap * one as i64, n);
            closes = this[0].iter().zip(&this[one]).map(|(a, b)| len(sub(a.x, b.x))).fold(0., f64::max);
            if last.is_empty() { last = this; lap += 1; continue }
            if lap + 1 >= least && closes < 0.004 || lap + 1 >= most {
                let over = (one as f64 * 0.45).max(1.);
                break this.iter().enumerate().map(|(i, p)| {
                    let k = ((i as f64 - (one as f64 - over)) / over).clamp(0., 1.);
                    let k = k * k * (3. - 2. * k);
                    p.iter().zip(&last[i]).map(|(a, b)| a.mix(b, k)).collect()
                }).collect();
            }
            last = this;
            lap += 1;
        }
    };
    if rig.seen.is_some() { for (i, p) in out.iter_mut().enumerate() { let see = way.frame(i as i64, 0); p.iter_mut().for_each(|p| {
        *p = see.then(p);
        // Under one who lies on it, it lies on the floor and not in it.
        if let Some(z) = c.stage.floor { p.x[2] = p.x[2].max(f64::from(z) + rig.thick) }
    }) } }
    if way.looped { let first = out[0].clone(); let end = way.lap; if let Some(l) = out.last_mut() { *l = first.iter().map(|p| end.then(p)).collect() } }
    (out, closes)
}

/// All that hangs on a figure, through every clip it has.
pub fn hanged(f: &Figure, hung: &[Hung], own: &(dyn Fn(&AssetRecipe) -> Result<Arc<Built>, RecipeError> + Sync), built: &(dyn Fn(&str) -> Option<Arc<Built>> + Sync)) -> Result<Hanged, RecipeError> {
    let t = std::time::Instant::now();
    let rest = globals(&f.joints, &f.rest());
    let flesh = limbs(f);
    let all: Vec<Ready> = hung.par_iter().map(|h| ready(h, f, &rest, &flesh, own, built)).collect::<Result<_, _>>()?;
    let mut out = Hanged { clips: f.clips.iter().map(|c| vec![Vec::new(); c.frames.len()]).collect(), notes: vec![Vec::new(); f.clips.len()], ..Default::default() };
    let first = f.joints.len();
    let moves: Vec<Vec<(Vec<Vec<Pose>>, f64)>> = all.par_iter().map(|r| f.clips.par_iter().map(|c| swing(r, f, c, &rest)).collect()).collect();
    for ((h, r), moves) in hung.iter().zip(all).zip(moves) {
        let at = out.joints.len();
        let n = r.rig.strands[0].len();
        let holder = if r.rig.seen.is_some() { r.rig.bones[0] } else { r.rig.bones[r.rig.holds[0].1] };
        // Each hangs on the one above it, a load on its first strand; what lies on a chest all on the chest.
        let parent = |i: usize| if r.rig.seen.is_some() && i < n { None } else if i == n * r.rig.strands.len() { Some(if r.rig.seen.is_some() { 0 } else if h.to.is_some() { n / 2 } else { n - 1 }) } else if i.is_multiple_of(n) { None } else { Some(i - 1) };
        let names: Vec<String> = (0..r.rest.len()).map(|i| {
            if i == n * r.rig.strands.len() { return format!("{}_load", h.name) }
            if r.rig.strands.len() > 1 { format!("{}_{}{:02}", h.name, (b'a' + (i / n) as u8) as char, i % n + 1) } else { format!("{}_{:02}", h.name, i + 1) }
        }).collect();
        let local = |i: usize, all: &[Pose], up: &[Pose]| match parent(i) { Some(p) => all[p].undo().then(&all[i]), None => up[holder].undo().then(&all[i]) };
        let up: Vec<Pose> = rest.iter().map(pose).collect();
        let still: Vec<Pose> = (0..r.rest.len()).map(|i| local(i, &r.rest, &up)).collect();
        for (i, name) in names.iter().enumerate() {
            out.joints.push(crate::rig::Joint { name: name.clone(), parent: Some(parent(i).map_or(holder, |p| first + at + p)), rest: trs(&still[i]) });
        }
        // Held at one end, a link is never farther from the next than it is long.
        let exact = r.rig.strands.len() == 1 && h.to.is_none() && r.rig.seen.is_none();
        let (mut far, mut off) = (0f64, 0f64);
        for (((c, poses), into), notes) in f.clips.iter().zip(&moves).zip(&mut out.clips).zip(&mut out.notes) {
            off = off.max(poses.1);
            // How far from hanging what it carries flies up, against where it is held.
            if let (Some(_), false, None) = (r.rig.load, h.worn, &h.to) {
                let up = flies(&r, f, c, &poses.0);
                if c.looped && up.1 > 80. { notes.push(format!("{} flies up to {:.0} degrees from hanging, at {:.2} s", h.name, up.1, up.0 as f64 / c.fps as f64)) }
            }
            for ((frame, all), to) in c.frames.iter().zip(&poses.0).zip(into) {
                let up: Vec<Pose> = globals(&f.joints, frame).iter().map(pose).collect();
                for (i, was) in still.iter().enumerate() {
                    let mut l = local(i, all, &up);
                    if exact { l.x = was.x }
                    to.push(trs(&l));
                }
                let stiff = up[holder].then(&pose(&rest[holder]).undo().then(r.rest.last().expect("one")));
                far = far.max(len(sub(all.last().expect("one").x, stiff.x)));
            }
        }
        for s in 0..r.rig.strands.len() {
            out.chains.push(Chain { of: h.mat.clone(), parent: f.joints[holder].name.clone(), bones: names[s * n..(s + 1) * n].iter().cloned().chain(if s == 0 && r.rig.load.is_some() { names.last().cloned() } else { None }).collect(), radius: match h.of { Links::Rope(r) => r as f32, Links::Ring(l) => (l * 0.35) as f32, _ => 0.01 } });
        }
        let base = at as u16;
        out.looks.extend(r.look.into_iter().map(|l| Look { hangs: l.hangs.into_iter().map(|h| h.map(|(j, w)| if w > 0. { (j + base, w) } else { (0, 0.) })).collect(), ..l }));
        let tenth = |x: f64| ((x * 1e4).round() / 10.) as f32;
        out.said.push(Said { of: format!("{}, {} links", h.name, r.links * r.rig.strands.len()), bones: names.len(), off_mm: [0., 0.], on_limbs_mm: None, swings_mm: tenth(far), loop_mm: tenth(off), line: None, ms: 0. });
    }
    let ms = (t.elapsed().as_secs_f32() * 1e4).round() / 10.;
    out.said.iter_mut().for_each(|s| s.ms = ms);
    Ok(out)
}


#[cfg(test)]
mod tests {
    use super::over;

    #[test]
    fn a_chain_is_held_on_the_slope_of_a_lid_and_not_above_it() {
        let lid = [[0., 0., 0.1], [0.1, 0., 0.], [0., 0.1, 0.]];
        assert!((over(lid, [0.05, 0.]).unwrap() - 0.05).abs() < 1e-12);
        assert!((over([lid[0], lid[2], lid[1]], [0.02, 0.02]).unwrap() - 0.06).abs() < 1e-12);
        assert_eq!(over(lid, [0.08, 0.08]), None);
        // On its edge it has no top.
        assert_eq!(over([[0., 0., 0.], [0.1, 0., 0.], [0.1, 0., 0.1]], [0.05, 0.]), None);
    }
}
