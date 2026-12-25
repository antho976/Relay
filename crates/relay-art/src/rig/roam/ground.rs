//! Ground that is not a flat floor, for steps that are planned: a slope, or what `scene()` holds. A slope
//! is the flat ground turned, so every foot rolls on it as it does on a floor; on a scene each foot is given
//! a place it can stand on, laid to what is there, and goes over what lies between.

use super::super::math::{between, inv, turn, Q, STILL};
use super::super::stage::Stage;
use crate::recipe::Walk;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, len, mul, sub, unit, V3};
use std::sync::Arc;

/// What a clip's feet are on where that is no flat floor.
#[derive(Debug, Clone, Copy, PartialEq, serde::Serialize, serde::Deserialize)]
pub enum Under {
    /// How far it rises straight ahead and to its left, in degrees, through where it stands.
    Slope([f32; 2]),
    /// The things of the clip's own scene, and its floor.
    Scene,
}

/// The flat ground turned so that it rises by so many degrees ahead (-Y) and to its left (+X).
pub fn tilt([ahead, left]: [f32; 2]) -> Q {
    if ahead == 0. && left == 0. { return STILL }
    let (a, b) = (ahead.to_radians().tan(), left.to_radians().tan());
    // The shortest turn that takes up to the slope's own up.
    between([0., 0., 1.], unit([-b, a, 1.]))
}

/// How a walk is on a slope, for one that goes `way` from where it faces: how far that rises, in degrees.
pub fn grade(w: &Walk) -> f64 {
    let (a, b) = (w.slope[0].to_radians().tan(), w.slope[1].to_radians().tan());
    let way = w.way.to_radians();
    (a * way.cos() + b * way.sin()).atan().to_degrees()
}

/// Shorter steps up a slope, and shorter and quicker ones down it.
pub fn shorter(w: &Walk) -> f64 {
    if w.slope == [0.; 2] { return 1. }
    let g = grade(w);
    let across = (w.slope[0].hypot(w.slope[1]) - g.abs()).max(0.);
    ((if g > 0. { 1. - 0.006 * g } else { 1. + 0.010 * g }) * (1. - 0.004 * across)).max(0.55)
}

/// What a slope makes of a person's trunk and arms: leant further, arms so many times as wide, the hips turned further.
pub fn bent(w: &Walk) -> [f64; 3] {
    if w.slope == [0.; 2] { return [0., 1., 0.] }
    let g = grade(w);
    let (up, down) = (g.max(0.), (-g).max(0.));
    // It leans to where its weight is over its feet: into the hill, and hardly back on the way down. Backwards, up the hill is behind it.
    [if w.way.abs() > 100. { -0.3 * up + 0.5 * down } else { 0.8 * up - 0.28 * down }, (1. + 0.018 * up - 0.012 * down).clamp(0.6, 1.4), 0.10 * up]
}

/// What a slope changes in a walk's numbers `o`, where the recipe `w` gave none. `long`: how long its legs are; `trunk`: [`bent`] sees to its trunk.
pub fn suits(mut o: Walk, w: &Walk, long: f64, trunk: bool) -> Walk {
    if w.slope == [0.; 2] { return o }
    let g = grade(w);
    let run = w.stand.map_or(w.speed * w.speed / (9.81 * long) > 0.5, |s| s < 0.5);
    let (up, down) = (g.max(0.), (-g).max(0.));
    let across = (w.slope[0].hypot(w.slope[1]) - g.abs()).max(0.);
    // Backwards, up the hill is behind it.
    let back = w.way.abs() > 100.;
    let more = |to: &mut Option<f64>, told: Option<f64>, plain: f64, by: f64, plus: f64| if told.is_none() { *to = Some(to.unwrap_or(plain) * by + plus) };
    // It leans to where its weight is over its feet: into the hill, and hardly back on the way down.
    if !trunk {
        more(&mut o.lean, w.lean, if run { 9. } else { 2. }, 1., if back { -0.3 * up + 0.5 * down } else { 0.8 * up - 0.28 * down });
        more(&mut o.swing, w.swing, if run { 38. } else { 20. }, (1. + 0.018 * up - 0.012 * down).clamp(0.6, 1.4), 0.);
        more(&mut o.twist, w.twist, if run { 8. } else { 5. }, 1., 0.10 * up);
    }
    more(&mut o.bob, w.bob, (if run { 0.045 } else { 0.022 }) * long, (1. + 0.02 * up - 0.01 * down).clamp(0.6, 1.5), 0.);
    // Down a hill the knees give; along one the legs are further apart.
    if w.crouch == 0. { o.crouch += long * (0.0016 * down + 0.0004 * across) }
    if w.narrow == 0.75 { o.narrow += 0.018 * across.min(20.) + 0.008 * down.min(20.) }
    o
}

