//! Lines drawn on a body by the places they pass: `f.line()`, `f.ring()`, and the seams a tailor
//! would sew, by name. What they give is points for tex.inlay, tex.line, tex.seam and
//! tex.engrave(along=): each is a place inside the body and the way out of it (`tex::way`).

use crate::nearest;
use crate::recipe::{BoneRecipe, FigureRecipe, Spot};

type P3 = [f64; 3];
/// Where from, and which way out.
pub type Look = [f64; 6];

fn sub(a: P3, b: P3) -> P3 { std::array::from_fn(|k| a[k] - b[k]) }
fn add(a: P3, b: P3, by: f64) -> P3 { std::array::from_fn(|k| a[k] + b[k] * by) }
fn dot(a: P3, b: P3) -> f64 { a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
fn unit(a: P3) -> P3 { let l = dot(a, a).sqrt().max(1e-12); a.map(|x| x / l) }
fn cross(a: P3, b: P3) -> P3 { [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]] }

/// Where a bone of the recipe's own is.
pub fn bone(r: &[BoneRecipe], name: &str, deep: u32) -> anyhow::Result<P3> {
    let Some(b) = r.iter().find(|b| b.name == name) else {
        let names: Vec<&str> = r.iter().map(|b| b.name.as_str()).collect();
        match nearest(name, &names) {
            Some(n) => anyhow::bail!("no bone named {name}; did you mean {n}?"),
            None => anyhow::bail!("this knows only bones the recipe made, not {name}; a place on a file's bone can be given by name"),
        }
    };
    match &b.at {
        Spot::At(p) => Ok(*p),
        Spot::On(s) if deep < 20 => place(r, s, deep + 1).map(|p| p.at),
        Spot::On(s) => anyhow::bail!("{name} and {s} stand on each other"),
    }
}

/// The bone a bone goes on to: one in the middle of the body to the next in the middle, any other to the farthest that hangs on it.
fn next(r: &[BoneRecipe], name: &str, at: P3, deep: u32) -> anyhow::Result<Option<P3>> {
    let mut all: Vec<P3> = Vec::new();
    for b in r.iter().filter(|b| b.parent.as_deref() == Some(name) && !b.socket) {
        all.push(bone(r, &b.name, deep + 1)?);
    }
    let middle = at[0].abs() < 1e-4;
    if middle && all.iter().any(|p| p[0].abs() < 1e-4) {
        all.retain(|p| p[0].abs() < 1e-4);
    }
    let far = |p: &P3| { let d = sub(*p, at); dot(d, d) };
    Ok(all.into_iter().max_by(|a, b| far(a).total_cmp(&far(b))))
}

/// A place read: where, along what, and how far round if it says.
#[derive(Clone, Copy)]
pub struct Read {
    pub at: P3,
    axis: P3,
    /// Which side of the body it is on: outward is that way, and on the middle to its left.
    side: f64,
    round: Option<f64>,
}

/// `calf_l:.3+0,-.02,0@45`: a bone, how far along it, how far from there, and how far round it from the front to the outside, in degrees.
pub fn place(r: &[BoneRecipe], s: &str, deep: u32) -> anyhow::Result<Read> {
    if s.contains('^') { anyhow::bail!("{s:?}: ^ is how far off in the world's axes while a bone moves: in a clip, a picture or an effect. On the body as it stands say +") }
    let (rest, round) = match s.split_once('@') {
        Some((a, b)) => (a, Some(b.trim().parse::<f64>().map_err(|_| anyhow::anyhow!("{s:?}: after the @ go degrees round the bone, 0 in front, 90 outside, 180 behind"))?)),
        None => (s, None),
    };
    let (name, off) = rest.split_once('+').map_or((rest, None), |(a, b)| (a, Some(b)));
    let (name, share) = match name.split_once(':') {
        Some((n, x)) => (n, x.parse::<f64>().map_err(|_| anyhow::anyhow!("{s:?}: after the : goes how far along the bone, such as 0.5"))?),
        None => (name, 0.),
    };
    let mut at = bone(r, name, deep)?;
    let side = if at[0] < -1e-4 { -1. } else { 1. };
    let mut axis = [0., 0., 1.];
    if share != 0. || round.is_some() {
        let on = next(r, name, at, deep)?;
        let parent = r.iter().find(|b| b.name == name).and_then(|b| b.parent.clone());
        let e = match (on, parent) {
            (Some(e), _) => sub(e, at),
            // The last bone of a line goes on as the one before it did; a head goes up.
            (None, Some(p)) if at[0].abs() > 1e-4 => sub(at, bone(r, &p, deep + 1)?),
            _ => [0., 0., 0.1],
        };
        if at[0].abs() > 1e-4 && dot(e, e) > 1e-10 { axis = unit(e) }
        at = add(at, e, share);
    }
    if let Some(off) = off {
        let v: Vec<f64> = off.split(',').filter_map(|x| x.trim().parse().ok()).collect();
        let [x, y, z] = v[..] else { anyhow::bail!("{s:?}: after the + go three numbers, in metres") };
        at = add(at, [x, y, z], 1.);
    }
    Ok(Read { at, axis, side, round })
}

