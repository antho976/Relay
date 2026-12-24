//! What a figure's hands hold in every clip (`f.grip()`) and how they are when they hold nothing
//! (`f.hand()`): worked out once with the body, by [`super::grip`], then laid on the end of each
//! clip. A thing at a hand's socket is brought into the palm and the socket with it; a second hand
//! on it, or a hand on something that hangs elsewhere, goes where that goes.

use super::act::{bend, turned_to};
use super::grip::{self, Ask, Grip, Thing};
use super::hand::{ready, Digits, Hand, READY};
use super::math::Trs;
use super::moved::plain;
use super::{globals, Clip, Figure};
use crate::forge::loft::HELD;
use crate::recipe::{HoldRecipe, RecipeError};
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::sync::Arc;

/// One hand and what it does.
#[derive(Debug, Clone)]
pub struct Hold {
    pub hand: Arc<Hand>,
    pub digits: Digits,
    pub on: Option<On>,
    /// How much of it there is where a clip says nothing.
    pub always: bool,
}

/// What a hand is on.
#[derive(Debug, Clone)]
pub struct On {
    pub grip: Grip,
    /// The bone it hangs on.
    pub joint: usize,
    /// It hangs on something else than this hand, which goes along with it.
    pub follows: bool,
    pub name: String,
}

/// The bones under a hand that are none of its fingers: sockets, and what else holds things.
fn sockets(f: &Figure, hand: usize) -> Vec<usize> {
    let mut on = vec![false; f.joints.len()];
    for j in 0..f.joints.len() {
        let n = plain(&f.joints[j].name);
        let own = ["thumb", "index", "middle", "ring", "pinky"].iter().any(|t| n.starts_with(t)) || ["half", "twist", "metacarpal", "bend"].iter().any(|t| n.contains(t));
        on[j] = f.joints[j].parent.is_some_and(|p| p == hand || on[p]) && !own;
    }
    (0..on.len()).filter(|j| on[*j]).collect()
}

/// For each face what holds it whole: the bone, when that is a socket or all of its part hangs on it alone.
fn rigid(f: &Figure, sockets: &[usize]) -> Vec<Option<usize>> {
    let part = f.mesh.u32s("part");
    let one = |t: usize| -> Option<usize> {
        let v = f.mesh.face_verts(t);
        let j = f.skin[v[0] as usize][0].0;
        v.iter().all(|v| { let h = &f.skin[*v as usize]; h[0].0 == j && h[0].1 > 0.99 }).then_some(j as usize)
    };
    let by: Vec<Option<usize>> = (0..f.mesh.faces()).map(one).collect();
    let mut whole: std::collections::BTreeMap<u32, Option<usize>> = Default::default();
    if let Some(p) = part { for (t, b) in by.iter().enumerate() { let e = whole.entry(p[t]).or_insert(*b); if *e != *b { *e = None } } }
    by.iter().enumerate().map(|(t, b)| b.filter(|j| sockets.contains(j) || part.is_some_and(|p| whole.get(&p[t]).is_some_and(|w| *w == Some(*j))))).collect()
}

fn faces(f: &Figure, keep: impl Fn(usize) -> bool) -> Mesh {
    let mut to = vec![u32::MAX; f.mesh.vertices()];
    let mut at = Vec::new();
    let mut tris = Vec::new();
    for (t, v) in f.mesh.tris().enumerate().filter(|(t, _)| keep(*t)) {
        let _ = t;
        tris.push(v.map(|v| { if to[v as usize] == u32::MAX { to[v as usize] = at.len() as u32; at.push(f.mesh.positions[v as usize]) } to[v as usize] }));
    }
    let mut m = Mesh::from_triangles(at, &tris);
    if let Some(relay_mesh::Data::F32(v)) = f.mesh.layer(HELD).filter(|l| l.domain == relay_mesh::Domain::Point).map(|l| &l.data) {
        let mut on = vec![0f32; m.vertices()];
        to.iter().zip(v.iter()).filter(|x| *x.0 != u32::MAX).for_each(|(i, v)| on[*i as usize] = *v);
        m.set_layer(HELD, relay_mesh::Domain::Point, relay_mesh::Data::F32(Arc::new(on)));
    }
    m
}

