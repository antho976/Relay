//! Flying on feathered wings, and on any wings at all: a wing that opens and shuts in its own plane
//! as a fan does and then rolls down onto the flank, beaten with its hand late behind its arm; the
//! body carried level under it; and the way up off the feet and down onto them again.

use crate::rig::act::{bend, turned_to};
use crate::rig::acting::Event;
use crate::rig::math::{axis, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use crate::rig::moved::plain;
use crate::rig::roam::{Borne, Roam, Roamed};
use crate::rig::{globals, Clip, Figure};
use relay_mesh::math::{add, len, lerp, sub};
use std::f32::consts::TAU;

use super::flesh::ease;

fn rx(a: f32) -> Q { axis([1., 0., 0.], a.to_radians()) }
fn ry(a: f32) -> Q { axis([0., 1., 0.], a.to_radians()) }
fn rz(a: f32) -> Q { axis([0., 0., 1.], a.to_radians()) }

/// One bone of a wing: how far it goes round in the wing's plane as that shuts, how far out of it, and how
/// far behind the arm's beat it is and how much of its own it bends by.
struct Bone { j: usize, side: f32, shuts: f32, leans: f32, late: f32, bends: f32, first: bool }

/// The wings of a figure, and what flies along with them.
pub struct Wings {
    bones: Vec<Bone>,
    rest: Vec<Trs>,
    /// The bone they hang on.
    trunk: usize,
    /// Its flight feathers have bones of their own.
    fans: bool,
}

/// How each of a bird's wing bones goes as the wing shuts: round in its plane, and out of it.
fn shuts(name: &str) -> Option<[f32; 4]> {
    Some(match name {
        "wing_01" => [66., 14., 0., 0.],
        "wing_02" => [-36., 3., 0.45, 9.],
        "wing_03" => [79., -5., 0.85, 9.],
        "primary_01" => [86., -5., 1.25, 14.],
        "primary_02" => [65., -4.7, 1.2, 9.],
        "primary_03" => [49., -4.4, 1.1, 6.],
        "primary_04" => [34., -4., 1.0, 3.],
        "secondary_01" => [19., -3.8, 0.8, 3.],
        "secondary_02" => [10., -3.8, 0.7, 3.],
        "secondary_03" => [0., -3.8, 0.6, 2.],
        "tertial_01" | "tertial_02" | "tertial_03" => [-6., -3.8, 0.4, 2.],
        _ => return None,
    })
}

impl Wings {
    pub fn of(f: &Figure) -> Option<Wings> {
        let rest = globals(&f.joints, &f.rest());
        let fans = f.joints.iter().any(|j| plain(&j.name) == "primary_01_l");
        let mut bones = Vec::new();
        let mut trunk = None;
        for (j, b) in f.joints.iter().enumerate() {
            let n = plain(&b.name);
            let (Some(stem), side) = (n.strip_suffix("_l").or(n.strip_suffix("_r")), if n.ends_with("_r") { -1. } else { 1. }) else { continue };
            let [shuts, leans, late, bends] = if fans { let Some(s) = shuts(stem) else { continue }; s } else {
                let Some(k) = stem.strip_prefix("wing_") else { continue };
                // Of another's wing only that each bone comes a little after the one before it.
                let k = k.trim_start_matches('0').parse::<f32>().unwrap_or(3.) - 1.;
                [0., 0., 0.5 * k, 12.]
            };
            let first = b.parent.is_none_or(|p| !plain(&f.joints[p].name).starts_with("wing_"));
            if first { trunk = trunk.or(b.parent) }
            bones.push(Bone { j, side, shuts, leans, late, bends, first });
        }
        let named = |n: &str| f.joints.iter().any(|j| plain(&j.name) == n);
        (named("wing_01_l") && named("wing_02_l")).then_some(Wings { bones, rest, trunk: trunk?, fans })
    }

    pub fn feathered(&self) -> bool { self.fans }

    /// Puts the wings on a pose. `level`: how the air they beat in is turned; `up`: the arm over level, in degrees;
    /// `beat`: where in its round it is; `much`: how far it beats; `twist`: its leading edge up; `flex`: drawn in,
    /// in its plane; `shut`: all the way, onto the flank.
    fn lay(&self, f: &Figure, p: &mut [Trs], w: &Wing) {
        let trunk = globals(&f.joints, p)[self.trunk].r;
        let own = qmul(trunk, inv(self.rest[self.trunk].r));
        let shut = w.shut.clamp(0., 1.);
        let flex = w.flex + (1. - w.flex) * ease(shut / 0.62);
        // It rolls down once it is nearly in.
        let roll = ease((shut - 0.30) / 0.70);
        let frame = slerp(w.level, own, ease(shut / 0.5));
        let mut lie: Vec<Q> = vec![STILL; f.joints.len()];
        for b in &self.bones {
            let s = b.side;
            // Those nearest the body lie over its back, where the rest stand against its flank.
            let lies = match plain(&f.joints[b.j].name).trim_end_matches(['l', 'r']) { "secondary_03_" => -10., "tertial_01_" => -20., "tertial_02_" => -30., "tertial_03_" => -38., _ => 0. };
            let fold = qmul(ry(s * lies * roll), qmul(rx(b.leans * roll), rz(s * b.shuts * flex)));
            // The whole wing down onto the flank, along the body.
            let onto = qmul(rx(-18. * roll), qmul(rz(s * 4. * roll), ry(s * 91. * roll)));
            let at = |late: f32| w.much * (w.beat - late).cos();
            let open = 1. - roll;
            let lift = ry(-s * open * (w.up + 38. * at(0.)));
            let lift = qmul(lift, rx(-w.twist * open));
            // Further out it bends the way the air pushes it: up as it goes down, and hangs as it comes up.
            let bent = ry(-s * open * (b.bends * w.much * (w.beat - b.late).sin() * 1.0 + if b.first { 0. } else { w.tips * b.bends * 0.5 }));
            let q = qmul(qmul(frame, qmul(onto, lift)), fold);
            // What the bone before it is bent by, it is too.
            let up = f.joints[b.j].parent.filter(|_| !b.first).map_or(STILL, |p| lie[p]);
            let bend = qmul(up, bent);
            lie[b.j] = bend;
            // Bent about the wing's own length, whichever way that lies.
            let q = qmul(q, qmul(inv(fold), qmul(bend, fold)));
            turned_to(f, p, b.j, norm(qmul(q, self.rest[b.j].r)), 1.);
        }
    }

    /// The wings as a body on its feet has them: 0 shut, 1 as they were made.
    pub fn stand(&self, f: &Figure, p: &mut [Trs], open: f32) {
        let trunk = globals(&f.joints, p)[self.trunk].r;
        let level = qmul(trunk, inv(self.rest[self.trunk].r));
        self.lay(f, p, &Wing { level, up: 26. * open, beat: 0., much: 0., twist: 0., flex: 0.25 * (1. - open), shut: (1. - open * 1.4).clamp(0., 1.), tips: 0. });
        // The tail's feathers slide over each other.
        for (n, s) in [("tail_fan_l", 1f32), ("tail_fan_r", -1.)] { if let Some(j) = f.joints.iter().position(|j| plain(&j.name) == n) { crate::rig::act::give(&self.rest, p, j, qmul(rx(-23.), qmul(rz(s * 11. * (1. - open)), rx(23.)))) } }
    }
}

struct Wing { level: Q, up: f32, beat: f32, much: f32, twist: f32, flex: f32, shut: f32, tips: f32 }

/// How a bird holds its neck, tail and wings as it goes on its feet: at `beat` of its stride the head is kept where
/// it is while the body goes on under it, and then thrown ahead, once for each step.
pub fn strides(f: &Figure, w: &Wings, p: &mut [Trs], beat: f32, run: bool) {
    let rest = &w.rest;
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let give = |p: &mut [Trs], j: usize, q: Q| crate::rig::act::give(rest, p, j, q);
    // Twice a round: slowly back, quickly ahead.
    let u = (2. * beat / TAU).rem_euclid(1.);
    let far = if u < 0.68 { 1. - 2. * ease(u / 0.68) } else { -1. + 2. * ease((u - 0.68) / 0.32) };
    let a = far * if run { 4. } else { 9. };
    if let Some(j) = find("neck_01") { give(p, j, rx(a + if run { 12. } else { 2. })) }
    if let Some(j) = find("neck_02") { give(p, j, rx(a * 0.5)) }
    if let Some(j) = find("head") { give(p, j, rx(-a * 1.5 - if run { 12. } else { 2. })) }
    if let Some(j) = find("tail_01") { give(p, j, qmul(rz(3.5 * (beat - 0.6).sin()), rx(4. + 2.5 * (2. * beat - 0.8).cos()))) }
    w.stand(f, p, 0.);
}

/// A walk as a bird goes it: a little lower than it stands, so that its short thighs have room to swing, and its feet
/// well off the ground at every step, the first and the last too.
pub fn walks<'a>(f: &Figure, w: &'a crate::recipe::Walk) -> std::borrow::Cow<'a, crate::recipe::Walk> {
    let leg = Wings::of(f).filter(|b| b.fans).and_then(|b| {
        let at = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n).map(|j| b.rest[j].t);
        let (hip, hock, foot, toes) = (at("thigh_l")?, at("calf_l")?, at("foot_l")?, at("ball_l")?);
        Some((f64::from(hip[2]), f64::from(len(sub(foot, toes)) / len(sub(hock, foot)))))
    });
    let Some((high, foot)) = leg else { return std::borrow::Cow::Borrowed(w) };
    // A foot that is short beside its shin has less to fold.
    let low = 0.028 + 0.027 * ((foot - 0.55) / 0.04).clamp(0., 1.);
    std::borrow::Cow::Owned(crate::recipe::Walk { crouch: if w.crouch == 0. { low * high } else { w.crouch }, lift: w.lift.or(Some(0.10 * high)), ..w.clone() })
}

