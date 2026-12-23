//! Getting about where the floor is not flat, or not there: slopes and what a scene holds, stairs, ladders,
//! ledges, water and air.

mod air;
pub mod body;
pub mod build;
pub mod ground;
mod hold;
mod ladder;
mod ledge;
mod stairs;
pub mod told;
mod vault;
mod water;

use super::acting::doll::Doll;
use super::acting::Event;
use super::hand::Hand;
use super::math::{inv, norm, qmul, turn, Trs};
use super::{globals, Clip, Figure};
use ground::Under;
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use serde::{Deserialize, Serialize};

/// What a clip says of where it goes, for its checks, its pictures and the game.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Roamed {
    pub under: Option<Under>,
    /// How far the game moves the body through a clip that stays on its spot.
    pub goes: V3,
    /// Seconds from and to in which no foot is asked to stand, and what bears it.
    pub borne: Vec<([f32; 2], Borne)>,
    /// Which limb has hold of what stands there, and seconds from and to: left hand, right hand, left foot, right foot.
    pub grips: Vec<(usize, [f32; 2])>,
    /// How high the water stands.
    pub water: Option<f32>,
    /// The edge it hangs from at its end: the middle of it.
    pub edge: Option<V3>,
    /// How high it stands at its end, where that is not the floor.
    pub stands: Option<f32>,
}

/// What bears a body whose feet do not.
#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Borne { Hands, Water, Air }

/// The clip as a picture shows it: its body where the game has it, and the slope or the water round it.
pub fn shown(f: &Figure, c: &Clip) -> Option<Clip> {
    let slope = match c.roam.under { Some(Under::Slope(s)) => Some(ground::tilt(s)), _ => None };
    if slope.is_none() && c.roam.water.is_none() && (c.roam.goes == [0.; 3] || c.stage.things.is_empty()) { return None }
    let mut c = c.travelled().into_owned();
    // As much of it as the body goes over, and a little more.
    let size = super::motion::scale_of(&globals(&f.joints, &f.rest()));
    let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
    let body = f.joints.iter().position(|j| j.name == "pelvis").unwrap_or(0);
    for p in &c.frames { let at = globals(&f.joints, p)[body].t; (0..2).for_each(|k| { lo[k] = lo[k].min(at[k]); hi[k] = hi[k].max(at[k]) }) }
    let room = if c.roam.water.is_some() { 1.0 } else { 0.55 } * size;
    let (lo, hi) = (lo.map(|x| x - room), hi.map(|x| x + room));
    if let Some(q) = slope {
        c.stage.put("the slope".into(), build::moved(&build::block([lo[0], lo[1], -0.02 * size], [hi[0], hi[1], -0.001]), |p| turn(q, p)));
    }
    if let Some(z) = c.roam.water {
        // Only its rim, so that what is under it can be seen.
        let (w, t) = (0.03 * size, 0.004 * size);
        let mut m = build::block([lo[0], lo[1], z - t], [hi[0], lo[1] + w, z]);
        for (a, b) in [([lo[0], hi[1] - w], [hi[0], hi[1]]), ([lo[0], lo[1]], [lo[0] + w, hi[1]]), ([hi[0] - w, lo[1]], [hi[0], hi[1]])] { m.append(&build::block([a[0], a[1], z - t], [b[0], b[1], z])) }
        c.stage.put("the water".into(), m);
    }
    Some(c)
}

/// What a body does where the floor is not flat, or not there.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum How { Stairs, Ladder, Mantle, Hang, PullUp, Shimmy, Drop, Vault, Swim, Fly }

impl Roam {
    /// The call that says it.
    pub fn word(&self) -> &'static str { match self.how { How::Stairs => "stairs()", How::Swim => "swim()", How::Fly => "fly()", _ => "climb()" } }
}

/// One move of the kind, as a recipe tells it.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
pub struct Roam {
    pub how: How,
    /// The clip it begins as and the one it ends as; standing at its ease when none is named.
    #[serde(default, skip_serializing_if = "String::is_empty")]
    pub start: String,
    #[serde(default, skip_serializing_if = "String::is_empty")]
    pub stop: String,
    /// Which stroke, or how it flies.
    #[serde(default, skip_serializing_if = "String::is_empty")]
    pub part: String,
    #[serde(default, skip_serializing_if = "String::is_empty")]
    pub way: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub seconds: Option<f64>,
    /// How many: steps, rungs, strokes.
    pub count: u32,
    /// What it goes about on, in metres: how high, how deep, how wide.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub high: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub deep: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub wide: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub speed: Option<f64>,
    /// The hand that has the rail, 0 left.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub hand: Option<usize>,
    /// How many steps or rungs at a time.
    pub by: u32,
    pub travel: bool,
    pub power: f64,
    /// Degrees it is banked, its left side down above zero.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub bank: Option<f64>,
}