pub fn add_to(f: &mut Figure, all: &[HoldRecipe]) -> Result<(), RecipeError> {
    // Hands that hold what hangs on them first: another may go on the same thing.
    let mut order: Vec<&HoldRecipe> = all.iter().collect();
    let own = |f: &Figure, r: &HoldRecipe| r.what.as_ref().is_none_or(|w| hand_of(f, &r.hand).is_some_and(|h| f.joint(w).is_none_or(|j| super::motion::under(f, j, h))));
    order.sort_by_key(|r| !own(f, r));
    for r in order {
        let h = one(f, r).map_err(|message| RecipeError { at: r.span.clone(), message, fix: None })?;
        f.holds.retain(|o| o.hand.side != h.hand.side);
        f.holds.push(Arc::new(h));
    }
    f.holds.sort_by_key(|h| h.on.as_ref().is_some_and(|o| o.follows));
    Ok(())
}

fn hand_of(f: &Figure, name: &str) -> Option<usize> {
    let s = super::hand::side_of(name)?;
    f.joints.iter().position(|j| plain(&j.name) == ["hand_l", "hand_r"][s])
}

fn one(f: &mut Figure, r: &HoldRecipe) -> Result<Hold, String> {
    let joint = hand_of(f, &r.hand).ok_or_else(|| Hand::of(f, &r.hand, &[]).err().unwrap_or_else(|| "no such hand".into()))?;
    let under = sockets(f, joint);
    if let Some(p) = &r.pose {
        let hand = Hand::of(f, &r.hand, &[])?;
        let digits = ready(p).ok_or_else(|| format!("no hand pose named {p}; there are {}", READY.join(", ")))?;
        return Ok(Hold { hand: Arc::new(hand), digits, on: None, always: true });
    }
    let all: Vec<usize> = (0..f.joints.len()).collect();
    let mut by = rigid(f, &if r.what.is_none() { under.clone() } else { all });
    // A gauntlet's cuff and the lames on its fingers have bones of their own under the hand, and are worn all the same.
    if let Some(p) = f.mesh.u32s("plate").filter(|_| r.what.is_none()) { by.iter_mut().zip(p).filter(|x| *x.1 > 0).for_each(|(b, _)| *b = None) }
    let part = f.mesh.u32s("part").map(<[u32]>::to_vec);
    let mat = f.mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
    let mine = |j: usize| j == joint || under.contains(&j);
    // What hangs on a socket is held; a plate or a ring on the hand itself is worn, unless nothing else is there.
    let socketed = by.iter().flatten().any(|j| under.contains(j));
    let named = |t: usize, w: &str| part.as_ref().and_then(|p| f.parts.get(p[t] as usize)).is_some_and(|m| m == w) || f.mats.get(mat[t] as usize).is_some_and(|m| m == w);
    let is: Vec<bool> = by.iter().enumerate().map(|(t, j)| j.is_some_and(|j| match &r.what {
        None => if socketed { under.contains(&j) } else { mine(j) },
        Some(w) => f.joint(w).is_some_and(|b| super::motion::under(f, j, b)) || f.joint(w).is_none() && named(t, w),
    })).collect();
    let Some(first) = is.iter().position(|x| *x) else {
        let held: Vec<&str> = { let mut v: Vec<&str> = by.iter().flatten().map(|j| f.joints[*j].name.as_str()).collect(); v.sort_unstable(); v.dedup(); v };
        return Err(match &r.what {
            None => format!("{} holds nothing: f.socket(\"grip_r\", \"hand_r\"), then f.add(solid, mat, at=\"grip_r\"), before grip()", f.joints[joint].name),
            Some(w) => format!("grip(): nothing hangs on a bone or is of a material named {w}{}", crate::nearest(w, &held).map(|n| format!("; did you mean {n}?")).unwrap_or_default()),
        });
    };
    let holder = by[first].unwrap_or(joint);
    // The bone nearest the hand of those it is made of holds it all.
    let mut top = holder;
    while let Some(p) = f.joints[top].parent.filter(|p| *p != joint && mine(*p)) { top = p }
    let g = globals(&f.joints, &f.rest());
    let not: Vec<u32> = { let mut v: Vec<u32> = part.iter().flat_map(|p| p.iter().zip(&is).filter(|x| *x.1).map(|x| *x.0)).collect(); v.sort_unstable(); v.dedup(); v };
    let hand = Hand::of(f, &r.hand, &not)?;
    if hand.skin.len() < 12 || !hand.has_fingers() { return Err(format!("{} has no fingers to close: skeleton(fingers=True), or human()", f.joints[joint].name)) }
    let mesh = faces(f, |t| is[t]);
    let thing = Thing::new(&mesh).ok_or("grip(): it has no surface")?;
    let follows = !mine(holder);
    let base = g[if follows { holder } else { top }];
    let base = if !follows && top == joint { Trs { t: thing.middle(), ..Trs::HERE } } else { base };
    let v3 = |v: [f64; 3]| v.map(|x| x as f32);
    let way = r.axis.map(|a| super::math::turn(base.r, v3(a)));
    let other = f.holds.iter().find(|o| o.on.as_ref().is_some_and(|on| on.joint == holder || super::motion::under(f, holder, on.joint))).cloned();
    let at = match (r.at, &other) {
        (Some(a), _) => base.point(v3(a)),
        // Beside the hand that holds it, away from its long end.
        (None, Some(o)) if follows => beside(&thing, o, &hand, None),
        _ => thing.handle.map_or(base.t, |h| h.place(base.t, hand.wide)),
    };
    let now = Trs::at(mul(hand.rest.t, -1.));
    let wall = |held: &Trs| -> super::hand::Side {
        // The other hand as it lies on the thing, seen from this one.
        let o = other.as_ref().expect("asked only then");
        let on = o.on.as_ref().expect("it holds");
        let m = o.hand.moves(&o.digits);
        let back = held.then(&Trs::HERE.from(&on.grip.held));
        o.hand.wall_in(&m, &back)
    };
    let ask = Ask { kind: r.kind, at, axis: way, roll: r.roll as f32, flip: r.flip, up: Some(super::math::turn(g[holder].r, if holder == joint { [0., -1., 0.] } else { [0., 0., 1.] })), now, seat: r.seat, other: if follows && other.is_some() { Some(&wall) } else { None } };
    let grip = grip::grip(&hand, &thing, &ask);
    let mut grip = grip;
    if !follows {
        // The thing goes into the palm, and the bone it hangs on.
        let by = Trs::at(hand.rest.t).then(&grip.held);
        let verts: Vec<bool> = { let mut v = vec![false; f.mesh.vertices()]; (0..is.len()).filter(|t| is[*t]).for_each(|t| f.mesh.face_verts(t).iter().for_each(|x| v[*x as usize] = true)); v };
        let mut pos = f.mesh.positions.to_vec();
        pos.iter_mut().zip(&verts).filter(|x| *x.1).for_each(|(p, _)| *p = by.point(*p));
        if let Some(n) = f.mesh.v3s("normal") {
            let n: Vec<V3> = n.iter().zip(f.mesh.corner_verts.iter()).map(|(n, v)| if verts[*v as usize] { super::math::turn(by.r, *n) } else { *n }).collect();
            f.mesh.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(Arc::new(n)));
        }
        f.mesh.positions = Arc::new(pos);
        let with: Vec<bool> = (0..f.joints.len()).map(|j| super::motion::under(f, j, top)).collect();
        f.sways.iter_mut().for_each(|s| s.goes(&by, &with));
        if top != joint {
            let to = by.then(&g[top]);
            f.joints[top].rest = to.from(&g[joint]);
        }
        grip.shape = grip.shape.moved(&by);
        // As it now is: just where it is at rest.
        grip.held = now;
    }
    let digits = grip.digits;
    let name = if holder == joint { not.first().and_then(|p| f.parts.get(*p as usize)).cloned().unwrap_or_default() } else { f.joints[holder].name.clone() };
    Ok(Hold { hand: Arc::new(hand), digits, on: Some(On { grip, joint: holder, follows, name }), always: true })
}

