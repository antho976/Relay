//! A clip of one body put on another: bones paired by what they are, whoever named them, each
//! turned as the other's turned from its own rest, the ways the two stand at rest allowed for.

use super::math::{between, inv, norm, qmul, Trs, Q};
use super::{globals, locals, Clip, Figure};
use relay_mesh::math::{add, len, mul, sub, V3};

/// A bone's name in Unreal's words with its side last, from Unreal's, Mixamo's, Blender's or a plain one.
pub fn plain(name: &str) -> String {
    let n = name.rsplit([':', '|']).next().unwrap_or(name);
    let n = n.strip_prefix("mixamorig").unwrap_or(n);
    let mut low = String::new();
    let mut last = ' ';
    for c in n.chars() {
        // LeftArm, left_arm and Left.Arm are the same words.
        if c.is_ascii_uppercase() && last.is_ascii_lowercase() {
            low.push('_');
        }
        low.push(if c.is_ascii_alphanumeric() { c.to_ascii_lowercase() } else { '_' });
        last = c;
    }
    let mut words: Vec<&str> = low.split('_').filter(|w| !w.is_empty()).collect();
    let mut side = "";
    words.retain(|w| match *w {
        "l" | "left" => { side = "_l"; false }
        "r" | "right" => { side = "_r"; false }
        "def" | "bip01" | "bip001" => false,
        _ => true,
    });
    let digits: String = words.iter().flat_map(|w| w.chars()).filter(char::is_ascii_digit).collect();
    let number = digits.parse::<u32>().ok();
    let word: String = words.iter().flat_map(|w| w.chars()).filter(|c| !c.is_ascii_digit()).collect();
    let nth = |base: &str, n: u32| format!("{base}_{n:02}{side}");
    match word.as_str() {
        "hips" | "hip" | "pelvis" | "cog" => "pelvis".into(),
        "spine" | "torso" | "abdomen" | "body" => nth("spine", number.map_or(1, |n| if n == 0 { 1 } else { n })),
        "chest" | "upperchest" | "ribcage" => nth("spine", if word == "chest" { 2 } else { 3 }),
        "neck" => nth("neck", number.unwrap_or(1).max(1)),
        "head" => "head".into(),
        "shoulder" | "clavicle" | "collar" | "collarbone" => format!("clavicle{side}"),
        "arm" | "upperarm" | "uparm" | "armupper" => format!("upperarm{side}"),
        "forearm" | "lowerarm" | "lowarm" | "armlower" | "elbow" => format!("lowerarm{side}"),
        "hand" | "wrist" => format!("hand{side}"),
        "upleg" | "thigh" | "upperleg" | "legupper" => format!("thigh{side}"),
        "leg" | "shin" | "calf" | "lowerleg" | "leglower" | "knee" => format!("calf{side}"),
        "foot" | "ankle" => format!("foot{side}"),
        "toebase" | "toe" | "toes" | "ball" => format!("ball{side}"),
        w => {
            for f in ["thumb", "index", "middle", "ring", "pinky"] {
                if w == f || w == format!("hand{f}") || w == format!("f{f}") {
                    return nth(f, number.unwrap_or(1));
                }
            }
            number.map_or_else(|| format!("{w}{side}"), |n| nth(w, n))
        }
    }
}

/// For each bone of `from`, the one of `to` that is the same: by name, by `map`, by what the
/// names mean, spines and necks spread over each other when one has more bones.
pub fn matched(from: &Figure, to: &Figure, map: &[(String, String)]) -> Vec<Option<usize>> {
    let theirs: Vec<String> = to.joints.iter().map(|j| plain(&j.name)).collect();
    // Sides are paired by where they are when one of the two names them the wrong way round.
    let cross = swapped(from) != swapped(to);
    let across = |n: String| match (cross, n.strip_suffix("_l"), n.strip_suffix("_r")) { (true, Some(b), _) => format!("{b}_r"), (true, _, Some(b)) => format!("{b}_l"), _ => n };
    let ours: Vec<String> = from.joints.iter().map(|j| across(plain(&j.name))).collect();
    let mut out: Vec<Option<usize>> = from.joints.iter().zip(&ours).map(|(j, p)| {
        if let Some((_, t)) = map.iter().find(|(a, _)| *a == j.name) {
            return to.joint(t);
        }
        to.joint(&j.name).filter(|_| !cross).or_else(|| theirs.iter().position(|t| t == p))
    }).collect();
    for run in ["spine_", "neck_"] {
        let run_of = |names: &[String]| -> Vec<usize> { (0..names.len()).filter(|&i| names[i].strip_prefix(run).is_some_and(|r| r.len() == 2)).collect() };
        let (a, b) = (run_of(&ours), run_of(&theirs));
        if a.len() != b.len() && !a.is_empty() && !b.is_empty() && map.is_empty() {
            for (i, &j) in a.iter().enumerate() {
                out[j] = Some(b[((i + 1) * b.len()).div_ceil(a.len()) - 1]);
            }
        }
    }
    out
}