impl Roam {
    pub fn new(how: How) -> Roam { Roam { how, start: String::new(), stop: String::new(), part: String::new(), way: String::new(), seconds: None, count: 0, high: None, deep: None, wide: None, speed: None, hand: None, by: 1, travel: false, power: 1., bank: None } }
}

/// What a move has to work with: the body, where it stands, its clip.
pub struct Scene<'a> {
    pub d: &'a Doll<'a>,
    pub hands: &'a [Option<Hand>; 2],
    /// Where each foot stands at the start and at the end, flat, from the middle, and how it is turned: as the clip
    /// has it that it begins or ends as.
    pub feet: [[(V3, f32); 2]; 2],
    pub looped: bool,
    /// Which hands have something in them.
    pub full: [bool; 2],
}

/// Where the feet of a pose stand, seen from its root.
fn stood(d: &Doll, pose: Option<&Vec<Trs>>) -> [(V3, f32); 2] {
    [0, 1].map(|k| {
        let Some(p) = pose else { return ([d.home(k)[0], d.home(k)[1], 0.], super::acting::doll::SIGN[k] * 7.) };
        let g = globals(&d.f.joints, p);
        let j = d.legs[k][2];
        let own = g[j].from(&Trs { t: g[0].t, r: qmul(g[0].r, inv(d.rest[0].r)), s: [1.; 3] });
        ([own.t[0], own.t[1], 0.], (2. * super::whole::yaw_of(qmul(own.r, inv(d.rest[j].r)))[2].asin()).to_degrees())
    })
}

/// A move worked out: what the body does, what it does it on, and what is to be told of it.
#[derive(Default)]
pub struct Made {
    pub part: body::Part,
    pub things: Vec<(String, Mesh)>,
    pub events: Vec<Event>,
    pub roam: Roamed,
    /// The edge it is on, if it is on one: the middle of it.
    pub edge: Option<V3>,
    /// The floor, where it changes that.
    pub floor: Option<Option<f32>>,
    pub did: serde_json::Value,
}

impl Made {
    /// All of it from its end to its start, begun where that is.
    fn back(&mut self, own: &mut Clip, f: &Figure, spot: bool) {
        let z = own.length();
        // On its spot it begins where a whole round would have brought it.
        let round = if spot { self.part.goes } else { [0.; 3] };
        own.frames.reverse();
        self.part.goes = self.part.goes.map(|x| -x);
        self.events.iter_mut().for_each(|e| e.t = (z - e.t - e.long.unwrap_or(0.)).max(0.));
        self.roam.borne.iter_mut().for_each(|(w, _)| *w = [(z - w[1]).max(0.), z - w[0]]);
        self.roam.grips.iter_mut().for_each(|(_, w)| *w = [(z - w[1]).max(0.), z - w[0]]);
        let first = own.frames.first().map_or([0.; 3], |p| relay_mesh::math::sub(p[0].t, f.rest()[0].t));
        own.frames.iter_mut().for_each(|p| p[0].t = relay_mesh::math::sub(p[0].t, first));
        let by = relay_mesh::math::add(first, round);
        let off = |p: V3| relay_mesh::math::sub(p, by);
        self.things.iter_mut().for_each(|(_, m)| *m = build::moved(m, off));
        self.floor = Some(match self.floor { Some(None) => None, _ => Some(-by[2]) });
        self.roam.stands = self.roam.stands.map(|_| -by[2]);
    }
}