/// A place on the skin as a recipe says it, `spine_04:.42@21.5`: how far along the bone it is, and how far round it.
pub fn says(r: &[BoneRecipe], name: &str, p: P3) -> Option<String> {
    let (a, b) = (place(r, &format!("{name}:0@0"), 0).ok()?, place(r, &format!("{name}:1@0"), 0).ok()?);
    let (e, d) = (sub(b.at, a.at), sub(p, a.at));
    let along = dot(e, a.axis);
    if along.abs() < 1e-6 { return None }
    let share = (dot(d, a.axis) / along * 1e3).round() / 1e3;
    let out = sub(p, add(a.at, e, share));
    let round = dot(out, way(a.axis, a.side, 90.)).atan2(dot(out, way(a.axis, a.side, 0.))).to_degrees();
    Some(format!("{name}:{share}@{}", (round * 10.).round() / 10.))
}

/// A place inside a body, and the way to look out of it.
pub fn look(r: &[BoneRecipe], s: &str) -> anyhow::Result<Look> {
    let p = place(r, s, 0)?;
    let d = way(p.axis, p.side, p.round.unwrap_or(0.));
    Ok([p.at[0], p.at[1], p.at[2], d[0], d[1], d[2]])
}

/// The way out of a bone at so many degrees: 0 the front (of a foot, its top), 90 outside.
fn way(axis: P3, side: f64, degrees: f64) -> P3 {
    let flat = |v: P3| add(v, axis, -dot(v, axis));
    let mut front = flat([0., -1., 0.]);
    if dot(front, front) < 0.1 { front = flat([0., 0., 1.]) }
    let front = unit(front);
    let out = cross(axis, front);
    let out = if out[0] * side + out[2] * 1e-3 < 0. { out.map(|x| -x) } else { out };
    let (s, c) = degrees.to_radians().sin_cos();
    std::array::from_fn(|k| front[k] * c + out[k] * s)
}

/// A smooth line through what it is given at 0, 1, 2...
fn eased<const N: usize>(p: &[[f64; N]], i: usize, t: f64) -> [f64; N] {
    let g = |k: isize| p[k.clamp(0, p.len() as isize - 1) as usize];
    let i = i as isize;
    let (a, b, c, d) = (g(i - 1), g(i), g(i + 1), g(i + 2));
    std::array::from_fn(|k| 0.5 * (2. * b[k] + (c[k] - a[k]) * t + (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k]) * t * t + (3. * b[k] - a[k] - 3. * c[k] + d[k]) * t * t * t))
}

/// Farther than this between two looks of a line, in metres, is from one bone to another.
pub const LEAP: f64 = 0.0305;

