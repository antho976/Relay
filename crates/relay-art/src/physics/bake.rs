//! Things that move, made a clip: assets let go, pushed, blown up, hung and hinged, each a bone of
//! one figure (each piece one, where it breaks), with what struck what and when beside it.

use super::hang::{between_two, top, Hung, Links, Slung};
use super::m::*;
use super::shape::Ground;
use super::thing::{Made, Thing};
use super::world::{Joint, Motor, World, FREE, LOCK};
use crate::engine::Built;
use crate::recipe::{AssetRecipe, FigureRecipe, RecipeError, Span};
use crate::rig::math::Trs;
use crate::rig::{Clip, Figure, HANGS};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use serde_json::{json, Value};
use std::sync::Arc;

/// `physics.sim(...)` and what was said to it.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Sim {
    pub seconds: Option<f64>,
    pub fps: f64,
    pub floor: Option<f64>,
    pub water: Option<f64>,
    pub wind: V,
    pub bodies: Vec<SimBody>,
    pub joints: Vec<SimJoint>,
    pub forces: Vec<Force>,
}

#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct SimBody {
    pub name: String,
    pub asset: String,
    pub made: Made,
    pub at: V,
    pub rot: V,
    /// It never moves, and is no bone: what the rest lands on, with its own triangles.
    pub fixed: bool,
    /// The fall that breaks it whole, metres a second.
    pub breaks: Option<f64>,
    pub push: V,
    pub spin: V,
    /// Held where it is until then.
    pub start: f64,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct SimJoint {
    pub kind: String,
    pub a: String,
    /// None: the world.
    pub b: Option<String>,
    pub at: V,
    /// Where it is held on the other, for a rope.
    pub to: Option<V>,
    pub axis: V,
    pub limits: Option<[f64; 2]>,
    /// How fast it is driven and how hard, degrees (metres) a second and newton metres.
    pub motor: Option<[f64; 2]>,
    pub snaps: Option<f64>,
    /// When it lets go, cut or opened.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub until: Option<f64>,
    /// A rope one sees: what of, and its material.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub seen: Option<Box<Hung>>,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Force {
    Blast { at: V, speed: f64, reach: f64, start: f64 },
    /// A knock: how fast it then goes.
    Push { body: String, by: V, at: Option<V>, start: f64 },
    /// A steady pull in newtons, along the body's own axes when `own`.
    Thrust { body: String, force: V, at: Option<V>, own: bool, start: f64, end: Option<f64> },
}

/// What struck what: for a sound, a spark, a puff of dust.
#[derive(Debug, Clone, PartialEq, Serialize, serde::Deserialize)]
pub struct Struck {
    pub t: f64,
    pub at: V,
    pub bone: String,
    pub on: String,
    /// What the two are made of.
    pub stuff: [String; 2],
    /// Metres a second as they met, and newton seconds.
    pub speed: f64,
    pub push: f64,
}

/// What a clip has of physics: when it is moved by it, and what is heard.
#[derive(Debug, Clone, Default, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Baked {
    /// From when until when bodies fall and lie as they do, and no eye for a performance applies.
    pub from: Option<[f32; 2]>,
    pub hits: Vec<Struck>,
    /// What broke: which, when, into how many.
    pub broke: Vec<(String, f64, usize)>,
    /// What came out otherwise than one would want it.
    pub notes: Vec<String>,
}

impl Baked {
    /// All of the clip, from no pose of a body: things let go.
    pub fn whole(&self) -> bool { self.from == Some([0., f32::MAX]) }
}

fn r(x: f64, by: f64) -> f64 { let y = (x * by).round() / by; if y == 0. { 0. } else { y } }

