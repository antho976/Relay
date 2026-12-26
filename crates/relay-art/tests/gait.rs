//! Walks and runs held to what bodies do: measured here from the bones and the skin, not by the tool's own checks.

use relay_art::check::Severity;
use relay_art::engine::Engine;
use relay_art::rig::math::{inv, qmul, turn, Q};
use relay_art::rig::motion::measure;
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::math::{dot, len, sub, unit, V3};
use std::sync::Arc;

const BODY: &str = "f = Figure('SK_A')\nf.human(masc=.8, tris=6000)\nf.done()\n";

fn one(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{BODY}{text}")).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure
}
fn clip<'a>(f: &'a Figure, name: &str) -> &'a Clip { f.clips.iter().find(|c| c.name == name).unwrap() }
fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap() }

/// Where the bones of every frame are, and how each is turned from rest.
struct Seen { at: Vec<Vec<V3>>, by: Vec<Vec<Q>> }

fn seen(f: &Figure, c: &Clip) -> Seen {
    let rest = globals(&f.joints, &f.rest());
    let g: Vec<_> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    Seen { at: g.iter().map(|g| g.iter().map(|t| t.t).collect()).collect(), by: g.iter().map(|g| g.iter().zip(&rest).map(|(t, r)| qmul(t.r, inv(r.r))).collect()).collect() }
}

fn bend(a: V3, b: V3, c: V3) -> f32 { 180. - dot(unit(sub(a, b)), unit(sub(c, b))).clamp(-1., 1.).acos().to_degrees() }
/// Turned to its left, and leant to its left, in degrees.
fn yaw(q: Q) -> f32 { let v = turn(q, [0., -1., 0.]); v[0].atan2(-v[1]).to_degrees() }
fn mean(v: &[f32]) -> f32 { v.iter().sum::<f32>() / v.len() as f32 }
fn wide(v: &[f32]) -> f32 { v.iter().copied().fold(f32::MIN, f32::max) - v.iter().copied().fold(f32::MAX, f32::min) }

const SPEEDS: [(&str, f32); 4] = [("Jog", 2.8), ("Run", 4.2), ("Fast", 6.), ("Sprint", 8.)];