/// How long a body's legs are, or how tall its bones stand when it has none: what steps scale by.
fn reach(f: &Figure, g: &[Trs]) -> f32 {
    let named = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    if let (Some(a), Some(b), Some(c)) = (named("thigh_l"), named("calf_l"), named("foot_l")) {
        return len(sub(g[a].t, g[b].t)) + len(sub(g[b].t, g[c].t));
    }
    let z = g.iter().map(|g| g.t[2]);
    (z.clone().fold(f32::MIN, f32::max) - z.fold(f32::MAX, f32::min)).max(0.01)
}

/// How much larger `to` is for the way it goes: its legs against theirs. Theirs are the bones that
/// move ours, whatever a file calls them: `LeftLeg` is a shin in one and a thigh in the next. Told
/// wrong, a body that kneels floats or sinks by what its hips come down too little or too much.
fn size(from: &Figure, clip: &Clip, to: &Figure, rs: &[Trs], rt: &[Trs], pairs: &[Option<usize>]) -> f32 {
    let named = reach(to, rt) / reach(from, rs);
    let find = |n: &str| to.joints.iter().position(|j| plain(&j.name) == n);
    let ours = [find("thigh_l"), find("calf_l"), find("foot_l")];
    let theirs = ours.map(|j| j.and_then(|j| pairs.iter().position(|p| *p == Some(j))));
    let long = |g: &[Trs], b: [Option<usize>; 3]| Some(len(sub(g[b[0]?].t, g[b[1]?].t)) + len(sub(g[b[1]?].t, g[b[2]?].t)));
    let (Some(a), Some(b)) = (long(rt, ours), long(rs, theirs).filter(|l| *l > 1e-4)) else { return named };
    let legs = a / b;
    let Some(hips) = find("pelvis").and_then(|j| pairs.iter().position(|p| *p == Some(j))).filter(|_| (legs / named - 1.).abs() > 0.03) else { return named };
    // A file may be made to come out right with the other: then its own body leaves the floor as it
    // kneels, and does not once its way is taken as much less as the two differ.
    let low = |g: &[Trs], more: f32| g.iter().map(|b| b.t[2]).fold(f32::MAX, f32::min) + (more - 1.) * (g[hips].t[2] - rs[hips].t[2]);
    let floor = low(rs, 1.);
    let off = |more: f32| {
        let mut d: Vec<f32> = clip.frames.iter().step_by(clip.frames.len().div_ceil(200)).map(|p| (low(&globals(&from.joints, p), more) - floor).abs()).collect();
        d.sort_unstable_by(f32::total_cmp);
        d[d.len() * 4 / 5]
    };
    if off(named / legs) < off(1.) * 0.7 { named } else { legs }
}

/// Which way a body faces at rest, on the ground: where its toes, or the skin of its feet, go from
/// its ankles; none when it has neither.
pub fn ahead(f: &Figure) -> Option<[f32; 2]> {
    let g = globals(&f.joints, &f.rest());
    let mut d = [0f32; 2];
    let feet = super::motion::feet(f);
    // The feet of one on many legs point all round it.
    if feet.len() > 4 { return None }
    for foot in feet {
        let toe = (0..f.joints.len()).filter(|&k| f.joints[k].parent == Some(foot) && plain(&f.joints[k].name).starts_with("ball")).map(|k| g[k].t).next();
        let to = toe.or_else(|| {
            let skin: Vec<V3> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].1 > 0.5 && h[0].0 as usize == foot).map(|(_, p)| *p).collect();
            // The middle of its reach: points crowd where a mesh is fine, not where a foot is long.
            let mid = |k: usize| { let v = skin.iter().map(|p| p[k]); (v.clone().fold(f32::MAX, f32::min) + v.fold(f32::MIN, f32::max)) / 2. };
            (!skin.is_empty()).then(|| [mid(0), mid(1), 0.])
        });
        if let Some(t) = to {
            d = [d[0] + t[0] - g[foot].t[0], d[1] + t[1] - g[foot].t[1]];
        }
    }
    let l = d[0].hypot(d[1]);
    (l > 0.01).then(|| [d[0] / l, d[1] / l])
}

