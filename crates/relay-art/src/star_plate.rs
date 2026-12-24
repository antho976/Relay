//! `f.plate(...)` and `f.armor(...)`: armour that fits the body it is made on. The ready pieces are
//! measured by the bones, so they fit any body with the usual names; each is a plate like one's own,
//! and any word of it can be said again.

use crate::recipe::*;
use crate::rig::check::twin;
use crate::starlib::*;
use starlark::values::{Heap, Value};

/// The ready pieces, in the order they are put on, and whether there is one for each side.
pub const PIECES: &[(&str, bool)] = &[
    ("gorget", false), ("breastplate", false), ("backplate", false), ("plackart", false), ("faulds", false), ("belt", false), ("tasset", true),
    ("rerebrace", true), ("vambrace", true), ("couter", true), ("pauldron", true), ("gauntlet", true), ("fingers", true),
    ("cuisse", true), ("greave", true), ("poleyn", true), ("sabaton", true), ("helm", false), ("mask", false),
];

/// Names for several at once.
const SETS: &[(&str, &[&str])] = &[
    ("full", &["gorget", "breastplate", "backplate", "faulds", "belt", "tasset", "rerebrace", "vambrace", "couter", "pauldron", "gauntlet", "fingers", "cuisse", "greave", "poleyn", "sabaton"]),
    ("torso", &["gorget", "breastplate", "backplate", "faulds", "belt"]),
    ("arms", &["rerebrace", "vambrace", "couter", "pauldron", "gauntlet", "fingers"]),
    ("legs", &["cuisse", "greave", "poleyn", "sabaton"]),
    ("light", &["breastplate", "backplate", "belt", "vambrace", "greave"]),
];

/// The pieces a list of names means, each `_l` and `_r` where there are two, in the order they are put on.
pub fn named(names: &[String]) -> anyhow::Result<Vec<String>> {
    let mut want: Vec<String> = Vec::new();
    for n in names {
        if let Some((_, all)) = SETS.iter().find(|s| s.0 == n) {
            want.extend(all.iter().map(|s| s.to_string()));
            continue;
        }
        let base = n.strip_suffix("_l").or(n.strip_suffix("_r")).unwrap_or(n);
        if !PIECES.iter().any(|p| p.0 == base && (p.1 || base == n)) {
            let all: Vec<&str> = PIECES.iter().map(|p| p.0).chain(SETS.iter().map(|s| s.0)).collect();
            anyhow::bail!("no piece of armour named {n:?}{}. Pieces: {}. Sets: {}", nearest(n, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), PIECES.iter().map(|p| p.0).collect::<Vec<_>>().join(", "), SETS.iter().map(|s| s.0).collect::<Vec<_>>().join(", "));
        }
        want.push(n.clone());
    }
    Ok(PIECES.iter().flat_map(|(p, two)| if *two { vec![format!("{p}_l"), format!("{p}_r")] } else { vec![p.to_string()] })
        .filter(|p| want.iter().any(|w| w == p || p.strip_suffix("_l").or(p.strip_suffix("_r")) == Some(w))).collect())
}

fn blank() -> PlateRecipe {
    PlateRecipe {
        name: String::new(), mat: String::new(), trim: None, along: Vec::new(), up: [0., 0., 1.], face: [0., -1., 0.], arc: 180., reach: [0., 1.], over: Vec::new(), above: Vec::new(),
        out: 0.008, thick: 0.0022, rim: 0.003, top: Vec::new(), low: Vec::new(), wide: Vec::new(), round: 0.012, stiff: 0.6, keel: 0., flutes: 0, flute: 0.003, flare: [0.; 2], bulge: 0.,
        lames: 1, lap: 0.25, hold: [Vec::new(), Vec::new()], rivets: 0, holes: Vec::new(), fine: 0.018, hide: true, after: 0, span: Span::default(),
    }
}