#[test]
fn a_run_leans_bends_its_elbows_and_flies() {
    let f = one(&SPEEDS.iter().map(|(n, v)| format!("f.clip('{n}', loop=True).walk({v})\n")).collect::<String>());
    let (mut lean, mut air, mut knee) = (Vec::new(), Vec::new(), Vec::new());
    for (n, _) in SPEEDS {
        let c = clip(&f, n);
        let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| x.severity == Severity::Error).collect();
        assert!(bad.is_empty(), "{n}: {bad:?}");
        let s = seen(&f, c);
        let b = |n: &str| bone(&f, n);
        lean.push(mean(&s.at.iter().map(|g| { let v = sub(g[b("neck_01")], g[b("pelvis")]); (-v[1]).atan2(v[2]).to_degrees() }).collect::<Vec<_>>()) - { let r = globals(&f.joints, &f.rest()); let v = sub(r[b("neck_01")].t, r[b("pelvis")].t); (-v[1]).atan2(v[2]).to_degrees() });
        for k in ["_l", "_r"] {
            let elbow: Vec<f32> = s.at.iter().map(|g| bend(g[b(&format!("upperarm{k}"))], g[b(&format!("lowerarm{k}"))], g[b(&format!("hand{k}"))])).collect();
            assert!((78. ..=108.).contains(&mean(&elbow)) && elbow.iter().all(|x| (62. ..=128.).contains(x)), "{n}{k}: elbows are bent {elbow:?}");
            // It pushes off a leg that is all but straight.
            let leg: Vec<f32> = s.at.iter().map(|g| bend(g[b(&format!("thigh{k}"))], g[b(&format!("calf{k}"))], g[b(&format!("foot{k}"))])).collect();
            let low = s.at.iter().map(|g| g[b(&format!("ball{k}"))][2]).fold(9f32, f32::min);
            let back = (0..s.at.len()).max_by(|a, z| { let y = |i: usize| s.at[i][b(&format!("ball{k}"))][1] - s.at[i][b("pelvis")][1] - if s.at[i][b(&format!("ball{k}"))][2] > low + 0.015 { 9. } else { 0. }; y(*a).total_cmp(&y(*z)) }).unwrap();
            // It leaves somewhere between that frame and the next.
            let left = leg[back].min(leg[(back + 1) % (leg.len() - 1)]);
            assert!(left < 30., "{n}{k}: its knee is bent {left} as it leaves the ground");
            knee.push(leg.iter().copied().fold(0f32, f32::max));
        }
        let low: Vec<f32> = c.frames.iter().map(|p| f.posed(p, &[]).iter().map(|v| v[2]).fold(9f32, f32::min)).collect();
        air.push(low.iter().filter(|z| **z > 0.008).count() as f32 / low.len() as f32);
        // Loosely shut: neither flat nor a fist to hit with.
        for p in &c.frames {
            let g = globals(&f.joints, p);
            let q = |j: &str| g[bone(&f, j)].t;
            let shut = bend(q("hand_l"), q("middle_01_l"), q("middle_02_l")) + bend(q("middle_01_l"), q("middle_02_l"), q("middle_03_l"));
            assert!((60. ..=170.).contains(&shut), "{n}: fingers are bent {shut}");
        }
    }
    assert!(lean[0] > 5. && lean[1] > 7. && lean[3] > 13. && lean.windows(2).all(|w| w[1] > w[0]), "leant {lean:?}");
    assert!(air[0] > 0.05 && air[1] > 0.2 && air[3] > 0.3 && air.windows(2).all(|w| w[1] >= w[0]), "in the air {air:?}");
    assert!(knee[0] > 65. && knee[6] > 105. && knee[6] > knee[0] + 25., "knees fold {knee:?}");
}

#[test]
fn a_walking_leg_swings_open_before_it_lands() {
    let f = one("f.clip('Slow', loop=True).walk(.9)\nf.clip('Walk', loop=True).walk(1.35)\nf.clip('Quick', loop=True).walk(1.8)\n");
    for n in ["Slow", "Walk", "Quick"] {
        let s = seen(&f, clip(&f, n));
        let b = |n: &str| bone(&f, n);
        for k in ["_l", "_r"] {
            let long = s.at.len() - 1;
            let knee: Vec<f32> = s.at.iter().map(|g| bend(g[b(&format!("thigh{k}"))], g[b(&format!("calf{k}"))], g[b(&format!("foot{k}"))])).collect();
            // From where it is folded the most it opens, and does not fold again until the foot is down.
            let top = (0..long).max_by(|a, b| knee[*a].total_cmp(&knee[*b])).unwrap();
            let on = |i: usize| knee[(top + i) % long];
            let low = (1..long / 3).min_by(|a, b| on(*a).total_cmp(&on(*b))).unwrap();
            assert!(on(low) < 15., "{n}{k}: it lands on a knee bent {} degrees", on(low));
            for i in 0..low { assert!(on(i + 1) < on(i) + 2.5, "{n}{k}: its knee folds again as the leg swings in: {knee:?}") }
            assert!((1..=low).map(|i| on(i - 1) - on(i)).fold(0f32, f32::max) * clip(&f, n).fps < 620., "{n}{k}: its shin is thrown: {knee:?}");
        }
    }
}