/// What hangs on a bone, or on those under it, as a mesh of its own at rest.
pub fn hung(f: &Figure, bone: usize) -> Option<Mesh> {
    let by = rigid(f, &(0..f.joints.len()).collect::<Vec<_>>());
    let mesh = faces(f, |t| by[t].is_some_and(|j| super::motion::under(f, j, bone)));
    (mesh.faces() > 0).then_some(mesh)
}

/// Where a second hand goes on a thing one holds already.
pub fn beside(t: &Thing, o: &Hold, h: &Hand, near: Option<V3>) -> V3 {
    let on = o.on.as_ref().expect("it holds");
    let s = &on.grip.shape;
    let a = s.ways[0];
    // How far it goes on past the hand each way.
    let ends = t.dots.iter().map(|p| dot(sub(*p, s.at), a)).fold([0f32, 0f32], |e, x| [e[0].min(x), e[1].max(x)]);
    let gap = (o.hand.wide + h.wide) * 0.56;
    // On the handle, if that has room for another one.
    let ends = t.handle.map(|k| { let (x, y) = (dot(sub(add(k.at, mul(k.way, k.ends[0])), s.at), a), dot(sub(add(k.at, mul(k.way, k.ends[1])), s.at), a)); [x.min(y).min(0.), x.max(y).max(0.)] })
        .filter(|e| e[1].max(-e[0]) > gap + h.wide * 0.3).unwrap_or(ends);
    let short = if -ends[0] < ends[1] { -1. } else { 1. };
    // Where there is room both ways, the side of the arm that comes.
    let short = match near { Some(n) if ends[1].min(-ends[0]) > gap + h.wide * 0.5 => dot(sub(n, s.at), a).signum(), _ => short };
    let room = if short < 0. { -ends[0] } else { ends[1] };
    let long = ends[1] - ends[0] > 1.1;
    let d = if long && room > 0.42 { 0.42 * short } else if room > gap + h.wide * 0.3 { gap * short } else if ends[1].max(-ends[0]) > gap + h.wide * 0.3 { -gap * short } else { 0. };
    add(s.at, mul(a, d))
}