/// A ready piece, its measures those of a body `k` times 1.8 m tall. Several plates for fingers.
pub fn ready(name: &str, k: f64) -> Vec<PlateRecipe> {
    let right = name.ends_with("_r");
    let base = name.strip_suffix("_l").or(name.strip_suffix("_r")).unwrap_or(name);
    let s = |l: &[&str]| -> Vec<String> { l.iter().map(|x| x.to_string()).collect() };
    let h = |l: &[(&str, f64)]| -> Vec<(String, f64)> { l.iter().map(|x| (x.0.to_string(), x.1)).collect() };
    let one = |along: &[&str], over: &[&str], hold: &[(&str, f64)]| PlateRecipe { name: name.to_string(), along: s(along), over: s(over), hold: [h(hold), h(hold)], ..blank() };
    let torso = &["neck_01", "spine_05", "spine_03", "spine_01", "pelvis"];
    let mut out = match base {
        "breastplate" => vec![PlateRecipe { arc: 176., reach: [0.11, 0.86], out: 0.011, top: vec![-0.035, -0.02, 0.012, 0.02], low: vec![0.03, 0.01, 0., 0.], wide: vec![0.6, 0.7, 0.86, 0.99, 1., 1., 1.], stiff: 0.45, keel: 0.012, flare: [0.002, 0.01], round: 0.02, ..one(torso, &["spine", "pelvis", "clavicle"], &[("spine_04", 0.6), ("spine_03", 0.4)]) }],
        "backplate" => vec![PlateRecipe { face: [0., 1., 0.], arc: 176., reach: [0.09, 0.86], out: 0.011, top: vec![-0.01, 0., 0.012, 0.02], low: vec![0.02, 0.01, 0., 0.], wide: vec![0.6, 0.72, 0.88, 0.99, 1., 1., 1.], stiff: 0.62, flare: [0., 0.01], round: 0.02, ..one(torso, &["spine", "pelvis", "clavicle"], &[("spine_04", 0.6), ("spine_03", 0.4)]) }],
        "plackart" => vec![PlateRecipe { arc: 160., reach: [0.45, 0.76], out: 0.003, top: vec![0.09, 0.03, -0.01, -0.03], low: vec![0.02, 0., 0., 0.], stiff: 0.8, keel: 0.006, flare: [0., 0.012], round: 0.015, above: s(&["breastplate"]), ..one(torso, &["spine", "pelvis"], &[("spine_03", 0.5), ("spine_02", 0.5)]) }],
        "gorget" => vec![PlateRecipe { arc: 360., reach: [0.3, 0.86], out: 0.007, stiff: 0.7, flare: [0.004, 0.018], lames: 3, round: 0.004, top: vec![-0.012, 0., 0.004, 0.008], low: vec![0.035, 0.012, 0., 0.01], hold: [h(&[("neck_01", 1.)]), h(&[("spine_05", 1.)])], ..one(&["head+0,.01,0", "neck_01+0,.005,0", "spine_05+0,-.005,0"], &["neck", "spine", "clavicle", "head"], &[("neck_01", 1.)]) }],
        "faulds" => vec![PlateRecipe { arc: 360., reach: [0.12, 0.92], out: 0.012, stiff: 0.85, flare: [0., 0.02], lames: 3, round: 0.006, low: vec![0.012, 0.004, 0., 0.], ..one(&["spine_01+0,0,.02", "pelvis", "pelvis+0,0,-.09"], &["spine", "pelvis", "thigh"], &[("pelvis", 1.)]) }],
        "belt" => vec![PlateRecipe { arc: 360., reach: [0.2, 0.62], out: 0.003, stiff: 0.9, thick: 0.004, round: 0.003, low: vec![0.02, 0.004, 0., 0.], above: s(&["breastplate", "backplate", "plackart", "faulds"]), ..one(&["spine_01+0,0,.03", "pelvis+0,0,.01"], &["spine", "pelvis"], &[("pelvis", 0.6), ("spine_01", 0.4)]) }],
        "tasset" => vec![PlateRecipe { face: [0.42, -0.9, 0.], arc: 110., reach: [0.02, 0.98], out: 0.008, stiff: 0.85, lames: 4, low: vec![0.045, 0.018, 0., 0.], wide: vec![0.9, 1., 1., 0.92, 0.75], round: 0.02, flare: [0., 0.012], above: s(&["faulds", "belt"]), rivets: 3, hold: [h(&[("pelvis", 1.)]), h(&[("thigh_l", 0.8), ("pelvis", 0.2)])], ..one(&["thigh_l+0,0,.03", "thigh_l:0.5"], &["thigh_l", "pelvis"], &[("pelvis", 1.)]) }],
        "pauldron" => vec![PlateRecipe { face: [0.6, -0.08, 0.8], arc: 215., reach: [0.02, 1.], out: 0.012, stiff: 0.85, lames: 5, lap: 0.3, top: vec![0.012, 0., -0.015], low: vec![0.02, 0.006, -0.004], wide: vec![0.72, 0.95, 1., 0.95, 0.85], round: 0.022, bulge: 0.012, flare: [0.012, 0.008], rivets: 2, above: s(&["breastplate", "backplate", "gorget", "rerebrace"]), hold: [h(&[("clavicle_l", 0.75), ("upperarm_l", 0.25)]), h(&[("upperarm_l", 1.)])], ..one(&["clavicle_l:0.35+0,0,-.012", "upperarm_l+0,0,-.008", "upperarm_l:0.52"], &["clavicle_l", "upperarm_l", "spine_05", "spine_04"], &[("upperarm_l", 1.)]) }],
        "rerebrace" => vec![PlateRecipe { face: [0.7, 0., 0.7], arc: 360., reach: [0.42, 0.9], out: 0.006, stiff: 0.7, round: 0.006, ..one(&["upperarm_l", "lowerarm_l"], &["upperarm_l"], &[("upperarm_l", 1.)]) }],
        "couter" => vec![PlateRecipe { face: [0.45, 0.75, 0.45], arc: 285., reach: [0.12, 0.88], out: 0.005, stiff: 0.8, wide: vec![0.5, 0.82, 1., 0.82, 0.5], round: 0.02, bulge: 0.02, keel: 0.009, above: s(&["vambrace", "rerebrace"]), rivets: 0, ..one(&["upperarm_l:0.72", "lowerarm_l", "lowerarm_l:0.28"], &["upperarm_l", "lowerarm_l"], &[("upperarm_l", 0.5), ("lowerarm_l", 0.5)]) }],
        "vambrace" => vec![PlateRecipe { face: [0.7, 0., 0.7], arc: 360., reach: [0.09, 0.92], out: 0.006, stiff: 0.6, flare: [0.005, 0.004], round: 0.006, top: vec![0.012, 0.004, 0.], ..one(&["lowerarm_l", "hand_l"], &["lowerarm_l"], &[("lowerarm_l", 1.)]) }],
        "gauntlet" => vec![
            PlateRecipe { face: [0.7, 0., 0.7], arc: 360., reach: [0.04, 0.96], out: 0.005, stiff: 0.8, flare: [0.022, 0.], round: 0.006, top: vec![0.025, 0.006, 0.], above: s(&["vambrace"]), ..one(&["lowerarm_l:0.7", "hand_l+0,0,-.0"], &["lowerarm_l", "hand_l"], &[("hand_l", 0.7), ("lowerarm_l", 0.3)]) },
            PlateRecipe { name: format!("{name}_back"), face: [0.7, 0.05, 0.7], arc: 165., reach: [0.02, 1.02], out: 0.0035, thick: 0.0016, rim: 0.0014, stiff: 0.55, lames: 4, round: 0.008, fine: 0.009, above: s(&[]), ..one(&["hand_l", "middle_01_l"], &["hand_l", "index_01_l", "middle_01_l", "ring_01_l", "pinky_01_l"], &[("hand_l", 1.)]) },
        ],
        "fingers" => ["index", "middle", "ring", "pinky", "thumb"].iter().flat_map(|f| (1..=3).map(move |i| (f, i))).map(|(f, i)| {
            let bone = format!("{f}_{i:02}_l");
            let thumb = *f == "thumb";
            PlateRecipe { name: format!("{name}_{f}_{i}"), face: if thumb { [0.45, -0.7, 0.5] } else { [0.7, 0., 0.7] }, arc: 210., reach: [if i == 1 { 0.12 } else { 0.02 }, if i == 3 { 0.95 } else { 0.9 }], out: 0.0014, thick: 0.0011, rim: 0.0008, stiff: 0.5, round: 0.004, fine: 0.009, low: vec![0.004, 0.001, 0.], ..one(&[&bone, &format!("{bone}:1")], &[&bone], &[(&bone, 1.)]) }
        }).filter(|p| !p.name.ends_with("thumb_1")).collect(),
        "cuisse" => vec![PlateRecipe { face: [0.5, -1., 0.], arc: 236., reach: [0.24, 0.84], out: 0.008, stiff: 0.65, top: vec![0.03, 0.01, -0.02], round: 0.02, keel: 0.004, wide: vec![0.85, 0.95, 1., 1., 1.], ..one(&["thigh_l", "calf_l"], &["thigh_l"], &[("thigh_l", 1.)]) }],
        "greave" => vec![PlateRecipe { arc: 360., reach: [0.12, 0.9], out: 0.007, stiff: 0.55, flare: [0.006, 0.008], round: 0.006, top: vec![0.02, 0.005, 0.], low: vec![-0.005, 0., 0.006], keel: 0.004, ..one(&["calf_l", "foot_l"], &["calf_l"], &[("calf_l", 1.)]) }],
        "poleyn" => vec![PlateRecipe { face: [0.05, -1., 0.], arc: 232., reach: [0.14, 0.86], out: 0.006, stiff: 0.8, wide: vec![0.5, 0.84, 1., 0.84, 0.5], round: 0.024, bulge: 0.024, keel: 0.01, above: s(&["cuisse", "greave"]), ..one(&["thigh_l:0.78", "calf_l", "calf_l:0.22"], &["thigh_l", "calf_l"], &[("thigh_l", 0.5), ("calf_l", 0.5)]) }],
        "sabaton" => vec![PlateRecipe { face: [0., 0., 1.], up: [0., -1., 0.], arc: 206., reach: [0.12, 1.06], rim: 0.0018, flare: [0., -0.012], out: 0.006, stiff: 0.7, lames: 6, lap: 0.3, round: 0.012, fine: 0.014, keel: 0.003, low: vec![0.015, 0.004, 0.], hold: [h(&[("foot_l", 1.)]), h(&[("ball_l", 1.)])], ..one(&["foot_l+0,-.015,-.058", "ball_l+0,0,.004", "ball_l+0,-.075,-.002"], &["foot_l", "ball_l"], &[("foot_l", 1.)]) }],
        "helm" => vec![PlateRecipe { face: [0., 1., 0.], arc: 360., reach: [0., 128.], out: 0.012, stiff: 0.8, wide: vec![1., 1., 1., 0.99, 0.8, 0.79, 0.82, 0.86], low: vec![0.008, 0.008, 0.008, 0.02], round: 0.02, keel: 0.005, thick: 0.003, above: s(&["mask"]), ..one(&["head+0,-.005,.085"], &["head", "neck"], &[("head", 1.)]) }],
        "mask" => vec![PlateRecipe { arc: 172., reach: [38., 140.], out: 0.004, stiff: 0.3, wide: vec![0.72, 0.95, 1., 0.92, 0.66], round: 0.045, thick: 0.0025, rim: 0.0018, fine: 0.008, ..one(&["head+0,.01,.075"], &["head"], &[("head", 1.)]) }],
        _ => Vec::new(),
    };
    for p in &mut out {
        for x in [&mut p.out, &mut p.thick, &mut p.rim, &mut p.round, &mut p.keel, &mut p.flute, &mut p.bulge, &mut p.fine].into_iter().chain(&mut p.top).chain(&mut p.low).chain(&mut p.flare) { *x *= k }
        // Places from a bone are measured too.
        for a in &mut p.along {
            if let Some((b, off)) = a.split_once('+') { *a = format!("{b}+{}", off.split(',').filter_map(|x| x.trim().parse::<f64>().ok()).map(|x| format!("{}", x * k)).collect::<Vec<_>>().join(",")) }
        }
        // A plate lies on others of its own side.
        let two = |n: &str| PIECES.iter().any(|p| p.0 == n && p.1);
        for a in &mut p.above { if two(a) { a.push_str("_l") } }
    }
    if right { out.iter_mut().for_each(flip) }
    out
}

