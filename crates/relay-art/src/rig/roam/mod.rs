//! Getting about where the floor is not flat, or not there: slopes and what a scene holds, stairs, ladders,
//! ledges, water and air.

mod air;
pub mod body;
pub mod build;
pub mod ground;
mod hold;
mod ladder;
mod ledge;
mod cliff;
mod rope;
mod stairs;
mod stow;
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
    /// It goes down from where it begins, and how far ahead of that.
    pub pit: Option<f32>,
    /// The bones of what it has on its back for a while that is in its hands else.
    pub away: Vec<usize>,
}

impl Roamed {
    /// Its times put through `when`; what has none any more is left out.
    pub fn timed(mut self, when: impl Fn([f32; 2]) -> Option<[f32; 2]>) -> Roamed {
        self.borne = self.borne.into_iter().filter_map(|(w, b)| Some((when(w)?, b))).collect();
        self.grips = self.grips.into_iter().filter_map(|(l, w)| Some((l, when(w)?))).collect();
        self
    }

    /// Backwards, in a clip `long` seconds long: what it took hold of last it has first, and it begins where it went to.
    pub fn back(self, long: f32) -> Roamed {
        let goes = self.goes;
        Roamed { goes: goes.map(|x| -x), water: self.water.map(|z| z - goes[2]), edge: None, stands: self.stands.map(|_| 0.), pit: None, ..self.timed(|w| Some([(long - w[1]).max(0.), long - w[0]])) }
    }

    /// As a mirror has it.
    pub fn mirrored(mut self) -> Roamed {
        self.goes[0] = -self.goes[0];
        self.grips.iter_mut().for_each(|g| g.0 ^= 1);
        if let Some(Under::Slope(s)) = &mut self.under { s[1] = -s[1] }
        if let Some(e) = &mut self.edge { e[0] = -e[0] }
        self
    }
}

/// What the end of a clip has under it, over the floor of the clip after it.
pub fn stands_at(c: &Clip) -> f32 { c.roam.stands.or(c.stage.floor).unwrap_or(0.) }

/// What a clip goes over and holds, had by one that goes on with it from `begin` seconds, all of it `put` there.
pub fn on_with(f: &Figure, c: &mut Clip, next: &Clip, put: &Trs, begin: f32) {
    let r = next.roam.clone().timed(|w| Some(w.map(|t| t + begin)));
    if next.stage.floor.is_none() { keep_floor(f, c, put, &next.frames, r.pit) }
    for t in next.stage.things.iter().filter(|t| t.made) { c.stage.make(t.name.clone(), build::moved(&t.mesh, |p| put.point(p))) }
    c.roam.away.extend(r.away);
    c.roam.borne.extend(r.borne);
    c.roam.grips.extend(r.grips);
    c.roam.under = r.under.or(c.roam.under);
    c.roam.water = r.water.map(|z| z + put.t[2]).or(c.roam.water);
    if c.roam.pit.is_none() { c.roam.pit = r.pit.map(|p| ahead(put, p, super::motion::scale_of(&globals(&f.joints, &f.rest())))) }
    c.roam.edge = r.edge.map(|e| put.point(e));
    c.roam.stands = r.stands.map(|z| z + put.t[2]).or(c.roam.stands);
}

/// How far ahead of the start of a clip the edge is that a move goes down over, itself put there at `base`. Of one that has turned, only that
/// it is past the toes.
fn ahead(base: &Trs, pit: f32, size: f32) -> f32 { if turn(base.r, [0., -1., 0.])[1] < -0.999 { pit - base.t[1] } else { 0.2 * size } }

