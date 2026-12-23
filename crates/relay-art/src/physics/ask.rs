//! What a thing weighs and whether it stands: `art_query {"physics": asset}`.

use super::m::*;
use super::thing::{Made, Thing};
use super::world::World;
use crate::engine::Built;
use serde_json::{json, Value};

fn r(x: f64, by: f64) -> f64 { let y = (x * by).round() / by; if y == 0. { 0. } else { y } }

/// Round some points on the floor, corner by corner to the left.
pub fn round(p: &[[f64; 2]]) -> Vec<[f64; 2]> {
    let mut s = p.to_vec();
    s.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
    s.dedup_by(|a, b| (a[0] - b[0]).hypot(a[1] - b[1]) < 1e-6);
    if s.len() < 3 { return s }
    let turn = |o: [f64; 2], a: [f64; 2], b: [f64; 2]| (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
    let mut out: Vec<[f64; 2]> = Vec::new();
    for pass in 0..2 {
        let from = out.len();
        let mut take = |q: [f64; 2]| { while out.len() >= from + 2 && turn(out[out.len() - 2], out[out.len() - 1], q) <= 1e-12 { out.pop(); } out.push(q) };
        if pass == 0 { s.iter().for_each(|q| take(*q)) } else { s.iter().rev().for_each(|q| take(*q)) }
        out.pop();
    }
    out
}

/// One asset as it stands on a floor at its lowest point.
pub fn thing(b: &Built, made: &Made) -> Value {
    let t = Thing::of(b, made);
    let c = t.heft.at;
    let (lo, hi) = (t.lo, t.hi);
    let high = c[2] - lo[2];
    // What touches the floor: all within 2 mm of the lowest.
    let feet: Vec<[f64; 2]> = t.shapes.iter().flat_map(|s| s.p.iter().filter(|p| p[2] - s.r < lo[2] + 0.002).map(|p| [p[0], p[1]])).collect();
    let hull = round(&feet);
    // The edge it goes over most readily.
    let mut least: Option<(f64, [f64; 2])> = None;
    if hull.len() > 2 {
        for i in 0..hull.len() {
            let (a, b) = (hull[i], hull[(i + 1) % hull.len()]);
            let l = (b[0] - a[0]).hypot(b[1] - a[1]);
            let out = [(b[1] - a[1]) / l, -(b[0] - a[0]) / l];
            let d = (a[0] - c[0]) * out[0] + (a[1] - c[1]) * out[1];
            if least.is_none_or(|(x, _)| d < x) { least = Some((d, out)) }
        }
    }
    let mut w = World::default();
    let i = w.add(t.body("it", Pose::new([0., 0., -lo[2] + super::world::SKIN], STILL)));
    let was = w.bodies[i].at;
    let quiet = w.settle(6.);
    let lean = len(log(qmul(w.bodies[i].at.q, qinv(was.q)))).to_degrees();
    let went = { let d = sub(w.bodies[i].at.x, was.x); d[0].hypot(d[1]) };
    let stands = quiet && lean < 5. && went < 0.02;
    let mut v = json!({
        "mass_kg": if t.heft.mass < 1. { r(t.heft.mass, 1e4) } else { r(t.heft.mass, 100.) },
        "made_of": t.stuff.name,
        "centre": c.map(|x| r(x, 1e3)),
        "stands": stands,
        "shapes": t.shapes.len(),
    });
    let weight = t.heft.mass * 9.81;
    match least {
        Some((d, out)) if stands => {
            let grip = (0.6 * t.stuff.friction).sqrt();
            v["tips_at_deg"] = json!(r(d.max(0.).atan2(high).to_degrees(), 10.));
            v["tips_toward"] = json!(out.map(|x| r(x, 100.)));
            // Pushed level at its top, towards that side.
            let over = weight * d.max(0.) / (hi[2] - lo[2]).max(1e-6);
            v["push_over_n"] = json!(r(over, 10.));
            v["slides_at_n"] = json!(r(weight * grip, 10.));
            v["pushed_at_top"] = json!(if over < weight * grip { "tips" } else { "slides" });
        }
        _ => {}
    }
    if !stands {
        v["ends"] = json!({"turned": r(lean, 1.), "went_cm": r(went * 100., 10.), "rot": degrees(w.bodies[i].at.q).map(|x| r(x, 10.)), "after_s": if quiet { json!(r(w.time, 10.)) } else { json!("rolls on") }});
        v["fix"] = json!("a wider or lower foot, or place it as it falls: physics.drop()");
    }
    if !t.unknown.is_empty() { v["unknown"] = json!(t.unknown) }
    v
}