/// How a foot lands and leaves on a slope that rises by `g` degrees its way: strike, push.
pub fn tips(g: f64, strike: f64, push: f64) -> (f64, f64) {
    if g == 0. { return (strike, push) }
    if g > 0. {
        // Flatter, then on the ball; off its toes with more behind it.
        (if strike < 0. { strike * (1. - g / 13.) } else { strike }.min(7.), (push + 0.5 * g).min(58.))
    } else {
        (strike * (1. + g / 60.).max(0.5), push * (1. + g / 45.).max(0.5))
    }
}

/// What feet that are planned one by one are put on.
pub struct Ground {
    /// All of it turned so.
    pub tilt: Q,
    over: Option<Over>,
}

struct Over {
    things: Vec<(Arc<super::super::stage::Thing>, Bvh)>,
    floor: Option<f32>,
}

/// Where a foot stands: its flat ankle's place on the ground, and how the ground there is turned.
#[derive(Clone, Copy, Debug)]
pub struct Lay {
    pub at: V3,
    pub tilt: Q,
}

impl Ground {
    pub fn slope(s: [f64; 2]) -> Ground { Ground { tilt: tilt(s.map(|x| x as f32)), over: None } }

    /// The things of a scene that `names` says, all of them when it says none.
    pub fn scene(stage: &Stage, names: &[String]) -> Result<Ground, String> {
        if let Some(n) = names.iter().find(|n| !stage.things.iter().any(|t| t.name == **n)) {
            let all: Vec<&str> = stage.things.iter().map(|t| t.name.as_str()).collect();
            return Err(format!("walk() `over`: scene() has no {n}{}; it has {}", crate::nearest(n, &all).map(|n| format!(", did you mean {n}?")).unwrap_or_default(), all.join(", ")));
        }
        if stage.things.is_empty() { return Err("walk() `over` goes over what scene() holds: say c.scene({\"hill\": solid}) first".into()) }
        let things = stage.things.iter().filter(|t| names.is_empty() || names.contains(&t.name)).map(|t| (t.clone(), Bvh::of(&t.mesh))).collect();
        Ok(Ground { tilt: STILL, over: Some(Over { things, floor: stage.floor }) })
    }

    pub fn is_scene(&self) -> bool { self.over.is_some() }
    pub fn is_flat(&self) -> bool { self.over.is_none() && self.tilt == STILL }

    /// How high the ground is at a place, the highest that is not over `top`.
    pub fn high(&self, x: f32, y: f32, top: f32) -> Option<f32> {
        let o = self.over.as_ref()?;
        o.things.iter().filter_map(|(_, b)| b.ray([x, y, top], [0., 0., -1.], 1000.).map(|h| top - h.t)).chain(o.floor.filter(|z| *z <= top)).max_by(f32::total_cmp)
    }

