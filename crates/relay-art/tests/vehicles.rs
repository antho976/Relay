//! Vehicles made whole: their moving parts, their states, and that the same words give the same bytes.

use relay_art::engine::Engine;
use relay_art::rig::{globals, Figure};
use relay_art::vehicle::{self, Painted, Spec, State, KINDS};
use relay_mesh::math::{len, sub, V3};
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{text}: {e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{text}: {e}")).remove(0).figure.clone()
}

fn fault(text: &str) -> String { Engine::default().recipe("t.star", text).err().unwrap_or_else(|| panic!("{text} should fail")).to_string() }

fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap_or_else(|| panic!("no bone {name} in {:?}", f.joints.iter().map(|j| &j.name).collect::<Vec<_>>())) }

fn spec(kind: &str, wrecked: bool, seed: u64, tris: u32) -> Spec { Spec { kind: kind.into(), wrecked, seed, tris, look: Painted { state: if wrecked { State::Wrecked } else { State::Clean }, ..Painted::default() } } }

/// All of its points, as bits.
fn bits(s: &Spec) -> Vec<u64> { vehicle::built(s).parts.iter().flat_map(|p| p.2.p.iter().flatten().map(|x| x.to_bits()).chain(p.2.t.iter().flatten().map(|v| u64::from(*v))).collect::<Vec<_>>()).collect() }

/// Its size over all: out, along, up.
fn size(s: &Spec) -> V3 {
    let (mut lo, mut hi) = ([f64::MAX; 3], [f64::MIN; 3]);
    for p in &vehicle::built(s).parts { for v in p.2.t.iter().flatten() { for k in 0..3 { let x = p.2.p[*v as usize][k]; lo[k] = lo[k].min(x); hi[k] = hi[k].max(x) } } }
    assert!(lo[2] > -0.02, "{} goes {} m into the floor", s.kind, lo[2]);
    assert!(lo[2] < 0.05, "{} hangs {} m over the floor", s.kind, lo[2]);
    [0, 1, 2].map(|k| (hi[k] - lo[k]) as f32)
}

/// Each is as large as such a thing is, stands on the floor, and has about the triangles asked for.
#[test]
fn each_kind_is_its_own_size() {
    let sizes: [(&str, V3); 9] = [("car", [2.0, 4.2, 1.5]), ("pickup", [2.3, 5.4, 1.8]), ("truck", [2.9, 7.6, 3.4]), ("motorbike", [0.9, 2.1, 1.2]), ("armoured", [3.1, 6.6, 4.1]), ("rowboat", [4.1, 4.0, 1.0]), ("ship", [15.4, 38., 33.6]), ("hovercraft", [4.4, 9.2, 4.4]), ("spaceship", [10.3, 12.4, 4.2])];
    for (kind, want) in sizes {
        let s = spec(kind, false, 1, vehicle::usual(kind));
        let is = size(&s);
        for k in 0..3 { assert!((is[k] / want[k] - 1.).abs() < 0.18, "{kind} is {is:?} m, not {want:?}") }
        let n = vehicle::built(&s).count() as f64;
        assert!((n / f64::from(s.tris) - 1.).abs() < 0.30, "{kind} has {n} triangles of {} asked for", s.tris);
        size(&spec(kind, true, 1, vehicle::usual(kind)));
    }
}

/// `tris` is a word that works, down and up.
#[test]
fn fewer_triangles_are_fewer() {
    for (kind, ..) in KINDS {
        let n = |t: u32| vehicle::built(&spec(kind, false, 1, t)).count();
        let (few, usual) = (n(30_000), n(vehicle::usual(kind)));
        assert!(few < 36_000 && few * 10 < usual * 9, "{kind}: {few} of 30000 asked for, {usual} as it comes");
    }
}

/// A door that opens takes nothing of the body with it: every triangle hangs on one bone.
#[test]
fn no_triangle_is_held_by_two_bones() {
    for (kind, tris) in KINDS.iter().map(|k| (k.0, 20_000)).chain([("car", 130_000)]) {
        let f = made(&format!("f = Figure('SK_A')\nf.vehicle('{kind}', tris={tris}, texture=False)\n"));
        let on = |v: u32| f.skin[v as usize].iter().max_by(|a, b| a.1.total_cmp(&b.1)).map(|h| h.0);
        let torn = f.mesh.tris().filter(|t| t.iter().any(|v| on(*v) != on(t[0]))).count();
        assert_eq!(torn, 0, "{kind}: {torn} triangles between two bones");
    }
}