impl Hold {
    /// Put on a pose: the fingers, and the arm when it goes where something else does. `by`: how much.
    pub fn onto(&self, f: &Figure, rest: &[Trs], pose: &mut [Trs], by: f32) -> f32 {
        let mut off = 0.;
        if by <= 0. { return off }
        if let Some(on) = self.on.as_ref().filter(|o| o.follows) {
            let j = self.hand.joint;
            let g = globals(&f.joints, pose);
            let now = g[on.joint].then(&Trs::HERE.from(&rest[on.joint]));
            let to = grip::hand_at(&self.hand, &on.grip.held, &now);
            if let Some((up, mid)) = super::act::limb(f, j) {
                bend(f, pose, [up, mid, j], to.t, None, by, 0.);
                turned_to(f, pose, j, to.r, by);
                off = len(sub(globals(&f.joints, pose)[j].t, to.t));
            }
        }
        self.hand.onto(f, rest, pose, &self.digits, |_| by);
        off
    }
}

/// The arm that holds a thing for two brought so near that the other hand reaches it.
fn nearer(f: &Figure, h: &Hold, rest: &[Trs], pose: &mut [Trs]) {
    let (Some(on), Some((up, mid))) = (h.on.as_ref().filter(|o| o.follows), super::act::limb(f, h.hand.joint)) else { return };
    let Some(main) = f.holds.iter().find(|o| o.hand.side != h.hand.side && super::motion::under(f, on.joint, o.hand.joint)) else { return };
    let Some((a, b)) = super::act::limb(f, main.hand.joint) else { return };
    let long = (len(sub(rest[mid].t, rest[up].t)) + len(sub(rest[h.hand.joint].t, rest[mid].t))) * 0.985;
    for _ in 0..4 {
        let g = globals(&f.joints, pose);
        let to = grip::hand_at(&h.hand, &on.grip.held, &g[on.joint].then(&Trs::HERE.from(&rest[on.joint]))).t;
        let way = sub(g[up].t, to);
        let over = len(way) - long;
        if over < 1e-4 { break }
        bend(f, pose, [a, b, main.hand.joint], add(g[main.hand.joint].t, mul(unit(way), over * 1.15)), None, 1., 0.);
    }
}

/// Hands a body was made with straight fingers for, and that no one gave a pose, hang as hands do while it walks.
fn easy(f: &Figure, c: &mut Clip, rest: &[Trs]) {
    for (side, name) in ["hand_l", "hand_r"].iter().enumerate() {
        if f.holds.iter().any(|h| h.hand.side == side) { continue }
        let Ok(h) = Hand::of(f, name, &[]) else { continue };
        if !h.has_fingers() || !h.straight() { continue }
        // Fingers the clip moves are its own.
        let local = f.rest();
        let own: Vec<usize> = (0..f.joints.len()).filter(|j| *j != h.joint && super::motion::under(f, *j, h.joint)).collect();
        if c.frames.iter().any(|p| own.iter().any(|j| p[*j].r.iter().zip(local[*j].r).any(|(a, b)| (a - b).abs() > 1e-4))) { continue }
        let Some(d) = ready("relaxed") else { continue };
        c.frames.iter_mut().for_each(|p| h.onto(f, rest, p, &d, |_| 1.));
    }
}