/// The floor of a clip where a move goes on from it that has none. One it never goes under stays; else there is as much of it as was
/// walked on before, up to the edge it goes down over. `on`: the move, as `base` puts it there.
fn keep_floor(f: &Figure, c: &mut Clip, base: &Trs, on: &[Vec<Trs>], pit: Option<f32>) {
    let Some(z) = c.stage.floor else { return };
    let size = super::motion::scale_of(&globals(&f.joints, &f.rest()));
    let low = on.iter().flat_map(|p| globals(&f.joints, p)).map(|g| base.point(g.t)[2]).fold(f32::MAX, f32::min);
    if low > z - 0.02 * size { return }
    let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
    for q in c.frames.iter().flat_map(|p| globals(&f.joints, p)).map(|g| seen(base, g.t)) { for k in 0..2 { lo[k] = lo[k].min(q[k] - 0.5 * size); hi[k] = hi[k].max(q[k] + 0.5 * size) } }
    if let Some(p) = pit { lo[1] = lo[1].max(-p) }
    c.stage.floor = None;
    if lo[0] < hi[0] && lo[1] < hi[1] { c.stage.make("ground".into(), build::moved(&build::block([lo[0], lo[1], z - base.t[2] - 0.2 * size], [hi[0], hi[1], z - base.t[2]]), |p| base.point(p))) }
    c.roam.under = Some(Under::Scene);
}

/// What bears a body whose feet do not.
#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Borne { Hands, Water, Air, Belly }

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
pub enum How { Stairs, Ladder, Mantle, Hang, PullUp, Shimmy, Drop, Vault, Rope, Cliff, Swim, Fly }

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
    fn back(&mut self, own: &mut Clip, d: &Doll, spot: bool) {
        let z = own.length();
        // On its spot it begins where a whole round would have brought it.
        let round = if spot { self.part.goes } else { [0.; 3] };
        own.frames.reverse();
        self.part.goes = self.part.goes.map(|x| -x);
        self.events.iter_mut().for_each(|e| e.t = (z - e.t - e.long.unwrap_or(0.)).max(0.));
        // Where a limb leaves, going up, it takes hold on the way down, and what it took hold of it lets go.
        self.events.retain(|e| !["grab", "footstep"].contains(&e.name.as_str()));
        for l in 0..4 {
            let Some(j) = (if l < 2 { d.arms[l].map(|a| a[2]) } else { Some(d.legs[l - 2][2]) }) else { continue };
            for h in self.part.holds[l].iter().filter(|h| h.to > 0. && (h.to as f32) < z - 1e-3) { self.events.push(Event { name: if l < 2 { "grab" } else { "footstep" }.into(), t: z - h.to as f32, long: None, bone: Some(d.f.joints[j].name.clone()) }) }
        }
        self.events.sort_by(|a, b| a.t.total_cmp(&b.t));
        self.roam.borne.iter_mut().for_each(|(w, _)| *w = [if z - w[1] < 0.6 / own.fps { 0. } else { z - w[1] }, z - w[0]]);
        self.roam.grips.iter_mut().for_each(|(_, w)| *w = [(z - w[1]).max(0.), z - w[0]]);
        let first = own.frames.first().map_or([0.; 3], |p| relay_mesh::math::sub(p[0].t, d.f.rest()[0].t));
        own.frames.iter_mut().for_each(|p| p[0].t = relay_mesh::math::sub(p[0].t, first));
        let by = relay_mesh::math::add(first, round);
        let off = |p: V3| relay_mesh::math::sub(p, by);
        self.things.iter_mut().for_each(|(_, m)| *m = build::moved(m, off));
        self.floor = Some(match self.floor { Some(None) => None, _ => Some(-by[2]) });
        self.roam.stands = self.roam.stands.map(|_| -by[2]);
    }
}

/// A place as it is from where a move begins.
fn seen(base: &Trs, p: V3) -> V3 { turn(inv(base.r), relay_mesh::math::sub(p, base.t)) }

/// A number as one would write it.
fn v_of(v: Option<f64>) -> String { v.map_or(String::new(), |v| if v < 1e6 { format!("{v:.0}") } else { format!("{v:.0e}") }) }

