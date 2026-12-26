//! Placing by letting go: things dropped, heaped, strewn or knocked into a level, left where they
//! come to rest. What `put()` placed stands under them; `settle()` lets go of that too.

use super::m::*;
use super::shape::{Convex, Ground};
use super::thing::{Made, Thing};
use super::world::{Body, World, FLOOR};
use crate::engine::Built;
use crate::recipe::{Collide, Placed, Recipe, RecipeError, Span};
use serde::Serialize;
use serde_json::{json, Value};
use std::sync::Arc;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum How { Drop, Pile, Scatter, Settle }

/// One `physics.drop()`, `pile()`, `scatter()` or `settle()`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Fall {
    pub how: How,
    /// The assets it takes from, turn about; for `settle` those let go of, all when none.
    pub things: Vec<String>,
    pub made: Made,
    pub n: u32,
    pub at: V,
    /// A placed asset they land on.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub on: Option<String>,
    /// How far they are spread, along X and Y.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub wide: Option<[f64; 2]>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub rot: Option<V>,
    /// Turned any way, or standing as they were made.
    pub tumble: bool,
    /// How fast some are knocked, by asset.
    pub push: Vec<(String, V)>,
    pub spin: V,
    pub floor: Option<f64>,
    pub seed: u64,
    pub kind: String,
    #[serde(skip)]
    pub span: Span,
}

/// A level with everything at rest.
#[derive(Debug, Clone, Default)]
pub struct Level {
    pub placed: Vec<Placed>,
    /// What each fall and each strewing came to, for the answer.
    pub said: Vec<Value>,
    /// What is there in many copies, and the place's eye: where, towards what, its lens.
    pub strewn: Vec<crate::place::Strewn>,
    pub eye: Option<([f64; 3], [f64; 3], f64)>,
    /// Where water throws up spray, and mist hangs: the middle, how far round, how much.
    pub spray: Vec<([f32; 3], f32, f32)>,
    /// Where the sky's sun went, if it could not stay ([`crate::place::Laid`]).
    pub sun: Option<[f32; 2]>,
    /// What part of the air before the eye the sun reaches, on the whole and towards the sun.
    pub open: Option<[f32; 2]>,
}

struct Stood { p: Placed, built: Arc<Built>, level: bool }

fn r(x: f64, by: f64) -> f64 { let y = (x * by).round() / by; if y == 0. { 0. } else { y } }

/// The place `put()` would be given for a body of this thing.
fn place(t: &Thing, b: &Body) -> (V, V) {
    let at = b.at.point(mul(t.heft.at, -1.));
    (at.map(|x| r(x, 1e4)), degrees(b.at.q).map(|x| r(x, 1e3)))
}

fn world_tris(b: &Built, at: &Pose) -> Vec<[V; 3]> {
    let m = &b.finished.mesh;
    let r = mat(at.q);
    let p: Vec<V> = m.positions.iter().map(|p| add(on(&r, wide(*p)), at.x)).collect();
    m.tris().map(|t| t.map(|v| p[v as usize])).collect()
}

fn pose(p: &Placed) -> Pose { Pose::new(p.at, euler(p.rot)) }

/// Every fall of a recipe, one after another, on what is there by then.
pub fn level(recipe: &Recipe, built: &dyn Fn(&str) -> Option<Arc<Built>>) -> Result<Level, RecipeError> {
    let mut all: Vec<Stood> = recipe.placed.iter().filter_map(|p| {
        let asset = recipe.assets.iter().find(|a| a.name == p.mesh);
        // What is entered or walked on as its own triangles is the level, not something in it.
        let level = asset.and_then(|a| a.done.as_ref()).is_some_and(|d| matches!(d.collide, Collide::Mesh | Collide::No));
        built(&p.mesh).map(|built| Stood { p: p.clone(), built, level })
    }).collect();
    let mut out = Level::default();
    for f in &recipe.falls {
        let said = fall(f, &mut all, built)?;
        out.said.push(said);
    }
    out.placed = if recipe.falls.is_empty() { recipe.placed.clone() } else { all.into_iter().map(|s| s.p).collect() };
    Ok(out)
}

fn wrong(f: &Fall, message: String, fix: &str) -> RecipeError { RecipeError { at: f.span.clone(), message, fix: Some(fix.into()) } }

