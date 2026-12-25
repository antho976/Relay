//! What an agent would see if it watched a clip, said in numbers so it need not: weight that is
//! off the feet, a blow with no weight behind it, a spine that never moves, a body that never
//! moves at all, something held that goes into the body, and what the
//! recipe said must be true (`expect()`). Each is one finding at most, with its time and how far.

use super::act::target;
use super::math::{degrees, inv, invert, qmul, Trs};
use super::motion::{feet, scale_of, soles};
use super::{Clip, Figure};
use crate::check::Severity::{self, Error, Warning};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{cross, dot, len, sub, unit, V3};

pub type Say<'a> = dyn FnMut(&'static str, Severity, String, &str) + 'a;

/// What the checks share: the clip's poses, each joint in the figure's space.
pub struct Seen<'a> {
    pub f: &'a Figure,
    pub c: &'a Clip,
    pub rest: &'a [Trs],
    pub frames: &'a [Vec<Trs>],
    /// It walks or runs: its weight is meant to fall from foot to foot.
    pub walks: bool,
}

impl Seen<'_> {
    pub fn time(&self, i: usize) -> f32 {
        (i as f32 / self.c.fps * 100.).round() / 100.
    }
    pub fn scale(&self) -> f32 {
        scale_of(self.rest)
    }
    pub fn name(&self, j: usize) -> &str {
        &self.f.joints[j].name
    }
}

pub fn all(s: &Seen, say: &mut Say) {
    if s.frames.len() < 2 {
        return;
    }
    let mass = masses(s.f, s.rest);
    let middle: Vec<V3> = s.frames.iter().map(|g| centre(&mass, g)).collect();
    balance(s, &middle, say);
    blow(s, &middle, say);
    lifeless(s, say);
    // The fingers of a grip() are on what they hold by their skin already: it is the rest of the body that is asked,
    // and by points all over the thing: a blade goes through a leg between its ends.
    let mut told = false;
    held(s, &mut |check, how, said, fix| if !super::watch::gripped(s, &said) { told = true; say(check, how, said, fix) });
    if !told { super::watch::through(s, say) }
    super::watch::all(s, say);
    expected(s, say);
}

// ------------------------------------------------------------------ weight

/// Each joint's share of the body's weight, by the area of skin on it, and where its middle is in
/// the joint's own space. A figure with no skin weighs the same at every joint.
fn masses(f: &Figure, rest: &[Trs]) -> Vec<(f32, V3)> {
    let mut sum = vec![(0f32, [0f32; 3]); f.joints.len()];
    if f.mesh.faces() == 0 || f.skin.len() != f.mesh.vertices() {
        return rest.iter().map(|_| (1., [0.; 3])).collect();
    }
    // Cloth and thin plate are none of it, a finger is.
    let (thick, scale) = (thickness(f), scale_of(rest));
    let mat = f.mesh.u32s("mat");
    for t in 0..f.mesh.faces() {
        let v = f.mesh.face_verts(t);
        let a = f.mesh.face_area(t) / 3. * mat.and_then(|m| thick.get(m[t] as usize)).map_or(1., |t| ((t / scale - 0.003) / 0.007).clamp(0., 1.));
        for &k in v {
            let (j, p) = (f.skin[k as usize][0].0 as usize, f.mesh.positions[k as usize]);
            sum[j].0 += a;
            (0..3).for_each(|i| sum[j].1[i] += a * p[i]);
        }
    }
    sum.iter().enumerate().map(|(j, (m, p))| {
        let at = if *m > 0. { p.map(|x| x / m) } else { rest[j].t };
        (*m, invert(&rest[j].xf()).point(at))
    }).collect()
}

/// The share of a body's weight that is of this joint and what hangs on it.
pub(super) fn weight_of(f: &Figure, rest: &[Trs], joint: usize) -> f32 {
    let mass = masses(f, rest);
    let of = |all: bool| mass.iter().enumerate().filter(|(j, _)| all || super::motion::under(f, *j, joint)).map(|(_, m)| m.0).sum::<f32>();
    of(false) / of(true).max(1e-9)
}