/// A move put into a clip: all of it, or on from where the clip has come to.
pub fn go(f: &Figure, c: &mut Clip, r: &Roam, fresh: bool, first: Option<Vec<Trs>>, last: Option<Vec<Trs>>) -> Result<(), String> {
    if r.how == How::Fly && crate::life::flight::is(f) { return crate::life::flight::fly(f, c, r, fresh) }
    if r.how == How::Swim && (crate::life::swim::is(f) || crate::life::swim::SWIMS.contains(&r.part.as_str())) { return crate::life::swim::swim(f, c, r, fresh) }
    if crate::life::crawl::stands(f) && !super::beast::motion::flies(f) { return Err("it has no wings, arms or fins for that: one on many legs has walk(), turn() and idle()".into()) }
    if r.how == How::Fly && super::beast::motion::flies(f) { return super::beast::motion::fly(f, c, r, fresh) }
    let d = Doll::new(f)?;
    // No more than there is any sense in, and than there is room for.
    let most = f64::from(60. * d.size);
    for (n, v) in [("high", r.high), ("deep", r.deep), ("wide", r.wide)] { if v.is_some_and(|v| v > most) { return Err(format!("{}: {} m {} is more than a clip of this body goes: up to {most:.0} m{}", r.word(), v_of(v), match (r.how, n) { (How::Stairs, "high") => "of `rise`", (How::Stairs, "deep") => "of `tread`", (How::Ladder, "high") => "of `rung`", (_, "high") => "of `high`", (_, "deep") => "of `deep`", _ => "of `wide`" }, if r.how == How::Fly { ", and on from there with fly(\"forward\")" } else { "" })) } }
    // What a hand has in it is none of its palm.
    let had = super::sense::in_hand(f);
    let not: Vec<u32> = had.iter().map(|h| h.0 as u32).collect();
    let full = ["hand_l", "hand_r"].map(|n| f.joint(n).is_some_and(|j| had.iter().any(|h| super::motion::under(f, h.1, j))));
    let hands = ["hand_l", "hand_r"].map(|h| Hand::of(f, h, &not).ok().filter(Hand::has_fingers));
    // A hand that has to climb has what is in it put away on its back, all through the move.
    let asks = |k: usize| match r.how { How::Stairs => r.hand == Some(k), How::Swim | How::Fly => false, How::Vault => k == 1, _ => true };
    let bones: Vec<usize> = had.iter().map(|h| h.1).collect();
    let mut away: [Option<stow::Stowed>; 2] = [None, None];
    for k in [1, 0] { if full[k] && asks(k) { away[k] = stow::Stowed::of(&d, k, &bones, away[1 - k].as_ref()) } }
    let full = [0, 1].map(|k| full[k] && away[k].is_none());
    // On from where it is: all is worked out as from the middle, and put there.
    let base = if fresh { Trs::HERE } else { c.frames.last().map_or(Trs::HERE, |p| { let r = p[0].from(&f.joints[0].rest); Trs { t: p[0].t, r: r.r, s: [1.; 3] } }) };
    // What goes on from hanging does so from the same edge.
    let edge = c.roam.edge.take().filter(|_| !fresh && matches!(r.how, How::PullUp | How::Drop));
    let told = edge.map(|e| Roam { high: Some(f64::from(e[2] - base.t[2])), ..r.clone() });
    let r = told.as_ref().unwrap_or(r);
    let mut base = base;
    // Down onto the ground from as high over it as it is, which is where it has been until now.
    let down = r.how == How::Fly && r.part == "land" && !fresh && c.borne(c.frames.len() - 1) == Some(Borne::Air);
    let told = down.then(|| Roam { high: Some(r.high.unwrap_or(f64::from(base.t[2] - c.stage.floor.unwrap_or(0.)))), ..r.clone() });
    let r = told.as_ref().unwrap_or(r);
    if down {
        let high = r.high.unwrap_or(0.) as f32;
        if high < 0.1 * d.size { return Err(format!("fly(\"land\"): it is {high:.2} m over the floor already: `high` says from how far up it comes, or put fly(\"take_off\") before it")) }
        base.t[2] -= high;
        let on = [base.t[0], base.t[1], base.t[2] + 0.05 * d.size];
        if c.stage.floor.is_none_or(|z| (z - base.t[2]).abs() > 0.03 * d.size) && !(1..=c.stage.things.len()).any(|k| c.stage.under(k, on).is_some_and(|z| (z - base.t[2]).abs() < 0.03 * d.size)) {
            c.notes.push(format!("fly(\"land\") from {high:.2} m comes down where nothing is: it is {:.2} m over the floor; leave `high` out, or stand something there with scene()", base.t[2] + high - c.stage.floor.unwrap_or(0.)));
        }
    }
    let s = Scene { d: &d, hands: &hands, feet: if r.how == How::Ladder && r.way == "down" { [stood(&d, last.as_ref()), stood(&d, first.as_ref())] } else { [stood(&d, first.as_ref()), stood(&d, last.as_ref())] }, looped: c.looped, full };
    let made = match r.how {
        How::Stairs => stairs::stairs(&s, r)?,
        How::Ladder => ladder::ladder(&s, r)?,
        How::Mantle | How::Hang | How::PullUp | How::Shimmy | How::Drop => ledge::ledge(&s, r)?,
        How::Vault => vault::vault(&s, r)?,
        How::Rope => rope::rope(&s, r)?,
        How::Cliff => cliff::cliff(&s, r)?,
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
    let back = matches!(r.how, How::Ladder | How::Rope | How::Cliff) && r.way == "down";
    let ends = if back { [last.as_ref(), first.as_ref()] } else { [first.as_ref(), last.as_ref()] };
    let mut solid = super::stage::Stage { floor: None, ..Default::default() };
    made.things.iter().for_each(|(n, m)| solid.put(n.clone(), m.clone()));
    if edge.is_some() { let back = |p: V3| seen(&base, p); c.stage.things.iter().for_each(|t| solid.put(t.name.clone(), build::moved(&t.mesh, back))) }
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
    if back { made.back(&mut own, &d, spot) }
    // Put away before it, where it begins standing, and taken again after it, where it ends so.
    let mut gone: [Vec<f32>; 2] = Default::default();
    let mut late = 0f32;
    let whole = own.length();
    if away.iter().any(Option::is_some) {
        let n = ((1.5 * d.slow * f64::from(c.fps)).round() as usize).max(6);
        let all: Vec<(usize, &stow::Stowed)> = [1, 0].into_iter().filter_map(|k| away[k].as_ref().map(|a| (k, a))).collect();
        // Standing, with the first few of them on its back and the others in its hands.
        let stands = |p: &[Trs], first: usize| {
            let mut p = p.to_vec();
            for (k, a) in &all[first..] { p = a.held(&d, *k, &p) }
            let mut p = vec![p; 2];
            super::acting::clear::hands(f, &mut p, c.fps, false, [0, 1].map(|k| !all[first..].iter().any(|a| a.0 == k)), |_, _| 1.);
            let mut p = p.swap_remove(0);
            for (_, a) in &all[..first] { a.onto(&d, &mut p) }
            p
        };
        // One after the other, each from a stand to the next.
        let puts = |p: &[Trs]| -> Vec<(Vec<Trs>, [f32; 2])> {
            (0..all.len()).flat_map(|i| {
                let (k, a) = all[i];
                let mut then = if i + 1 < all.len() { stands(p, i + 1) } else { p.to_vec() };
                for (_, a) in &all[..=i] { a.onto(&d, &mut then) }
                a.goes(&d, k, &stands(p, i), &then, n).into_iter().map(|(mut p, g)| {
                    for (_, a) in &all[..i] { a.onto(&d, &mut p) }
                    let mut much = [0.; 2];
                    for (j, (k, _)) in all.iter().enumerate() { much[*k] = if j < i { 1. } else if j == i { g } else { 0. } }
                    (p, much)
                }).collect::<Vec<_>>()
            }).collect()
        };
        let begins = !c.looped && matches!(r.how, How::Stairs | How::Ladder | How::Mantle | How::Hang);
        let ends = !c.looped && matches!(r.how, How::Stairs | How::Ladder | How::Mantle | How::PullUp | How::Drop);
        let (Some(from), Some(to)) = (own.frames.first().cloned(), own.frames.last().cloned()) else { return Err(format!("{}: nothing came of it", r.word())) };
        let mut frames = if begins { puts(&from) } else { Vec::new() };
        late = frames.len() as f32 / c.fps;
        frames.extend(own.frames.drain(..).map(|mut p| { for (_, a) in &all { a.onto(&d, &mut p) } (p, [1.; 2]) }));
        if ends { frames.extend(puts(&to).into_iter().rev()) }
        for (p, g) in frames { own.frames.push(p); (0..2).for_each(|k| gone[k].push(g[k])) }
        made.events.iter_mut().for_each(|e| e.t += late);
        made.roam = std::mem::take(&mut made.roam).timed(|w| Some(w.map(|t| t + late)));
        made.roam.away = all.iter().map(|a| a.1.bone()).collect();
    }
    let begin = if fresh { 0. } else { c.length() };
    if !fresh {
        if let Some(None) = made.floor { made.floor = None; keep_floor(f, c, &base, &own.frames, made.roam.pit) }
        // What it stood on goes no further than to the edge it goes down over.
        if let Some(p) = made.roam.pit { let b = base;
            // And the edge begins behind its heels.
            let heel = s.feet[0].iter().map(|x| x.0[1]).fold(f32::MIN, f32::max) + 0.07 * d.size;
            if let Some((_, m)) = made.things.first_mut() { *m = build::moved(m, |q| [q[0], q[1].min(heel), q[2]]) }
            c.stage.cut(b.t, |q| { let v = seen(&b, q); if v[1] < -p { b.point([v[0], -p, v[2]]) } else { q } }) }
    }
    if fresh { c.frames.clear() } else { c.frames.pop(); }
    c.frames.extend(own.frames.into_iter().map(|mut p| { p[0] = Trs { t: base.point(p[0].t), r: norm(qmul(base.r, p[0].r)), s: p[0].s }; p }));
    // A hand that takes hold lets go what it carries as far as its fingers are asked.
    for k in 0..2 {
        // One whose thing is on its back has it no more, nor has the other that goes on the same thing.
        let of = if away[k].is_some() { k } else { 1 - k };
        let none = away[k].is_some() || away[of].is_some() && f.holds.iter().any(|h| h.hand.side == k && h.on.as_ref().is_some_and(|o| o.follows));
        if made.part.holds[k].is_empty() && !none { continue }
        let n = c.frames.len();
        let at = (begin * c.fps).round() as usize;
        let end = made.part.seconds;
        let own: Vec<f32> = (0..n - at).map(|i| if none { gone[of].get(i).copied().unwrap_or(1.) } else { let t = i as f32 / c.fps - late; made.part.busy(k, f64::from(if back { whole - t } else { t }).min(end)) }).collect();
        let i = c.free.iter().position(|x| x.0 == k).unwrap_or_else(|| { c.free.push((k, Vec::new())); c.free.len() - 1 });
        c.free[i].1.resize(at, 0.);
        c.free[i].1.extend(own);
    }
    c.morphs = if f.morphs.is_empty() { Vec::new() } else { vec![vec![0.; f.morphs.len()]; c.frames.len()] };
    if let Some(z) = made.floor { c.stage.floor = z.map(|z| z + base.t[2]) }
    for (n, m) in made.things { c.stage.make(n, build::moved(&m, |p| base.point(p))) }
    c.events.extend(made.events.into_iter().map(|e| Event { t: e.t + begin, ..e }));
    c.roam.away.append(&mut made.roam.away);
    c.roam.borne.extend(made.roam.borne.iter().map(|(w, b)| (w.map(|t| t + begin), *b)));
    c.roam.grips.extend(made.roam.grips.iter().map(|(l, w)| (*l, w.map(|t| t + begin))));
    c.roam.under = made.roam.under.or(c.roam.under);
    c.roam.water = made.roam.water.map(|z| z + base.t[2]).or(c.roam.water);
    c.roam.edge = made.edge.filter(|_| r.how == How::Hang).map(|e| base.point(e));
    c.roam.stands = made.roam.stands.or(down.then_some(0.)).map(|z| z + base.t[2]);
    if fresh { c.roam.pit = made.roam.pit } else if c.roam.pit.is_none() { c.roam.pit = made.roam.pit.map(|p| ahead(&base, p, d.size)) }
    if spot { c.roam.goes = made.part.goes }
    let mut did = made.did;
    let on: Vec<&str> = away.iter().flatten().map(|a| a.name(&d)).collect();
    if !on.is_empty() { did["on_its_back"] = on.into() }
    c.did.push(serde_json::json!({ "roams": did }));
    Ok(())
}
