//! `c.reach(.., palm="up", fingers="front")`: a hand's turn said by where its palm looks and its fingers point, in the
//! model's axes. Degrees about three axes tell nobody which way a palm looks: it hangs at an angle of its own at rest.

use super::math::{axis, between, inv, norm, qmul, turn, Trs, Q};
use super::Figure;
use relay_mesh::math::{cross, dot, len, mul, sub, unit, V3};
use serde::Serialize;

/// Where a palm may look, by a word.
pub const PALMS: [&str; 4] = ["up", "down", "in", "front"];
/// Where fingers may point, by a word.
pub const FINGERS: [&str; 6] = ["up", "down", "in", "out", "front", "back"];

/// How a hand is held: where its palm looks, and where its fingers point. What is not said is left as the arm has it.
#[derive(Debug, Clone, Copy, Default, PartialEq, Serialize)]
pub struct Held {
    #[serde(skip_serializing_if = "Option::is_none")]
    pub palm: Option<[f64; 3]>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fingers: Option<[f64; 3]>,
}

/// The way a word means for a hand of the left side or the right: `in` is toward the other hand.
pub fn way(word: &str, all: &[&str], left: bool) -> Option<[f64; 3]> {
    let side = if left { 1. } else { -1. };
    all.contains(&word).then(|| match word {
        "up" => [0., 0., 1.],
        "down" => [0., 0., -1.],
        "in" => [-side, 0., 0.],
        "out" => [side, 0., 0.],
        "front" => [0., -1., 0.],
        _ => [0., 1., 0.],
    })
}

/// A hand told only where its palm looks: its fingers go on the way the forearm (`arm`) comes, as a raised hand's do, and do not hang
/// as they did at its side. Where the palm looks along the arm they stand up, as a hand's that pushes.
pub fn eased(how: &Held, arm: V3) -> Held {
    let (Some(look), None) = (how.palm, how.fingers) else { return *how };
    let look = unit(look.map(|x| x as f32));
    let flat = |v: V3| sub(v, mul(look, dot(v, look)));
    let a = flat(unit(arm));
    let up = flat([0., 0., 1.]);
    let to: V3 = std::array::from_fn(|k| a[k] + up[k] * ((0.55 - len(a)) * 2.5).max(0.));
    if len(to) < 0.15 { return *how }
    Held { fingers: Some(to.map(|x| x as f64)), ..*how }
}

/// How the hand `j` stands when it is held so, from how it stands `now`: turned no further than it takes.
pub fn held(f: &Figure, rest: &[Trs], now: &Trs, j: usize, how: &Held) -> Result<Q, String> {
    let name = &f.joints[j].name;
    let hand = super::moved::plain(name).strip_prefix("hand").is_some_and(|r| r.is_empty() || r.starts_with('_'));
    let palm = super::parts::palm(f, rest, j).filter(|_| hand).ok_or_else(|| format!("palm= and fingers= are of a hand with fingers, and {name} is none: rot= turns any bone"))?;
    let side = if super::check::is_left(name) { "_l" } else { "_r" };
    let mid = ["middle_01", "index_01", "ring_01"].iter().find_map(|n| f.joints.iter().position(|o| super::moved::plain(&o.name) == format!("{n}{side}"))).map_or([0., 0., -1.], |i| sub(rest[i].t, rest[j].t));
    let ahead = unit(sub(mid, mul(palm, dot(mid, palm))));
    // Both as the hand's own bone has them.
    let [palm, ahead] = [palm, ahead].map(|v| turn(inv(rest[j].r), v));
    let narrow = |v: [f64; 3]| unit(v.map(|x| x as f32));
    let Some(look) = how.palm.map(narrow) else {
        return Ok(match how.fingers.map(narrow) { Some(to) => norm(qmul(over(turn(now.r, ahead), to, turn(now.r, palm)), now.r)), None => now.r });
    };
    let q = norm(qmul(over(turn(now.r, palm), look, turn(now.r, ahead)), now.r));
    let Some(to) = how.fingers.map(narrow) else { return Ok(q) };
    // What of it lies across the way the palm looks.
    let flat = sub(to, mul(look, dot(to, look)));
    if len(flat) < 0.1 { return Err(format!("{name}: its fingers cannot point the way its palm looks, or away from it: another fingers=, or leave it out")) }
    let (a, b) = (turn(q, ahead), unit(flat));
    Ok(norm(qmul(axis(look, dot(look, cross(a, b)).atan2(dot(a, b))), q)))
}

/// The least turn from one way to another; half round, it goes about `by`.
fn over(from: V3, to: V3, by: V3) -> Q {
    if dot(from, to) < -0.9999 { axis(unit(by), std::f32::consts::PI) } else { between(from, to) }
}