/// Faces of a built asset put on a figure, `hangs` one a point. What it is painted with comes with
/// it, under a name of its own where the figure has another of that name.
pub(super) fn put_on(f: &mut Figure, mut m: Mesh, mats: &[String], hangs: Vec<crate::rig::Hang>, maps: Option<&Arc<crate::tex::Maps>>, of: &str, stuffs: &[crate::tex::stuff::Stuff]) {
    let same = |a: Option<&crate::tex::Maps>, b: Option<&crate::tex::Maps>| match (a, b) { (None, None) => true, (Some(a), Some(b)) => a.files.len() == b.files.len() && a.files.iter().zip(&b.files).all(|(a, b)| Arc::ptr_eq(&a.1, &b.1) || a.1 == b.1), _ => false };
    let slot: Vec<u32> = mats.iter().map(|x| {
        let own = maps.and_then(|m| m.of(x));
        let short = of.strip_prefix("SM_").unwrap_or(of);
        let name = [x.clone(), format!("{x}_{short}")].into_iter().find(|n| !f.mats.contains(n) || same(f.maps.as_ref().and_then(|m| m.of(n)), own)).unwrap_or_else(|| x.clone());
        if let Some(k) = f.mats.iter().position(|y| *y == name) { return k as u32 }
        if f.look.materials.len() == f.mats.len() { f.look.materials.push(crate::gltf::plain_material(&name)) }
        f.mats.push(name.clone());
        // Glass on a lamp that hangs is glass still.
        if let Some(s) = stuffs.iter().find(|s| s.name == *x) {
            if f.look.materials.len() != f.mats.len() { f.look.materials = f.mats.iter().map(|m| crate::gltf::plain_material(m)).collect() }
            if let Some(m) = f.look.materials.last_mut() { s.onto(m) }
        }
        if let Some(own) = own {
            let own = crate::tex::Maps { material: name, others: Vec::new(), ..own.clone() };
            f.maps = Some(Arc::new(match f.maps.take() {
                None => own,
                Some(m) => { let mut m = (*m).clone(); m.others.push(Arc::new(own)); m }
            }));
        }
        f.mats.len() as u32 - 1
    }).collect();
    let of_face = |f: usize| m.u32s("mat").and_then(|s| slot.get(s[f] as usize)).or(slot.first()).copied().unwrap_or(0);
    let own: Vec<u32> = (0..m.faces()).map(of_face).collect();
    if f.mesh.u32s("named").is_some() && !f.named.is_empty() {
        let first = f.named.len() as u32;
        f.named.extend(mats.iter().cloned());
        let named: Vec<u32> = (0..m.faces()).map(|t| first + m.u32s("mat").map_or(0, |s| s[t])).collect();
        m.set_layer("named", Domain::Face, Data::U32(Arc::new(named)));
    }
    m.set_layer("mat", Domain::Face, Data::U32(Arc::new(own)));
    m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![f.parts.len() as u32; m.faces()])));
    f.parts.push(mats.first().cloned().unwrap_or_default());
    f.mesh.append(&m);
    f.skin.extend(hangs);
}

/// What one would hear of all the blows: of those at one time and between the same two the
/// strongest, of a landslide not each pebble.
pub(super) fn loudest(mut all: Vec<Struck>) -> Vec<Struck> {
    all.sort_by(|a, b| b.push.total_cmp(&a.push).then(a.t.total_cmp(&b.t)));
    let least = all.first().map_or(0., |h| h.push) * 0.02;
    let mut out: Vec<Struck> = Vec::new();
    for h in all {
        if h.push < least || out.len() >= 120 { break }
        let near = |o: &Struck| (o.t - h.t).abs() < 0.07 && (o.bone == h.bone && o.on == h.on || len(sub(o.at, h.at)) < 0.35);
        if !out.iter().any(near) { out.push(h) }
    }
    out.sort_by(|a, b| a.t.total_cmp(&b.t).then(b.push.total_cmp(&a.push)));
    out
}

/// One bone of what is made: a whole thing, or one piece of it.
struct Bit {
    bone: String,
    body: usize,
    mesh: Mesh,
    mats: Vec<String>,
    /// From the asset's origin to the bone's.
    middle: V,
}

pub fn asks(s: &Sim) -> impl Iterator<Item = &String> {
    s.bodies.iter().map(|b| &b.asset).chain(s.joints.iter().filter_map(|j| match j.seen.as_ref().map(|h| &h.of) { Some(Links::Asset(a)) => Some(a), _ => None }))
}

/// A rope one sees: its look, the bodies of its links, and the joint that holds it all.
struct Line { name: String, look: super::hang::Look, step: f64, links: Vec<usize>, all: usize, ends: [usize; 2] }