/// How thick what is of each material is, all told: what it holds inside by its surface. A man is some
/// centimetres, a cape under two millimetres: square metres of silk, and next to no weight.
fn thickness(f: &Figure) -> Vec<f32> {
    let Some(mat) = f.mesh.u32s("mat") else { return Vec::new() };
    // From a place in it, so that what is open somewhere comes out nearly right.
    let mut sum = vec![(0f32, 0f32, None::<V3>); f.mats.len()];
    for (t, m) in mat.iter().enumerate() {
        let Some(s) = sum.get_mut(*m as usize) else { continue };
        let v = f.mesh.face_verts(t);
        let [a, b, c] = [0, 1, 2].map(|k| f.mesh.positions[v[k] as usize]);
        let o = *s.2.get_or_insert(a);
        s.0 += dot(sub(a, o), cross(sub(b, o), sub(c, o))) / 6.;
        s.1 += f.mesh.face_area(t);
    }
    // What is open for the most part (a card, a skin with nothing in it) says nothing of itself.
    sum.iter().map(|(v, a, _)| if *a > 0. && *v > 0. { 2. * v / a } else { 1. }).collect()
}

fn centre(mass: &[(f32, V3)], g: &[Trs]) -> V3 {
    let (mut all, mut p) = (0f32, [0f32; 3]);
    for ((m, at), g) in mass.iter().zip(g) {
        let q = g.point(*at);
        all += m;
        (0..3).for_each(|i| p[i] += m * q[i]);
    }
    p.map(|x| x / all.max(1e-12))
}