/// The same plate on the other side. Its own name says already which it is of.
pub fn flip(p: &mut PlateRecipe) {
    let other = |n: &str| twin(n).unwrap_or_else(|| n.to_string());
    for a in &mut p.along {
        let (bone, off) = a.split_once('+').map_or((a.as_str(), None), |(b, o)| (b, Some(o)));
        let (name, share) = bone.split_once(':').map_or((bone, None), |(b, s)| (b, Some(s)));
        let mut n = other(name);
        if let Some(s) = share { n = format!("{n}:{s}") }
        if let Some(o) = off {
            let v: Vec<f64> = o.split(',').filter_map(|x| x.trim().parse().ok()).collect();
            if v.len() == 3 { n = format!("{n}+{},{},{}", -v[0], v[1], v[2]) }
        }
        *a = n;
    }
    p.over.iter_mut().chain(&mut p.above).for_each(|x| *x = other(x));
    p.hold.iter_mut().flatten().for_each(|x| x.0 = other(&x.0));
    (p.face[0], p.up[0]) = (-p.face[0], -p.up[0]);
}

/// How tall a figure is against the usual, by where its head is.
pub fn size(r: &FigureRecipe) -> f64 {
    let at = |n: &str| r.bones.iter().find(|b| b.name == n).and_then(|b| match &b.at { Spot::At(p) => Some(p[2]), _ => None });
    match (&r.human, at("head")) {
        (Some(h), _) => h.height / 1.8,
        (_, Some(z)) if z > 0.1 => z / 1.545,
        _ => 1.,
    }
}