    /// A foot of the flat plan put on the ground. `sole`: points of it from its flat ankle; `near`: how high the last one stood;
    /// `goes`: it came from somewhere and goes on, so it keeps off what it goes over.
    pub fn lay(&self, at: V3, yaw: Q, sole: &[V3], near: f32, step: f32, goes: bool) -> Lay {
        if self.over.is_none() { return Lay { at: turn(self.tilt, at), tilt: self.tilt } }
        let size = step;
        let try_at = |dx: f32, dy: f32| -> Option<(f32, Lay)> {
            let to = add(at, turn(yaw, [dx, dy, 0.]));
            let pts: Vec<V3> = sole.iter().filter_map(|p| { let q = add(to, turn(yaw, *p)); Some([q[0], q[1], self.high(q[0], q[1], near + 0.75 * size)?]) }).collect();
            if pts.len() < sole.len().max(3) { return None }
            let (lay, rough) = rest_on(&pts, to);
            let steep = super::super::math::degrees(lay.tilt);
            // Not with its heel or its toes against what goes up there.
            let by = sole.iter().filter(|p| self.high(to[0] + turn(yaw, mul(**p, 1.4))[0], to[1] + turn(yaw, mul(**p, 1.4))[1], near + 0.75 * size).is_some_and(|h| h > lay.at[2] + 0.02 * size + 1.4 * len(**p) * steep.to_radians().tan())).count();
            // As far from a high edge as that asks: the shin leans over the toes as it leaves and over the heel as it lands, and the foot has to get up.
            let (toe, heel) = sole.iter().fold((0f32, 0f32), |m, p| (m.0.min(p[1]), m.1.max(p[1])));
            let up = turn(lay.tilt, [0., 0., 1.]);
            let shut = if !goes { 0. } else { [-1f32, 1.].into_iter().flat_map(|way| (1..=12).map(move |k| (way, 0.02 * k as f32 * size))).map(|(way, d)| {
                let q = add(to, turn(yaw, [0., if way < 0. { toe - d } else { heel + d }, 0.]));
                let plane = lay.at[2] - (up[0] * (q[0] - lay.at[0]) + up[1] * (q[1] - lay.at[1])) / up[2];
                let over = self.high(q[0], q[1], near + 0.75 * size).map_or(0., |h| h - plane);
                if over < 0.10 * size { 0. } else { (1. - d / (if way < 0. { 0.52 } else { 0.7 } * over)).max(0.) }
            }).fold(0f32, f32::max) };
            // As flat, as whole and as near to where the step was to go as can be.
            Some((1.5 * by as f32 + 16. * shut * shut + rough / (0.012 * size) + (steep / 24.).powi(2) + (dx.hypot(dy) / (0.10 * size)).powi(2), lay))
        };
        let mut best: Option<(f32, Lay)> = None;
        for i in -17i32..=17 { for k in -1i32..=1 {
            if let Some(b) = try_at(k as f32 * 0.035 * size, i as f32 * 0.02 * size).filter(|b| best.is_none_or(|a| b.0 < a.0 - 1e-4)) { best = Some(b) }
        } }
        best.map_or(Lay { at: [at[0], at[1], self.high(at[0], at[1], near + 0.75 * size).unwrap_or(near)], tilt: STILL }, |b| b.1)
    }
}

/// A sole laid on points of the ground: the plane through them put on the highest, and how far from it they lie.
fn rest_on(p: &[V3], to: V3) -> (Lay, f32) {
    let n = p.len() as f32;
    let m = p.iter().fold([0.; 3], |s, q| add(s, *q)).map(|x| x / n);
    let (mut xx, mut xy, mut yy, mut xz, mut yz) = (1e-9f32, 0f32, 1e-9f32, 0f32, 0f32);
    for q in p { let d = sub(*q, m); xx += d[0] * d[0]; xy += d[0] * d[1]; yy += d[1] * d[1]; xz += d[0] * d[2]; yz += d[1] * d[2] }
    let det = xx * yy - xy * xy;
    let (mut a, mut b) = if det.abs() > 1e-12 { ((xz * yy - yz * xy) / det, (yz * xx - xz * xy) / det) } else { (0., 0.) };
    // An ankle goes no further than this.
    let steep = a.hypot(b);
    let most = 32f32.to_radians().tan();
    if steep > most { (a, b) = (a * most / steep, b * most / steep) }
    let off = |q: &V3| q[2] - (m[2] + a * (q[0] - m[0]) + b * (q[1] - m[1]));
    let up = p.iter().map(off).fold(f32::MIN, f32::max);
    let rough = (p.iter().map(|q| (up - off(q)).powi(2)).sum::<f32>() / n).sqrt();
    let z = m[2] + a * (to[0] - m[0]) + b * (to[1] - m[1]) + up;
    (Lay { at: [to[0], to[1], z], tilt: between([0., 0., 1.], unit([-a, -b, 1.])) }, rough)
}

/// How far up from the ground a clip has it a point is.
pub struct Height {
    back: Option<Q>,
    over: Option<Ground>,
}

impl Height {
    pub fn of(under: Option<Under>, stage: &Stage) -> Height {
        Height { back: match under { Some(Under::Slope(s)) => Some(inv(tilt(s))), _ => None }, over: match under { Some(Under::Scene) => Ground::scene(stage, &[]).ok(), _ => None } }
    }

    pub fn is_flat(&self) -> bool { self.back.is_none() && self.over.is_none() }

    /// The point as it would be on a flat floor at 0.
    pub fn flat(&self, p: V3) -> V3 {
        if let Some(q) = self.back { return turn(q, p) }
        match &self.over { Some(g) => [p[0], p[1], p[2] - g.high(p[0], p[1], p[2] + 0.06).or_else(|| g.high(p[0], p[1], p[2] + 1.)).unwrap_or(-1000.)], None => p }
    }
}