#[test]
fn hips_drop_and_turn_and_the_chest_goes_against_them() {
    let f = one("f.clip('Walk', loop=True).walk(1.4)\nf.clip('Run', loop=True).walk(4.2)\n");
    for (n, hips, chest) in [("Walk", 9., 8.), ("Run", 11., 12.)] {
        let c = clip(&f, n);
        let s = seen(&f, c);
        let b = |n: &str| bone(&f, n);
        let of = |j: &str| -> Vec<f32> { s.by.iter().map(|q| yaw(q[b(j)])).collect() };
        let (p, t, h) = (of("pelvis"), of("spine_05"), of("head"));
        assert!(wide(&p) > hips && wide(&t) > chest, "{n}: hips turn {} and the chest {}", wide(&p), wide(&t));
        // Against each other: what one does the other undoes.
        let (mp, mt) = (mean(&p), mean(&t));
        let (ab, aa, bb) = p.iter().zip(&t).fold((0f32, 0f32, 0f32), |s, (a, z)| (s.0 + (a - mp) * (z - mt), s.1 + (a - mp).powi(2), s.2 + (z - mt).powi(2)));
        assert!(ab / (aa * bb).sqrt() < -0.6, "{n}: the chest goes with the hips");
        assert!(wide(&h) < wide(&t) * 0.6, "{n}: the head turns {}", wide(&h));
        // Early in the left stand the right hip is the lower one, and the hips are over the left foot.
        let m = c.frames.len() - 1;
        let i = (m as f32 * 0.17) as usize;
        let drop = s.at[i][b("thigh_l")][2] - s.at[i][b("thigh_r")][2];
        assert!(drop > 0.010, "{n}: the free hip is {drop} m lower");
        let mid = |i: usize| (s.at[i][b("thigh_l")][0] + s.at[i][b("thigh_r")][0]) / 2.;
        assert!(mid((m as f32 * 0.25) as usize) - mid((m as f32 * 0.75) as usize) > 0.012, "{n}: its weight does not go over its feet");
        // Fingers go on after the wrist, and are never flat.
        let tip: Vec<f32> = s.at.iter().map(|g| bend(g[b("hand_r")], g[b("middle_01_r")], g[b("middle_02_r")])).collect();
        assert!(wide(&tip) > 1.5, "{n}: its fingers are stiff");
        assert!(tip.iter().all(|x| *x > 10.), "{n}: its fingers are flat {tip:?}");
        assert!(len(sub(s.at[0][b("middle_02_r")], s.at[m][b("middle_02_r")])) < 1e-3, "{n}: the loop does not meet");
    }
}

#[test]
fn it_stands_on_one_leg_with_its_shoulders_against_its_hips() {
    let f = one("f.clip('Idle', loop=True).idle(4)\n");
    let s = seen(&f, clip(&f, "Idle"));
    let (g, b) = (&s.at[0], |n: &str| bone(&f, n));
    // How much higher its left is than its right, in degrees.
    let tipped = |j: &str| { let v = sub(g[b(&format!("{j}_l"))], g[b(&format!("{j}_r"))]); v[2].atan2(v[0].hypot(v[1])).to_degrees() };
    let (hips, shoulders) = (tipped("thigh"), tipped("upperarm"));
    assert!(hips.abs() > 3. && shoulders.abs() > 1.5 && hips * shoulders < 0., "hips are tipped {hips}, shoulders {shoulders}");
    let knee = |k: &str| bend(g[b(&format!("thigh{k}"))], g[b(&format!("calf{k}"))], g[b(&format!("foot{k}"))]);
    let (on, free) = if hips < 0. { ("_r", "_l") } else { ("_l", "_r") };
    assert!(knee(on) < 18. && knee(free) > knee(on) + 5., "it stands on a leg bent {}, the other {}", knee(on), knee(free));
    let mid = g[b("pelvis")][0];
    assert!((mid - g[b(&format!("foot{on}"))][0]).abs() < 0.6 * (mid - g[b(&format!("foot{free}"))][0]).abs(), "its weight is over neither");
    // It breathes and shifts, and no hand is flat.
    let off = |i: usize, k: usize| s.at[i].iter().zip(&s.at[k]).map(|(a, b)| len(sub(*a, *b))).fold(0f32, f32::max);
    assert!((1..s.at.len()).all(|i| off(i - 1, i) > 1e-6) && (0..s.at.len()).map(|i| off(0, i)).fold(0f32, f32::max) > 0.01);
    for k in ["_l", "_r"] { let shut = bend(g[b(&format!("hand{k}"))], g[b(&format!("middle_01{k}"))], g[b(&format!("middle_02{k}"))]); assert!(shut > 12., "fingers{k} are bent {shut}") }
}