/// Built twice from nothing it is the same to the bit; another seed wrecks it another way.
#[test]
fn the_same_words_give_the_same_vehicle() {
    for (kind, ..) in KINDS {
        for wrecked in [false, true] {
            let one = bits(&spec(kind, wrecked, 4, 40_000));
            // Three others push it out of what is kept.
            for i in 5..9 { vehicle::built(&spec("rowboat", true, i, 20_000)); }
            assert!(one == bits(&spec(kind, wrecked, 4, 40_000)), "{kind} differs from itself");
        }
        assert!(bits(&spec(kind, true, 4, 40_000)) != bits(&spec(kind, true, 11, 40_000)), "{kind}: every wreck alike");
    }
}

#[test]
fn the_file_is_the_same_each_time() {
    let one = || { let e = Engine::default(); let r = e.recipe("t.star", "f = Figure('SK_A')\nf.vehicle('rowboat', tris=12000, texture=256)\n").unwrap(); relay_art::rig::glb::write(&e.figures(None, &r, &[]).unwrap()[0].figure) };
    assert!(one() == one());
}

/// What moves is on a bone at its own hinge, and only that goes along.
#[test]
fn doors_wheels_and_steering_turn_about_their_own_hinges() {
    let f = made("f = Figure('SK_Car')\nf.vehicle('car', tris=30000, texture=False, clips=False)\nc = f.clip('go', 1)\nc.key(0, 'door_front_l', rot=(0, 0, 0))\nc.key(1, 'door_front_l', rot=(0, 0, -60))\nc.key(0, 'hub_front_l', rot=(0, 0, 0))\nc.key(1, 'hub_front_l', rot=(0, 0, 30))\n");
    for n in ["chassis", "bonnet", "tailgate", "steering", "door_rear_r", "hub_rear_r", "wheel_rear_l", "seat_1_l"] { bone(&f, n); }
    let c = &f.clips[0];
    let (a, b) = (globals(&f.joints, &c.frames[0]), globals(&f.joints, c.frames.last().unwrap()));
    let still = |n: &str| len(sub(a[bone(&f, n)].t, b[bone(&f, n)].t));
    assert!(still("door_front_l") < 1e-5 && still("wheel_front_l") < 0.02 && still("bonnet") < 1e-6);
    // The door's own points go with it, out from the body and not into it.
    let j = bone(&f, "door_front_l") as u16;
    let on: Vec<usize> = (0..f.mesh.positions.len()).filter(|v| f.skin[*v].iter().any(|h| h.0 == j && h.1 > 0.99)).collect();
    assert!(on.len() > 300, "{} points are on the door", on.len());
    let hinge = a[j as usize].t;
    let back = on.iter().map(|v| f.mesh.positions[*v]).max_by(|p, q| p[1].total_cmp(&q[1])).unwrap();
    let d = sub(back, hinge);
    let (s, k) = (-60f32).to_radians().sin_cos();
    assert!(hinge[0] + d[0] * k - d[1] * s > back[0] + 0.5, "the door opens into the car");
}

/// All three states have their own look; a wreck has lost some of itself.
#[test]
fn a_wreck_is_not_a_dirty_one() {
    for (kind, ..) in KINDS {
        let (whole, lost) = (vehicle::built(&spec(kind, false, 1, 60_000)), vehicle::built(&spec(kind, true, 1, 60_000)));
        assert_eq!(whole.bones.len(), lost.bones.len(), "{kind}: a clip for one fits the other");
        let moved = whole.parts.iter().filter(|p| lost.parts.iter().find(|q| q.0 == p.0 && q.1 == p.1).is_none_or(|q| q.2.p != p.2.p || q.2.t != p.2.t)).count();
        assert!(moved * 3 > whole.parts.len(), "{kind}: only {moved} of {} parts are touched", whole.parts.len());
    }
    let mats = |state: &str| { let e = Engine::default(); let r = e.recipe("t.star", &format!("f = Figure('SK_A')\nf.vehicle('car', state='{state}', tris=8000)\n")).unwrap(); format!("{:?}", r.figures[0].texture) };
    let (clean, dirty, wrecked) = (mats("clean"), mats("dirty"), mats("wrecked"));
    assert!(clean != dirty && dirty != wrecked);
}