/// Every hold of the figure on every frame of a clip, less where the clip itself has a hand do something else.
/// `acted`: the clip knows what is held; `walks`: it is on its way somewhere.
pub fn drive(f: &Figure, c: &mut Clip, acted: bool, walks: bool) {
    let rest = globals(&f.joints, &f.rest());
    if walks && !acted { easy(f, c, &rest) }
    if f.holds.is_empty() { return }
    let fps = c.fps;
    let mut short: Option<(f32, f32, String)> = None;
    let free = std::mem::take(&mut c.free);
    // A clip that knows nothing of a thing for two hands swings it at its side: it is brought before the body.
    if let Some(h) = f.holds.iter().find(|h| h.on.as_ref().is_some_and(|o| o.follows)) {
        let far = |p: &Vec<Trs>| { let mut p = p.clone(); h.onto(f, &rest, &mut p, 1.) };
        let own = free.iter().find(|x| x.0 == h.hand.side).map(|x| &x.1);
        let step = (c.frames.len() / 24).max(1);
        let lost = c.frames.iter().enumerate().step_by(step).any(|(i, p)| own.and_then(|o| o.get(i)).copied().unwrap_or(0.) < 0.01 && far(p) > 0.03);
        if let (true, Ok(d)) = (lost && !acted, super::acting::doll::Doll::new(f)) { c.frames.iter_mut().for_each(|p| d.carry(p)) }
        for (i, p) in c.frames.iter_mut().enumerate() { if own.and_then(|o| o.get(i)).copied().unwrap_or(0.) < 0.5 { nearer(f, h, &rest, p) } }
    }
    for h in &f.holds {
        let own = free.iter().find(|x| x.0 == h.hand.side).map(|x| &x.1);
        for (i, p) in c.frames.iter_mut().enumerate() {
            let by = 1. - own.and_then(|o| o.get(i)).copied().unwrap_or(0.);
            let off = h.onto(f, &rest, p, by);
            if by > 0.99 && off > short.as_ref().map_or(0.02, |s| s.0) { short = Some((off, i as f32 / fps, f.joints[h.hand.joint].name.clone())) }
        }
    }
    c.free = free;
    if let Some((d, t, n)) = short { c.notes.push(format!("{n} cannot reach what it holds with the other hand: {:.0} cm short at {t:.2} s; hold it nearer the body, or let go with hand(\"{n}\", \"relaxed\", start, end)", d * 100.)) }
}

/// The figure as it stands with its hands closed on what they hold: what pictures of it at rest show.
pub fn standing(f: &Figure) -> Vec<Trs> {
    let mut p = f.rest();
    let rest = globals(&f.joints, &p);
    if f.holds.iter().any(|h| h.on.as_ref().is_some_and(|o| o.follows)) { if let Ok(d) = super::acting::doll::Doll::new(f) { d.carry(&mut p) } }
    f.holds.iter().for_each(|h| { h.onto(f, &rest, &mut p, 1.); });
    p
}

/// Each hold in a line.
pub fn said(f: &Figure) -> Vec<String> {
    f.holds.iter().filter_map(|h| {
        let on = h.on.as_ref()?;
        let kind = grip::KINDS.iter().find(|k| k.1 == on.grip.kind).map_or("", |k| k.0);
        let off: Vec<String> = on.grip.off.iter().zip(super::hand::DIGITS).filter_map(|(o, d)| o.map(|o| if o[1] > 0. { format!("{d} -{:.1}", o[1] * 1000.) } else { format!("{d} {:.1}", o[0] * 1000.) })).collect();
        Some(format!("{} on {}: {kind}, {:.0} x {:.0} mm thick; skin off it in mm: {}", f.joints[h.hand.joint].name, on.name, on.grip.shape.half[1] * 2000., on.grip.shape.half[2] * 2000., off.join(", ")))
    }).collect()
}

/// What is wrong with how they hold.
pub fn check(f: &Figure, out: &mut Vec<crate::check::Finding>) {
    for h in &f.holds {
        let Some(on) = &h.on else { continue };
        let name = &f.joints[h.hand.joint].name;
        if let Some(near) = on.grip.missed(h.hand.k) {
            out.push(crate::check::Finding { check: "grip", severity: crate::check::Severity::Error, message: format!("{name} holds nothing: no finger touches {}, the nearest is {:.0} mm off it", on.name, near * 1000.), fix: "take it where it is thick enough to hold: grip(at=(x, y, z)) in the thing's own axes, metres; or kind= for what it is".into(), of: vec![name.clone()], at: None });
            continue;
        }
        let Some(w) = on.grip.wrong(h.hand.k) else { continue };
        let kind = grip::KINDS.iter().find(|k| k.1 == on.grip.kind).map_or("", |k| k.0);
        out.push(crate::check::Finding { check: "grip", severity: crate::check::Severity::Warning, message: format!("{name} on {} ({kind}, {:.0} mm thick there): {w}", on.name, (on.grip.shape.half[1] + on.grip.shape.half[2]) * 1000.), fix: "take it at a slimmer place with grip(at=), or say how with kind=\"power\", \"hook\", \"pinch\", \"ball\"".into(), of: vec![name.clone()], at: None });
    }
}