#[test]
fn seated_hands_lie_on_its_thighs() {
    let f = one("s = f.clip('Sit')\ns.scene({'bench': solid.box((1.2, .42, .45), at=(0, .46, .225))})\ns.go('sit', hold=1)\n");
    let c = clip(&f, "Sit");
    let i = c.frames.len() - 8;
    let at = f.posed(&c.frames[i], &[]);
    let of = |v: usize, names: &[&str], k: &str| { let (j, w) = f.skin[v].into_iter().max_by(|a, b| a.1.total_cmp(&b.1)).map(|s| (s.0 as usize, s.1)).unwrap(); w > 0.5 && names.iter().any(|n| f.joints[j].name.starts_with(n)) && f.joints[j].name.ends_with(k) };
    let tris = |names: &[&str], k: &str| -> Vec<[V3; 3]> { f.mesh.corner_verts.chunks(3).filter(|c| c.iter().all(|v| of(*v as usize, names, k))).map(|c| [0, 1, 2].map(|i| at[c[i] as usize])).collect() };
    for k in ["_l", "_r"] {
        let thigh = relay_mesh::bvh::Bvh::new(tris(&["thigh", "calf", "pelvis"], k).into_iter().chain(tris(&["pelvis"], "s")).collect());
        // How far off the nearest place of the palm and of each finger is, and how deep the deepest.
        let near = |names: &[&str]| (0..at.len()).filter(|v| of(*v, names, k)).filter_map(|v| { let (d, q, t) = thigh.nearest(at[v], 0.3)?; let [a, b, c] = thigh.triangles()[t as usize]; let n = relay_mesh::math::cross(sub(b, a), sub(c, a)); Some(if dot(sub(at[v], q), n) < 0. { -d } else { d }) }).fold(9f32, f32::min);
        let palm = near(&["hand"]);
        assert!(palm.abs() < 0.010, "hand{k} is {palm} m off its thigh");
        let on = ["index", "middle", "ring", "pinky"].iter().filter(|n| (-0.008..0.012).contains(&near(&[n]))).count();
        assert!(on >= 3, "{on} fingers{k} lie on it");
    }
}

#[test]
fn a_clip_is_led_into_a_loop_and_does_not_play_it() {
    let f = one("f.clip('Idle', loop=True).idle(4)\nf.clip('Wave').gesture('wave').then('Idle')\nf.clip('Both').gesture('wave').then('Idle', whole=True)\nf.clip('Alone').gesture('wave')\n");
    let long = |n: &str| clip(&f, n).length();
    assert!(long("Wave") < long("Alone") + 0.6, "{} after {}", long("Wave"), long("Alone"));
    assert!(long("Both") > long("Alone") + 3.);
    let (last, first) = (clip(&f, "Wave").frames.last().unwrap(), &clip(&f, "Idle").frames[0]);
    for (j, (a, b)) in last.iter().zip(first).enumerate().skip(1) { assert!(2. * qmul(a.r, inv(b.r))[3].abs().min(1.).acos().to_degrees() < 0.5, "{} is not as the idle has it", f.joints[j].name) }
}