/// Ready clips move only bones there are, and end inside their time.
#[test]
fn every_kind_has_clips_that_move_it() {
    for (kind, ..) in KINDS {
        let f = made(&format!("f = Figure('SK_A')\nf.vehicle('{kind}', tris=9000, texture=False)\n"));
        assert!(f.clips.len() >= 2, "{kind} has {} clips", f.clips.len());
        for c in &f.clips {
            let moves = (0..f.joints.len()).any(|j| c.frames.iter().any(|p| { let (a, b) = (c.frames[0][j], p[j]); len(sub(a.t, b.t)) > 1e-3 || (0..4).map(|k| a.r[k] * b.r[k]).sum::<f32>().abs() < 0.9999 }));
            assert!(moves, "{kind}: nothing moves in {}", c.name);
        }
    }
}

/// Rams, dampers and cables reach from one end to the other whatever a clip does, and never come apart (a cable runs on through its pulley).
#[test]
fn rams_reach_what_they_push() {
    let mut met = 0;
    for (kind, ..) in KINDS {
        let f = made(&format!("f = Figure('SK_A')\nf.vehicle('{kind}', tris=9000, texture=False)\n"));
        let pairs: Vec<(usize, usize)> = f.joints.iter().enumerate().filter_map(|(i, j)| { let rod = j.name.strip_prefix("ram_")?; Some((i, f.joints.iter().position(|k| k.name == format!("rod_{rod}"))?)) }).collect();
        met += pairs.len();
        let reach = |j: usize| { let g = globals(&f.joints, &f.clips[0].frames[0])[j].t; (0..f.mesh.positions.len()).filter(|v| f.skin[*v].iter().any(|h| usize::from(h.0) == j && h.1 > 0.99)).map(|v| len(sub(f.mesh.positions[v], g))).fold(0f32, f32::max) };
        for c in &f.clips {
            let first = globals(&f.joints, &c.frames[0]);
            for p in &c.frames {
                let g = globals(&f.joints, p);
                for (ram, rod) in &pairs {
                    let seen = |g: &[relay_art::rig::math::Trs]| { let d = sub(g[*rod].t, g[*ram].t); let l = len(d); (l, relay_art::rig::math::turn(relay_art::rig::math::inv(g[*ram].r), d).map(|x| x / l)) };
                    let ((_, d0), (l, d)) = (seen(&first), seen(&g));
                    let off = len(sub(d0, d));
                    assert!(off < 0.03, "{kind}, {}: {} looks {off} past its other end", c.name, f.joints[*ram].name);
                    // Its two halves are long enough to stay in one another.
                    let long = reach(*rod) + reach(*ram);
                    assert!(long > l, "{kind}, {}: {} is {l} m long, its two halves {long}", c.name, f.joints[*ram].name);
                }
            }
        }
    }
    assert!(met >= 18, "{met} rams");
}