fn fall(f: &Fall, all: &mut Vec<Stood>, built: &dyn Fn(&str) -> Option<Arc<Built>>) -> Result<Value, RecipeError> {
    let word = serde_json::to_value(f.how).ok().and_then(|v| v.as_str().map(str::to_string)).unwrap_or_default();
    let mut things: Vec<(Arc<Built>, Arc<Thing>)> = Vec::new();
    for n in &f.things {
        let b = built(n).ok_or_else(|| wrong(f, format!("physics.{word}() of {n:?}, which the recipe does not build"), "give it an asset of this recipe that ends with .done()"))?;
        let t = Thing::of(&b, &f.made);
        if t.shapes.is_empty() { return Err(wrong(f, format!("{n} has no shape to fall with"), "give the asset a part")) }
        things.push((b, t));
    }
    let mut w = World::default();
    w.floor = f.floor;
    let mut notes: Vec<String> = Vec::new();
    let mut unknown: Vec<String> = things.iter().flat_map(|t| t.1.unknown.clone()).collect();

    // Who is let go of, of what stands.
    let loose: Vec<usize> = if f.how != How::Settle { Vec::new() } else {
        (0..all.len()).filter(|i| if f.things.is_empty() { !all[*i].level } else { f.things.contains(&all[*i].p.mesh) }).collect()
    };
    if f.how == How::Settle && loose.is_empty() {
        return Err(wrong(f, "physics.settle() has nothing to let go of".into(), "put() props first; an asset whose done() says collide=\"mesh\" is the level and stays"));
    }
    // Where it lands.
    let stand = match &f.on {
        None => None,
        Some(n) => {
            let s = all.iter().find(|s| s.p.mesh == *n).ok_or_else(|| wrong(f, format!("physics.{word}() on {n:?}, which is not placed"), "put() it first: on= is the name of a placed asset"))?;
            let m = pose(&s.p);
            let (lo, hi) = super::shape::bounds(s.built.finished.mesh.positions.iter().map(|p| m.point(wide(*p))));
            Some((lo, hi))
        }
    };
    let size = things.iter().map(|(_, t)| len(sub(t.hi, t.lo))).fold(0., f64::max);
    let n = f.n.max(1) as usize;
    let heap = things.iter().map(|(_, t)| { let s = sub(t.hi, t.lo); s[0] * s[1] * s[2] }).sum::<f64>() / things.len().max(1) as f64 * n as f64;
    let own = match f.how { How::Drop => 0., How::Pile => (2. * (heap * 0.8 / 2.8).cbrt()).max(size * 1.15), _ => (heap.cbrt() * 2.).max(size * (n as f64).sqrt() * 1.3) };
    let (at, spread) = match stand {
        Some((lo, hi)) => {
            let full = [(hi[0] - lo[0] - size * 0.5).max(0.) * 0.9, (hi[1] - lo[1] - size * 0.5).max(0.) * 0.9];
            ([(lo[0] + hi[0]) / 2. + f.at[0], (lo[1] + hi[1]) / 2. + f.at[1], hi[2] + f.at[2]], f.wide.unwrap_or(if f.how == How::Scatter { full } else { full.map(|x| x.min(own)) }))
        }
        None => (f.at, f.wide.unwrap_or([own; 2])),
    };
    // What stands still under and round it, near enough to be met.
    let far = 3. + spread[0].max(spread[1]) / 2. + size;
    let mut ground: Vec<(usize, Arc<Ground>)> = Vec::new();
    for (i, s) in all.iter().enumerate() {
        if loose.contains(&i) { continue }
        let m = pose(&s.p);
        let r = &s.built.report;
        let c = m.point(mul(add(wide(r.bbox_min), wide(r.bbox_max)), 0.5));
        let half = len(sub(wide(r.bbox_max), wide(r.bbox_min))) / 2.;
        if f.how != How::Settle && (c[0] - at[0]).hypot(c[1] - at[1]) > far + half { continue }
        ground.push((i, Arc::new(Ground::new(&world_tris(&s.built, &m)))));
    }
    for (i, g) in &ground {
        let t = Thing::of(&all[*i].built, &Made::default());
        w.ground.push((g.clone(), t.stuff.friction, t.stuff.bounce));
    }
    let top = |x: f64, y: f64, from: f64| -> f64 {
        let own = ground.iter().filter_map(|(_, g)| g.under([x, y, from])).fold(f64::MIN, f64::max);
        own.max(f.floor.unwrap_or(f64::MIN))
    };
    let mut d = Dice(f.seed.wrapping_mul(0x9E37_79B9).wrapping_add(17));
    let mut who: Vec<(usize, usize)> = Vec::new();
    let mut before: Vec<Pose> = Vec::new();
    if f.how == How::Settle {
        for i in &loose {
            let t = Thing::of(&all[*i].built, &f.made);
            unknown.extend(t.unknown.clone());
            let mut b = t.body(&all[*i].p.mesh, pose(&all[*i].p));
            before.push(b.at);
            for (n, v) in &f.push { if *n == all[*i].p.mesh { b.v = *v } }
            things.push((all[*i].built.clone(), t));
            who.push((w.add(b), things.len() - 1));
        }
        for (n, _) in &f.push {
            if !loose.iter().any(|i| all[*i].p.mesh == *n) { return Err(wrong(f, format!("physics.settle() pushes {n:?}, which is not among what it lets go of"), "push= is {placed asset: (x, y, z) metres a second}")) }
        }
        // What was put a hair into what it stands on is let out of it gently; what is deep is said.
        free(&mut w, &who, &mut notes);
        w.settle(1.);
    }
    // The rest are let go one after another, each over what is there, where there is room.
    let turn_of = |d: &mut Dice| match f.rot {
        Some(r) if f.how == How::Drop => euler(r),
        r => {
            let base = r.map_or(STILL, euler);
            if f.tumble { d.turn() } else { qmul(exp([0., 0., d.from(0., std::f64::consts::TAU)]), qmul(exp([d.from(-0.12, 0.12), d.from(-0.12, 0.12), 0.]), base)) }
        }
    };
    let mut spots: Vec<[f64; 2]> = Vec::new();
    if f.how == How::Scatter {
        // Each the farthest of some from those before it: spread as thrown grain is, not in rows.
        for _ in 0..n {
            let mut best = (-1., [0.; 2]);
            for _ in 0..12 {
                let p = [d.from(-0.5, 0.5) * spread[0], d.from(-0.5, 0.5) * spread[1]];
                let near = spots.iter().map(|s: &[f64; 2]| (s[0] - p[0]).hypot(s[1] - p[1])).fold(f64::MAX, f64::min);
                if near > best.0 { best = (near, p) }
            }
            spots.push(best.1);
        }
    }
    let count = if f.how == How::Settle { 0 } else { n };
    // A heap is poured into a ring that is then taken away, or big things would each roll off alone.
    let ring: Vec<usize> = if f.how != How::Pile || n < 3 { Vec::new() } else {
        let r = (spread[0].max(spread[1]) / 2.).max(size * 0.55);
        (0..14).map(|k| {
            let a = k as f64 / 14. * std::f64::consts::TAU;
            let half = r * (std::f64::consts::PI / 14.).tan() * 1.1;
            let wall = Convex::block([0., -half, -2.], [0.1, half, 60. * size.max(0.1)]);
            let mut b = Body::fixed("ring", vec![wall], Pose::new([at[0] + r * a.cos(), at[1] + r * a.sin(), at[2]], exp([0., 0., a])));
            b.friction = 0.02;
            w.add(b)
        }).collect()
    };
    let mut next = 0;
    let mut quiet = 0;
    let mut last = w.time;
    // A ceiling is over it all: what is looked for is under that.
    let from = at[2] + 2.2;
    while next < count && w.time < 60. {
        for _ in 0..3 {
            if next >= count { break }
            let (_, t) = &things[next % f.things.len()];
            let reach = t.shapes.iter().map(|s| len(sub(s.middle, t.heft.at)) + s.reach).fold(0., f64::max);
            let spot = match f.how {
                How::Drop if next == 0 => [0.; 2],
                How::Drop => [d.from(-0.2, 0.2) * size, d.from(-0.2, 0.2) * size],
                How::Scatter => spots[next],
                // Nearer the middle more often, as a heap grows.
                _ => { let (a, r) = (d.from(0., std::f64::consts::TAU), 0.5 * d.one().sqrt() * (1. - reach / spread[0].max(spread[1]).max(reach * 1.4) * 1.4).max(0.)); [a.cos() * r * spread[0], a.sin() * r * spread[1]] }
            };
            let q = turn_of(&mut d);
            let m = mat(q);
            let low = t.shapes.iter().flat_map(|s| s.p.iter().map(|p| dot(m[2], sub(*p, t.heft.at)) - s.r)).fold(f64::MAX, f64::min);
            let (x, y) = (at[0] + spot[0], at[1] + spot[1]);
            let mut b = t.body(&t.name, Pose::HERE);
            b.at.q = q;
            if f.how == How::Drop && next == 0 {
                b.at.x = Pose::new(at, q).point(t.heft.at);
            } else {
                let under = [[0., 0.], [0.7, 0.], [-0.7, 0.], [0., 0.7], [0., -0.7]].iter().map(|o| top(x + o[0] * reach, y + o[1] * reach, from.max(at[2] + reach * 4.))).fold(f64::MIN, f64::max).max(if ground.is_empty() && f.floor.is_none() { at[2] } else { f64::MIN });
                let least = under.max(if f.on.is_some() || f.how == How::Drop { at[2] } else { f64::MIN }) - low + 0.004;
                b.at.x = [x, y, least];
                let near: Vec<usize> = who.iter().map(|w| w.0).filter(|k| { let o = &w.bodies[*k]; (o.at.x[0] - x).hypot(o.at.x[1] - y) < reach + o.far() }).collect();
                // In the way of what still falls there: a moment later.
                if near.iter().any(|k| w.bodies[*k].v[2] < -0.4) && w.time - last < 0.4 { continue }
                b.at.x[2] = lay(&mut w, &b, &near, least) + if f.how == How::Scatter { 0.01 } else { 0.04 * size };
            }
            (b.v, b.w) = (f.push.first().map_or(O, |p| p.1), f.spin.map(f64::to_radians));
            if f.how == How::Pile { b.damp = 0.5 }
            who.push((w.add(b), next % f.things.len()));
            next += 1;
            last = w.time;
        }
        w.step();
    }
    if !ring.is_empty() {
        for _ in 0..(1.2 / w.dt) as usize { w.step() }
        for k in ring { w.bodies[k].gone = true }
        // It gives, and does not burst.
        for (b, _) in &who { w.wake(*b); w.bodies[*b].damp = 2. }
        last = w.time;
    }
    // Until all is at rest; what rocks on and on is held back more and more.
    let end = w.time + 25.;
    while !w.rests() && w.time < end {
        w.step();
        quiet += 1;
        if w.time - last > 2. && quiet % 30 == 0 { for (b, _) in &who { let b = &mut w.bodies[*b]; b.damp = (b.damp * 1.3).max(0.1) } }
        // Off the edge of the world.
        for (b, _) in &who { let b = &mut w.bodies[*b]; if b.at.x[2] < f.floor.unwrap_or(0.) - 30. && !b.gone { b.gone = true } }
    }
    let rests = w.rests();
    // Weight has pressed them a hair into each other: hardly heavy for a moment, they part.
    w.gravity = mul(w.gravity, 0.04);
    w.sleeps = false;
    for (b, _) in &who { let b = &mut w.bodies[*b]; (b.asleep, b.damp, b.v, b.w) = (false, 25., O, O) }
    let settled = w.time;
    for _ in 0..40 { w.step() }
    let lost = who.iter().filter(|(b, _)| w.bodies[*b].gone).count();
    if lost > 0 { notes.push(format!("{lost} fell out of the level and are left out: put() a floor under them, or leave floor=0")) }
    if !rests { notes.push("some still rocked after 25 s and were stopped where they were".into()) }
    let high = who.iter().filter(|(b, _)| !w.bodies[*b].gone).map(|(b, _)| w.bodies[*b].high()).fold(f64::MIN, f64::max);
    if let Some((lo, hi)) = stand {
        let off = who.iter().filter(|(b, _)| { let x = w.bodies[*b].at.x; x[2] < hi[2] - 0.02 || x[0] < lo[0] || x[0] > hi[0] || x[1] < lo[1] || x[1] > hi[1] }).count();
        if off > 0 { notes.push(format!("{off} of {} fell off {}: fewer, or a smaller wide=", who.len(), f.on.as_deref().unwrap_or(""))) }
    }
    let mut said = json!({"physics": word, "of": f.things, "n": who.len() - lost, "seconds": r(settled, 100.)});
    if f.how == How::Settle {
        // Who went anywhere, the farthest first.
        let mut went: Vec<(f64, f64, usize)> = who.iter().enumerate().map(|(k, (b, _))| (len(sub(w.bodies[*b].at.x, before[k].x)), len(log(qmul(w.bodies[*b].at.q, qinv(before[k].q)))).to_degrees(), k)).collect();
        went.sort_by(|a, b| (b.0 + b.1 / 90.).total_cmp(&(a.0 + a.1 / 90.)).then(a.2.cmp(&b.2)));
        let far: Vec<Value> = went.iter().filter(|g| g.0 > 0.02 || g.1 > 5.).take(6).map(|g| json!({"asset": all[loose[g.2]].p.mesh, "from": all[loose[g.2]].p.at, "went_cm": r(g.0 * 100., 10.), "turned": r(g.1, 1.)})).collect();
        said["moved"] = json!(went.iter().filter(|g| g.0 > 0.02 || g.1 > 5.).count());
        if !far.is_empty() { said["farthest"] = json!(far) }
        said.as_object_mut().map(|o| if f.things.is_empty() { o.remove("of") } else { None });
    } else {
        if high > f64::MIN { said["top"] = json!(r(high, 1000.)) }
    }
    unknown.sort();
    unknown.dedup();
    if !unknown.is_empty() { notes.push(format!("{} says no stuff: weighed as {} kg/m3. made_of= or mass= says better", unknown.join(", "), super::stuff::UNKNOWN.density)) }
    if !notes.is_empty() { said["notes"] = json!(notes) }
    let gone: Vec<usize> = who.iter().enumerate().filter(|(_, (b, _))| w.bodies[*b].gone).map(|(k, _)| k).collect();
    for (k, (b, t)) in who.iter().enumerate() {
        let (at, rot) = place(&things[*t].1, &w.bodies[*b]);
        if f.how == How::Settle {
            let s = &mut all[loose[k]];
            (s.p.at, s.p.rot) = (at, rot);
        } else if !gone.contains(&k) {
            all.push(Stood { p: Placed { mesh: things[*t].1.name.clone(), at, rot, kind: f.kind.clone(), props: Default::default(), span: f.span.clone() }, built: things[*t].0.clone(), level: false });
        }
    }
    if f.how == How::Settle && !gone.is_empty() {
        let out: Vec<usize> = gone.iter().map(|k| loose[*k]).collect();
        let mut i = 0;
        all.retain(|_| { i += 1; !out.contains(&(i - 1)) });
    }
    Ok(said)
}