/// Which way its bones named left are, on the ground.
fn left_of(f: &Figure) -> Option<[f32; 2]> {
    let g = globals(&f.joints, &f.rest());
    ["thigh", "upperarm", "foot", "foreleg_upper"].iter().find_map(|n| {
        let at = |side: &str| f.joints.iter().position(|j| plain(&j.name) == plain(&format!("{n}{side}")));
        let d = sub(g[at("_l")?].t, g[at("_r")?].t);
        let l = d[0].hypot(d[1]);
        (l > 1e-3).then(|| [d[0] / l, d[1] / l])
    })
}

/// Whether the bones named left are on its right, as some files have them.
pub fn swapped(f: &Figure) -> bool {
    matches!((ahead(f), left_of(f)), (Some(a), Some(l)) if -a[1] * l[0] + a[0] * l[1] < -0.5)
}

/// How far round Z, in degrees, `from` is turned to face as `to` does; by quarters when near one.
pub fn facing(from: &Figure, to: &Figure) -> f32 {
    let way = |f: &Figure| ahead(f).or_else(|| left_of(f).map(|l| [l[1], -l[0]]));
    let (Some(a), Some(b)) = (way(from), way(to)) else { return 0. };
    let d = (a[0] * b[1] - a[1] * b[0]).atan2(a[0] * b[0] + a[1] * b[1]).to_degrees();
    let q = (d / 90.).round() * 90.;
    if (d - q).abs() < 20. { q } else { d }
}

/// How each of our bones is first turned to stand as theirs does at rest: an arm held out in one
/// body and down in the other. Only limbs are: a back, a neck and a shoulder keep this body's own
/// way of standing, and a foot stays flat, turned out as theirs is.
fn stood(from: &Figure, to: &Figure, rs: &[Trs], rt: &[Trs], by: &[Option<usize>]) -> Vec<Q> {
    let names: Vec<String> = to.joints.iter().map(|j| plain(&j.name)).collect();
    let feet = super::motion::feet(to);
    let mut out = vec![super::math::STILL; to.joints.len()];
    for j in 0..to.joints.len() {
        let n = &names[j];
        let up = to.joints[j].parent;
        if super::check::twin(&to.joints[j].name).is_none() || ["clavicle", "scapula", "ball"].iter().any(|k| n.starts_with(k)) || up.is_some_and(|u| feet.contains(&u)) {
            continue;
        }
        // The way it points: to the longest bone on it that both bodies have.
        let way = by[j].and_then(|i| {
            let k = (0..to.joints.len()).filter(|&k| to.joints[k].parent == Some(j) && by[k].is_some_and(|m| from.joints[m].parent == Some(i))).max_by(|a, b| len(sub(rt[*a].t, rt[j].t)).total_cmp(&len(sub(rt[*b].t, rt[j].t))))?;
            let (mut a, mut b) = (sub(rs[by[k]?].t, rs[i].t), sub(rt[k].t, rt[j].t));
            if feet.contains(&j) {
                (a[2], b[2]) = (0., 0.);
            }
            (len(a) > 1e-4 && len(b) > 1e-4).then(|| between(b, a))
        });
        out[j] = match way {
            Some(q) => q,
            // A hand with no fingers stands as its forearm does; a foot with no toes as it did.
            None if feet.contains(&j) => super::math::STILL,
            None => up.map_or(super::math::STILL, |u| out[u]),
        };
    }
    out
}