/// How far a point lies outside the smallest shape round `pts` on the floor, and which way; 0 inside.
fn outside(pts: &[[f32; 2]], p: [f32; 2]) -> (f32, [f32; 2]) {
    // The hull, by Andrew's monotone chain.
    let mut s: Vec<[f32; 2]> = pts.to_vec();
    s.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
    s.dedup_by(|a, b| (a[0] - b[0]).abs() < 1e-5 && (a[1] - b[1]).abs() < 1e-5);
    let turn = |o: [f32; 2], a: [f32; 2], b: [f32; 2]| (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
    let mut hull: Vec<[f32; 2]> = Vec::new();
    for pass in 0..2 {
        let start = hull.len();
        let it: Box<dyn Iterator<Item = &[f32; 2]>> = if pass == 0 { Box::new(s.iter()) } else { Box::new(s.iter().rev()) };
        for q in it {
            while hull.len() >= start + 2 && turn(hull[hull.len() - 2], hull[hull.len() - 1], *q) <= 0. {
                hull.pop();
            }
            hull.push(*q);
        }
        hull.pop();
    }
    if hull.is_empty() {
        hull = s;
    }
    let inside = hull.len() >= 3 && (0..hull.len()).all(|i| turn(hull[i], hull[(i + 1) % hull.len()], p) >= 0.);
    if inside {
        return (0., [0.; 2]);
    }
    // The nearest point of its edges (or of the one point or line it is).
    let mut best = (f32::MAX, [0f32; 2]);
    for i in 0..hull.len() {
        let (a, b) = (hull[i], hull[(i + 1) % hull.len()]);
        let ab = [b[0] - a[0], b[1] - a[1]];
        let l = ab[0] * ab[0] + ab[1] * ab[1];
        let t = if l > 0. { (((p[0] - a[0]) * ab[0] + (p[1] - a[1]) * ab[1]) / l).clamp(0., 1.) } else { 0. };
        let q = [a[0] + ab[0] * t, a[1] + ab[1] * t];
        let d = [p[0] - q[0], p[1] - q[1]];
        let dl = d[0].hypot(d[1]);
        if dl < best.0 {
            best = (dl, if dl > 0. { [d[0] / dl, d[1] / dl] } else { [0.; 2] });
        }
    }
    best
}

/// How far the body's middle is past what carries it, frame by frame, and which way; none where that says nothing: in the
/// air, borne by something, or on one foot of two.
fn past(s: &Seen, middle: &[V3]) -> Vec<Option<(f32, [f32; 2])>> {
    let legs = feet(s.f);
    let scale = s.scale();
    let near = 0.02 * scale.max(0.5);
    let level = super::roam::ground::Height::of(s.c.roam.under, &s.c.stage);
    let sole: Vec<Vec<(usize, V3)>> = legs.iter().map(|&k| soles(s.f, k, s.rest, 0.012, 40)).collect();
    let floor = sole.iter().flatten().map(|(j, p)| s.rest[*j].point(*p)[2]).fold(f32::MAX, f32::min).min(0.);
    // Knees, hands or a seat that carry it do so as feet do.
    let more = super::touch::carriers(s.f, s.c, near);
    // And the trunk of whoever lies on it, a beast or one who crawls on its belly: no hand or knee need be down for that.
    let belly: Vec<(usize, V3)> = {
        let on = |j: usize| { let n = super::moved::plain(&s.f.joints[j].name); n == "pelvis" || n.starts_with("spine") };
        let all: Vec<_> = s.f.skin.iter().zip(s.f.mesh.positions.iter()).map(|(h, p)| (h[0].0 as usize, *p)).filter(|x| on(x.0)).collect();
        all.iter().step_by((all.len() / 400).max(1)).map(|(j, p)| (*j, invert(&s.rest[*j].xf()).point(*p))).collect()
    };
    // One that lies along the floor is held by it a hand's breadth up too, as it hitches itself on: it has nowhere to fall.
    let named = |n: &str| s.f.joints.iter().position(|j| super::moved::plain(&j.name) == n);
    let trunk = named("pelvis").zip(named("upperarm_l").or(named("spine_05")));
    let lying = |g: &[Trs]| trunk.is_some_and(|(a, b)| { let v = sub(g[b].t, g[a].t); v[2].abs() < 0.5 * len(v) });
    let soon = (0.12 * scale.max(1.).sqrt() * s.c.fps).round() as usize;
    s.frames.iter().zip(middle).enumerate().map(|(i, (g, m))| {
        if s.c.is_tossed(i) || s.c.leans(i) || s.c.borne(i).is_some() { return None }
        let down: Vec<Vec<[f32; 2]>> = sole.iter().map(|one| one.iter().map(|(j, p)| g[*j].point(*p)).filter(|p| level.flat(*p)[2] < floor + near).map(|p| [p[0], p[1]]).collect()).collect();
        let reach = if lying(g) { 5. } else { 2. };
        let lies: Vec<[f32; 2]> = belly.iter().map(|(j, p)| g[*j].point(*p)).filter(|p| level.flat(*p)[2] < floor + reach * near).map(|p| [p[0], p[1]]).collect();
        let own = [more.get(i).cloned().unwrap_or_default(), lies].concat();
        if !own.is_empty() {
            // A body lets itself fall the last of the way onto a hand or a knee: what is down in a moment has it already.
            let next = more.get((i + soon).min(more.len().saturating_sub(1))).cloned().unwrap_or_default();
            return Some(outside(&[down.concat(), own, next].concat(), [m[0], m[1]]));
        }
        // Only with every foot down: on one, a body that steps is meant to be falling to the next.
        down.iter().all(|d| !d.is_empty()).then(|| outside(&down.concat(), [m[0], m[1]]))
    }).collect()
}

/// The same of a clip that is being made.
pub(super) fn leans(f: &Figure, c: &Clip, rest: &[Trs]) -> Vec<Option<(f32, [f32; 2])>> {
    let mass = masses(f, rest);
    let frames: Vec<Vec<Trs>> = c.frames.iter().map(|p| super::globals(&f.joints, p)).collect();
    let middle: Vec<V3> = frames.iter().map(|g| centre(&mass, g)).collect();
    past(&Seen { f, c, rest, frames: &frames, walks: false }, &middle)
}

/// Its weight over what holds it up: where the body's middle falls on the floor against the soles
/// on it, held for a while. A walk or a run is left out: its weight is meant to fall.
fn balance(s: &Seen, middle: &[V3], say: &mut Say) {
    if s.walks || feet(s.f).is_empty() {
        return;
    }
    let scale = s.scale();
    let off = past(s, middle);
    // The longest run of frames past the line, and the worst in it.
    // What is large falls as slowly as it moves.
    let (line, hold) = (0.06 * scale, (0.3 * scale.max(1.).sqrt() * s.c.fps).ceil() as usize);
    // A run past the line: its first and last frame, how far at worst, which way, and when.
    type Run = (usize, usize, f32, [f32; 2], usize);
    let (mut run, mut best): (usize, Option<Run>) = (0, None);
    for (i, o) in off.iter().enumerate() {
        match o.filter(|o| o.0 > line) {
            Some(_) => run += 1,
            None => run = 0,
        }
        if run >= hold.max(1) || run > 0 && s.frames.len() <= hold {
            let from = i + 1 - run;
            let (w, at) = (from..=i).map(|k| (off[k].map_or(0., |o| o.0), k)).fold((0f32, from), |a, b| if b.0 > a.0 { b } else { a });
            // The same run goes on, or a worse one is found.
            if best.is_none_or(|b| b.0 == from || w > b.2) {
                let w = best.filter(|b| b.0 == from).map_or(w, |b| w.max(b.2));
                best = Some((from, i, w, off[at].map_or([0.; 2], |o| o.1), at));
            }
        }
    }
    if let Some((from, to, w, way, _)) = best {
        let bad = if w > 0.15 * scale { Error } else { Warning };
        // A figure faces -Y.
        let side = if way[1].abs() >= way[0].abs() { if way[1] < 0. { "in front of" } else { "behind" } } else if way[0] > 0. { "to the +x side of" } else { "to the -x side of" };
        say("balance", bad, format!("its weight is {:.0} cm {side} its feet from {} to {} s: it would fall", w * 100., s.time(from), s.time(to)), "move the hips over the feet, or put a foot out under the weight");
    }
}

/// The fastest a hand or a foot goes, and whether the body's middle went its way just before: a
/// blow with the weight still behind it reads as weak.
fn blow(s: &Seen, middle: &[V3], say: &mut Say) {
    if s.walks || s.frames.len() < 4 {
        return;
    }
    let scale = s.scale();
    let ends: Vec<usize> = (0..s.f.joints.len()).filter(|&j| {
        let n = s.name(j).to_lowercase();
        ["hand", "foot", "fist"].iter().any(|k| n.contains(k)) && !["ik", "twist", "socket", "attach", "finger", "toe"].iter().any(|k| n.contains(k)) && s.f.joints[j].parent.is_some_and(|p| { let n = s.name(p).to_lowercase(); !n.contains("hand") && !n.contains("foot") })
    }).collect();
    // An act that knows when it hits is asked of that alone.
    let hits: Option<Vec<f32>> = (!s.c.events.is_empty() || !s.c.tossed.is_empty()).then(|| s.c.events.iter().filter(|e| matches!(e.name.as_str(), "hit" | "release")).map(|e| e.t).collect());
    let hips = (0..s.f.joints.len()).find(|&k| { let n = s.name(k).to_lowercase(); n.contains("pelvis") || n.contains("hips") });
    let mut top: Option<(f32, usize, usize, V3)> = None;
    for &j in &ends {
        for i in 1..s.frames.len() {
            if hits.as_ref().is_some_and(|h| !h.iter().any(|t| (t - s.time(i)).abs() < 0.15)) { continue }
            let d = sub(s.frames[i][j].t, s.frames[i - 1][j].t);
            let v = len(d) * s.c.fps;
            // A blow goes out from the body; a wave goes across it.
            let out = hips.is_none_or(|h| dot(d, unit(sub(s.frames[i][j].t, s.frames[i][h].t))) > 0.7 * len(d));
            if out && top.is_none_or(|t| v > t.0) {
                top = Some((v, j, i, d));
            }
        }
    }
    let Some((v, j, i, d)) = top.filter(|t| t.0 > 6. * scale) else { return };
    let back = ((0.25 * s.c.fps).round() as usize).max(1);
    let from = i.saturating_sub(back);
    let way = unit([d[0], d[1], 0.]);
    if len(way) < 0.5 {
        return;
    }
    // The hips carry the weight: the arm that strikes moves the body's middle with it, so that says little.
    let at = |k: usize| hips.map_or(middle[k], |h| s.frames[k][h].t);
    let moved = dot(sub(at(i), at(from)), way);
    if moved < 0.02 * scale {
        say("weight", Warning, format!("{} strikes at {:.1} m/s at {} s with the weight still: the hips move {:.1} cm its way in the {:.2} s before", s.name(j), v, s.time(i), moved * 100., back as f32 / s.c.fps), "shift the hips, or step, toward the blow just before it lands");
    }
}

// ------------------------------------------------------------------ life

/// How far each joint turns from one frame to the next, in degrees.
fn turns(s: &Seen, j: usize) -> Vec<f32> {
    (1..s.c.frames.len()).map(|i| degrees(qmul(inv(s.c.frames[i - 1][j].r), s.c.frames[i][j].r))).collect()
}

/// A body that never moves, and a spine that holds still while the rest goes: what makes a clip
/// look stiff when every number else is fine.
fn lifeless(s: &Seen, say: &mut Say) {
    let n = s.c.frames.len();
    if (n as f32) < 0.5 * s.c.fps {
        return;
    }
    let secs = s.c.length().max(1e-3);
    let rate: Vec<f32> = (0..s.f.joints.len()).map(|j| turns(s, j).iter().sum::<f32>() / secs).collect();
    let moved = len(sub(s.frames[n - 1][0].t, s.frames[0][0].t));
    let most = rate.iter().copied().fold(0f32, f32::max);
    let posed = ["still", "pose", "rest"].iter().any(|k| s.c.name.to_lowercase().contains(k));
    if most < 3. && moved < 0.02 * s.scale() && secs >= 1.5 && !posed {
        say("lifeless", Warning, format!("nothing turns more than {most:.1} degrees a second in {secs:.1} s"), "even standing, a body breathes and shifts its weight: key the chest and hips a little");
        return;
    }
    let is = |j: usize, k: &[&str]| { let n = s.name(j).to_lowercase(); k.iter().any(|k| n.contains(k)) && !n.contains("twist") && !n.contains("ik") };
    let spine: Vec<usize> = (0..s.f.joints.len()).filter(|&j| is(j, &["spine", "chest", "neck", "head"])).collect();
    if s.walks && !spine.is_empty() && spine.iter().all(|&j| rate[j] < 4.) {
        let still = spine.iter().map(|&j| rate[j]).fold(0f32, f32::max);
        say("lifeless", Warning, format!("the spine, neck and head turn at most {still:.1} degrees a second while it walks"), "give walk() twist= and sway=, or key the chest against the hips");
    }
}

// ------------------------------------------------------------------ what is held

/// Each part that hangs on one bone alone, with that bone; none when every part does.
fn rigid_parts(f: &Figure) -> Vec<(usize, usize)> {
    let Some(part) = f.mesh.u32s("part").filter(|_| f.skin.len() == f.mesh.vertices()) else { return Vec::new() };
    let parts = part.iter().copied().max().map_or(0, |m| m as usize + 1);
    // Each part's one bone, if every point of it hangs on that bone alone.
    let mut one: Vec<Option<Option<u16>>> = vec![None; parts];
    for t in 0..f.mesh.faces() {
        for &v in f.mesh.face_verts(t) {
            let h = &f.skin[v as usize];
            let b = (h[0].1 > 0.999).then_some(h[0].0);
            let e = &mut one[part[t] as usize];
            *e = Some(match *e { None => b, Some(x) if x == b => x, _ => None });
        }
    }
    let all: Vec<(usize, usize)> = one.iter().enumerate().filter_map(|(p, b)| b.flatten().map(|b| (p, b as usize))).collect();
    if all.len() == parts { Vec::new() } else { all }
}

/// The parts a hand holds, with their bones: an eye or a hat moves with the head and is no prop.
pub fn in_hand(f: &Figure) -> Vec<(usize, usize)> {
    of_hands(f, &rigid_parts(f))
}

fn of_hands(f: &Figure, rigid: &[(usize, usize)]) -> Vec<(usize, usize)> {
    // A gauntlet is on the hand, not in it.
    let mut plates = Vec::new();
    if let (Some(plate), Some(part)) = (f.mesh.u32s("plate"), f.mesh.u32s("part")) {
        plates = vec![false; part.iter().max().map_or(0, |m| *m as usize + 1)];
        plate.iter().zip(part).filter(|(p, _)| **p > 0).for_each(|(_, p)| plates[*p as usize] = true);
    }
    let hand = |mut j: usize| loop {
        if f.joints[j].name.to_lowercase().contains("hand") { break true }
        match f.joints[j].parent { Some(p) => j = p, None => break false }
    };
    // What hangs from it on a chain is kept off the body as it swings.
    let hung = super::swing::added(f);
    rigid.iter().copied().filter(|(p, b)| !plates.get(*p).is_some_and(|x| *x) && hand(*b) && !hung[*b]).collect()
}

/// Something worn that moves with one bone (a sword, a cup): how far it goes into the body, at up
/// to sixteen times. The hand that holds it, and the bones beside, do not count; nor does cloth
/// that swings, which goes aside. Which way the nearest face looks only says where to look closer:
/// behind cloth with one side, or past the edge of a plate, it says inside where there is only air,
/// so a point counts when the whole body goes round it (a flat sheet by itself goes round half).
fn held(s: &Seen, say: &mut Say) {
    let (f, n) = (s.f, s.c.frames.len());
    let Some(part) = f.mesh.u32s("part") else { return };
    let all = rigid_parts(f);
    let rigid = of_hands(f, &all);
    if rigid.is_empty() {
        return;
    }
    // The body: faces of parts that bend, but not what hangs on bones of its own.
    let sways = super::swing::added(f);
    let hangs = |t: usize| f.mesh.face_verts(t).iter().any(|v| f.skin[*v as usize].iter().filter(|x| sways.get(x.0 as usize) == Some(&true)).map(|x| x.1).sum::<f32>() > 0.5);
    // Armour is of the body by its outer side alone: the skin under it is left out.
    let plate = f.mesh.u32s("plate");
    let mut loose = vec![false; part.iter().max().map_or(0, |m| *m as usize + 1)];
    all.iter().for_each(|(p, _)| loose[*p] = true);
    let body: Vec<usize> = (0..f.mesh.faces()).filter(|t| match plate.map_or(0, |p| p[*t]) { 0 => !loose[part[*t] as usize] && !hangs(*t), u32::MAX => false, _ => true }).collect();
    if body.len() < 50 {
        return;
    }
    let near = |a: usize, b: usize| a == b || f.joints[a].parent == Some(b) || f.joints[b].parent == Some(a) || f.joints[a].parent.is_some() && f.joints[a].parent == f.joints[b].parent;
    let step = n.div_ceil(16).max(1);
    let scale = s.scale();
    // Each held thing: the body's faces it may meet, and up to 64 of its points.
    let what: Vec<(usize, Vec<usize>, Vec<u32>)> = rigid.iter().map(|&(p, b)| {
        let own: Vec<usize> = body.iter().copied().filter(|&t| !f.mesh.face_verts(t).iter().any(|v| near(f.skin[*v as usize][0].0 as usize, b))).collect();
        let mut pts: Vec<u32> = (0..f.mesh.faces()).filter(|t| part[*t] as usize == p).flat_map(|t| f.mesh.face_verts(t).iter().copied()).collect();
        pts.sort_unstable();
        pts.dedup();
        let every = pts.len().div_ceil(64).max(1);
        (p, own, pts.into_iter().step_by(every).collect())
    }).filter(|w| !w.1.is_empty()).collect();
    let mut worst: Option<(f32, usize, usize, usize)> = None;
    for i in (0..n).step_by(step) {
        let at = f.posed(&s.c.frames[i], s.c.morphs.get(i).map_or(&[][..], |m| &m[..]));
        let whole = std::cell::OnceCell::new();
        let round = |q: V3| whole.get_or_init(|| relay_mesh::Winding::new(body.iter().flat_map(|&t| { let v = f.mesh.face_verts(t); (2..v.len()).map(|k| [v[0], v[k - 1], v[k]].map(|v| at[v as usize])).collect::<Vec<_>>() }).collect())).at(q) > 0.6;
        for (p, own, pts) in &what {
            let p = *p;
            // Only the body near it is looked through: a box round its points, as far again as it looks.
            let reach = 0.15 * scale;
            let (lo, hi) = pts.iter().map(|v| at[*v as usize]).fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), q| (std::array::from_fn(|k| l[k].min(q[k] - reach)), std::array::from_fn(|k| h[k].max(q[k] + reach))));
            let close: Vec<usize> = own.iter().copied().filter(|&t| f.mesh.face_verts(t).iter().any(|v| { let q = at[*v as usize]; (0..3).all(|k| q[k] >= lo[k] && q[k] <= hi[k]) })).collect();
            if close.is_empty() {
                continue;
            }
            let own = &close;
            let tree = Bvh::new(own.iter().map(|&t| { let v = f.mesh.face_verts(t); [v[0], v[1], v[2]].map(|v| at[v as usize]) }).collect());
            for &v in pts {
                let q = at[v as usize];
                let Some((d, on, tri)) = tree.nearest(q, reach) else { continue };
                let [a, b2, c] = tree.triangles()[tri as usize];
                if dot(sub(q, on), cross(sub(b2, a), sub(c, a))) < 0. && d > 0.01 * scale && worst.is_none_or(|w| d > w.0) && round(q) {
                    worst = Some((d, p, i, own[tri as usize]));
                }
            }
        }
    }
    if let Some((d, p, i, t)) = worst {
        let what = f.parts.get(p).cloned().unwrap_or_else(|| format!("part {p}"));
        let into = s.name(f.skin[f.mesh.face_verts(t)[0] as usize][0].0 as usize).to_string();
        let bad = if d > 0.03 * scale { Error } else { Warning };
        say("held", bad, format!("{what} goes {:.1} cm into the body near {into} at {} s", d * 100., s.time(i)), "move the hand that holds it, or turn it away from the body at that time");
    }
}

