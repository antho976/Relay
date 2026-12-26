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
    ("full", &["gorget", "breastplate", "backplate", "plackart", "faulds", "tasset", "rerebrace", "vambrace", "couter", "pauldron", "gauntlet", "fingers", "cuisse", "greave", "poleyn", "sabaton"]),
    ("torso", &["gorget", "breastplate", "backplate", "plackart", "faulds", "belt"]),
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
        out: 0.008, thick: 0.0022, rim: 0.003, top: Vec::new(), low: Vec::new(), wide: Vec::new(), round: 0.012, stiff: 0.6, keel: 0., flutes: 0, flute: 0.003, flare: [0.; 2], bulge: 0., full: 0.5,
        lames: 1, lap: 0.25, yoke: 0., cap: 0., hold: [Vec::new(), Vec::new()], rivets: 0, head: "dome".into(), border: 0., step: 0.0012, roped: 0., every: false, cusp: 0., wing: [0.; 3], dome: [0.; 2], hang: false, helm: None, straps: None, holes: Vec::new(), fine: 0.011, hide: true, after: 0, span: Span::default(),
    }
}

/// What covers an elbow or a knee: a cop that goes with both bones by half, and a lame above and one below it that slide in under
/// it, each long enough to be there still when the joint is bent all the way: a quarter of it opens at each of the four.
fn joint(name: &str, bones: &[&str; 2], under: &[&str], cop: PlateRecipe) -> Vec<PlateRecipe> {
    let (a, b) = (bones[0], bones[1]);
    let (base, side) = name.split_at(name.len() - 2);
    let along = vec![format!("{a}:0.72"), b.to_string(), format!("{b}:0.28")];
    let over = vec![a.to_string(), b.to_string()];
    let hold = |x: f64| -> [Vec<(String, f64)>; 2] { let h = vec![(a.to_string(), 1. - x), (b.to_string(), x)]; [h.clone(), h] };
    let ball = cop.bulge * 1.4;
    let lame = |n: &str, reach: [f64; 2], x: f64| PlateRecipe {
        dome: if x < 0.5 { [0., ball] } else { [ball, 0.] },
        name: format!("{base}_{n}{side}"), face: cop.face, arc: cop.arc - 6., reach, out: cop.out - 0.0035, stiff: 0.8, round: 0.012, bulge: 0.004, along: along.clone(), over: over.clone(), hold: hold(x),
        above: under.iter().map(|s| s.to_string()).collect(), ..blank()
    };
    let mut on: Vec<String> = under.iter().map(|s| s.to_string()).collect();
    on.extend(["up", "low"].map(|n| format!("{base}_{n}_l")));
    vec![
        lame("up", [0.03, 0.495], 0.25), lame("low", [0.505, 0.97], 0.75),
        PlateRecipe { name: name.to_string(), along: along.clone(), over: over.clone(), hold: hold(0.5), above: on, reach: [0.27, 0.73], stiff: 0.8, round: 0.018, keel: 0.012, border: 0.006, rivets: 0, fine: 0.007, ..cop },
    ]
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
        "breastplate" => vec![PlateRecipe { arc: 176., reach: [0.11, 0.86], out: 0.011, top: vec![-0.035, -0.02, 0.012, 0.02], low: vec![0.03, 0.01, 0., 0.], wide: vec![0.6, 0.7, 0.86, 0.99, 1., 1., 1.], stiff: 0.45, keel: 0.018, bulge: 0.022, full: 0.7, flare: [0.006, 0.01], round: 0.02, border: 0.012, rim: 0.0042, ..one(torso, &["spine", "pelvis", "clavicle"], &[("spine_04", 0.6), ("spine_03", 0.4)]) }],
        "backplate" => vec![PlateRecipe { face: [0., 1., 0.], arc: 176., reach: [0.09, 0.86], out: 0.011, top: vec![-0.01, 0., 0.012, 0.02], low: vec![0.02, 0.01, 0., 0.], wide: vec![0.6, 0.72, 0.88, 0.99, 1., 1., 1.], stiff: 0.62, flare: [0., 0.01], round: 0.02, border: 0.012, rim: 0.0036, ..one(torso, &["spine", "pelvis", "clavicle"], &[("spine_04", 0.6), ("spine_03", 0.4)]) }],
        "plackart" => vec![PlateRecipe { arc: 168., reach: [0.50, 0.80], out: 0.0022, top: vec![0.10, 0.045, 0.012, -0.012, -0.03], low: vec![0.01, 0., 0., 0.], stiff: 0.7, keel: 0.002, flare: [0., 0.008], round: 0.012, border: 0.009, rivets: 0, fine: 0.009, above: s(&["breastplate"]), ..one(torso, &["spine", "pelvis"], &[("spine_03", 0.5), ("spine_02", 0.5)]) }],
        // A collar of narrow lames that stands round the neck, and over its foot a plate for the chest and one for the back, which lie on them
        // and on the shoulders and meet on top of those, hinged on the one side and shut with a turning pin on the other.
        "gorget" => {
            let yoke = |n: &str, y: f64, reach: [f64; 2], out: f64, above: &[&str]| PlateRecipe {
                name: n.to_string(), face: [0., y, 0.], up: [0., -0.13, 1.], arc: 181., reach, out, stiff: 0.3, round: 0.02, border: 0.010, rim: 0.0036, flare: [0.004, 0.002], wide: vec![1., 1., 0.98, 0.88, 0.70], top: vec![if y < 0. { -0.012 } else { 0. }, if y < 0. { -0.011 } else { 0. }, -0.008, -0.014], low: vec![0.022, 0.010, -0.050, -0.100], above: s(above),
                ..one(&["neck_01+0,-.01,-.075"], &["neck", "spine", "clavicle"], &[("spine_05", 1.)])
            };
            vec![
                PlateRecipe { name: "gorget_neck".into(), above: s(&["breastplate", "backplate"]), arc: 360., reach: [-0.12, 1.05], out: 0.006, stiff: 0.8, flare: [0.007, 0.], lames: 3, lap: 0.35, round: 0.004, rivets: 5, top: vec![-0.012, -0.004, 0.002, 0.004], hold: [h(&[("neck_01", 1.)]), h(&[("spine_05", 1.)])], ..one(&["head+0,.01,-.005", "neck_01+0,.005,-.03"], &["neck", "spine", "clavicle"], &[("neck_01", 1.)]) },
                yoke("gorget_back", 1., [47., 90.], 0.006, &["breastplate", "backplate", "gorget_neck"]),
                yoke("gorget", -1., [42., 90.], 0.005, &["breastplate", "backplate", "gorget_neck", "gorget_back"]),
            ]
        }
        // Hollow over the seat, whose muscle stands out as a leg goes back.
        "faulds" => [("faulds_back", 1., 184.), ("faulds", -1., 196.)].iter().map(|(n, y, arc)| PlateRecipe { name: n.to_string(), face: [0., *y, 0.], arc: *arc, reach: [0.10, 0.76], out: if *y < 0. { 0.013 } else { 0.014 }, stiff: 0.85, flare: [0., 0.02], bulge: if *y < 0. { 0. } else { 0.007 }, full: if *y < 0. { 0.5 } else { 0.64 }, lames: 3, cusp: if *y < 0. { 0.006 } else { 0. }, round: 0.008, top: vec![0., 0.012, 0.03, 0.034], low: vec![0.012, 0.004, 0., 0.], hang: true, hide: false, ..one(&["spine_01+0,0,.02", "pelvis", "pelvis+0,0,-.09"], &["spine", "pelvis", "thigh"], &[("pelvis", 1.)]) }).collect(),
        "belt" => vec![PlateRecipe { arc: 360., reach: [0.24, 0.58], out: 0.0015, stiff: 0.9, thick: 0.0014, round: 0.003, above: s(&["breastplate", "backplate", "plackart", "faulds", "faulds_back"]), ..one(&["spine_01+0,0,.03", "pelvis+0,0,.01"], &["spine", "pelvis"], &[("pelvis", 0.6), ("spine_01", 0.4)]) }],
        "tasset" => vec![PlateRecipe { face: [0.42, -0.9, 0.], arc: 112., reach: [0., 0.96], out: 0.008, stiff: 0.9, lames: 4, low: vec![0.014, 0.011, 0.004, 0.], wide: vec![0.88, 0.96, 1., 1., 0.97], round: 0.016, flare: [0., 0.012], above: s(&["faulds", "belt"]), rivets: 3, hang: true, hide: false, hold: [h(&[("pelvis", 1.)]), h(&[("thigh_l", 0.8), ("pelvis", 0.2)])], ..one(&["thigh_l+0,0,.004", "thigh_l:0.5"], &["thigh_l", "pelvis"], &[("pelvis", 1.)]) }],
        // It ends short of the collar: over that it would stand up beside the face.
        "pauldron" => vec![PlateRecipe { face: [0.6, 0.0, 0.8], arc: 218., reach: [0.18, 1.], out: 0.012, stiff: 0.85, lames: 5, lap: 0.42, top: vec![0.008, 0., -0.02, -0.05], low: vec![0.02, 0.006, -0.004], wide: vec![0.88, 0.96, 0.93, 0.84, 0.76], round: 0.004, bulge: 0.012, flare: [0.003, 0.008], rivets: 2, cusp: 0.006, above: s(&["breastplate", "backplate", "gorget_back", "gorget", "rerebrace"]), hold: [h(&[("clavicle_l", 0.75), ("upperarm_l", 0.25)]), h(&[("upperarm_l", 1.)])], ..one(&["clavicle_l:0.35+0,0,-.012", "upperarm_l+0,0,-.008", "upperarm_l:0.52"], &["clavicle_l", "upperarm_l", "spine_05", "spine_04"], &[("upperarm_l", 1.)]) }],
        // Open on the inner side, where it would go into the breastplate as the arm hangs.
        "rerebrace" => vec![PlateRecipe { face: [0.7, 0., 0.7], arc: 250., reach: [0.46, 0.9], out: 0.0048, stiff: 0.7, round: 0.006, border: 0.007, ..one(&["upperarm_l", "lowerarm_l"], &["upperarm_l"], &[("upperarm_l", 1.)]) }],
        "couter" => joint(name, &["upperarm_l", "lowerarm_l"], &["vambrace", "rerebrace"], PlateRecipe { face: [0.45, 0.75, 0.45], arc: 230., out: 0.007, wide: vec![0.55, 0.86, 1., 0.86, 0.55], bulge: 0.009, wing: [0.017, 0.016, 0.005], ..blank() }),
        "vambrace" => vec![PlateRecipe { face: [0.7, 0., 0.7], arc: 360., reach: [0.09, 0.92], out: 0.006, stiff: 0.6, flare: [0.005, 0.004], round: 0.006, border: 0.007, top: vec![0.012, 0.004, 0.], ..one(&["lowerarm_l", "hand_l"], &["lowerarm_l"], &[("lowerarm_l", 1.)]) }],
        "gauntlet" => vec![
            // Narrow lames go round the wrist under the cuff and turn with the hand: no glove is seen between the two however it bends.
            PlateRecipe { name: format!("{name}_wrist"), face: [0.7, 0., 0.7], arc: 322., reach: [0., 1.], out: 0.0042, thick: 0.0014, rim: 0.0012, stiff: 0.85, lames: 4, lap: 0.85, round: 0.003, fine: 0.009, rivets: 0, hold: [h(&[("lowerarm_l", 0.9), ("hand_l", 0.1)]), h(&[("hand_l", 1.)])], ..one(&["lowerarm_l:0.86", "hand_l", "hand_l:0.26"], &["lowerarm_l", "hand_l"], &[("hand_l", 1.)]) },
            PlateRecipe { face: [0.7, 0., 0.7], arc: 336., reach: [0.0, 0.94], out: 0.0088, stiff: 0.8, flare: [0.026, 0.], round: 0.006, border: 0.006, top: vec![0.03, 0.008, 0.], above: vec!["vambrace".into(), "gauntlet_l_wrist".into()], ..one(&["lowerarm_l:0.58", "hand_l+0,0,-.0"], &["lowerarm_l", "hand_l"], &[("hand_l", 0.12), ("lowerarm_l", 0.88)]) },
            PlateRecipe { name: format!("{name}_back"), face: [0.7, 0.05, 0.7], arc: 188., reach: [0.03, 1.03], out: 0.0035, thick: 0.0016, rim: 0.0014, stiff: 0.85, keel: 0.0015, lames: 4, low: vec![0., -0.002, -0.008, -0.018], round: 0.008, fine: 0.006, above: ["index", "middle", "ring", "pinky"].map(|f| format!("fingers_l_{f}_1")).into_iter().chain(["gauntlet_l_wrist".to_string()]).collect(), ..one(&["hand_l", "middle_01_l"], &["hand_l", "index_01_l", "middle_01_l", "ring_01_l", "pinky_01_l"], &[("hand_l", 1.)]) },
        ],
        "fingers" => {
            // A scale over each bone of a finger, whose upper end is a ball about the knuckle there: it turns under the lip of the one
            // before it, or of the plate on the back of the hand, and nothing opens however far the finger closes.
            let mut all = Vec::new();
            for f in ["index", "middle", "ring", "pinky", "thumb"] {
                let thumb = f == "thumb";
                let face = if thumb { [0.45, -0.7, 0.5] } else { [0.7, 0., 0.7] };
                let bone = |i: u32| format!("{f}_{i:02}_l");
                for i in if thumb { 2 } else { 1 }..=3 {
                    let b = bone(i);
                    let last = i == 3;
                    all.push(PlateRecipe {
                        name: format!("{name}_{f}_{i}"), face, thick: 0.001, rim: 0.0009, stiff: 0.6, round: 0.003, fine: 0.0036, arc: 168., cap: 80., reach: [-0.28, if last { 1.04 } else { 1.03 }],
                        // Each clear of the next one's ball.
                        out: 0.0012 + 0.0004 * (3 - i) as f64, flare: [0., if last { 0. } else { 0.0014 }], keel: 0.0008,
                        low: if last { vec![0.004, 0.001, -0.003] } else { vec![0.0012, 0.0004, -0.001] }, wide: if last { vec![1., 1., 1., 0.96, 0.78] } else { vec![] },
                        along: s(&[&b, &format!("{b}:1")]), over: s(&[&b]), hold: [h(&[(&b, 1.)]), h(&[(&b, 1.)])], ..blank()
                    });
                }
            }
            all
        }
        "cuisse" => vec![PlateRecipe { face: [0.5, -1., 0.], arc: 236., reach: [0.24, 0.84], out: 0.008, stiff: 0.65, top: vec![0.03, 0.01, -0.02], round: 0.02, keel: 0.005, border: 0.009, wide: vec![0.85, 0.95, 1., 1., 1.], ..one(&["thigh_l", "calf_l"], &["thigh_l"], &[("thigh_l", 1.)]) }],
        "greave" => vec![PlateRecipe { arc: 360., reach: [0.12, 0.9], out: 0.007, stiff: 0.55, flare: [0.006, 0.008], round: 0.006, border: 0.008, top: vec![0.02, 0.005, 0.], low: vec![-0.005, 0., 0.006], keel: 0.004, ..one(&["calf_l", "foot_l"], &["calf_l"], &[("calf_l", 1.)]) }],
        "poleyn" => joint(name, &["thigh_l", "calf_l"], &["cuisse", "greave"], PlateRecipe { face: [0.05, -1., 0.], arc: 210., out: 0.008, wide: vec![0.6, 0.88, 1., 0.88, 0.6], bulge: 0.012, wing: [0.021, 0.02, 0.006], ..blank() }),
        "sabaton" => vec![PlateRecipe { face: [0., 0., 1.], up: [0., -1., 0.], arc: 206., reach: [0.12, 1.], rim: 0.0018, flare: [0., 0.002], out: 0.0105, stiff: 0.7, lames: 10, lap: 0.3, thick: 0.0014, round: 0.012, fine: 0.009, keel: 0.003, cusp: 0.004, low: vec![0.006, 0.003, 0.], hold: [h(&[("foot_l", 1.)]), h(&[("ball_l", 1.)])], ..one(&["foot_l+0,-.015,-.058", "ball_l+0,0,.004", "ball_l+0,-.058,0", "ball_l+0,-.086,-.010", "ball_l+0,-.098,-.028"], &["foot_l", "ball_l"], &[("foot_l", 1.)]) }],
        "helm" => vec![PlateRecipe { face: [0., 1., 0.], arc: 360., reach: [0., 128.], out: 0.012, stiff: 0.8, wide: vec![1., 1., 1., 0.99, 0.8, 0.79, 0.82, 0.86], low: vec![0.008, 0.008, 0.008, 0.02], round: 0.02, keel: 0.005, thick: 0.003, above: s(&["mask"]), ..one(&["head+0,-.005,.085"], &["head", "neck"], &[("head", 1.)]) }],
        "mask" => vec![PlateRecipe { arc: 172., reach: [38., 140.], out: 0.004, stiff: 0.3, wide: vec![0.72, 0.95, 1., 0.92, 0.66], round: 0.045, thick: 0.0025, rim: 0.0018, fine: 0.008, ..one(&["head+0,.01,.075"], &["head"], &[("head", 1.)]) }],
        _ => Vec::new(),
    };
    for p in &mut out {
        for x in [&mut p.out, &mut p.thick, &mut p.rim, &mut p.round, &mut p.keel, &mut p.flute, &mut p.bulge, &mut p.fine, &mut p.border, &mut p.step, &mut p.cusp].into_iter().chain(&mut p.top).chain(&mut p.low).chain(&mut p.flare).chain(&mut p.wing).chain(&mut p.dome) { *x *= k }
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

/// Each after those it lies over, whichever was asked for first.
pub fn order(plates: &mut Vec<PlateRecipe>) {
    let mut left = std::mem::take(plates);
    while !left.is_empty() {
        let i = left.iter().position(|p| !left.iter().any(|o| o.name != p.name && p.above.contains(&o.name))).unwrap_or(0);
        plates.push(left.remove(i));
    }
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
        ("keel", &mut p.keel, -0.2, 0.2), ("flute", &mut p.flute, 0., 0.05), ("bulge", &mut p.bulge, -0.2, 0.3), ("full", &mut p.full, 0.1, 0.9), ("lap", &mut p.lap, 0., 0.8), ("fine", &mut p.fine, 0.002, 0.2),
        ("border", &mut p.border, 0., 0.2), ("step", &mut p.step, -0.01, 0.01), ("roped", &mut p.roped, 0., 0.6), ("cusp", &mut p.cusp, 0., 0.05),
        ("yoke", &mut p.yoke, 0., 0.9), ("cap", &mut p.cap, 0., 88.),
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
    if let Some(v) = numbers(b, "wing", heap)? { p.wing = match v[..] { [t] => [t, t * 0.8, t * 0.5], [t, w] => [t, w, w * 0.6], [t, w, o] => [t, w, o], _ => anyhow::bail!("{what} `wing` is how much taller, broader and farther out the side that looks away from the body fans, metres: (.03, .025, .015)") } }
    if given(b, "head").is_some() {
        p.head = b.string("head", "dome")?;
        if !["dome", "flat", "rose"].contains(&p.head.as_str()) { anyhow::bail!("{what} `head` is what its rivets look like: dome, flat or rose, not {:?}", p.head) }
    }
    if given(b, "hang").is_some() { p.hang = b.bool("hang", true)? }
    if given(b, "every").is_some() { p.every = b.bool("every", true)? }
    // What lifts shows what is under it.
    if p.hang { p.hide = false }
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

/// Whether a ready piece is closed with straps of its own.
fn strapped(name: &str) -> bool {
    matches!(name.strip_suffix("_l").or(name.strip_suffix("_r")).unwrap_or(name), "breastplate" | "backplate" | "cuisse" | "greave" | "vambrace" | "rerebrace" | "pauldron" | "tasset" | "belt" | "gorget")
}

/// `helmet()`: the plates of a helmet of a kind, each put on over the one before.
pub fn helmet<'v>(r: &FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: &Span) -> anyhow::Result<Vec<PlateRecipe>> {
    use crate::forge::helm;
    let kind = b.string("kind", "armet")?;
    if !helm::KINDS.contains(&kind.as_str()) { anyhow::bail!("no kind of helmet named {kind:?}{}. Kinds: {}", nearest(&kind, helm::KINDS).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), helm::KINDS.join(", ")) }
    let open = b.f64("open", 0.)?;
    if !(0. ..=60.).contains(&open) { anyhow::bail!("helmet() `open` is how many degrees its visor is turned up, 0 to 60, not {open}") }
    let has = helm::plates(&kind).iter().any(|p| helm::turns(&kind, p));
    if open > 0. && !has { anyhow::bail!("a {kind} has no visor to open; an armet, a sallet and a bascinet have") }
    let (mat, trim) = (b.string("mat", "")?, b.get("trim").is_some().then(|| b.string("trim", "")).transpose()?);
    let k = size(r);
    let skull = "helmet".to_string();
    helm::plates(&kind).into_iter().map(|part| {
        let turns = helm::turns(&kind, part);
        let mut p = PlateRecipe {
            name: if part.is_empty() { skull.clone() } else if turns { "visor".into() } else { format!("helmet_{part}") },
            along: vec!["head".into()], over: vec!["head".into(), "neck".into()], hold: [vec![("head".into(), 1.)], vec![("head".into(), 1.)]],
            thick: 0.0022 * k, rim: 0.0026 * k, border: 0.007 * k, fine: 0.006 * k, rivets: if turns { 0 } else { 9 }, helm: Some((kind.clone(), part.into(), if turns { open } else { 0. })), ..blank()
        };
        told(&mut p, b, heap, "helmet()")?;
        if r.plates.iter().any(|o| o.name == p.name) { anyhow::bail!("{} has a helmet on already", r.name) }
        (p.mat, p.trim, p.after, p.span) = (mat.clone(), trim.clone(), r.parts.len(), span.clone());
        Ok(p)
    }).collect()
}