/// How low a body may be where it is, over some others, without being in any: poured, not thrown.
fn lay(w: &mut World, b: &Body, near: &[usize], least: f64) -> f64 {
    let low = b.at.x[2] - b.low();
    let over = near.iter().map(|k| w.bodies[*k].high()).fold(f64::MIN, f64::max) + low + 0.002;
    if over <= least { return least }
    let i = w.add(Body { at: Pose::new([b.at.x[0], b.at.x[1], over], b.at.q), ..b.clone() });
    let step = b.far() * 0.2;
    let mut z = over;
    let clear = |w: &mut World, z: f64| { w.bodies[i].at.x[2] = z; w.sunk(i, near) <= 0. };
    while z > least && clear(w, z - step) { z -= step }
    let (mut free, mut met) = (0., step);
    for _ in 0..5 { let m = (free + met) / 2.; if clear(w, z - m) { free = m } else { met = m } }
    w.bodies.pop();
    (z - free).max(least)
}

/// Things put into each other or into the ground lifted out before they are let go, or they would
/// burst apart: each up until it is clear, the lowest first.
fn free(w: &mut World, who: &[(usize, usize)], notes: &mut Vec<String>) {
    let mut order: Vec<usize> = who.iter().map(|b| b.0).collect();
    order.sort_by(|a, b| w.bodies[*a].low().total_cmp(&w.bodies[*b].low()).then(a.cmp(b)));
    let mut set: Vec<usize> = Vec::new();
    let mut raised = 0;
    for i in order {
        let from = w.bodies[i].at.x[2];
        for _ in 0..40 {
            let deep = w.sunk(i, &set);
            if deep <= 0.0008 { break }
            w.bodies[i].at.x[2] += deep + 0.0004;
        }
        if w.bodies[i].at.x[2] - from > 0.02 { raised += 1 }
        set.push(i);
    }
    if raised > 0 { notes.push(format!("{raised} stood more than 2 cm in something and were lifted out before they were let go")) }
}