/// `clip` of `from` as `to` would do it, at `fps`.
pub fn onto(from: &Figure, clip: &Clip, to: &Figure, fps: f32, map: &[(String, String)]) -> Result<Clip, String> {
    let pairs = matched(from, to, map);
    // The other way: which of theirs moves each of ours. Of a long spine's bones the last to match.
    let mut by: Vec<Option<usize>> = vec![None; to.joints.len()];
    pairs.iter().enumerate().for_each(|(i, p)| if let Some(p) = p { by[*p] = Some(i) });
    // A shorter spine's bones move a longer one's too, a share each.
    for run in ["spine_", "neck_"] {
        let run_of = |f: &Figure| -> Vec<usize> { (0..f.joints.len()).filter(|&i| plain(&f.joints[i].name).strip_prefix(run).is_some_and(|r| r.len() == 2)).collect() };
        let (a, b) = (run_of(from), run_of(to));
        if a.len() < b.len() && !a.is_empty() && map.is_empty() {
            for (i, &j) in b.iter().enumerate() {
                by[j] = Some(a[i * a.len() / b.len()]);
            }
        }
    }
    let hit = by.iter().flatten().count();
    if hit < 2.min(to.joints.len()) || hit * 5 < from.joints.len().min(to.joints.len()) && hit < 8 {
        let some: Vec<&str> = from.joints.iter().take(6).map(|j| j.name.as_str()).collect();
        return Err(format!("only {hit} bones of {} are ones this figure has (its are {}, ...); pair them with map={{\"theirs\": \"ours\"}}", from.name, some.join(", ")));
    }
    let same = from.joints.len() == to.joints.len() && from.joints.iter().zip(&to.joints).all(|(a, b)| a.name == b.name && a.parent == b.parent && len(sub(a.rest.t, b.rest.t)) < 1e-4 && a.rest.r.iter().zip(b.rest.r).map(|(x, y)| x * y).sum::<f32>().abs() > 0.99999);
    let n = ((clip.length() * fps).round() as usize).max(1) + 1;
    let step = clip.length() / (n - 1) as f32;
    let weights = |t: f32| -> Vec<f32> {
        if clip.morphs.is_empty() || to.morphs.is_empty() { return Vec::new() }
        let k = ((t * clip.fps).round() as usize).min(clip.morphs.len() - 1);
        to.morphs.iter().map(|m| from.morphs.iter().position(|x| x.name == m.name).map_or(0., |i| clip.morphs[k][i])).collect()
    };
    let morphs: Vec<Vec<f32>> = if clip.morphs.is_empty() || to.morphs.is_empty() { Vec::new() } else { (0..n).map(|i| weights(i as f32 * step)).collect() };
    if same {
        return Ok(Clip { name: clip.name.clone(), fps, looped: clip.looped, frames: (0..n).map(|i| clip.at(i as f32 * step)).collect(), morphs, ..Clip::default() });
    }
    let (rs, rt) = (globals(&from.joints, &from.rest()), globals(&to.joints, &to.rest()));
    let size = size(from, clip, to, &rs, &rt, &pairs);
    let stand = stood(from, to, &rs, &rt, &by);
    // A foot in a high heel is tipped less than one that is flat, and its toes as it is.
    let feet = if from.pitch == to.pitch { Vec::new() } else { super::motion::feet(to) };
    let shod = |j: usize, q: Q| -> Q {
        if !feet.iter().any(|f| *f == j || to.joints[j].parent == Some(*f)) { return q }
        let yaw = super::whole::yaw_of(q);
        let own = qmul(inv(yaw), q);
        let t = (2. * own[0].atan2(own[3]).to_degrees() + 180.).rem_euclid(360.) - 180.;
        let d = super::feet::shod(t as f64, from.pitch, to.pitch) as f32 - t;
        norm(qmul(yaw, qmul(super::math::axis([1., 0., 0.], d.to_radians()), own)))
    };
    // What high heels give the hips they give while the body is on its feet: on a knee or its seat it is as low as any.
    let low: Vec<usize> = (0..from.joints.len()).filter(|&i| { let n = plain(&from.joints[i].name); n.starts_with("calf_") || n == "pelvis" }).collect();
    let up = reach(from, &rs);
    let less = |gs: &[Trs]| -> f32 {
        if feet.is_empty() || low.is_empty() { return 0. }
        let z = low.iter().map(|i| gs[*i].t[2]).fold(f32::MAX, f32::min) / up;
        let x = ((0.30 - z) / 0.16).clamp(0., 1.);
        (size * from.high - to.high) * x * x * (3. - 2. * x)
    };
    let carrier = |j: usize| to.joints[j].parent.is_none() || plain(&to.joints[j].name) == "pelvis";
    let frames = (0..n).map(|i| {
        let gs = globals(&from.joints, &clip.at(i as f32 * step));
        let mut g: Vec<Trs> = Vec::with_capacity(to.joints.len());
        let less = less(&gs);
        for (j, joint) in to.joints.iter().enumerate() {
            let kept = joint.parent.map_or(joint.rest, |p| g[p].then(&joint.rest));
            g.push(match by[j] {
                None => kept,
                Some(i) => {
                    let turned = shod(j, qmul(gs[i].r, inv(rs[i].r)));
                    let t = if carrier(j) { { let t = add(rt[j].t, mul(sub(gs[i].t, rs[i].t), size)); [t[0], t[1], t[2] + if joint.parent.is_some() { less } else { 0. }] } } else { kept.t };
                    Trs { t, r: norm(qmul(turned, qmul(stand[j], rt[j].r))), s: [1.; 3] }
                }
            });
        }
        locals(&to.joints, &g)
    }).collect();
    Ok(Clip { name: clip.name.clone(), fps, looped: clip.looped, frames, morphs, ..Clip::default() })
}