fn numbers<'v>(b: &Bound<'v>, name: &str, heap: Heap<'v>) -> anyhow::Result<Option<Vec<f64>>> {
    given(b, name).map(|v| match num(v, "") { Ok(x) => Ok(vec![x]), Err(_) => list(v, heap, &b.what(name))?.into_iter().map(|x| num(x, &b.what(name))).collect() }).transpose()
}

fn names<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<String>> {
    match v.unpack_str() {
        Some(s) => Ok(vec![s.to_string()]),
        None => list(v, heap, what)?.into_iter().map(|x| x.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{what} should be names"))).collect(),
    }
}

/// `"hand_l"`, `{"upperarm_l": .6, "clavicle_l": .4}`, or two of either: the first lame's and the last's.
fn holds<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<[Vec<(String, f64)>; 2]> {
    let one = |v: Value<'v>| -> anyhow::Result<Vec<(String, f64)>> {
        if let Some(s) = v.unpack_str() { return Ok(vec![(s.to_string(), 1.)]) }
        let Some(d) = starlark::values::dict::DictRef::from_value(v) else { anyhow::bail!("{what} is a bone, {{bone: share}}, or two of them: what the first lame hangs on and what the last does") };
        let all: Vec<(String, f64)> = d.iter().map(|(k, v)| Ok((k.unpack_str().ok_or_else(|| anyhow::anyhow!("{what} has bones for keys"))?.to_string(), num(v, what)?))).collect::<anyhow::Result<_>>()?;
        let sum: f64 = all.iter().map(|x| x.1).sum();
        if sum <= 0. || all.iter().any(|x| x.1 < 0.) { anyhow::bail!("{what}: the shares should add up to 1") }
        Ok(all.into_iter().map(|(b, w)| (b, w / sum)).collect())
    };
    match list(v, heap, what) {
        Ok(two) if v.unpack_str().is_none() && two.len() == 2 && starlark::values::dict::DictRef::from_value(v).is_none() => Ok([one(two[0])?, one(two[1])?]),
        _ => { let x = one(v)?; Ok([x.clone(), x]) }
    }
}

