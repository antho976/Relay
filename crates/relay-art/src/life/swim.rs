//! Swimming as a fish does: a wave that runs down its back and grows to its tail, which goes across
//! the way it came while its head hardly turns; the fins at its breast steer, brake and scull.

use crate::rig::act::give;
use crate::rig::acting::Event;
use crate::rig::math::{axis, norm, qmul, Trs, Q, STILL};
use crate::rig::moved::plain;
use crate::rig::roam::{Borne, Roam, Roamed};
use crate::rig::{globals, Clip, Figure};
use relay_mesh::math::{add, len, sub};
use std::f32::consts::TAU;

/// The strokes there are for a body with no arms.
pub const SWIMS: [&str; 3] = ["cruise", "dart", "hover"];

/// Whether a figure swims so: a chain of bones to a tail and fins, and neither legs nor arms.
pub fn is(f: &Figure) -> bool {
    let named = |n: &str| f.joints.iter().any(|j| plain(&j.name).starts_with(n));
    named("fin") && named("tail_01") && !named("thigh") && !named("upperarm")
}

fn deg(a: f32, k: usize) -> Q {
    let mut v = [0.; 3];
    v[k] = 1.;
    axis(v, a.to_radians())
}

pub fn swim(f: &Figure, c: &mut Clip, r: &Roam, fresh: bool) -> Result<(), String> {
    let what = r.part.as_str();
    if !is(f) { return Err(format!("swim({what:?}) is a fish's, with fins and a tail; a person has \"tread\", \"crawl\", \"breast\", \"under\" and \"dive\"")) }
    if !SWIMS.contains(&what) { return Err(format!("swim({what:?}) is for a person's body; a fish's has {}", SWIMS.join(", "))) }
    if !c.looped { return Err(format!("swim({what:?}) goes round and round: clip(…, loop=True), and travel=True for the root to go with it")) }
    let rest = globals(&f.joints, &f.rest());
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let all = |n: &str| (1..=30).filter_map(|i| find(&format!("{n}_{i:02}"))).collect::<Vec<_>>();
    let (spine, tail) = (all("spine"), all("tail"));
    let body = f.joints[*spine.first().or(tail.first()).ok_or("swim() needs a chain of bones to a tail")?].parent.unwrap_or(0);
    let chain: Vec<usize> = spine.iter().chain(&tail).copied().collect();
    let end = chain[chain.len() - 1];
    let long = len(sub(rest[end].t, find("head").map_or(rest[body].t, |h| rest[h].t))).max(1e-3) * 1.45;
    // A small one beats quicker; two thirds of its length goes by in a beat.
    let slow = (long / 0.5).clamp(0.02, 60.).powf(0.55);
    let (usual, gone, wide) = match what { "dart" => (0.16 * slow, 0.78, 1.45), "hover" => (1.5 * slow, 0., 0.22), _ => (0.52 * slow, 0.62, 1.) };
    let usual_speed = gone * long / usual;
    let speed = if what == "hover" { 0. } else { r.speed.map_or(usual_speed, |s| s as f32) };
    if what != "hover" && !(0.25 * usual_speed..=4. * usual_speed).contains(&speed) { return Err(format!("swim({what:?}) `speed` is {:.2} to {:.2} m/s for this body, not {speed:.2}", 0.25 * usual_speed, 4. * usual_speed)) }
    // Faster is quicker beats, and a little further ones.
    let quick = if what == "hover" { 1. } else { (speed / usual_speed).powf(0.85) };
    let one = usual / quick;
    let whole = r.seconds.map_or_else(|| if c.frames.len() > 2 && fresh { c.length() } else { one * if what == "dart" { 2. } else { 1. } }, |s| s as f32);
    let beats = (whole / one).round().max(1.);
    let n = ((whole * c.fps).round() as usize).max(6) + 1;
    let root = if fresh { Trs::HERE } else { c.frames.last().map_or(Trs::HERE, |p| { let r = p[0].from(&f.joints[0].rest); Trs { t: r.t, r: r.r, s: [1.; 3] } }) };
    let fins: Vec<(usize, String, f32)> = f.joints.iter().enumerate().filter(|(_, j)| plain(&j.name).starts_with("fin")).map(|(j, b)| (j, plain(&b.name), if b.name.ends_with("_r") { -1. } else { 1. })).collect();
    let mut frames = Vec::with_capacity(n);
    for i in 0..n {
        let u = i as f32 / (n - 1) as f32;
        let ph = u * beats * TAU;
        let mut p = f.rest();
        let on = |p: &mut [Trs], j: usize, q: Q| give(&rest, p, j, q);
        // The body is pushed aside as its tail goes over, and turns a little against it.
        let yaw = 2.6 * wide * (ph + 0.5).sin();
        p[body].t = add(f.joints[body].rest.t, [0.010 * long * wide * (ph + 0.2).cos(), 0.006 * long * wide * (2. * ph).cos(), if what == "hover" { 0.010 * long * (u * TAU).sin() } else { 0.004 * long * (u * TAU).sin() }]);
        p[body].r = norm(qmul(f.joints[body].rest.r, qmul(deg(yaw, 2), deg(1.6 * wide * (ph + 1.2).cos(), 1))));
        let m = chain.len() as f32;
        for (k, j) in chain.iter().enumerate() {
            let x = (k as f32 + 1.) / m;
            // The bend at a place of the back: small at the shoulder, most before the tail, later the further back.
            let bend = wide * (2.5 + 17. * x.powf(1.7)) * (ph - 0.4 - 3.7 * x).sin();
            on(&mut p, *j, deg(bend, 2));
        }
        if let Some(h) = find("head") { on(&mut p, h, deg(-0.75 * yaw, 2)) }
        // Water goes in at the mouth and out under the gills.
        let breath = (u * TAU * if what == "hover" { 1. } else { (beats / 2.).round().max(1.) }).sin();
        if let Some(j) = find("jaw") { on(&mut p, j, deg(4. + 4. * breath, 0)) }
        // The lids are hinged ahead: their hind edges go out from the body.
        for (n, s) in [("gill_l", -1f32), ("gill_r", 1.)] { if let Some(j) = find(n) { on(&mut p, j, deg(s * (3.5 - 3.5 * breath), 2)) } }
        for (j, name, s) in &fins {
            let late = if name.contains("_02") { 0.8 } else { 0. };
            let q = if name.starts_with("fin_breast") {
                // Laid back at speed; at rest they scull, one after the other.
                if what == "hover" { let a = 2. * u * TAU + if *s > 0. { 0. } else { 0.9 } - late; qmul(deg(s * (14. + 20. * a.sin()), 2), deg(s * 16. * (a - 1.1).sin(), 1)) }
                else { let a = ph - late; qmul(deg(s * -if what == "dart" { 34. } else { 15. + 7. * a.sin() }, 2), deg(s * 8. * (a - 0.9).cos(), 1)) }
            } else if name.starts_with("fin_belly") { deg(s * 7. * (if what == "hover" { 2. * u * TAU } else { ph } - 1.4 - late).sin(), 1) }
            // Those on its back and under it hang behind the wave of the body.
            else { deg(5. * wide.max(0.6) * (if what == "hover" { 2. * u * TAU } else { ph } - 3.2 - late).sin(), 1) };
            on(&mut p, *j, q);
        }
        p[0] = root.then(&Trs { t: if r.travel { [0., -speed * u * whole, 0.] } else { [0.; 3] }, r: STILL, s: [1.; 3] }).then(&p[0]);
        frames.push(p);
    }
    if !r.travel { let first = frames[0].clone(); let last = frames.len() - 1; frames[last] = first }
    let base = if fresh { 0 } else { c.frames.len() - 1 };
    let begin = base as f32 / c.fps;
    c.frames.truncate(base);
    c.frames.append(&mut frames);
    c.roam = Roamed { goes: if r.travel { [0.; 3] } else { [0., -speed * whole, 0.] }, borne: c.roam.borne.iter().cloned().chain([([begin, begin + whole], Borne::Water)]).collect(), ..std::mem::take(&mut c.roam) };
    if what != "hover" { for i in 0..beats as usize { c.events.push(Event { name: "stroke".into(), t: begin + (i as f32 + 0.25) / beats * whole, long: None, bone: Some(f.joints[end].name.clone()) }) } }
    if !c.morphs.is_empty() { let last = c.morphs.last().cloned().unwrap_or_default(); c.morphs.resize(base + n, last) }
    Ok(())
}