/// Where the feet of `from` are at a time, for `to` to reach: each foot of ours and its place.
pub fn footing(from: &Figure, clip: &Clip, to: &Figure, map: &[(String, String)]) -> Vec<(usize, Vec<V3>)> {
    let pairs = matched(from, to, map);
    let (rs, rt) = (globals(&from.joints, &from.rest()), globals(&to.joints, &to.rest()));
    let size = size(from, clip, to, &rs, &rt, &pairs);
    let feet: Vec<(usize, usize)> = super::motion::feet(from).into_iter().filter_map(|i| Some((i, pairs[i]?))).collect();
    let g: Vec<Vec<Trs>> = clip.frames.iter().map(|p| globals(&from.joints, p)).collect();
    feet.into_iter().map(|(i, j)| (j, g.iter().map(|g| add(rt[j].t, mul(sub(g[i].t, rs[i].t), size))).collect())).collect()
}

/// When the feet of `to` stand by when those of `from` do, in `n` frames at `fps`, and how fast the
/// ground goes by for legs so long.
pub fn standing(from: &Figure, clip: &Clip, to: &Figure, fps: f32, n: usize, map: &[(String, String)]) -> (Vec<super::feet::Stand>, [f32; 3]) {
    let pairs = matched(from, to, map);
    let rest = globals(&from.joints, &from.rest());
    let size = size(from, clip, to, &rest, &globals(&to.joints, &to.rest()), &pairs);
    let (stands, way) = super::motion::stands(from, clip, true);
    let last = clip.frames.len() - 1;
    let of = |i: usize| if i == last { n - 1 } else { ((i as f32 / clip.fps * fps).round() as usize).min(n - 1) };
    let frames: Vec<Vec<Trs>> = clip.frames.iter().map(|p| globals(&from.joints, p)).collect();
    let out = stands.into_iter().filter_map(|s| {
        let sole = super::motion::soles(from, s.foot, &rest, f32::MAX, 200);
        let low = |g: &[Trs]| sole.iter().map(|(j, p)| g[*j].point(*p)[2]).fold(f32::MAX, f32::min);
        let floor = low(&rest);
        let high: Vec<f32> = frames.iter().map(|g| (low(g) - floor) * size).collect();
        let runs = s.runs.into_iter().map(|(a, b)| (of(a), of(b))).filter(|(a, b)| a < b).collect();
        Some(super::feet::Stand { foot: pairs[s.foot]?, runs, high: (0..n).map(|i| { let t = (i as f32 / fps * clip.fps).min(last as f32); let k = (t.floor() as usize).min(last.saturating_sub(1)); let b = high[(k + 1).min(last)]; high[k] + (b - high[k]) * (t - k as f32) }).collect() })
    }).collect();
    (out, [way[0] * size, way[1] * size, way[2]])
}

#[cfg(test)]
mod tests {
    use super::plain;

    #[test]
    fn names_mean_the_same() {
        for (a, b) in [("mixamorig:LeftArm", "upperarm_l"), ("mixamorig:LeftForeArm", "lowerarm_l"), ("mixamorig:Hips", "pelvis"), ("mixamorig:RightUpLeg", "thigh_r"), ("mixamorig:LeftHandIndex2", "index_02_l"), ("Foot.L", "foot_l"), ("UpperArm.R", "upperarm_r"), ("Shin.L", "calf_l"), ("spine_03", "spine_03"), ("index_01_l", "index_01_l"), ("ball_r", "ball_r"), ("DEF-forearm.L", "lowerarm_l"), ("Head", "head"), ("tail_04", "tail_04"), ("thigh_twist_01_l", "thightwist_01_l")] {
            assert_eq!(plain(a), b, "{a}");
        }
    }
}