#[test]
fn a_word_says_how_it_walks_runs_and_stands() {
    let words: Vec<&str> = relay_art::rig::manner::STYLES.into_iter().collect();
    let f = one(&words.iter().map(|w| format!("f.clip('W{w}', loop=True).walk({v}, style='{w}')\nf.clip('R{w}', loop=True).walk(3.4, style='{w}')\nf.clip('S{w}', loop=True).idle(2, style='{w}')\n", v = if ["pushing", "wading", "balancing"].contains(w) { 0.7 } else { 1.2 })).collect::<String>());
    for k in ["W", "R", "S"] {
        let plain = seen(&f, clip(&f, k));
        for w in &words {
            let c = clip(&f, &format!("{k}{w}"));
            let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| x.severity == Severity::Error).collect();
            assert!(bad.is_empty(), "{k}{w}: {bad:?}");
            if w.is_empty() { continue }
            // Another body altogether, somewhere in it: not the same with a number changed.
            let s = seen(&f, c);
            let far = |j: &str| { let j = bone(&f, j); (0..20).map(|i| { let at = |s: &Seen| { let g = &s.at[i * (s.at.len() - 1) / 20]; sub(g[j], g[bone(&f, "pelvis")]) }; len(sub(at(&s), at(&plain))) }).fold(0f32, f32::max) };
            let most = ["head", "hand_l", "hand_r", "foot_l", "foot_r"].map(far).into_iter().fold(0f32, f32::max);
            assert!(most > 0.05, "{k}{w} is as it is without: {most} m");
        }
    }
}

#[test]
fn a_load_is_felt_all_through_the_body() {
    let f = one("f.clip('None', loop=True).walk(1.2, stance='carry', kg=0)\nf.clip('Crate', loop=True).walk(1.2, stance='carry', kg=30)\nf.clip('Pack', loop=True).walk(1.2, kg=40)\nf.clip('Bare', loop=True).walk(1.2)\n");
    // How far its chest is ahead of its hips, and how high those go, on the whole.
    let of = |n: &str| { let s = seen(&f, clip(&f, n)); let (c, h) = (bone(&f, "spine_03"), bone(&f, "pelvis")); [mean(&s.at.iter().map(|g| g[h][1] - g[c][1]).collect::<Vec<_>>()), mean(&s.at.iter().map(|g| g[h][2]).collect::<Vec<_>>())] };
    let (none, held, pack, bare) = (of("None"), of("Crate"), of("Pack"), of("Bare"));
    assert!(held[0] < none[0] - 0.02, "it does not lean back from what is before it: {held:?} and {none:?}");
    assert!(pack[0] > bare[0] + 0.03, "it does not lean under what is on its back: {pack:?} and {bare:?}");
    assert!(held[1] < none[1] - 0.004 && pack[1] < bare[1] - 0.004, "its knees do not give: {held:?} {none:?} {pack:?} {bare:?}");
    // It takes shorter, quicker steps.
    assert!(clip(&f, "Crate").length() < clip(&f, "None").length() - 0.02);
    for n in ["None", "Crate", "Pack"] { let bad: Vec<_> = measure(&f, clip(&f, n)).findings.into_iter().filter(|x| x.severity == Severity::Error).collect(); assert!(bad.is_empty(), "{n}: {bad:?}") }
    let e = Engine::default().recipe("t.star", &format!("{BODY}f.clip('W').walk(1, kg=900)\n")).map(|_| ()).unwrap_err().to_string();
    assert!(e.contains("`kg`") && e.contains("300"), "{e}");
}