/// A move put into a clip: all of it, or on from where the clip has come to.
pub fn go(f: &Figure, c: &mut Clip, r: &Roam, fresh: bool, first: Option<Vec<Trs>>, last: Option<Vec<Trs>>) -> Result<(), String> {
    let d = Doll::new(f)?;
    // What a hand has in it is none of its palm.
    let had = super::sense::in_hand(f);
    let not: Vec<u32> = had.iter().map(|h| h.0 as u32).collect();
    let full = ["hand_l", "hand_r"].map(|n| f.joint(n).is_some_and(|j| had.iter().any(|h| super::motion::under(f, h.1, j))));
    let hands = ["hand_l", "hand_r"].map(|h| Hand::of(f, h, &not).ok().filter(Hand::has_fingers));
    // On from where it is: all is worked out as from the middle, and put there.
    let base = if fresh { Trs::HERE } else { c.frames.last().map_or(Trs::HERE, |p| { let r = p[0].from(&f.joints[0].rest); Trs { t: p[0].t, r: r.r, s: [1.; 3] } }) };
    // What goes on from hanging does so from the same edge.
    let edge = c.roam.edge.take().filter(|_| !fresh && matches!(r.how, How::PullUp | How::Drop));
    let told = edge.map(|e| Roam { high: Some(f64::from(e[2] - base.t[2])), ..r.clone() });
    let r = told.as_ref().unwrap_or(r);
    let mut base = base;
    let s = Scene { d: &d, hands: &hands, feet: if r.how == How::Ladder && r.way == "down" { [stood(&d, last.as_ref()), stood(&d, first.as_ref())] } else { [stood(&d, first.as_ref()), stood(&d, last.as_ref())] }, looped: c.looped, full };
    let made = match r.how {
        How::Stairs => stairs::stairs(&s, r)?,
        How::Ladder => ladder::ladder(&s, r)?,
        How::Mantle | How::Hang | How::PullUp | How::Shimmy | How::Drop => ledge::ledge(&s, r)?,
        How::Vault => vault::vault(&s, r)?,
        How::Swim => water::swim(&s, r)?,
        How::Fly => air::fly(&s, r)?,
    };
    let spot = c.looped && !r.travel;
    let mut made = made;
    if let (Some(e), Some(own)) = (edge, made.edge) {
        let off = relay_mesh::math::sub(e, base.point(own));
        base.t = relay_mesh::math::add(base.t, off);
        // Its root is still where it was.
        body::key(&mut made.part.root, 0., turn(inv(base.r), off).map(|x| -x));
        made.things.clear();
    }
    let mut own = Clip { fps: c.fps, looped: c.looped, ..Clip::default() };
    // What goes down as it goes up, the other way round: it ends as it would begin.
    let back = r.how == How::Ladder && r.way == "down";
    let ends = if back { [last.as_ref(), first.as_ref()] } else { [first.as_ref(), last.as_ref()] };
    let mut solid = super::stage::Stage { floor: None, ..Default::default() };
    made.things.iter().for_each(|(n, m)| solid.put(n.clone(), m.clone()));
    if edge.is_some() { let back = |p: V3| turn(inv(base.r), relay_mesh::math::sub(p, base.t)); c.stage.things.iter().for_each(|t| solid.put(t.name.clone(), build::moved(&t.mesh, back))) }
    body::onto(&d, &mut own, &made.part, &hands, spot, ends.map(|p| p.filter(|_| !c.looped)), &solid);
    if !made.things.is_empty() || edge.is_some() {
        let end = made.part.seconds;
        for l in 0..4 { for h in made.part.held(l) {
            let w = [h.from.max(0.), h.to.min(end)];
            if w[1] - w[0] > 0.05 { made.roam.grips.push((l, w.map(|t| t as f32))) }
        } }
    }
    for k in 0..2 {
        if !full[k] || made.part.holds[k].is_empty() { continue }
        let word = r.word();
        c.notes.push(format!("{word} takes hold with {}, which has something in it already: make this clip on a figure with that hand empty (the thing on its back, f.add(…, at=) a socket there)", ["hand_l", "hand_r"][k]));
    }
    if back { made.back(&mut own, f, spot) }
    let begin = if fresh { 0. } else { c.length() };
    if fresh { c.frames.clear() } else { c.frames.pop(); }
    c.frames.extend(own.frames.into_iter().map(|mut p| { p[0] = Trs { t: base.point(p[0].t), r: norm(qmul(base.r, p[0].r)), s: p[0].s }; p }));
    // A hand that takes hold lets go what it carries as far as its fingers are asked.
    for k in 0..2 {
        if made.part.holds[k].is_empty() { continue }
        let n = c.frames.len();
        let at = (begin * c.fps).round() as usize;
        let end = made.part.seconds;
        let mut own: Vec<f32> = (0..n - at).map(|i| made.part.busy(k, f64::from(i as f32 / c.fps).min(end))).collect();
        if back { own.reverse() }
        let i = c.free.iter().position(|x| x.0 == k).unwrap_or_else(|| { c.free.push((k, Vec::new())); c.free.len() - 1 });
        c.free[i].1.resize(at, 0.);
        c.free[i].1.extend(own);
    }
    c.morphs = if f.morphs.is_empty() { Vec::new() } else { vec![vec![0.; f.morphs.len()]; c.frames.len()] };
    if let Some(z) = made.floor { c.stage.floor = z.map(|z| z + base.t[2]) }
    for (n, m) in made.things { c.stage.put(n, build::moved(&m, |p| base.point(p))) }
    c.events.extend(made.events.into_iter().map(|e| Event { t: e.t + begin, ..e }));
    c.roam.borne.extend(made.roam.borne.iter().map(|(w, b)| (w.map(|t| t + begin), *b)));
    c.roam.grips.extend(made.roam.grips.iter().map(|(l, w)| (*l, w.map(|t| t + begin))));
    c.roam.under = made.roam.under.or(c.roam.under);
    c.roam.water = made.roam.water.map(|z| z + base.t[2]).or(c.roam.water);
    c.roam.edge = made.edge.filter(|_| r.how == How::Hang).map(|e| base.point(e));
    c.roam.stands = made.roam.stands.map(|z| z + base.t[2]);
    if spot { c.roam.goes = made.part.goes }
    c.did.push(serde_json::json!({ "roams": made.did }));
    Ok(())
}