/// What a call gave for an option, if it has such a one.
fn given<'v>(b: &Bound<'v>, name: &str) -> Option<Value<'v>> {
    b.knows(name).then(|| b.get(name)).flatten()
}

/// Says a plate's words again as a call gave them.
pub fn told<'v>(p: &mut PlateRecipe, b: &Bound<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<()> {
    if let Some(v) = given(b, "along") { p.along = names(v, heap, &b.what("along"))? }
    if let Some(v) = given(b, "over") { p.over = names(v, heap, &b.what("over"))? }
    if let Some(v) = given(b, "above") { p.above = names(v, heap, &b.what("above"))? }
    if let Some(v) = given(b, "hold") { p.hold = holds(v, heap, &b.what("hold"))? }
    if given(b, "face").is_some() { p.face = b.v3("face", p.face, heap)? }
    if given(b, "up").is_some() { p.up = b.v3("up", p.up, heap)? }
    if let Some(v) = numbers(b, "reach", heap)? { let [a, z] = v[..] else { anyhow::bail!("{what} `reach` is from and to: shares of its line, or degrees from the pole of a ball") }; p.reach = [a, z] }
    if let Some(v) = numbers(b, "flare", heap)? { p.flare = match v[..] { [a] => [a, a], [a, z] => [a, z], _ => anyhow::bail!("{what} `flare` is how far its ends turn out: (upper, lower)") } }
    for (n, to) in [("top", &mut p.top), ("low", &mut p.low), ("wide", &mut p.wide)] { if let Some(v) = numbers(b, n, heap)? { *to = v } }
    for (n, to, lo, hi) in [
        ("arc", &mut p.arc, 10., 360.), ("out", &mut p.out, 0., 0.5), ("thick", &mut p.thick, 0.0002, 0.1), ("rim", &mut p.rim, 0., 0.05), ("round", &mut p.round, 0., 1.), ("stiff", &mut p.stiff, 0., 1.),
        ("keel", &mut p.keel, -0.2, 0.2), ("flute", &mut p.flute, 0., 0.05), ("bulge", &mut p.bulge, -0.2, 0.3), ("lap", &mut p.lap, 0., 0.8), ("fine", &mut p.fine, 0.002, 0.2),
    ] {
        if given(b, n).is_none() { continue }
        *to = b.f64(n, 0.)?;
        if !(lo..=hi).contains(to) { anyhow::bail!("{what} `{n}` is from {lo} to {hi}, not {to}") }
    }
    for (n, to, hi) in [("flutes", &mut p.flutes, 24), ("lames", &mut p.lames, 24), ("rivets", &mut p.rivets, 60)] {
        if given(b, n).is_some() { *to = b.uint(n, 0, 0)?; if *to > hi { anyhow::bail!("{what} `{n}` is at most {hi}, not {to}") } }
    }
    if let Some(v) = given(b, "holes") {
        p.holes = list(v, heap, &b.what("holes"))?.into_iter().map(|h| vecn::<4>(h, heap, &b.what("holes"))).collect::<anyhow::Result<_>>()?;
    }
    if given(b, "hide").is_some() { p.hide = b.bool("hide", true)? }
    if p.along.is_empty() || p.over.is_empty() || p.hold[0].is_empty() {
        let left: Vec<&str> = [(p.along.is_empty(), "along= (the places its line goes through, such as [\"lowerarm_l\", \"hand_l\"])"), (p.over.is_empty(), "over= (the bones whose skin it covers)"), (p.hold[0].is_empty(), "hold= (the bone it hangs on)")].into_iter().filter(|x| x.0).map(|x| x.1).collect();
        anyhow::bail!("{what}: a plate of your own lacks {}. Ready ones, which need none of it: {}", left.join(" and "), PIECES.iter().map(|p| p.0).collect::<Vec<_>>().join(", "));
    }
    if p.reach[1] <= p.reach[0] { anyhow::bail!("{what} `reach` goes from its upper end to its lower: {} is not below {}", p.reach[1], p.reach[0]) }
    if p.face == [0.; 3] { anyhow::bail!("{what} `face` is the way its middle looks, such as (0, -1, 0) for the front") }
    if p.lames > 1 && !p.holes.is_empty() { anyhow::bail!("{what}: holes= go in a plate of one piece, not of {} lames", p.lames) }
    Ok(())
}