/// A line through places that each say how far round their bone they are.
pub fn through(p: &[Read]) -> Vec<Look> {
    // Round every bone the same way, and along each the way the one before went: a back goes up and a thigh down, and
    // halfway between those two would be no way at all.
    let mut all: Vec<[f64; 7]> = p.iter().map(|p| { let r = p.round.unwrap_or(0.) * p.side; [p.at[0], p.at[1], p.at[2], p.axis[0], p.axis[1], p.axis[2], r] }).collect();
    for i in 1..all.len() {
        let same = (3..6).map(|k| all[i][k] * all[i - 1][k]).sum::<f64>();
        if same < 0. { (3..6).for_each(|k| all[i][k] = -all[i][k]) }
    }
    let mut out = Vec::new();
    let outs: Vec<P3> = p.iter().map(|p| way(p.axis, p.side, p.round.unwrap_or(0.))).collect();
    for i in 0..p.len() - 1 {
        // From an arm to a chest, degrees round what lies between two bones mean nothing: it goes straight over the skin
        // there, which is known only where it is laid (rig/panel.rs, LEAP).
        let apart = (3..6).map(|k| all[i][k] * all[i + 1][k]).sum::<f64>() < 0.94 && dot(outs[i], outs[i + 1]) > 0.2;
        let far = dot(sub(p[i + 1].at, p[i].at), sub(p[i + 1].at, p[i].at)).sqrt();
        let n = if apart && far > LEAP { 1 } else { (far / 0.03).max((all[i + 1][6] - all[i][6]).abs() / 10.).ceil().clamp(2., 72.) as usize };
        for k in usize::from(i > 0)..=n {
            let t = k as f64 / n as f64;
            let v = eased(&all, i, t);
            let d = way(unit([v[3], v[4], v[5]]), 1., v[6]);
            out.push([v[0], v[1], v[2], d[0], d[1], d[2]].map(|x| (x * 1e5).round() / 1e5));
        }
    }
    out
}

/// A line round a bone, `tilt` metres farther along it in front (at `turn` degrees) and as much less behind.
pub fn ring(p: &Read, tilt: f64, turn: f64) -> Vec<Look> {
    (0..=48).map(|k| {
        let a = (k % 48) as f64 * 7.5;
        let at = add(p.at, p.axis, tilt * (a - turn).to_radians().cos());
        let d = way(p.axis, p.side, a);
        [at[0], at[1], at[2], d[0], d[1], d[2]].map(|x| (x * 1e5).round() / 1e5)
    }).collect()
}

/// The other side's.
pub fn other(l: &[Look]) -> Vec<Look> {
    l.iter().map(|p| [-p[0], p[1], p[2], -p[3], p[4], p[5]]).collect()
}

enum Seam {
    /// Bone, how far along it, degrees round it, and metres up from there on a body 1.8 m tall. On both sides.
    Line(&'static [(&'static str, f64, f64, f64)]),
    /// The same in the middle of the body, once.
    One(&'static [(&'static str, f64, f64, f64)]),
    /// Bone, how far along it, metres up from there, how much farther along it is on one side, and which side, in degrees.
    Ring(&'static str, f64, f64, f64, f64),
    /// Round the face: metres up from the head's bone to its middle, half its height, and degrees to each side.
    Face(f64, f64, f64),
    /// Over the head: from the front to the back, or from ear to ear; degrees from and to.
    Over(bool, f64, f64),
}
use Seam::*;