#[test]
fn who_gets_going_leans_into_it_and_who_stops_leans_back_and_settles() {
    let f = one("f.clip('Idle', loop=True).idle(2)\nf.clip('Walk').walk(1.4, cycles=3, start='Idle', stop='Idle')\nf.clip('Run').walk(4.2, cycles=3, start='Idle', stop='Idle')\nf.clip('Loop', loop=True).walk(4.2)\n");
    // How far ahead of its hips its neck is, in degrees from how it stands.
    let of = |n: &str| -> Vec<f32> { let s = seen(&f, clip(&f, n)); s.at.iter().map(|g| { let v = sub(g[bone(&f, "neck_01")], g[bone(&f, "pelvis")]); (-v[1]).atan2(v[2]).to_degrees() }).collect() };
    let running = mean(&of("Loop"));
    for (n, into, back, long) in [("Walk", 4., 3., 0.4), ("Run", 6., 6., 0.5)] {
        let c = clip(&f, n);
        let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| x.severity == Severity::Error).collect();
        assert!(bad.is_empty(), "{n}: {bad:?}");
        let v = of(n);
        let (stands, half) = (v[v.len() - 1], v.len() / 2);
        let goes = if n == "Run" { running } else { stands + 2. };
        let most = v[..half].iter().copied().fold(f32::MIN, f32::max);
        assert!(most > goes + into, "{n}: it gets going leant {most} degrees, and goes on at {goes}");
        let low = (half..v.len()).min_by(|a, b| v[*a].total_cmp(&v[*b])).unwrap();
        assert!(v[low] < stands - back, "{n}: it stops leant {} degrees, and stands at {stands}", v[low]);
        // Past the middle, back to it, and still at the end.
        let past = v[low..].iter().copied().fold(f32::MIN, f32::max);
        assert!(past > stands + 0.4, "{n}: it does not swing past how it stands: {:?}", &v[low..]);
        let feet = seen(&f, c);
        let lands = (1..v.len()).rev().find(|i| ["foot_l", "foot_r"].iter().any(|k| len(sub(feet.at[*i][bone(&f, k)], feet.at[*i - 1][bone(&f, k)])) > 0.01)).unwrap();
        assert!((v.len() - 1 - lands) as f32 / c.fps > long * 0.6, "{n}: it ends {} s after its last step", (v.len() - 1 - lands) as f32 / c.fps);
        assert!((v[v.len() - 1] - v[v.len() - 2]).abs() < 0.3, "{n}: it is cut off while it moves");
    }
}

#[test]
fn a_running_knee_gives_as_it_lands_and_never_snaps() {
    let f = one("f.clip('Run', loop=True, fps=120).walk(4)\nf.clip('Sprint', loop=True, fps=120).walk(7)\n");
    for (n, most) in [("Run", 600.), ("Sprint", 1000.)] {
        let s = seen(&f, clip(&f, n));
        let b = |n: &str| bone(&f, n);
        let knee: Vec<f32> = s.at.iter().map(|g| bend(g[b("thigh_l")], g[b("calf_l")], g[b("foot_l")])).collect();
        let deep = knee[..knee.len() / 4].iter().copied().fold(0f32, f32::max);
        assert!(knee[0] < 32. && deep < 64. && deep > knee[0] + 15., "{n}: it lands on a knee bent {} and gives to {deep}", knee[0]);
        // How much faster or slower it turns from one hundred-and-twentieth of a second to the next, degrees a second.
        let goes: Vec<f32> = knee.windows(2).map(|w| (w[1] - w[0]) * 120.).collect();
        let snap = goes.windows(2).map(|w| (w[1] - w[0]).abs()).fold(0f32, f32::max);
        assert!(snap < most, "{n}: its knee snaps by {snap} degrees a second");
    }
}

/// Its licence wants whoever was recorded named: a clip, the figure and its file say it, and one nobody was recorded for does not.
#[test]
fn what_goes_as_somebody_was_recorded_to_names_them() {
    let f = one("f.clip('Walk', loop=True).walk(1.4)\nf.clip('Nod').gesture('nod')\nf.clip('Side', loop=True).walk(1, way=90)\n");
    let says = |n: &str| clip(&f, n).did.iter().any(|d| d["recorded"].as_str().is_some_and(|s| s.contains("100STYLE") && s.contains("CC BY 4.0") && s.contains("zenodo")));
    assert!(says("Walk") && !says("Nod") && !says("Side"));
    assert_eq!(relay_art::rig::taken::owed(&f).len(), 1);
    let file = relay_art::rig::glb::write(&f);
    assert!(String::from_utf8_lossy(&file[..file.len().min(4_000_000)]).contains("Movement made from recordings: 100STYLE"), "its file does not say whose movement it is");
}