/// What opens lies over an opening: straight in behind the middle of a door, lid, hatch or ramp there is room.
#[test]
fn what_opens_is_open_behind() {
    let mut seen = 0;
    for (kind, ..) in KINDS {
        let v = vehicle::built(&spec(kind, false, 1, vehicle::usual(kind)));
        let lids = ["door_", "hatch_", "port_", "cargo_door_", "cabin_door_", "fore_door_", "canopy", "ramp"];
        for lid in v.bones.iter().map(|b| b.name.as_str()).filter(|n| lids.iter().any(|l| n.starts_with(l))) {
            let own: Vec<[f64; 3]> = v.parts.iter().filter(|p| p.0 == lid).flat_map(|p| p.2.t.iter().flatten().map(|i| p.2.p[*i as usize])).collect();
            let (lo, hi) = own.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), p| ([0, 1, 2].map(|k| l[k].min(p[k])), [0, 1, 2].map(|k| h[k].max(p[k]))));
            let mid = [0, 1, 2].map(|k| (lo[k] + hi[k]) / 2.);
            // In is the way it is thinnest, towards the middle of the whole; down for what lies on top.
            let k = (0..3).min_by(|a, b| (hi[*a] - lo[*a]).total_cmp(&(hi[*b] - lo[*b]))).unwrap();
            let way = if k == 2 || lid.starts_with("cabin") { 1. } else { mid[k].signum() } * if lid.starts_with("cabin") { 1. } else { -1. };
            let way = if lid.starts_with("fore") { -1. } else { way };
            let (a, b) = ((k + 1) % 3, (k + 2) % 3);
            let near = v.parts.iter().filter(|p| p.0 != lid && !p.0.starts_with("ram_") && !p.0.starts_with("rod_")).flat_map(|p| p.2.t.iter().map(|t| t.map(|i| p.2.p[i as usize]))).filter_map(|[p, q, r]| {
                let d = (q[a] - p[a]) * (r[b] - p[b]) - (q[b] - p[b]) * (r[a] - p[a]);
                let (u, w) = (((mid[a] - p[a]) * (r[b] - p[b]) - (mid[b] - p[b]) * (r[a] - p[a])) / d, ((q[a] - p[a]) * (mid[b] - p[b]) - (q[b] - p[b]) * (mid[a] - p[a])) / d);
                (u >= 0. && w >= 0. && u + w <= 1.).then(|| (p[k] + u * (q[k] - p[k]) + w * (r[k] - p[k]) - mid[k]) * way).filter(|d| *d > 0.)
            }).fold(f64::MAX, f64::min);
            assert!(near > 0.05, "{kind}: {near} m behind {lid} it is shut");
            seen += 1;
        }
    }
    assert!(seen > 35, "{seen} lids");
}

/// Pressed down on its springs, a car's wheels stay where they stand.
#[test]
fn springs_leave_the_wheels_on_the_ground() {
    for kind in ["car", "pickup", "truck", "motorbike"] {
        let f = made(&format!("f = Figure('SK_A')\nf.vehicle('{kind}', tris=9000, texture=False)\n"));
        let c = f.clips.iter().find(|c| c.name.ends_with("suspension")).unwrap_or_else(|| panic!("{kind} has no suspension clip"));
        let first = globals(&f.joints, &c.frames[0]);
        let wheels: Vec<usize> = (0..f.joints.len()).filter(|j| f.joints[*j].name.starts_with("wheel_")).collect();
        assert!(wheels.len() >= 2);
        let mut deep = 0f32;
        for p in &c.frames {
            let g = globals(&f.joints, p);
            for w in &wheels { let up = (g[*w].t[2] - first[*w].t[2]).abs(); assert!(up < 0.012, "{kind}: {} leaves the ground by {up}", f.joints[*w].name) }
            deep = deep.max(first[bone(&f, "chassis")].t[2] - g[bone(&f, "chassis")].t[2]);
        }
        assert!(deep > 0.04, "{kind} goes down by {deep}");
    }
}