/// Every seam by its name, and what it is.
const SEAMS: &[(&str, &[Seam])] = &[
    ("centre_front", &[One(&[("neck_01", 0., 0., -0.02), ("spine_05", 0., 0., 0.), ("spine_03", 0., 0., 0.), ("spine_01", 0., 0., 0.), ("pelvis", 0., 0., -0.07)])]),
    ("centre_back", &[One(&[("neck_01", 0., 180., 0.), ("spine_05", 0., 180., 0.), ("spine_03", 0., 180., 0.), ("spine_01", 0., 180., 0.), ("pelvis", 0., 180., -0.06)])]),
    ("princess", &[Line(&[("spine_05", 0., 56., 0.05), ("spine_04", 0., 40., 0.06), ("spine_04", 0., 33., -0.01), ("spine_02", 0., 34., 0.02), ("pelvis", 0., 42., 0.02), ("thigh_l", 0.18, 12., 0.), ("thigh_l", 0.6, 16., 0.), ("calf_l", 0.05, 30., 0.), ("calf_l", 0.5, 60., 0.), ("calf_l", 0.92, 80., 0.)])]),
    ("princess_back", &[Line(&[("spine_05", 0., 128., 0.04), ("spine_04", 0., 148., 0.), ("spine_02", 0., 154., 0.), ("pelvis", 0., 146., 0.02), ("thigh_l", 0.1, 172., 0.)])]),
    ("side", &[Line(&[("spine_04", 0., 88., 0.05), ("spine_02", 0., 90., 0.), ("pelvis", 0., 90., 0.), ("thigh_l", 0.12, 90., 0.), ("thigh_l", 0.6, 90., 0.), ("calf_l", 0., 92., 0.), ("calf_l", 0.5, 96., 0.), ("calf_l", 0.92, 96., 0.)])]),
    ("yoke", &[Line(&[("neck_01", 0., 62., -0.035), ("spine_05", 0., 34., 0.03), ("spine_04", 0., 0., 0.045)])]),
    ("bust", &[Line(&[("spine_04", 0., 0., 0.012), ("spine_04", 0., 30., -0.02), ("spine_04", 0., 62., -0.005), ("spine_04", 0., 92., 0.055)])]),
    ("chevron", &[Line(&[("spine_03", 0., 92., 0.05), ("spine_02", 0., 48., 0.05), ("spine_02", 0., 0., -0.05)])]),
    ("basque", &[Line(&[("spine_02", 0., 92., 0.), ("spine_01", 0., 48., 0.02), ("pelvis", 0., 0., -0.03)])]),
    ("waist", &[Ring("spine_02", 0., 0.02, -0.012, 0.)]),
    ("belt", &[Ring("pelvis", 0., 0.045, -0.02, 0.)]),
    ("hips", &[Line(&[("pelvis", 0., 92., 0.06), ("pelvis", 0., 48., 0.), ("pelvis", 0., 14., -0.07)])]),
    ("neck", &[Ring("neck_01", 0., 0.042, -0.03, 0.)]),
    ("collar", &[Ring("neck_01", 0., 0.018, -0.038, 0.)]),
    ("throat", &[Ring("neck_01", 0., 0.072, -0.022, 0.)]),
    ("armhole", &[Ring("upperarm_l", 0.27, 0., 0.045, -90.)]),
    ("sleeve", &[Line(&[("upperarm_l", 0.12, 75., 0.), ("upperarm_l", 0.6, 70., 0.), ("lowerarm_l", 0., 62., 0.), ("lowerarm_l", 0.5, 66., 0.), ("lowerarm_l", 0.94, 78., 0.)])]),
    ("forearm", &[Line(&[("lowerarm_l", 0.08, -20., 0.), ("lowerarm_l", 0.45, 18., 0.), ("lowerarm_l", 0.92, 56., 0.)]), Line(&[("lowerarm_l", 0.08, 150., 0.), ("lowerarm_l", 0.45, 122., 0.), ("lowerarm_l", 0.92, 96., 0.)])]),
    ("elbow", &[Ring("upperarm_l", 0.9, 0., 0.012, 0.), Ring("lowerarm_l", 0.12, 0., 0.012, 0.)]),
    ("cuff", &[Ring("lowerarm_l", 0.7, 0., 0.02, 0.)]),
    ("wrist", &[Ring("lowerarm_l", 0.94, 0., 0., 0.)]),
    ("thigh", &[Ring("thigh_l", 0.24, 0., -0.03, 60.)]),
    ("stocking", &[Ring("thigh_l", 0.38, 0., 0.015, 0.)]),
    ("knee", &[Ring("thigh_l", 0.86, 0., 0.014, 0.), Ring("calf_l", 0.14, 0., 0.014, 0.)]),
    ("kneecap", &[Line(&[("thigh_l", 0.86, 0., 0.), ("thigh_l", 0.95, 34., 0.), ("calf_l", 0.03, 38., 0.), ("calf_l", 0.14, 0., 0.), ("calf_l", 0.03, -38., 0.), ("thigh_l", 0.95, -34., 0.), ("thigh_l", 0.86, 0., 0.)])]),
    ("shin", &[Line(&[("calf_l", 0.14, 0., 0.), ("calf_l", 0.5, 0., 0.), ("calf_l", 0.94, 0., 0.)])]),
    ("calf", &[Ring("calf_l", 0.3, 0., 0.02, 0.)]),
    ("ankle", &[Ring("calf_l", 0.94, 0., 0., 0.)]),
    ("hood", &[Face(0.13, 0.13, 72.)]),
    ("face", &[Face(0.12, 0.105, 52.)]),
    ("crown", &[Over(true, 24., 215.)]),
    ("ears", &[Over(false, -85., 85.)]),
    ("cheeks", &[Line(&[("head", 0., 10., 0.235), ("head", 0., 34., 0.17), ("head", 0., 40., 0.11), ("head", 0., 20., 0.045)])]),
    ("brow", &[One(&[("head", 0., -78., 0.17), ("head", 0., -38., 0.165), ("head", 0., 0., 0.14), ("head", 0., 38., 0.165), ("head", 0., 78., 0.17)])]),
];