/// Whether what a level places holds as it stands, and what does not.
pub fn holds(placed: &[Placed], recipe: &Recipe, built: &dyn Fn(&str) -> Option<Arc<Built>>, seconds: f64) -> Value {
    let mut w = World::default();
    let mut who = Vec::new();
    for p in placed {
        let Some(b) = built(&p.mesh) else { continue };
        let level = recipe.assets.iter().find(|a| a.name == p.mesh).and_then(|a| a.done.as_ref()).is_some_and(|d| matches!(d.collide, Collide::Mesh | Collide::No));
        if level {
            w.ground.push((Arc::new(Ground::new(&world_tris(&b, &pose(p)))), 0.6, 0.1));
        } else {
            let t = Thing::of(&b, &Made::default());
            let i = w.add(t.body(&p.mesh, pose(p)));
            who.push((i, p, w.bodies[i].at));
        }
    }
    let quiet = w.settle(seconds);
    let mut went: Vec<(f64, f64, &Placed)> = who.iter().map(|(i, p, was)| (len(sub(w.bodies[*i].at.x, was.x)), len(log(qmul(w.bodies[*i].at.q, qinv(was.q)))).to_degrees(), *p)).collect();
    went.retain(|g| g.0 > 0.02 || g.1 > 6.);
    went.sort_by(|a, b| (b.0 + b.1 / 90.).total_cmp(&(a.0 + a.1 / 90.)));
    let mut v = json!({"holds": went.is_empty(), "things": who.len(), "moved": went.len()});
    if !quiet { v["still_moving_after_s"] = json!(seconds) }
    if !went.is_empty() {
        v["farthest"] = json!(went.iter().take(8).map(|g| json!({"asset": g.2.mesh, "at": g.2.at, "went_cm": r(g.0 * 100., 10.), "turned": r(g.1, 1.)})).collect::<Vec<_>>());
        v["fix"] = json!("physics.settle() leaves them where they come to rest");
    }
    v
}