/// The plates a call on a figure adds: ready ones, or one's `own` by its name, and whether on both sides.
pub fn made<'v>(r: &FigureRecipe, b: &Bound<'v>, which: &[String], own: Option<(&str, bool)>, heap: Heap<'v>, what: &str, span: &Span) -> anyhow::Result<Vec<PlateRecipe>> {
    let text = |n: &str| given(b, n).map(|_| b.string(n, "")).transpose();
    let k = size(r);
    let mut out = match own {
        Some((name, both)) => {
            let mut p = PlateRecipe { name: name.to_string(), ..blank() };
            told(&mut p, b, heap, what)?;
            let mut all = vec![p];
            if both {
                let mut q = all[0].clone();
                flip(&mut q);
                q.name = twin(name).unwrap_or_else(|| format!("{name}_2"));
                all.push(q);
            }
            all
        }
        None => {
            let mut all = Vec::new();
            for n in which {
                // The words are of the left one; the right one is it turned over.
                let right = n.ends_with("_r");
                for mut p in ready(n, k) {
                    if right { flip(&mut p) }
                    told(&mut p, b, heap, what)?;
                    if right { flip(&mut p) }
                    all.push(p);
                }
            }
            all
        }
    };
    let (mat, trim) = (b.string("mat", "")?, text("trim")?);
    for p in &mut out {
        if r.plates.iter().any(|o| o.name == p.name) { anyhow::bail!("{what}: {} has a plate named {} already", r.name, p.name) }
        (p.mat, p.trim, p.after, p.span) = (mat.clone(), trim.clone(), r.parts.len(), span.clone());
    }
    Ok(out)
}