/// Leather gloves and shoes under gauntlets and sabatons, where hands and feet are bare.
pub fn beneath(r: &mut FigureRecipe, b: &Bound, which: &[String], span: &Span) -> anyhow::Result<()> {
    if which.is_empty() || b.knows("under") && !b.bool("under", true)? { return Ok(()) }
    let mat = if given(b, "strap").is_some() { b.string("strap", "")? } else { "Strap".into() };
    // Their thread and buckles are of what the armour is of: a recipe has nothing more to name and to paint.
    let metal = if given(b, "trim").is_some() { b.string("trim", "")? } else { b.string("mat", "")? };
    let (metal, thread) = (Some(metal).filter(|m| !m.is_empty()), Some(mat.clone()));
    let has = |n: &[&str]| which.iter().any(|w| n.iter().any(|n| w.starts_with(n)));
    let own = |n: &str| r.bones.iter().any(|b| b.name.starts_with(n)) || r.human.is_some();
    // Seen in the gaps between lames alone: half as fine as those worn for themselves.
    if r.gloves.is_empty() && has(&["gauntlet", "fingers"]) && own("hand_") {
        r.gloves.push(GlovesRecipe { kind: "fitted".into(), mat: mat.clone(), trim: None, lining: None, metal: metal.clone(), thread: thread.clone(), cuff: None, flare: None, thick: None, fingers: None, straps: None, pads: None, stitch: true, tuck: None, hide: true, fine: 0.5, after: r.parts.len(), span: span.clone() });
    }
    if r.shoes.is_empty() && has(&["sabaton"]) && own("foot_") {
        r.shoes.push(ShoesRecipe { kind: "turnshoe".into(), mat, trim: None, under: None, post: None, shape: None, platform: None, lining: None, lace: None, metal: metal.clone(), thread: thread.clone(), high: None, sole: None, heel: None, toe: None, ahead: None, loose: None, slouch: None, cuff: None, laces: None, straps: None, cap: None, lugs: None, stitch: true, lift: None, tuck: None, hide: true, fine: 0.5, after: r.parts.len(), span: span.clone() });
    }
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
                    let was = p.clone();
                    told(&mut p, b, heap, what)?;
                    // A word for a whole suit is of its great plates: a scale, or a lame of a foot, has it as far as it is large enough for it.
                    if which.len() > 1 && was.thick < 0.0018 * k {
                        p.flutes = 0;
                        for (x, was, least) in [(&mut p.rim, was.rim, 0.), (&mut p.thick, was.thick, 0.), (&mut p.cusp, was.cusp, 0.002 * k), (&mut p.keel, was.keel, 0.002 * k), (&mut p.border, was.border, 0.004 * k), (&mut p.out, was.out, 0.002 * k)] { *x = x.min(was.max(least) * 1.6) }
                    }
                    // A gorget's words are of the two plates that lie on the shoulders; how many lames it has, and its metal, of its collar too.
                    match p.name.as_str() {
                        "gorget_neck" => { let own = p.clone(); p = PlateRecipe { lames: own.lames, thick: own.thick, rim: own.rim.min(was.rim * 1.6), roped: own.roped, every: own.every, head: own.head, ..was } }
                        "gorget" | "gorget_back" => { (p.face, p.arc, p.lames) = (was.face, was.arc, 1); if p.name == "gorget_back" { p.keel = 0. } }
                        _ => {}
                    }
                    if right { flip(&mut p) }
                    all.push(p);
                }
            }
            all
        }
    };
    let (mat, trim) = (b.string("mat", "")?, text("trim")?);
    let many = match given(b, "straps") { None => None, Some(v) => Some(match v.unpack_bool() { Some(yes) => yes as u32 * 2, None => b.uint("straps", 0, 0)? }) };
    if many.is_some_and(|n| n > 12) { anyhow::bail!("{what} `straps` is at most 12") }
    let strap = if given(b, "strap").is_some() { b.string("strap", "")? } else { "Strap".into() };
    let backed = out.iter().chain(&r.plates).any(|p| p.name == "backplate");
    // What guards an arm under a gauntlet's cuff ends well inside that, without a lip: both have the wrist to go round.
    let cuffed: Vec<String> = out.iter().filter_map(|p| p.name.strip_prefix("gauntlet_").filter(|s| s.len() == 1).map(|s| format!("vambrace_{s}"))).collect();
    for p in out.iter_mut().filter(|p| cuffed.contains(&p.name) && !(b.knows("reach") && b.get("reach").is_some())) { (p.reach[1], p.flare[1]) = (0.66, 0.) }
    let alone = out.len() == 1;
    for p in &mut out {
        // One's own that is open at its back and lies on no other plate would hold on to nothing.
        let open = own.is_some() && p.along.len() > 1 && p.above.is_empty() && !p.hang && (100. ..300.).contains(&p.arc);
        if many.unwrap_or((open || strapped(&p.name)) as u32) > 0 && (own.is_some() || strapped(&p.name)) { p.straps = Some(Strapped { mat: strap.clone(), many: many.unwrap_or(2), alone: !backed }) }
        if r.plates.iter().any(|o| o.name == p.name) { anyhow::bail!("{what}: {} has a plate named {} already: leave it out of armor(), without=[{:?}], and make it here", r.name, p.name, p.name) }
        (p.mat, p.trim, p.after, p.span) = (mat.clone(), trim.clone(), r.parts.len(), span.clone());
        // What holds the halves of a gorget together is of metal.
        if let (true, Some(s)) = (p.name == "gorget", &mut p.straps) { s.mat = trim.clone().unwrap_or_else(|| mat.clone()) }
        // A belt is of what it was asked in; one that comes with a set of plates is leather as their straps are.
        if let (true, Some(s)) = (p.name == "belt", &mut p.straps) { if alone { s.mat.clone_from(&mat) } else { p.mat.clone_from(&s.mat) } }
    }
    Ok(out)
}