pub const FLIES: [&str; 5] = ["hover", "flap", "glide", "take_off", "land"];

/// Whether a figure flies as this has it: it has wings, and is neither a person nor a beast that has its own way.
pub fn is(f: &Figure) -> bool {
    let named = |n: &str| f.joints.iter().any(|j| plain(&j.name) == n);
    Wings::of(f).is_some_and(|w| w.fans || !crate::rig::acting::beast::is(f) && !named("thigh_l"))
}

/// A body in the air: how high, how pitched and banked, and its wings.
struct Air { up: f32, ahead: f32, pitch: f32, bank: f32, wing: Wing, tuck: f32, reach: f32, spread: f32, tail: f32, crouch: f32, look: f32 }

pub fn fly(f: &Figure, c: &mut Clip, r: &Roam, fresh: bool) -> Result<(), String> {
    let w = Wings::of(f).ok_or("fly() beats wings: this body has no bones named wing_01_l, wing_02_l and on")?;
    let what = match r.part.as_str() { "forward" => "flap", x => x };
    if !FLIES.contains(&what) { return Err(format!("fly({what:?}) is for a person's body; one with wings has {}", FLIES.join(", "))) }
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let legs: Vec<[usize; 3]> = ["foot_l", "foot_r"].iter().filter_map(|n| { let j = find(n)?; let mid = f.joints[j].parent?; let up = f.joints[mid].parent?; f.joints[up].parent?; (w.fans || plain(&f.joints[up].name).starts_with("thigh")).then_some([up, mid, j]) }).collect();
    let once = matches!(what, "take_off" | "land");
    if once && legs.len() < 2 { return Err(format!("fly({what:?}) is from or onto two feet, thigh_l, calf_l, foot_l and _r: this body has none; \"hover\", \"flap\" and \"glide\" need only wings")) }
    if once == c.looped { return Err(if once { format!("fly({what:?}) is done once: clip(…) without loop=True") } else { format!("fly({what:?}) goes round and round: clip(…, loop=True); \"take_off\" and \"land\" are done once") }) }
    // How long a wing is says how quick it beats and how fast it goes.
    let long = f.joints.iter().enumerate().filter(|(_, j)| { let n = plain(&j.name); n.ends_with("_l") && (n.starts_with("wing_") || n.starts_with("primary")) }).map(|(j, _)| len(sub(w.rest[j].t, w.rest[w.trunk].t))).fold(1e-3f32, f32::max) * if w.fans { 1.9 } else { 1.25 };
    let slow = (long / 0.45).clamp(0.05, 40.).sqrt();
    let body = find("pelvis").unwrap_or(w.trunk);
    let size = w.rest[body].t[2].max(0.4 * long);
    let beat = 0.30 * slow;
    let usual = match what { "hover" => 2. * beat * 0.9, "flap" => 2. * beat, "glide" => 3.2 * slow.max(0.6), "take_off" => 0.35 * slow + 3. * beat, _ => 4. * beat + 0.7 * slow };
    let end = r.seconds.map_or(usual, |s| s as f32);
    if !(0.3 * beat..=30.).contains(&end) { return Err(format!("fly({what:?}) takes {:.2} to 30 seconds of this body, not {end:.2}", 0.3 * beat)) }
    let speed = match what { "flap" => r.speed.map_or(9. * slow, |s| s as f32), "glide" => r.speed.map_or(8. * slow, |s| s as f32), _ => 0. };
    let bank = -(r.bank.unwrap_or(0.) as f32);
    let high = r.high.map_or(2.2 * size, |h| h as f32);
    if once && !(0.3 * size..=40. * size).contains(&high) { return Err(format!("fly({what:?}): `high` is {:.2} to {:.0} metres for this body, not {high}", 0.3 * size, 40. * size)) }
    let beats = (end / (if what == "hover" { 0.9 } else { 1. } * beat)).round().max(1.);
    let n = ((end * c.fps).round() as usize).max(4) + 1;
    let mid = |lift: f32| if w.fans { lift } else { 0. };
    // As it stands its back slopes: in the air that is brought level.
    let slope = if w.fans { 25. } else { 0. };
    let root = if fresh { Trs::HERE } else { c.frames.last().map_or(Trs::HERE, |p| { let r = p[0].from(&f.joints[0].rest); Trs { t: r.t, r: r.r, s: [1.; 3] } }) };
    let stroke = |ph: f32, much: f32, up: f32| -> Wing {
        // Down in the longer part of the round; drawn in and tipped up as it comes back.
        let ph = ph + 0.30 * ph.sin();
let rising = 0.5 - 0.5 * ph.sin();
        Wing { level: STILL, up, beat: ph, much, twist: -9. * much * ph.sin(), flex: mid(0.03 + 0.24 * much * rising), shut: 0., tips: 0.4 }
    };
    // Where it comes down, or leaves, in seconds.
    let ground = match what { "take_off" => 0.30 * slow.min(end), "land" => end - 0.62 * slow.min(0.8 * end), _ => 0. };
    let mut frames = Vec::with_capacity(n);
    for i in 0..n {
        let t = i as f32 / (n - 1) as f32 * end;
        let u = t / end;
        let air = match what {
            "glide" => Air { up: 0.02 * size * (u * TAU).sin(), ahead: 0., pitch: slope + 1.2 * (u * TAU + 1.).sin(), bank: bank + 2.2 * (u * TAU + 0.4).sin(), wing: Wing { level: STILL, up: 5. + 1.2 * (2. * u * TAU).sin(), beat: 0., much: 0., twist: 1.5 * (u * TAU + 2.).sin(), flex: mid(0.07 + 0.02 * (u * TAU + 0.7).sin()), shut: 0., tips: 1. }, tuck: 1., reach: 0., spread: 0.35 + 0.1 * (u * TAU).sin(), tail: 2. * (u * TAU + 2.).sin(), crouch: 0., look: 2. * (u * TAU).sin() },
            "flap" => { let ph = u * beats * TAU; Air { up: -0.045 * size * (ph - 0.35).cos(), ahead: 0., pitch: slope + 2.5 * (ph - 0.9).cos(), bank, wing: stroke(ph, 1., 9.), tuck: 1., reach: 0., spread: 0.12, tail: 4. * (ph - 1.4).cos(), crouch: 0., look: -2.5 * (ph - 0.9).cos() } }
            "hover" => { let ph = u * beats * TAU; Air { up: -0.04 * size * (ph - 0.35).cos(), ahead: 0.02 * size * ph.sin(), pitch: slope - 48., bank, wing: Wing { level: rx(-26.), ..stroke(ph, 1.1, 12.) }, tuck: 0.45, reach: 0.1, spread: 1., tail: -10. + 6. * (ph - 1.2).cos(), crouch: 0., look: 2.5 * (ph - 0.6).cos() } }
            "take_off" => {
                // Down on its legs as the wings open, up off them with the first beat.
                let g = ((t - ground) / (end - ground)).max(0.);
                let ph = if t < ground { 0. } else { (t - ground) / (end - ground) * ((end - ground) / beat).round().max(1.) * TAU };
                let opens = ease((t / ground - 0.10) / 0.70);
                let off = ease(g * 1.1);
                let mut wing = stroke(ph, 1.15 * opens, 6. + 12. * (1. - off));
                wing.shut = 1. - opens;
                wing.level = rx(-24. * (1. - off));
                Air { up: high * g.powf(1.25) - 0.03 * size * (ph - 0.35).cos() * off, ahead: -0.9 * high * g * g, pitch: -16. * ease((t / ground - 0.45) / 0.55) * (1. - ease(g / 0.55)) + slope * ease((g - 0.25) / 0.75), bank: 0., wing, tuck: ease((g - 0.10) / 0.45), reach: 0., spread: 0.5 * opens * (1. - 0.7 * off), tail: -8. * opens * (1. - off), crouch: 0.22 * ease(t / ground / 0.62) * (1. - ease((t / ground - 0.66) / 0.34)), look: 0. }
            }
            _ => {
                let g = (t / ground).min(1.);
                let left = (t - ground).max(0.) / (end - ground);
                let ph = g * (ground / beat).round().max(1.) * TAU;
                // It glides in, throws itself back on spread wings and tail, and lets itself down on its legs.
                let brake = ease((g - 0.12) / 0.45) * (1. - ease(left / 0.45));
                let shut = ease((left - 0.22) / 0.62);
                let mut wing = stroke(ph, (0.35 + 0.75 * ease((g - 0.2) / 0.4)) * (1. - ease(left / 0.25)), 10. + 16. * ease(left / 0.2));
                wing.level = rx(-30. * brake);
                wing.shut = shut;
                let fall = 1. - g;
                Air { up: high * (0.35 * fall + 0.65 * fall * fall), ahead: 1.5 * high * fall, pitch: slope * (1. - ease(g / 0.4)) - 24. * brake, bank: 0., wing, tuck: 1. - ease((g - 0.25) / 0.40), reach: ease((g - 0.30) / 0.40) * (1. - ease((g - 0.90) / 0.10)), spread: ease((g - 0.1) / 0.4) * (1. - ease((left - 0.2) / 0.5)), tail: -14. * brake, crouch: 0.26 * ease(left / 0.22) * (1. - ease((left - 0.25) / 0.55)), look: 0. }
            }
        };
        let mut p = pose(f, &w, body, &legs, &air, size, match what { "take_off" => t <= ground, "land" => t >= ground, _ => false });
        let go = root.then(&Trs { t: if r.travel { [0., -speed * t, 0.] } else { [0.; 3] }, ..Trs::HERE });
        p[0] = go.then(&p[0]);
        frames.push(p);
    }
    if c.looped && !r.travel { let first = frames[0].clone(); let last = frames.len() - 1; frames[last] = first }
    let base = if fresh { 0 } else { c.frames.len() - 1 };
    let begin = base as f32 / c.fps;
    c.frames.truncate(base);
    c.frames.append(&mut frames);
    let free = match what { "take_off" => [ground, end], "land" => [0., ground], _ => [0., end] };
    c.roam = Roamed { goes: if r.travel { [0.; 3] } else { [0., -speed * end, 0.] }, borne: c.roam.borne.iter().cloned().chain([(free.map(|t| t + begin), Borne::Air)]).collect(), ..std::mem::take(&mut c.roam) };
    let mut say = |name: &str, t: f32| c.events.push(Event { name: name.into(), t: begin + t, long: None, bone: None });
    if what == "take_off" { say("takeoff", ground) }
    if what == "land" { say("footstep", ground) }
    if !once && what != "glide" { for i in 0..beats as usize { say("flap", (i as f32 + 0.25) / beats * end) } }
    if !c.morphs.is_empty() { let last = c.morphs.last().cloned().unwrap_or_default(); c.morphs.resize(base + n, last) }
    Ok(())
}

