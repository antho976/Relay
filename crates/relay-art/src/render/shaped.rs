//! Where a picture's effects are ([`crate::fx`]): each put on what it is said to be on, at every moment of the picture.

use super::draw::{ends_of, part_of, placed, points_of, Cell, Given};
use super::eye::Eye;
use super::light::Light;
use super::mood::Spot;
use crate::fx::flying::Solid;
use crate::fx::{FxAsk, Glows, Here, Kind, Now};
use relay_mesh::math::{add, dot, len, mul, sub, V3};

/// What of the picture effects go by when they are not told where to be.
#[derive(Clone, Copy)]
pub(super) struct Round {
    pub lo: V3,
    pub hi: V3,
    /// There is something in the picture besides effects.
    pub things: bool,
}

type Clips<'a> = &'a [Option<&'a crate::rig::Clip>];

/// The hand that is held higher.
fn hand(given: &[Given], clips: Clips, cell: &Cell) -> Option<V3> {
    let at = |n: &str| given.iter().any(|g| g.figure.joint(n).is_some()).then(|| placed(&Spot::Of(n.into(), [0.; 3]), given, clips, cell).ok()).flatten().map(|p| p.0);
    let (l, r) = (at("hand_l"), at("hand_r"));
    match (l, r) { (Some(l), Some(r)) => Some(if l[2] > r[2] + 0.02 { l } else { r }), (l, r) => l.or(r) }
}

/// The places of an effect at one moment.
fn places(a: &FxAsk, given: &[Given], clips: Clips, cell: &Cell, all: &Round) -> Result<Vec<V3>, String> {
    let find = |s: &Spot| placed(s, given, clips, cell).map(|p| p.0).map_err(|e| format!("effect {}: {e}", if a.name.is_empty() { "in effects".into() } else { format!("{:?}", a.name) }));
    if !a.path.is_empty() {
        return a.path.iter().map(find).collect();
    }
    // A campfire burns among its logs and not on top of them, where they are no higher than it is.
    if a.kind == Kind::Flame && a.like.name == "campfire" {
        let of = |n: &str| given.iter().zip(clips).find_map(|(g, clip)| part_of(n, g, *clip, cell));
        let (lo, hi, off) = match &a.at {
            Some(Spot::Of(n, off)) => of(n).map_or(([0.; 3], [f32::MAX; 3], *off), |p| p.iter().fold(([f32::MAX; 3], [f32::MIN; 3], *off), |(lo, hi, off), q| (std::array::from_fn(|k| lo[k].min(q[k])), std::array::from_fn(|k| hi[k].max(q[k])), off))),
            None if all.things => (all.lo, all.hi, [0.; 3]),
            _ => ([0.; 3], [f32::MAX; 3], [0.; 3]),
        };
        if hi[2] - lo[2] < a.size * 1.2 {
            return Ok(vec![add([(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., lo[2] + a.size * a.like.sunk + 0.01], off)]);
        }
    }
    if let Some(at) = &a.at {
        return std::iter::once(at).chain(&a.to).map(find).collect();
    }
    // Told nothing: where one would look for it.
    let mid = mul(add(all.lo, all.hi), 0.5);
    let tall = (all.hi[2] - all.lo[2]).max(1e-3);
    let top = [mid[0], mid[1], all.hi[2]];
    let to = a.to.as_ref().map(find).transpose()?;
    Ok(match a.kind {
        Kind::Orb if !all.things => vec![[0., 0., a.size]],
        Kind::Orb => vec![hand(given, clips, cell).map_or(add(top, [0., 0., a.size * 0.75]), |h| add(h, [0., 0., a.size * 0.5 + 0.09]))],
        Kind::Beam | Kind::Lightning | Kind::Stream => {
            let to = to.unwrap_or(if all.things { top } else { [0.; 3] });
            vec![add(to, [0., 0., if all.things { tall.max(1.) * 1.6 } else { 2.4 }]), to]
        }
        Kind::Ring => vec![if all.things { [mid[0], mid[1], all.lo[2] + 0.004] } else { [0., 0., 0.004] }],
        // On a wick, when there is one; else on top.
        Kind::Flame if all.things => vec![given.iter().flat_map(|g| g.mats.iter().map(|m| m.name.as_str()).chain(g.figure.named.iter().map(String::as_str))).find(|n| n.to_lowercase().contains("wick")).and_then(|n| placed(&Spot::Of(n.into(), [0.; 3]), given, clips, cell).ok()).map_or(top, |p| p.0)],
        Kind::Flame => vec![[0.; 3]],
        Kind::Splash | Kind::Explosion => vec![if all.things { [mid[0], mid[1], all.lo[2]] } else { [0.; 3] }],
        // Winds up round what is there.
        Kind::Water => {
            let (foot, r) = if all.things { ([mid[0], mid[1], all.lo[2]], (all.hi[0] - all.lo[0]).max(all.hi[1] - all.lo[1]).max(tall * 0.35) * 0.62) } else { ([0.; 3], 0.45) };
            let tall = if all.things { tall } else { 1.4 };
            (0..=14).map(|i| { let x = i as f32 / 14.; let (s, c) = (x * 9.2 + 2.4).sin_cos(); let r = r * (1.08 - 0.25 * x); add(foot, [r * c, r * s, tall * (0.12 + 0.8 * x)]) }).collect()
        }
        k if k.flies() => vec![if all.things { mid } else { [0., 0., 1.] }],
        Kind::Shield | Kind::Aura => vec![if all.things { mid } else { [0., 0., a.size * 0.5] }],
        Kind::Trail => match &a.on {
            Some(n) => {
                let (i, ends) = ends_of(n, given).ok_or_else(|| format!("effect {:?}: nothing in the picture is named {n:?} for the trail to be behind: a thing or a material is, as \"Steel\"", a.name))?;
                points_of(&given[i], clips[i], cell, &ends)
            }
            None => return Err(format!("effect {:?}: a trail is behind what moves: say on=\"Steel\", what a blade is made of, or the near and far end of it, at=\"hand_r\", to=\"middle_03_r\"", a.name)),
        },
        _ => vec![mid],
    })
}

/// Each effect as what it is on makes it: a torch burns on all of its rag, as far down as that goes, and not on its top alone.
pub(super) fn rooted(fx: &[FxAsk], given: &[Given], clips: Clips, cell: &Cell) -> Vec<FxAsk> {
    fx.iter().map(|a| {
        let mut a = a.clone();
        let Some(Spot::Of(n, _)) = a.at.as_ref().filter(|_| a.kind == Kind::Flame && a.like.name == "torch") else { return a };
        // Of a whole thing no one knows which part of it burns.
        let part = given.iter().zip(clips).filter(|(g, _)| g.figure.name != *n && g.ask.of != *n).find_map(|(g, c)| part_of(n, g, *c, cell));
        if let Some(p) = part {
            let (lo, hi) = p.iter().fold((f32::MAX, f32::MIN), |(lo, hi), q| (lo.min(q[2]), hi.max(q[2])));
            a.like.sunk = ((hi - lo) / a.size).clamp(a.like.sunk, 0.42);
        }
        a
    }).collect()
}

/// Where each effect is at each moment of a picture whose lens is open for `open` seconds.
pub(super) fn here(fx: &[FxAsk], given: &[Given], clips: Clips, cell: &Cell, all: &Round, open: f32) -> Result<Vec<Vec<Here>>, String> {
    let many = if open > 0. { 3 } else { 1 };
    fx.iter().map(|a| (0..many).map(|k| {
        let c = if k * 2 + 1 == many { *cell } else { cell.at(open * (k as f32 / (many - 1) as f32 - 0.5)) };
        let back = match a.kind { Kind::Trail => 28, Kind::Flame if clips.iter().any(Option::is_some) || given.iter().any(Given::goes) => 8, _ => 0 };
        let past = if back > 0 { (0..=back).map(|i| places(a, given, clips, &c.at(c.off() - a.seconds * i as f32 / back as f32), all)).collect::<Result<_, _>>()? } else { Vec::new() };
        let bare = a.kind == Kind::Flame && a.like.sunk > 0.2 && match &a.at { Some(Spot::Of(n, _)) => given.iter().any(|g| g.figure.joint(n).is_some() && g.figure.name != *n && g.ask.of != *n), Some(Spot::At(_)) => true, None => !all.things };
        Ok(Here { at: places(a, given, clips, &c, all)?, past, bare })
    }).collect::<Result<Vec<Here>, String>>().map(|mut here| {
        // Of the two ends of a thing, the one that goes farther is the far one: a sword is held by the other.
        let gone = |k: usize| here.iter().flat_map(|h| h.past.windows(2)).map(|w| len(sub(w[1][k], w[0][k]))).sum::<f32>();
        if a.kind == Kind::Trail && a.on.is_some() && gone(0) > gone(1) {
            here.iter_mut().for_each(|h| { h.at.reverse(); h.past.iter_mut().for_each(|p| p.reverse()) });
        }
        here
    })).collect()
}

/// The fires that burn torn and high: where the foot of each is, how high it goes, and how wide it is about that.
pub(super) fn fires(fx: &[FxAsk], given: &[Given], clips: Clips, cell: &Cell, all: &Round) -> Result<Vec<(V3, f32, f32)>, String> {
    let fx: Vec<FxAsk> = fx.iter().filter(|a| a.kind == Kind::Flame && a.like.churn > 0.).cloned().collect();
    Ok(fx.iter().zip(here(&fx, given, clips, cell, all, 0.)?).flat_map(|(a, h)| h[0].at.iter().map(|p| (*p, a.size, (a.like.base + a.like.slim) * a.wide * a.size)).collect::<Vec<_>>()).collect())
}

/// What of an effect the camera is to have in its picture: its places, and how far it reaches round them.
pub(super) fn reach(a: &FxAsk, h: &Here, alone: bool) -> Vec<V3> {
    let r = match a.kind {
        Kind::Orb => a.size * 0.72,
        Kind::Ring | Kind::Shield => a.size * 0.57,
        Kind::Trail => 0.02,
        Kind::Aura => 0.,
        // All round: a picture of nothing else shows a room of them.
        k if k.flies() && !alone => return Vec::new(),
        k if k.flies() => if a.at.is_some() { a.wide } else { 0.8 },
        // They may come from far out of the picture.
        Kind::Beam | Kind::Lightning | Kind::Stream if !alone => return Vec::new(),
        _ => a.size,
    };
    if a.kind == Kind::Explosion {
        // From something that blows up the picture steps back; alone it has all of its cloud in it.
        let (r, z) = (a.size * 0.5, a.size * if alone { 1.15 } else { 0.8 });
        return h.at.iter().flat_map(|p| [[r, 0., 0.], [-r, 0., 0.], [0., r, 0.], [0., -r, 0.], [0., 0., z]].map(|o| add(*p, o))).collect();
    }
    if a.kind == Kind::Splash {
        let r = a.size * 0.8;
        return h.at.iter().flat_map(|p| [[r, 0., 0.], [-r, 0., 0.], [0., r, 0.], [0., -r, 0.], [0., 0., a.size * 0.72]].map(|o| add(*p, o))).collect();
    }
    if a.kind == Kind::Flame {
        // It stands on its place.
        let (r, z) = ((a.like.base + a.like.slim) * a.wide * a.size * 1.2, a.size * if a.smoke > 0. && alone { 2.6 } else { 1.12 });
        return h.at.iter().flat_map(|p| [[r, 0., 0.], [-r, 0., 0.], [0., r, 0.], [0., -r, 0.], [0., 0., z], [0., 0., -0.1 * a.size]].map(|o| add(*p, o))).collect();
    }
    h.at.iter().chain(h.past.iter().flatten()).flat_map(|p| (0..6).map(move |k| { let mut q = *p; q[k / 2] += if k % 2 == 0 { r } else { -r }; q })).collect()
}

/// Whether the eye sees some of it: a place of it, or one on its way.
pub(super) fn in_view(a: &FxAsk, h: &Here, eye: &Eye) -> bool {
    let seen = |p: V3| dot(sub(p, eye.at), eye.back) < 0. && eye.see(p).iter().all(|x| (0. ..=1.).contains(x));
    let near = |p: V3| [0., 0.3, 0.6].iter().any(|z| seen(add(p, [0., 0., z * a.size])));
    !a.kind.flies() && (h.at.iter().any(|p| near(*p)) || h.at.windows(2).any(|w| (1..16).any(|i| seen(add(w[0], mul(sub(w[1], w[0]), i as f32 / 16.))))))
}

/// Points all over what an aura is on, no farther apart than `least`.
fn body(a: &FxAsk, given: &[Given], clips: Clips, cell: &Cell, least: f32) -> Result<Vec<V3>, String> {
    if a.kind != Kind::Aura {
        return Ok(Vec::new());
    }
    let tris: Vec<V3> = match &a.on {
        Some(n) => given.iter().zip(clips).find_map(|(g, clip)| part_of(n, g, *clip, cell)).ok_or_else(|| format!("effect {:?}: nothing in the picture is named {n:?} for the aura to be on: a thing or a material is", a.name))?,
        None => {
            let Some((g, clip)) = given.iter().zip(clips).next() else { return Err("an aura is on something: give the picture an `of` too".into()) };
            part_of(&g.figure.name, g, *clip, cell).unwrap_or_default()
        }
    };
    Ok(tris.as_chunks::<3>().0.iter().flat_map(|t| {
        let long = (0..3).map(|k| len(sub(t[k], t[(k + 1) % 3]))).fold(0f32, f32::max);
        let n = ((long / least).ceil() as usize).clamp(1, 40);
        (0..=n).flat_map(move |i| (0..=n - i).map(move |j| { let (u, v) = (i as f32 / n as f32, j as f32 / n as f32); add(mul(t[0], 1. - u - v), add(mul(t[1], u), mul(t[2], v))) }))
    }).collect())
}

/// The second it is. A thing shown at a time of its clip has its effects as they are then.
fn clock(given: &[Given], cell: &Cell) -> f32 {
    cell.now() + given.iter().map(|g| g.ask.time).fold(0f32, f32::max)
}

/// Those that are things and no light, at each of so many moments of a picture. `eye` sees all of it, `across` pixels wide.
#[allow(clippy::too_many_arguments)]
pub(super) fn solids(fx: &[FxAsk], given: &[Given], clips: Clips, cell: &Cell, all: &Round, open: f32, many: usize, eye: &Eye, across: u32) -> Result<Vec<Solid>, String> {
    let fx: Vec<FxAsk> = fx.iter().filter(|a| a.kind.solid()).cloned().collect();
    let offs: Vec<f32> = (0..many).map(|k| if many < 2 { 0. } else { open * (k as f32 / (many - 1) as f32 - 0.5) }).collect();
    Ok(fx.iter().zip(here(&fx, given, clips, cell, all, open)?).filter_map(|(ask, here)| Now { ask, time: clock(given, cell), open, here, body: Vec::new(), eye, across, exposure: 1., film: false }.solid(&offs)).collect())
}

/// All of them as light in the air, for one picture.
#[allow(clippy::too_many_arguments)]
pub(super) fn glows(fx: &[FxAsk], given: &[Given], clips: Clips, cell: &Cell, all: &Round, open: f32, eye: &Eye, across: u32, whole: (&Eye, u32), exposure: f32, film: bool, lights: &mut Vec<Light>) -> Result<Option<Box<Glows>>, String> {
    // A splash is both: water, and what of it is torn so finely that it is white.
    let fx: Vec<FxAsk> = fx.iter().filter(|a| !a.kind.solid() || a.kind == Kind::Splash && (a.sparks > 0. || a.rings > 0)).cloned().collect();
    if fx.is_empty() {
        return Ok(None);
    }
    let time = clock(given, cell);
    let made = fx.iter().zip(here(&fx, given, clips, cell, all, open)?).map(|(ask, here)| {
        // How many there are in the air goes by all of the picture, whatever part of it is drawn.
        let (eye, across) = if ask.kind.flies() { whole } else { (eye, across) };
        Ok(Now { ask, time, open, here, body: body(ask, given, clips, cell, ask.size / 8.)?, eye, across, exposure, film }.made())
    }).collect::<Result<_, String>>()?;
    Ok(Some(Box::new(Glows::new(made, eye, across, lights, 30))))
}

/// How long all of it takes to be as it was, for a film that is not told how long to be.
pub(super) fn round(fx: &[FxAsk]) -> Option<f32> {
    fx.iter().map(|a| a.round).reduce(f32::max)
}