// ------------------------------------------------------------------ what was asked

fn expected(s: &Seen, say: &mut Say) {
    for e in &s.c.expects {
        let Some(j) = s.f.joint(&e.bone) else {
            say("expect", Error, format!("expect() names no bone {}", e.bone), "name a bone of the figure");
            continue;
        };
        let last = s.frames.len() - 1;
        let from = ((e.start * s.c.fps as f64).round() as usize).min(last);
        let to = e.end.map_or(last, |t| ((t * s.c.fps as f64).round() as usize).min(last));
        let w = e.within as f32;
        // The worst miss: how far, when, and what was asked.
        let mut worst: Option<(f32, usize, String)> = None;
        let mut miss = |d: f32, i: usize, what: String| if d > 0. && worst.as_ref().is_none_or(|w| d > w.0) { worst = Some((d, i, what)) };
        let first = s.frames[from][j].t;
        for i in from..=to.max(from) {
            let p = s.frames[i][j].t;
            if !e.near.is_empty() {
                let to = match target(s.f, s.rest, &s.c.frames[i], &e.near, i as f64 / s.c.fps as f64) {
                    Ok(q) => q,
                    Err(m) => { say("expect", Error, format!("expect() {}: {m}", e.bone), "name a place on the figure"); return }
                };
                miss(len(sub(p, to)) - w, i, "from where it should be".into());
            }
            if e.still {
                miss(len(sub(p, first)) - w, i, format!("from where it was at {} s", s.time(from)));
            }
            if let Some(a) = e.above { miss(a as f32 - w - p[2], i, format!("under {a} m")) }
            if let Some(b) = e.below { miss(p[2] - b as f32 - w, i, format!("over {b} m")) }
        }
        if let Some((d, i, what)) = worst {
            say("expect", Error, format!("{} is {:.1} cm {what} at {} s, past the {:.1} cm asked", e.bone, d * 100. + w * 100., s.time(i), w * 100.), "move the bone there over that time (reach(), plant()), or ask for what is meant");
        }
    }
}