/// Behind each lid that goes up a gun runs out through the opening; the wind lets go of her sails and fills them again.
#[test]
fn a_ship_runs_out_her_guns_and_her_sails_give() {
    let f = made("f = Figure('SK_A')\nf.vehicle('ship', tris=9000, texture=False)\n");
    let clip = |name: &str| f.clips.iter().find(|c| c.name.ends_with(name)).unwrap_or_else(|| panic!("no clip {name}"));
    let c = clip("open_ports");
    let (a, z) = (globals(&f.joints, &c.frames[0]), globals(&f.joints, &c.frames[c.frames.len() - 1]));
    for i in 1..=7 { for (s, m) in [("l", 1.), ("r", -1.)] { let j = bone(&f, &format!("gun_{i}_{s}")); let out = (z[j].t[0] - a[j].t[0]) * m; assert!(out > 0.6, "gun {i} {s} comes out by {out}") } }
    let c = clip("sail");
    for name in ["sails_slack", "flags_1", "flags_2"] {
        let i = f.morphs.iter().position(|m| m.name == name).unwrap_or_else(|| panic!("no shape {name}"));
        let (lo, hi) = c.morphs.iter().fold((f32::MAX, f32::MIN), |(l, h), m| (l.min(m[i]), h.max(m[i])));
        assert!(hi - lo > 0.8, "{name} goes from {lo} to {hi}");
        let far = f.morphs[i].moves.iter().map(|(_, d)| (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt()).fold(0f32, f32::max);
        assert!(far > 0.08 && far < 1.6, "{name} moves by {far}");
    }
}

/// Over the board of a rowing boat's stern the tiller swings clear of it, however far the rudder is put over.
#[test]
fn a_tiller_clears_the_stern() {
    let v = vehicle::built(&spec("rowboat", false, 1, vehicle::usual("rowboat")));
    let rail = v.parts.iter().filter(|p| p.0 == "hull").flat_map(|p| p.2.t.iter().flatten().map(|i| p.2.p[*i as usize])).filter(|p| p[1] > 1.80 && p[0].abs() < 0.10).map(|p| p[2]).fold(f64::MIN, f64::max);
    let low = v.parts.iter().filter(|p| p.0 == "rudder").flat_map(|p| p.2.t.iter().flatten().map(|i| p.2.p[*i as usize])).filter(|p| p[1] < 1.82 && p[2] > 0.40).map(|p| p[2]).fold(f64::MAX, f64::min);
    assert!(low > rail + 0.02, "the tiller is {low} m up, the board {rail}");
}

#[test]
fn unknown_words_are_named_with_the_right_ones() {
    let at = |text: &str| fault(&format!("f = Figure('SK_A')\nf.vehicle({text})\n"));
    let e = at("'tractor'");
    for (k, ..) in KINDS { assert!(e.contains(k), "{e}") }
    assert!(at("'moterbike'").contains("did you mean \"motorbike\""), "{}", at("'moterbike'"));
    let e = at("'car', state='rusty'");
    assert!(e.contains("clean, dirty, wrecked"), "{e}");
    assert!(at("'car', colour='#fff'").contains("color"));
    assert!(at("'car', tris=10").contains("4000 to 400000"));
    assert!(at("'car', texture=1000").contains("2048"));
    assert!(fault("f = Figure('SK_A')\nf.vehicle('car')\nf.vehicle('ship')\n").contains("comes first"));
    assert!(fault("a = Asset('SM_A')\na.add(forge.vehicle('boot'))\n").contains("rowboat"));
}

/// Standing still it is an asset like any other, with something simple to run into.
#[test]
fn one_can_be_parked() {
    let (_, a, _) = Engine::default().build("t.star", "a = Asset('SM_Car')\na.add(forge.vehicle('car', tris=12000, texture=False))\na.done(ao=0, collide='hull')\n", &[]).unwrap_or_else(|e| panic!("{e}"));
    let b = &a[0].built;
    assert!(b.finished.mesh.faces() > 5_000);
    assert!(b.glb.windows(4).any(|w| w == b"UCX_"), "nothing to run into");
}

/// As it comes, each passes what is checked of every asset: triangles enough and no more, none turned over against its neighbour.
#[test]
fn parked_ones_pass_their_own_check() {
    for (kind, ..) in KINDS {
        for state in ["clean", "wrecked"] {
            let (_, a, _) = Engine::default().build("t.star", &format!("a = Asset('SM_A')\na.add(forge.vehicle('{kind}', state='{state}', texture=False))\na.done(ao=0)\n"), &[]).unwrap_or_else(|e| panic!("{e}"));
            let r = a[0].built.finished.mesh.weld(1e-6).report();
            println!("{kind} {state}: {} triangles, {} flipped, {} inside out", r.triangles, r.flipped_edges, r.inside_out_shells);
            assert!(r.triangles <= 120_000, "{kind}, {state}: {} triangles", r.triangles);
            assert!(r.flipped_edges == 0, "{kind}, {state}: {} flipped edges", r.flipped_edges);
            let of = a[0].built.finished.mats.len();
            assert!(of <= 12, "{kind}, {state}: {of} stuffs");
        }
    }
}

#[test]
fn its_topic_is_told() {
    let t = relay_art::spec::topic("vehicles").expect("a topic");
    for (k, ..) in KINDS { assert!(t.contains(k), "the topic does not name {k}") }
}