/// The figure and its one clip.
pub fn figure(fr: &FigureRecipe, s: &Sim, own: &dyn Fn(&AssetRecipe) -> Result<Arc<Built>, RecipeError>, built: &dyn Fn(&str) -> Option<Arc<Built>>) -> Result<Figure, RecipeError> {
    let wrong = |at: &Span, message: String, fix: &str| RecipeError { at: at.clone(), message, fix: Some(fix.into()) };
    if s.bodies.iter().all(|b| b.fixed) { return Err(wrong(&fr.span, format!("physics.sim({:?}) has nothing that moves", fr.name), "add(asset, at=(0, 0, 2))")) }
    // Whole steps between the clip's frames.
    let fps = s.fps.clamp(1., 240.);
    let every = (120. / fps).ceil().max(1.) as usize;
    let mut w = World::default();
    (w.floor, w.water, w.wind, w.dt) = (s.floor, s.water, s.wind, 1. / (fps * every as f64));
    let mut grounds: Vec<(String, &'static str)> = Vec::new();
    let mut stage = crate::rig::stage::Stage { floor: s.floor.map(|z| z as f32), things: Vec::new(), loose: Vec::new() };
    type Held = (usize, Arc<Built>, Arc<Thing>);
    let mut things: Vec<Option<Held>> = Vec::new();
    let mut notes: Vec<String> = Vec::new();
    for b in &s.bodies {
        let asset = built(&b.asset).ok_or_else(|| wrong(&b.span, format!("physics.sim() has {:?}, which the recipe does not build", b.asset), "give it an asset of this recipe that ends with .done()"))?;
        let at = Pose::new(b.at, euler(b.rot));
        if b.fixed {
            let mut m = asset.finished.mesh.clone();
            m.transform(&at.xf());
            let t = Thing::of(&asset, &b.made);
            w.ground.push((Arc::new(Ground::new(&m.tris().map(|t| t.map(|v| wide(m.positions[v as usize]))).collect::<Vec<_>>())), t.stuff.friction, t.stuff.bounce));
            grounds.push((b.name.clone(), t.stuff.name));
            stage.put(b.name.clone(), m);
            things.push(None);
            continue;
        }
        let t = if b.breaks.is_some() { Thing::broken(&asset, &b.made) } else { Thing::of(&asset, &b.made) };
        if b.breaks.is_some() && t.own.len() < 2 { return Err(wrong(&b.span, format!("{} is one part, and breaks into nothing", b.asset), "give the asset pieces: .done(shatter=shatter(20))")) }
        for u in &t.unknown { let n = format!("{u} says no stuff: weighed as {} kg/m3. made_of= or mass= says better", super::stuff::UNKNOWN.density); if !notes.contains(&n) { notes.push(n) } }
        let mut body = match b.breaks { Some(v) => t.breakable(&b.name, at, v), None => t.body(&b.name, at) };
        body.tag = things.len() as u32;
        (body.v, body.w) = (b.push, b.spin.map(f64::to_radians));
        let i = w.add(body);
        things.push(Some((i, asset, t)));
    }
    let find = |n: &str| s.bodies.iter().position(|b| b.name == n);
    // Bodies put a hair into each other are let be: what stands in another by design is held by a joint or welds.
    let moving: Vec<usize> = things.iter().flatten().map(|t| t.0).collect();
    for (k, i) in moving.iter().enumerate() {
        let deep = w.sunk(*i, &moving[..k]);
        if deep > 0.02 { notes.push(format!("{} begins {:.0} cm in something: it will be pushed out, so put it clear", w.bodies[*i].name, deep * 100.)) }
    }
    let world = w.add(super::world::Body::fixed("world", Vec::new(), Pose::HERE));
    let mut lines: Vec<Line> = Vec::new();
    let mut cut: Vec<(f64, usize)> = Vec::new();
    for j in &s.joints {
        let get = |n: &str| find(n).and_then(|k| things[k].as_ref().map(|t| t.0).or(Some(world))).ok_or_else(|| wrong(&j.span, format!("{}() of {n:?}, which the sim does not have", j.kind), "add() it first; its name is the asset's, or name="));
        let (a, b) = (match &j.b { Some(b) => get(b)?, None => world }, get(&j.a)?);
        if a == b { return Err(wrong(&j.span, format!("{}() holds {:?} to itself", j.kind, j.a), "to= another body, or none for the world")) }
        // Its own Z is what it turns about or slides along.
        let frame = Pose::new(j.at, between([0., 0., 1.], j.axis));
        let mut made = Joint::at(&w, a, b, frame);
        let lim = |deg: bool| j.limits.map_or(FREE, |[lo, hi]| if deg { [lo.to_radians(), hi.to_radians()] } else { [lo, hi] });
        match j.kind.as_str() {
            "hinge" => made.ang = [LOCK, LOCK, lim(true)],
            "slide" => { made.ang = [LOCK; 3]; made.lin = [LOCK, LOCK, lim(false)] }
            "weld" => made.ang = [LOCK; 3],
            "rope" => {
                let to = j.to.unwrap_or(j.at);
                made.fa = w.bodies[a].at.undo().then(&Pose::new(to, STILL));
                made.fb = w.bodies[b].at.undo().then(&Pose::new(j.at, STILL));
                let long = j.limits.map_or(len(sub(to, j.at)), |l| l[1]);
                made.rope = Some([0., long.max(0.001)]);
            }
            _ => if j.limits.is_some() { let l = lim(true); made.ang = [l, l, FREE] },
        }
        // Hinges drag a little, or a door that was kicked would swing for a minute.
        if j.kind == "hinge" { made.motor = Some(Motor { axis: 2, speed: 0., most: 0.12 * w.bodies[b].mass }) }
        if let Some([speed, most]) = j.motor { made.motor = Some(Motor { axis: 2, speed: speed.to_radians(), most }) }
        if let Some(n) = j.snaps { made.snaps = n }
        made.name = j.kind.clone();
        if j.kind != "rope" { w.pass(a, b) }
        if let (Some(to), Some([_, long])) = (j.to, made.rope) {
            let far = len(sub(to, j.at));
            if far > long * 1.001 { return Err(wrong(&j.span, format!("rope() of {:?} is {long:.2} m long and its ends are {far:.2} m apart", j.a), "a longer long=, or none: then it is as long as it is far")) }
        }
        let Some(h) = &j.seen else { if let Some(t) = j.until { cut.push((t, w.joints.len())) } w.joints.push(made); continue };
        let (from, long) = (j.to.unwrap_or(j.at), made.rope.map_or(0.1, |r| r[1]));
        let link = match &h.of { Links::Asset(a) => built(a).ok_or_else(|| wrong(&j.span, format!("rope() is of {a:?}, which the recipe does not build"), "give it an asset of this recipe that ends with .done()"))?, _ => own(&h.own(long).expect("links"))? };
        let Slung { bodies, step, look } = between_two(&h.of, &link, from, j.at, long).map_err(|m| wrong(&j.span, m, "link=.05"))?;
        let links: Vec<usize> = bodies.into_iter().map(|mut b| { b.tag = u32::MAX; b.name = h.name.clone(); w.add(b) }).collect();
        let half = [0., 0., step / 2.];
        let held = |w: &World, a: usize, b: usize, pa: V, pb: V| { let mut j = Joint::at(w, a, b, Pose::HERE); (j.fa, j.fb) = (Pose::new(pa, STILL), Pose::new(pb, STILL)); j };
        let (fa, fb) = (made.fa.x, made.fb.x);
        let first = w.joints.len();
        let down = mul(half, -1.);
        let mut more = vec![held(&w, a, links[0], fa, half), held(&w, *links.last().expect("a link"), b, down, fb)];
        for k in links.windows(2) { more.push(held(&w, k[0], k[1], down, half).ang([[-1.4, 1.4], [-1.4, 1.4], [-0.6, 0.6]])) }
        w.joints.extend(more);
        // What it hangs from and what hangs on it do not push its last links about.
        for l in links.iter().take(2).chain(links.iter().rev().take(2)) { w.pass(a, *l); w.pass(b, *l) }
        // Its links carry it; this one only sees that they are not drawn long.
        made.rope = Some([0., long * 1.01]);
        if let Some(t) = j.until { cut.push((t, w.joints.len())) }
        lines.push(Line { name: h.name.clone(), look, step, links, all: w.joints.len(), ends: [first, first + 1] });
        w.joints.push(made);
    }
    for f in &s.forces {
        if let Force::Push { body, .. } | Force::Thrust { body, .. } = f {
            if find(body).is_none_or(|k| s.bodies[k].fixed) { return Err(wrong(&fr.span, format!("a push on {body:?}, which is nothing that moves in it"), "name what was add()ed")) }
        }
    }
    // Held until their time.
    let mut held: Vec<(usize, f64, f64, V, V)> = s.bodies.iter().zip(&things).filter(|(b, _)| b.start > 0.).filter_map(|(b, t)| t.as_ref().map(|t| { let o = &mut w.bodies[t.0]; let was = (t.0, b.start, o.mass, o.v, o.w); (o.mass, o.v, o.w) = (0., O, O); was })).collect();

    // Its bones: one a thing, or one a piece when it is broken before the end; which is known only then.
    let longest = s.seconds.unwrap_or(10.).clamp(0.1, 120.);
    let frames = (longest * fps).round() as usize;
    let mut poses: Vec<Vec<Pose>> = Vec::with_capacity(frames + 1);
    let whole: Vec<(usize, u32)> = things.iter().enumerate().filter_map(|(k, t)| t.as_ref().map(|_| k)).flat_map(|k| { let t = &things[k].as_ref().expect("moves").2; (0..t.own.len().max(1) as u32).map(move |p| (k, p)) }).collect();
    let look = |w: &World| -> Vec<Pose> {
        whole.iter().map(|&(k, p)| {
            let (_, _, t) = things[k].as_ref().expect("moves");
            // The body the piece is of by now.
            let b = w.bodies.iter().find(|b| !b.gone && b.tag as usize == k && b.name == s.bodies[k].name && b.bonds.as_ref().is_none_or(|o| o.piece.contains(&p))).expect("a body");
            // Where the asset's origin is in the body's own space.
            let origin = match (&b.bonds, t.own.get(p as usize)) { (Some(o), Some(own)) => sub(o.own[p as usize].at, own.at), _ => mul(t.heft.at, -1.) };
            Pose::new(b.at.point(origin), b.at.q)
        }).chain(lines.iter().flat_map(|l| l.links.iter().map(|b| top(&w.bodies[*b].at, l.step)))).collect()
    };
    // What is a blow at all, by the weights there are: the rest is rattling.
    let loud = 0.3 * w.bodies.iter().filter(|b| b.mass > 0.).map(|b| b.mass).fold(0., f64::max);
    let mut hits = 0;
    let mut heard: Vec<Struck> = Vec::new();
    let mut quiet = 0;
    let stuff_of = |w: &World, i: usize| -> (String, String) {
        if i == super::world::FLOOR { return ("floor".into(), "floor".into()) }
        if i > super::world::FLOOR { let g = &grounds[i - super::world::FLOOR - 1]; return (g.0.clone(), g.1.into()) }
        let k = w.bodies[i].tag as usize;
        // Of what broke, the piece it was.
        let piece = w.bodies[i].bonds.as_ref().and_then(|b| b.piece.iter().min());
        (piece.map_or(w.bodies[i].name.clone(), |p| format!("{}_S{p:02}", w.bodies[i].name)), things.get(k).and_then(|t| t.as_ref()).map_or("", |t| t.2.stuff.name).into())
    };
    poses.push(look(&w));
    for frame in 0..frames {
        for sub_ in 0..every {
            let now = (frame * every + sub_) as f64 * w.dt;
            held.retain(|&(i, t, mass, v, spin)| {
                if now + 1e-9 < t { return true }
                let o = &mut w.bodies[i];
                (o.mass, o.v, o.w) = (mass, v, spin);
                false
            });
            let dt = w.dt;
            cut.retain(|&(t, j)| { if now + 1e-9 < t { return true } w.joints[j].on = false; let (a, b) = (w.joints[j].a, w.joints[j].b); w.wake(a); w.wake(b); false });
            let at = |t: f64| now <= t + 1e-9 && t < now + dt - 1e-9;
            for f in &s.forces {
                match f {
                    Force::Blast { at: p, speed, reach, start } if at(*start) => w.blast(*p, *speed, *reach),
                    Force::Push { body, by, at: p, start } if at(*start) => {
                        let k = find(body).unwrap_or(0);
                        for i in 0..w.bodies.len() {
                            if w.bodies[i].tag as usize != k || !w.bodies[i].moves() || i == world { continue }
                            let (mass, c) = (w.bodies[i].mass, w.bodies[i].at.x);
                            w.kick(i, mul(*by, mass), p.unwrap_or(c));
                        }
                    }
                    Force::Thrust { body, force, at: p, own, start, end } if now >= *start && end.is_none_or(|e| now < e) => {
                        let k = find(body).unwrap_or(0);
                        if let Some(i) = (0..w.bodies.len()).find(|i| w.bodies[*i].tag as usize == k && w.bodies[*i].moves()) {
                            let b = &w.bodies[i];
                            let (f, arm) = if *own { (turn(b.at.q, *force), p.map_or(O, |p| turn(b.at.q, sub(p, things[k].as_ref().map_or(O, |t| t.2.heft.at))))) } else { (*force, p.map_or(O, |p| sub(p, b.at.x))) };
                            w.force.push((i, f, cross(arm, f)));
                            w.wake(i);
                        }
                    }
                    _ => {}
                }
            }
            w.step();
            // Torn, it comes off where it hung.
            for l in &lines { if !w.joints[l.all].on && w.joints[l.ends[1]].on { w.joints[l.ends[1]].on = false; l.links.iter().for_each(|b| w.wake(*b)) } }
            for h in &w.hits[hits..] {
                if [h.a, h.b].iter().any(|i| w.bodies.get(*i).is_some_and(|b| b.tag == u32::MAX)) { continue }
                let ((on, so), (bone, sb)) = (stuff_of(&w, h.a), stuff_of(&w, h.b));
                let at = if h.a == super::world::FLOOR { [h.at[0], h.at[1], w.floor.unwrap_or(h.at[2])] } else { h.at };
                heard.push(Struck { t: r(h.t, 1e3), at: at.map(|x| r(x, 1e3)), bone, on, stuff: [sb, so], speed: r(h.speed, 100.), push: r(h.push, 100.) });
            }
            hits = w.hits.len();
        }
        poses.push(look(&w));
        // Still to the eye is still: where it was a third of a second ago.
        let ago = &poses[poses.len().saturating_sub(1 + (fps / 3.) as usize)];
        let still = w.time > 0.5 && ago.iter().zip(poses.last().expect("a pose")).all(|(a, b)| len(sub(a.x, b.x)) < 0.003 && len(log(qmul(b.q, qinv(a.q)))) < 0.02);
        quiet = if (w.rests() || still) && held.is_empty() && cut.is_empty() { quiet + 1 } else { 0 };
        // Left to itself it ends a moment after all lies still, and after all that was to happen has.
        let later = s.forces.iter().map(|f| match f { Force::Blast { start, .. } | Force::Push { start, .. } | Force::Thrust { start, .. } => *start }).fold(0., f64::max);
        if s.seconds.is_none() && quiet as f64 > fps * 0.3 && w.time > later { break }
        // And what only swings on, or rolls, dies down sooner than it would, or no clip would end.
        if s.seconds.is_none() && cut.is_empty() && w.time > later.max(s.joints.iter().filter_map(|j| j.until).fold(0., f64::max)).max(w.hits.iter().rev().find(|h| h.push > loud).map_or(0., |h| h.t)) + 1.2 { for b in w.bodies.iter_mut() { b.damp = (b.damp.max(0.05) * 1.03f64.powf(30. / fps)).min(8.) } }
    }
    if s.seconds.is_none() && quiet == 0 { notes.push(format!("still moving after {longest} s, where it is cut: seconds= says how long")) }

    let broken: Vec<bool> = (0..things.len()).map(|k| w.broke.iter().any(|b| w.bodies[b.0].tag as usize == k)).collect();
    let mut bits: Vec<Bit> = Vec::new();
    // Each bone's column among the poses.
    let mut column: Vec<usize> = Vec::new();
    for (c, &(k, p)) in whole.iter().enumerate() {
        let (_, asset, t) = things[k].as_ref().expect("moves");
        let name = &s.bodies[k].name;
        if broken[k] {
            let (mesh, mats, at) = &t.looks[p as usize];
            bits.push(Bit { bone: format!("{name}_S{p:02}"), body: k, mesh: mesh.clone(), mats: mats.clone(), middle: *at });
            column.push(c);
        } else if p == 0 {
            bits.push(Bit { bone: name.clone(), body: k, mesh: asset.finished.mesh.clone(), mats: asset.finished.mats.clone(), middle: O });
            column.push(c);
        }
    }
    let to = |p: &Pose, middle: V| Trs { t: thin(p.point(middle)), r: p.q.map(|x| x as f32), s: [1.; 3] };
    let mut f = Figure { name: fr.name.clone(), ..Figure::default() };
    f.joints.push(crate::rig::Joint { name: "root".into(), parent: None, rest: Trs::HERE });
    for (n, b) in bits.iter().enumerate() {
        let rest = to(&poses[0][column[n]], b.middle);
        f.joints.push(crate::rig::Joint { name: b.bone.clone(), parent: Some(0), rest });
        let mut m = b.mesh.clone();
        m.transform(&rest.xf());
        let mut hang = [(0u16, 0f32); HANGS];
        hang[0] = (n as u16 + 1, 1.);
        let hangs = vec![hang; m.vertices()];
        let of = &things[b.body].as_ref().expect("moves").1;
        put_on(&mut f, m, &b.mats, hangs, of.finished.maps.as_ref(), &of.finished.name, &of.stuffs);
    }
    f.notes = notes;
    let mut c = whole.len();
    for l in lines {
        let first = f.joints.len();
        for k in 0..l.links.len() { f.joints.push(crate::rig::Joint { name: format!("{}_{:02}", l.name, k + 1), parent: Some(0), rest: to(&poses[0][c + k], O) }) }
        c += l.links.len();
        let hangs = l.look.hangs.iter().map(|h| h.map(|(j, w)| if w > 0. { (j + first as u16, w) } else { (0, 0.) })).collect();
        put_on(&mut f, l.look.mesh, &l.look.built.finished.mats, hangs, l.look.built.finished.maps.as_ref(), &l.look.built.finished.name, &l.look.built.stuffs);
    }
    let frames: Vec<Vec<Trs>> = poses.iter().map(|p| std::iter::once(Trs::HERE).chain(bits.iter().enumerate().map(|(n, b)| to(&p[column[n]], b.middle))).chain(p[whole.len()..].iter().map(|p| to(p, O))).collect()).collect();
    // What was whole to the end has the one bone.
    for h in &mut heard { for n in [&mut h.bone, &mut h.on] { if let Some((k, _)) = n.rsplit_once("_S").and_then(|(a, _)| s.bodies.iter().enumerate().find(|(_, b)| b.name == a)) { if !broken[k] { *n = s.bodies[k].name.clone() } } } }
    let heard = loudest(heard);
    let broke: Vec<(String, f64, usize)> = w.broke.iter().map(|b| (w.bodies[b.0].name.clone(), r(b.1, 1e3), b.2.len())).collect();
    let mut did = Vec::new();
    if let Some(h) = heard.iter().max_by(|a, b| a.push.total_cmp(&b.push).then(b.t.total_cmp(&a.t))) {
        did.push(json!({"hits": heard.len(), "hardest": {"t": h.t, "bone": h.bone, "on": h.on, "speed": h.speed}}));
    }
    for (n, t, k) in broke.iter().take(4) { did.push(json!({"broke": n, "t": t, "into": k})) }
    for (i, t) in w.snapped.iter().take(4) { did.push(json!({"snapped": w.joints[*i].name, "t": r(*t, 1e3)})) }
    did.push(json!({"rests": if quiet > 0 { json!(r(frames.len() as f64 / fps - quiet as f64 / fps, 100.)) } else { Value::Bool(false) }}));
    f.clips.push(Clip { name: fr.name.clone(), fps: fps as f32, frames, stage, did, physics: Baked { from: Some([0., f32::MAX]), hits: heard, broke, notes: Vec::new() }, ..Clip::default() });
    Ok(f)
}
