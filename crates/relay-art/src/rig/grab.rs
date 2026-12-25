//! A hand that takes something in a clip (`c.grip()`): it goes there open just wide enough, its palm
//! first, closes on the thing's own surface, and then holds on to what stands there, carries it as the
//! arm goes, puts it somewhere, or gives it to the other hand. And hand poses at a time (`c.hand()`).

use super::act::{along, bend, limb, turned_to};
use crate::recipe::Ease;
use super::grip::{self, Ask, Thing};
use super::hand::{self, mix, ready, Hand};
use super::holds::{self, Hold, On};
use super::math::{inv, norm, qmul, slerp, turn, Trs};
use super::{globals, whole, Clip, Figure};
use relay_mesh::math::{add, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use serde_json::json;
use std::sync::Arc;

/// Where something is put: a time, a place, and how it is then turned, in degrees.
pub type Put = (f64, [f64; 3], Option<[f64; 3]>);

/// One take, as a recipe tells it.
#[derive(Debug, Clone, PartialEq, Serialize, Default)]
pub struct Grab {
    pub hand: String,
    /// What of `scene()`, or a bone of its own that something hangs on; none for a hand's pose alone.
    #[serde(skip_serializing_if = "String::is_empty")]
    pub what: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub pose: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub at: Option<[f64; 3]>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub axis: Option<[f64; 3]>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub kind: Option<grip::Kind>,
    pub roll: f64,
    pub flip: bool,
    /// When it has it, and lets go.
    pub start: f64,
    pub end: Option<f64>,
    /// How long it takes to get there, and to come back.
    pub reach: Option<f64>,
    pub leave: Option<f64>,
    pub carry: bool,
    pub to: Vec<Put>,
    pub much: f64,
}

/// Something that is taken in a clip: where it is each frame, from where the scene has it, and by which hands.
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct Prop {
    pub name: String,
    /// The thing of the scene; none for one that hangs on a bone, whose frames say where it is.
    pub thing: Option<usize>,
    pub at: Vec<Trs>,
    pub by: Vec<(Arc<Hold>, [f32; 2])>,
    /// How much an arm is led to it, a frame: its three bones and that.
    pub led: Vec<([usize; 3], Vec<f32>)>,
}

impl PartialEq for Prop {
    fn eq(&self, o: &Prop) -> bool { self.name == o.name && self.thing == o.thing && self.at == o.at }
}

fn quick(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * x * (x * (6. * x - 15.) + 10.) }

/// How a hand goes to a thing: how much it is there, how far it still is off it, how open it is.
struct Way { by: f32, off: f32, open: f32, shut: f32 }

impl Grab {
    fn way(&self, t: f64, reach: f64, end: f64, leave: f64) -> Way {
        if t <= self.start {
            let x = ((t - self.start + reach) / reach) as f32;
            // It is open widest at two thirds of the way, and shuts as it gets there.
            return Way { by: quick(x / 0.8), off: 1. - quick((x - 0.5) / 0.44), open: quick(x / 0.62), shut: quick((x - 0.76) / 0.24) };
        }
        if t <= end { return Way { by: 1., off: 0., open: 1., shut: 1. } }
        // The fingers first, then the hand.
        let x = ((t - end) / leave) as f32;
        Way { by: 1. - quick((x - 0.32) / 0.68), off: quick((x - 0.1) / 0.45), open: 1. - quick((x - 0.5) / 0.5), shut: 1. - quick(x / 0.26) }
    }
}

/// The hand's bone where what is left of the reach still parts it from the thing, on its palm's side.
fn off(h: &Hand, at: &Trs, far: f32, up: f32) -> Trs {
    let out = turn(qmul(at.r, inv(h.rest.r)), h.palm);
    Trs { t: add(sub(at.t, mul(out, far * 0.075 * h.k)), [0., 0., up * far * 0.10 * h.k]), ..*at }
}

pub fn grab(f: &Figure, c: &mut Clip, g: &Grab) -> Result<(), String> {
    let side = hand::side_of(&g.hand).ok_or("grip() needs a hand: \"hand_l\" or \"hand_r\"")?;
    let (fps, whole) = (c.fps as f64, c.length() as f64);
    let n = c.frames.len();
    let time = |i: usize| i as f64 / fps;
    let rest = globals(&f.joints, &f.rest());
    let slow = (super::motion::scale_of(&rest) as f64).max(0.05).sqrt();
    let call = if g.pose.is_some() { "hand()" } else { "grip()" };
    if g.start > whole + 1e-6 { return Err(format!("{call} `start` is {} s and the clip {whole:.2} s long", g.start)) }
    let end = g.end.unwrap_or(f64::MAX);
    if end <= g.start { return Err(format!("{call} ends before it starts")) }
    let mut free: Vec<f32> = c.free.iter().find(|x| x.0 == side).map_or_else(|| vec![0.; n], |x| x.1.clone());
    free.resize(n, 0.);
    if let Some(p) = &g.pose {
        let d = ready(p).ok_or_else(|| format!("no hand pose named {p}; there are {}", hand::READY.join(", ")))?;
        let h = Hand::of(f, &g.hand, &[])?;
        let fade = g.reach.unwrap_or(0.18 * slow).max(1e-3);
        for (i, pose) in c.frames.iter_mut().enumerate() {
            let t = time(i);
            // One that is there from the clip's start, or to its end, does not come or go there.
            let on = if g.start <= 0. { 1. } else { quick(((t - g.start) / fade + 0.5) as f32) };
            let by = on.min(if end >= whole { 1. } else { quick(((end - t) / fade + 0.5) as f32) }) * g.much as f32;
            if by > 0. { h.onto(f, &rest, pose, &d, |_| by); free[i] = free[i].max(by) }
        }
        keep(c, side, free);
        return Ok(());
    }

    // ---- what it takes, and where that is
    let thing = c.stage.things.iter().position(|t| t.name == g.what);
    let joint = f.joint(&g.what);
    let j = f.joints.iter().position(|j| super::moved::plain(&j.name) == ["hand_l", "hand_r"][side]).ok_or_else(|| format!("grip(): the body has no {}", g.hand))?;
    let mesh: Arc<Mesh> = match (thing, joint) {
        (Some(k), _) => c.stage.things[k].mesh.clone(),
        (None, Some(b)) => {
            if super::motion::under(f, b, j) { return Err(format!("{} hangs on {} already: f.grip(\"{}\", \"{}\") has it hold it in every clip", g.what, g.hand, g.hand, g.what)) }
            Arc::new(holds::hung(f, b).ok_or_else(|| format!("grip(): nothing hangs on {}", g.what))?)
        }
        _ => {
            let mut all: Vec<&str> = c.stage.things.iter().map(|t| t.name.as_str()).collect();
            all.extend(f.joints.iter().map(|j| j.name.as_str()));
            return Err(format!("grip(): no {} here{}: name what scene({{\"cup\": solid}}) puts there, or a bone of the figure that something hangs on", g.what, crate::nearest(&g.what, &all).map(|n| format!("; did you mean {n}?")).unwrap_or_default()));
        }
    };
    let slot = match c.props.iter().position(|p| p.name == g.what) {
        Some(k) => k,
        None => {
            let at = if thing.is_some() { vec![Trs::HERE; n] } else { c.frames.iter().map(|p| { let b = joint.expect("one of the two"); globals(&f.joints, p)[b].then(&Trs::HERE.from(&rest[b])) }).collect() };
            c.props.push(Prop { name: g.what.clone(), thing, at, by: Vec::new(), led: Vec::new() });
            c.props.len() - 1
        }
    };
    let prop = c.props[slot].clone();
    let first = ((g.start * fps).round() as usize).min(n - 1);
    // Whoever has it already: it goes where they go until they let go.
    let others: Vec<[f32; 2]> = prop.by.iter().filter(|b| b.0.hand.side != side).map(|b| b.1).collect();
    let theirs = |i: usize| others.iter().any(|w| (w[0] as f64..=w[1] as f64).contains(&time(i)));
    let (line_up, mid) = limb(f, j).ok_or("grip(): the hand has no arm")?;
    let hand = Arc::new(Hand::of(f, &g.hand, &[])?);
    if !hand.has_fingers() { return Err(format!("{} has no fingers to close: skeleton(fingers=True), or human()", g.hand)) }
    let surface = Thing::new(&mesh).ok_or_else(|| format!("grip(): {} has no surface", g.what))?;

    // ---- how it is held: turned as the hand comes to it
    let there = prop.at[first];
    let v3 = |v: [f64; 3]| v.map(|x| x as f32);
    // Its middle is what is put where it is told to; the hand may take it elsewhere.
    let middle = g.at.map_or(surface.middle(), v3);
    let mut near = surface.handle.filter(|_| g.at.is_none()).map_or(middle, |h| h.place(middle, hand.wide));
    let mut small = false;
    if g.at.is_none() {
        // On a table, a hand takes it so high that its little finger stays off that.
        let world: Vec<V3> = mesh.positions.iter().map(|p| there.point(*p)).collect();
        let low = world.iter().copied().min_by(|a, b| a[2].total_cmp(&b[2])).unwrap_or([0.; 3]);
        let top = world.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
        let m = there.point(near);
        small = thing.is_some_and(|k| rests(c, k, low).is_some()) && top - low[2] < 0.092 * hand.k;
        if thing.is_some_and(|k| rests(c, k, low).is_some()) && m[2] - low[2] < 0.062 * hand.k && !small { near = Trs::HERE.from(&there).point([m[0], m[1], (low[2] + 0.062 * hand.k).min(top - 0.01 * hand.k).max(m[2])]) }
    }
    let place = there.point(near);
    let mut p = c.frames[first].clone();
    bend(f, &mut p, [line_up, mid, j], place, None, 1., 0.);
    let now = globals(&f.joints, &p)[j];
    let mut own = Trs { t: place, r: qmul(now.r, inv(hand.rest.r)), s: [1.; 3] };
    if small {
        // What is too low for a fist beside it is taken from above, the palm down and a little back.
        let palm = turn(own.r, hand.palm);
        own.r = norm(qmul(super::math::between(palm, unit([0., 0.35, -1.])), own.r));
    }
    let hands: Vec<whole::Hold> = c.props.iter().flat_map(|p| &p.led).filter(|l| l.0[0] != j).map(|l| whole::Hold { line: l.0.to_vec(), by: l.1.clone() }).collect();
    let last = prop.by.iter().rev().find(|b| b.0.hand.side != side && (b.1[0]..=b.1[1]).contains(&(time(first) as f32))).map(|b| b.0.clone());
    let wall = |held: &Trs| {
        let o = last.as_ref().expect("asked only then");
        let on = o.on.as_ref().expect("it holds");
        o.hand.wall_in(&o.hand.moves(&o.digits), &held.then(&Trs::HERE.from(&on.grip.held)))
    };
    let at = match (&g.at, &last) { (None, Some(o)) => holds::beside(&surface, o, &hand, Some(Trs::HERE.from(&there).point(globals(&f.joints, &c.frames[first])[line_up].t))), _ => near };
    let ask = Ask { kind: g.kind, at, axis: g.axis.map(v3), roll: g.roll as f32, flip: g.flip, up: Some(turn(inv(there.r), [0., 0., 1.])), now: Trs::HERE.from(&own).then(&there), seat: true, other: if last.is_some() { Some(&wall) } else { None } };
    let got = grip::grip(&hand, &surface, &ask);
    let kind = grip::KINDS.iter().find(|k| k.1 == got.kind).map_or("", |k| k.0);
    if let Some(w) = got.wrong(hand.k).filter(|_| last.is_none()) { c.notes.push(format!("{} on {} ({kind}): {w}; take it at a slimmer place with at=, or say how with kind=", g.hand, g.what)) }

    // Given over, it was not let go of in the air.
    if last.is_some() { c.notes.retain(|n| !n.contains(&format!("lets go of {}", g.what))) }

    // ---- where it goes, each frame
    let far = len(sub(globals(&f.joints, &c.frames[first])[j].t, grip::hand_at(&hand, &got.held, &there).t)) as f64;
    let reach = g.reach.unwrap_or(((0.26 + 0.5 * far / slow / slow) * slow).min(1.2 * slow)).max(2. / fps);
    let leave = g.leave.unwrap_or(0.45 * slow).max(2. / fps);
    let mut to = g.to.clone();
    to.sort_by(|a, b| a.0.total_cmp(&b.0));
    let carried = g.carry || !to.is_empty();
    let begin = if carried { (first..n).find(|i| !theirs(*i)).unwrap_or(n) } else { n };
    let mut at = prop.at.clone();
    if !to.is_empty() && begin < n {
        // It is put where it is told to by its middle; it goes up a little on its way, as what is carried does.
        let mut keys: Vec<(f64, [f32; 3], Ease)> = vec![(time(begin) + 0.06 * slow, prop.at[begin].point(middle), Ease::Smooth)];
        let first = keys[0].0;
        keys.extend(to.iter().filter(|k| k.0 > first).map(|k| (k.0, v3(k.1), Ease::Smooth)));
        let as_is = prop.at[begin].r;
        let mut turns = vec![(first, as_is)];
        turns.extend(to.iter().filter(|k| k.0 > first).map(|k| (k.0, k.2.map_or(as_is, super::math::euler))));
        for (i, a) in at.iter_mut().enumerate().skip(begin).filter(|(i, _)| time(*i) <= end + 1e-6) {
            let t = time(i);
            let k = turns.iter().rposition(|k| k.0 <= t).unwrap_or(0);
            let next = turns[(k + 1).min(turns.len() - 1)];
            let x = if next.0 > turns[k].0 { ((t - turns[k].0) / (next.0 - turns[k].0)).clamp(0., 1.) as f32 } else { 0. };
            let r = slerp(turns[k].1, next.1, quick(x));
            let mut p = along(&keys, t, None);
            let (a0, b0) = (keys[k.min(keys.len() - 1)].1, keys[(k + 1).min(keys.len() - 1)].1);
            p[2] += (len(sub(b0, a0)) * 0.10).min(0.06 * hand.k) * (std::f32::consts::PI * quick(x)).sin().max(0.);
            *a = Trs { t: sub(p, turn(r, middle)), r, s: [1.; 3] };
        }
        let z = (begin..n).rev().find(|i| time(*i) <= end + 1e-6).unwrap_or(begin);
        let stays = at[z];
        at[z + 1..].iter_mut().for_each(|a| *a = stays);
    }
    let lift = 0.5 * slow;
    let ways: Vec<Way> = (0..n).map(|i| {
        let t = time(i);
        let mut w = g.way(t, reach, end, leave);
        // Taken along, the arm is soon its own again; what it holds goes where it goes.
        if g.carry && to.is_empty() && i > begin {
            let x = ((t - time(begin)) / lift) as f32;
            w.by = 1. - quick((x - 0.25) / 0.75);
            if t <= end { w.off = -quick(x / 0.5) }
        }
        w
    }).collect();
    // Over the edge of what it stands on.
    let up = if thing.is_some_and(|k| rests(c, k, there.point(mesh.positions.iter().copied().min_by(|a, b| there.point(*a)[2].total_cmp(&there.point(*b)[2])).unwrap_or([0.; 3]))).is_some_and(|z| z > 0.1)) { 1. } else { 0. };
    let led = |at: &[Trs], i: usize| {
        let to = grip::hand_at(&hand, &got.held, &at[i]);
        // Below zero it is straight up: what is carried off is lifted first.
        if ways[i].off < 0. { Trs { t: add(to.t, [0., 0., -ways[i].off * up * 0.09 * hand.k]), ..to } } else { off(&hand, &to, ways[i].off, up) }
    };
    // What stays past the arm's own length the body goes to.
    let long = len(sub(rest[mid].t, rest[line_up].t)) + len(sub(rest[j].t, rest[mid].t));
    let wants: Vec<(V3, f32)> = (0..n).map(|i| (led(&at, i).t, ways[i].by)).collect();
    let over = |c: &Clip| c.frames.iter().zip(&wants).filter(|(_, w)| w.1 > 0.97).map(|(p, w)| len(sub(w.0, globals(&f.joints, p)[line_up].t)) - long).fold(f32::MIN, f32::max);
    if over(c) > -0.03 * long {
        let want = whole::Want { line: vec![j, mid, line_up], to: wants.clone() };
        let did = whole::help(f, c, std::slice::from_ref(&want), &hands)?;
        for (i, p) in c.frames.iter_mut().enumerate().filter(|(i, _)| ways[*i].by > 0.) { whole::lead(f, &rest, p, &want.line, wants[i].0, None, ways[i].by, 0., did.far[0][i]) }
    } else {
        for (i, p) in c.frames.iter_mut().enumerate().filter(|(i, _)| ways[*i].by > 0.) { bend(f, p, [line_up, mid, j], wants[i].0, None, ways[i].by, 0.) }
    }
    let mut short = (0f32, 0f64);
    // Its fingers, on the way there and back, go over what the thing stands on.
    let near = |i: usize| { let t = time(i); if ways[i].by <= 0. { 0. } else if t < g.start { quick(((g.start - t) / (0.12 * slow)) as f32) } else if t > end { quick(((t - end) / (0.14 * slow)) as f32) } else { 0. } };
    for (i, p) in c.frames.iter_mut().enumerate() {
        let w = &ways[i];
        if w.by > 0. {
            let goal = led(&at, i);
            // The hand turns to it a little before it is there.
            turned_to(f, p, j, goal.r, if time(i) < g.start { quick(w.by * 1.25) } else { w.by });
            let miss = len(sub(globals(&f.joints, p)[j].t, goal.t));
            if w.by > 0.999 && miss > short.0 { short = (miss, time(i)) }
        }
        if w.open > 0. {
            let d = mix(&got.open, &got.digits, w.shut);
            hand.onto(f, &rest, p, &d, |_| w.open);
            free[i] = free[i].max(w.open);
        }
        // What is in the hand is just where the hand is.
        if carried && i >= begin && time(i) <= end + 1e-6 { at[i] = grip::thing_at(&hand, &got.held, &globals(&f.joints, p)[j]) }
    }
    super::acting::clear::over(f, c, [line_up, mid, j], thing, near);
    if carried && begin < n {
        // Let go of, it stays.
        let z = (begin..n).rev().find(|i| time(*i) <= end + 1e-6).unwrap_or(begin);
        let stays = at[z];
        at[z + 1..].iter_mut().for_each(|a| *a = stays);
        if let (Some(b), None) = (joint, thing) {
            for (i, p) in c.frames.iter_mut().enumerate().skip(begin) {
                let g = globals(&f.joints, p);
                p[b] = at[i].then(&rest[b]).from(&f.joints[b].parent.map_or(Trs::HERE, |q| g[q]));
            }
        }
        if let (true, Some(k)) = (thing.is_some() && z + 1 < n, thing) {
            let low = mesh.positions.iter().map(|p| stays.point(*p)).min_by(|a, b| a[2].total_cmp(&b[2])).unwrap_or([0.; 3]);
            let under = below(c, k, low);
            if low[2] - under > 0.02 * hand.k && !g.to.is_empty() | g.carry && !prop.by.iter().any(|b| b.1[1] as f64 > end) {
                c.notes.push(format!("{} lets go of {} {:.0} cm in the air at {end:.2} s: end a grip() where it stands, or have the other hand take it before", g.hand, g.what, (low[2] - under) * 100.));
            }
        }
    }
    if short.0 > 0.012 * hand.k { c.notes.push(format!("{} stops {:.1} cm short of {} at {:.2} s: stand nearer, or step there first", g.hand, short.0 * 100., g.what, short.1)) }
    if let Some(k) = thing { if carried && !c.stage.loose.contains(&(k + 1)) { c.stage.loose.push(k + 1) } }
    let digits = got.digits;
    let held = Trs { t: got.held.t, r: got.held.r, s: [1.; 3] };
    let hold = Arc::new(Hold { hand: hand.clone(), digits, on: Some(On { grip: got, joint: joint.filter(|_| thing.is_none()).unwrap_or(j), follows: true, name: g.what.clone() }), always: false });
    let till = end.min(whole);
    c.props[slot].at = at;
    c.props[slot].led.push(([j, mid, line_up], ways.iter().map(|w| w.by).collect()));
    c.props[slot].by.push((hold.clone(), [g.start as f32, till as f32]));
    c.events.push(super::acting::Event { name: format!("hold_{}", g.what.replace(' ', "_")), t: g.start as f32, long: Some((till - g.start) as f32), bone: Some(f.joints[j].name.clone()) });
    let r2 = |x: f64| (x * 100.).round() / 100.;
    let mut did = json!({"grip": g.what, "hand": g.hand, "how": kind, "from": r2(g.start - reach), "has_it": r2(g.start), "lets_go": if g.end.is_some_and(|e| e < whole) { json!(r2(end)) } else { json!(null) }, "skin_off_mm": skin(&hold)});
    if carried && thing.is_some() {
        // For the game: the thing's own zero, from the hand's bone.
        let at = Trs { t: [0.; 3], r: rest[j].r, s: [1.; 3] };
        let own = Trs::HERE.from(&at).then(&held);
        did["on_the_bone"] = json!({"at": own.t.map(|x| (x as f64 * 1e4).round() / 1e4), "quat": own.r.map(|x| (x as f64 * 1e4).round() / 1e4)});
    }
    c.did.push(did);
    keep(c, side, free);
    Ok(())
}

/// How high what is under a thing of the scene is.
fn below(c: &Clip, thing: usize, low: V3) -> f32 {
    (1..=c.stage.things.len()).filter(|o| *o != thing + 1).filter_map(|o| c.stage.under(o, add(low, [0., 0., 0.03]))).chain(c.stage.floor).filter(|z| *z < low[2] + 0.03).fold(f32::MIN, f32::max)
}

/// The height of what a thing stands on, when it does.
fn rests(c: &Clip, thing: usize, low: V3) -> Option<f32> { Some(below(c, thing, low)).filter(|z| low[2] - z < 0.03) }

/// How long a clip is that only takes things.
pub fn needs(acts: &[(crate::recipe::Act, crate::recipe::NoSpan)]) -> f64 {
    acts.iter().filter_map(|a| if let crate::recipe::Act::Grab(g) = &a.0 { Some(g) } else { None }).map(|g| {
        let last = g.to.iter().map(|k| k.0).fold(g.start, f64::max);
        g.end.map_or(last + 0.8, |e| e.max(last) + g.leave.unwrap_or(0.5) + 0.4)
    }).fold(0.5, f64::max).min(600.)
}

/// How far each finger's skin is from what it holds, in millimetres; below zero in it.
fn skin(h: &Hold) -> serde_json::Value {
    let Some(on) = &h.on else { return json!(null) };
    json!(on.grip.off.iter().zip(hand::DIGITS).filter_map(|(o, d)| o.map(|o| (d.to_string(), json!((if o[1] > 0. { -o[1] } else { o[0] } as f64 * 1e4).round() / 10.)))).collect::<serde_json::Map<_, _>>())
}

fn keep(c: &mut Clip, side: usize, free: Vec<f32>) {
    c.free.retain(|x| x.0 != side);
    c.free.push((side, free));
}

/// Whether a hand is busy with a thing of the scene (from 1) at a time: going there, on it, or leaving.
pub fn busy(c: &Clip, bones: &[usize], of: usize, t: f32) -> bool {
    c.props.iter().filter(|p| p.thing.is_some_and(|k| k + 1 == of)).flat_map(|p| &p.led).any(|(line, by)| bones.contains(&line[0]) && by.get((t * c.fps).round() as usize).is_some_and(|b| *b > 0.))
}

/// Where each thing of the scene is at a time, for those that are carried.
pub fn moved(c: &Clip, time: f32) -> Vec<(usize, Trs)> {
    c.props.iter().filter_map(|p| {
        let k = p.thing?;
        let x = (time * c.fps).clamp(0., p.at.len().saturating_sub(1) as f32);
        let (i, j) = (x.floor() as usize, (x.floor() as usize + 1).min(p.at.len() - 1));
        Some((k, p.at[i].mix(&p.at[j], x - i as f32)))
    }).collect()
}