fn pose(f: &Figure, w: &Wings, body: usize, legs: &[[usize; 3]], a: &Air, size: f32, stands: bool) -> Vec<Trs> {
    let mut p = f.rest();
    let rest = &w.rest;
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let level = qmul(rz(0.), qmul(ry(a.bank), rx(0.)));
    let above = f.joints[body].parent.map_or(Trs::HERE, |k| rest[k]);
    let to = Trs { t: add(rest[body].t, [0., a.ahead, a.up - a.crouch * size * 0.9]), r: norm(qmul(level, qmul(rx(a.pitch), rest[body].r))), s: [1.; 3] };
    p[body] = to.from(&above);
    // The neck stretched ahead, the head kept level whatever the body does.
    let neck = [find("neck_01"), find("neck_02")];
    let out = 0.55 * a.tuck.max(0.4 * a.pitch.max(0.) / 25.);
    for (j, share) in neck.iter().zip([26., 24.]) { if let Some(j) = j { crate::rig::act::give(rest, &mut p, *j, rx(share * out - a.pitch * 0.30 - 0.8 * a.look)) } }
    if let Some(h) = find("head") { turned_to(f, &mut p, h, norm(qmul(slerp(STILL, level, 0.35), qmul(rx(a.look + 6. * a.tuck), rest[h].r))), 1.) }
    if let Some(j) = find("tail_01") { crate::rig::act::give(rest, &mut p, j, rx(a.tail + 4. * a.tuck)) }
    for (n, s) in [("tail_fan_l", 1f32), ("tail_fan_r", -1.)] { if let Some(j) = find(n) { crate::rig::act::give(rest, &mut p, j, qmul(rx(-23.), qmul(rz(-s * 25. * a.spread), rx(23.)))) } }
    let wing = Wing { level: norm(qmul(level, a.wing.level)), ..a.wing };
    w.lay(f, &mut p, &wing);
    if legs.is_empty() { return p }
    let g = globals(&f.joints, &p);
    for l in legs {
        let [up, mid, foot] = *l;
        let toes = (0..f.joints.len()).find(|j| f.joints[*j].parent == Some(foot));
        let hip = g[up].t;
        let long = len(sub(rest[mid].t, rest[up].t)) + len(sub(rest[foot].t, rest[mid].t));
        let stood = rest[foot].t;
        if stands {
            bend(f, &mut p, *l, stood, None, 1., 0.);
            turned_to(f, &mut p, foot, rest[foot].r, 1.);
            if let Some(t) = toes { turned_to(f, &mut p, t, rest[t].r, 1.) }
            continue;
        }
        let side = (stood[0] - rest[up].t[0]).signum();
        let own = qmul(g[body].r, inv(rest[body].r));
        // Hanging; drawn up under the tail; thrown ahead to meet the ground.
        let hang = add(hip, [0.02 * side * long, 0.12 * long, -0.93 * long]);
        let back = add(hip, turn(own, [0.05 * side * long, 0.72 * long, -0.24 * long]));
        let ahead = add(hip, [0.06 * side * long, -0.30 * long, -0.84 * long]);
        let at = lerp(lerp(hang, back, a.tuck), ahead, a.reach);
        // As it leaves the ground, or comes to it, from where it stood.
        let near = (1. - a.up / (0.35 * size)).clamp(0., 1.);
        let at = lerp(at, add(stood, [0., a.ahead, a.up]), ease(near) * (1. - 0.8 * a.tuck));
        bend(f, &mut p, *l, at, None, 1., 0.);
        let shin = |x: f32| norm(qmul(rx(x), rest[foot].r));
        // The foot trails, or comes up with its toes spread.
        let tip = 0. + a.tuck * (86. + a.pitch * 0.4) * (1. - a.reach) - a.reach * 44.;
        turned_to(f, &mut p, foot, shin(tip * (1. - ease(near) * (1. - a.tuck))), 1.);
        if let Some(t) = toes { crate::rig::act::give(rest, &mut p, t, rx(46. * a.tuck * (1. - a.reach) + 10. * a.reach)) }
    }
    p
}

/// The middle of a wing's beat for a look at it in tests: how far it is from shut, by its longest feather's bone.
pub fn wide(f: &Figure, pose: &[Trs]) -> f32 {
    let g = globals(&f.joints, pose);
    let at = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n).map(|j| g[j]);
    let (Some(a), Some(b)) = (at("wing_01_l"), at("primary_01_l").or(at("wing_02_l"))) else { return 0. };
    len(sub(a.t, b.t))
}