/// The assets a level's falls ask for.
pub fn asks(f: &Fall) -> impl Iterator<Item = &String> { f.things.iter().chain(&f.on) }

impl World {
    /// How far a body is in the floor, the ground or some others, at worst.
    pub fn sunk(&self, i: usize, others: &[usize]) -> f64 {
        use super::contact::{meet, meet_side, Hint};
        let b = &self.bodies[i];
        let m = mat(b.at.q);
        let mut deep = 0f64;
        for s in b.shapes.iter() {
            if let Some(z) = self.floor { deep = deep.max(s.p.iter().map(|p| z - (dot(m[2], *p) + b.at.x[2] - s.r)).fold(f64::MIN, f64::max)) }
            let c = add(on(&m, s.middle), b.at.x);
            for (g, ..) in &self.ground {
                g.near(c.map(|x| x - s.reach), c.map(|x| x + s.reach), |t| if let Some(p) = meet_side(&g.tris[t], s, &m, b.at.x, 0.) { deep = p.points.iter().fold(deep, |d, p| d.max(-p.d)) });
            }
            for &j in others {
                let o = &self.bodies[j];
                let mo = mat(o.at.q);
                let rel = mm(&flip(&mo), &m);
                let x = back(&mo, sub(b.at.x, o.at.x));
                for t in o.shapes.iter() {
                    if len(sub(add(on(&rel, s.middle), x), t.middle)) > s.reach + t.reach { continue }
                    if let Some(p) = meet(t, s, &rel, x, &mut Hint::default(), 0.) { deep = p.points.iter().fold(deep, |d, p| d.max(-p.d)) }
                }
            }
        }
        deep
    }
}

impl Ground {
    /// How high the ground is straight under a place.
    pub fn under(&self, p: V) -> Option<f64> {
        let mut best: Option<f64> = None;
        self.near([p[0], p[1], self.lo[2] - 1.], p, |t| {
            let [a, b, c] = [self.tris[t].p[0], self.tris[t].p[1], self.tris[t].p[2]];
            let side = |a: V, b: V| (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
            let (u, v, w) = (side(b, c), side(c, a), side(a, b));
            let s = u + v + w;
            if s.abs() < 1e-14 || !(u >= 0. && v >= 0. && w >= 0. || u <= 0. && v <= 0. && w <= 0.) { return }
            let z = (u * a[2] + v * b[2] + w * c[2]) / s;
            if z <= p[2] && best.is_none_or(|b| z > b) { best = Some(z) }
        });
        best
    }
}

/// What a hit was on: the floor, or a name.
pub fn name_of(w: &World, i: usize, ground: &[String]) -> String {
    if i == FLOOR { "floor".into() } else if i > FLOOR { ground.get(i - FLOOR - 1).cloned().unwrap_or_else(|| "ground".into()) } else { w.bodies[i].name.clone() }
}