/// Several at once: a suit's own, and those of what is worn with it.
const SETS: &[(&str, &[&str])] = &[
    ("suit", &["centre_back", "princess", "princess_back", "side", "bust", "basque", "hips", "neck", "armhole", "sleeve", "wrist", "kneecap", "ankle"]),
    ("bodice", &["princess", "princess_back", "bust", "chevron", "basque", "yoke"]),
    ("sleeves", &["armhole", "sleeve", "forearm", "elbow", "wrist"]),
    ("legs", &["hips", "side", "thigh", "knee", "kneecap", "shin", "ankle"]),
    ("head", &["hood", "crown", "ears", "cheeks"]),
];

/// Whether there is a seam of this name that goes right round the body or a limb.
pub fn is_ring(name: &str) -> bool {
    SEAMS.iter().any(|s| s.0 == name && s.1.iter().all(|s| matches!(s, Ring(..))))
}

pub fn names() -> String {
    let all = |v: Vec<&str>| v.join(", ");
    format!("{}; or sets of them: {}", all(SEAMS.iter().map(|s| s.0).collect()), all(SETS.iter().map(|s| s.0).collect()))
}

/// The seams of these names, on both sides of the body.
pub fn seams(r: &FigureRecipe, asked: &[String]) -> anyhow::Result<Vec<Vec<Look>>> {
    let tall = crate::star_plate::size(r);
    let mut out = Vec::new();
    let mut had: Vec<&str> = Vec::new();
    for a in asked {
        let some: Vec<&str> = SETS.iter().find(|s| s.0 == a).map(|s| s.1.to_vec()).unwrap_or_else(|| vec![a.as_str()]);
        for n in some {
            let Some((name, seams)) = SEAMS.iter().find(|s| s.0 == n) else {
                let all: Vec<&str> = SEAMS.iter().map(|s| s.0).chain(SETS.iter().map(|s| s.0)).collect();
                match nearest(n, &all) { Some(m) => anyhow::bail!("no seam {n:?}; did you mean {m:?}?"), None => anyhow::bail!("no seam {n:?}; there are {}", names()) }
            };
            if had.contains(name) { continue }
            had.push(name);
            let read = |(b, share, round, up): &(&str, f64, f64, f64)| -> anyhow::Result<Read> {
                let mut p = place(&r.bones, &format!("{b}:{share}@{round}"), 0)?;
                p.at[2] += up * tall;
                Ok(p)
            };
            for s in *seams {
                match s {
                    One(p) => out.push(through(&p.iter().map(read).collect::<anyhow::Result<Vec<_>>>()?)),
                    Line(p) => {
                        let l = through(&p.iter().map(read).collect::<anyhow::Result<Vec<_>>>()?);
                        out.extend([other(&l), l]);
                    }
                    Ring(b, share, up, tilt, turn) => {
                        let l = ring(&read(&(b, *share, 0., *up))?, tilt * tall, *turn);
                        if b.ends_with("_l") { out.push(other(&l)) }
                        out.push(l);
                    }
                    Face(up, half, wide) => out.push((0..=48).map(|k| {
                        let (s, c) = (((k % 48) as f64) * 7.5).to_radians().sin_cos();
                        read(&("head", 0., wide * s, up + half * c)).map(|p| { let d = way(p.axis, p.side, wide * s); [p.at[0], p.at[1], p.at[2], d[0], d[1], d[2]] })
                    }).collect::<anyhow::Result<_>>()?),
                    Over(along, from, to) => {
                        let c = read(&("head", 0., 0., 0.13))?.at;
                        out.push((0..=40).map(|k| {
                            let (s, co) = (from + (to - from) * k as f64 / 40.).to_radians().sin_cos();
                            if *along { [c[0], c[1], c[2], 0., -co, s] } else { [c[0], c[1], c[2], s, 0., co] }
                        }).collect());
                    }
                }
            }
        }
    }
    Ok(out)
}
