//! Robots: every kind whole, moving as the clips' own checks ask, the same each time, and with errors that say what there is.

use relay_art::engine::Engine;
use relay_art::mech::{self, moves, Robot};
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{dot, len, sub, unit};
use std::sync::Arc;

const KINDS: [&str; 4] = ["drone", "spider", "humanoid", "mech"];
const ACTS: [&str; 4] = ["idle", "walk", "attack", "shut_down"];

fn figure(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}\n{text}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}\n{text}")).remove(0).figure.clone()
}
fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}
fn moving(kind: &str) -> Arc<Figure> {
    figure(&format!("f = Figure('SK_A')\nf.robot('{kind}', tris=16000, size=256)\nf.done()\n{}", ACTS.map(|a| format!("f.clip('{a}').robot('{a}')\n")).concat()))
}
fn robot(kind: &str, tris: u32) -> Robot { Robot { kind: kind.into(), height: mech::kind(kind).unwrap().height, tris, number: "07".into(), legs: 8 } }

#[test]
fn every_kind_is_whole_and_stands_on_the_ground() {
    for k in KINDS {
        let (own, b) = (mech::kind(k).unwrap(), robot(k, mech::kind(k).unwrap().tris).built());
        let n: usize = b.parts.iter().map(|p| p.2.faces()).sum();
        assert!(n as u32 <= own.tris && n as f32 > own.tris as f32 * 0.5, "{k}: {n} triangles of {}", own.tris);
        let (mut lo, mut hi) = (f32::MAX, f32::MIN);
        for p in b.parts.iter().flat_map(|p| &p.2.positions) { assert!(p.iter().all(|x| x.is_finite())); lo = lo.min(p[2]); hi = hi.max(p[2]) }
        assert!(lo.abs() < 0.01 * own.height as f32, "{k} stands at {lo}");
        assert!((hi / own.height as f32 - 1.).abs() < 0.12, "{k} is {hi} high");
        // Every part is on a bone there is, or finds its own.
        for (bone, _, _) in &b.parts { if let Some(x) = bone { assert!(b.bones.iter().any(|j| j.name == *x), "{k}: no bone {x}") } }
    }
}

#[test]
fn fewer_triangles_when_asked_and_never_fewer_than_said() {
    for k in KINDS {
        let of = |t: u32| robot(k, t).built().parts.iter().map(|p| p.2.faces()).sum::<usize>() as u32;
        let least = mech::least(k);
        let (few, many) = (of(least), of(400_000));
        assert!(few <= least && many > few * 2, "{k}: {few} to {many}");
        assert!(fault(&format!("f = Figure('SK_A')\nf.robot('{k}', tris=500)\nf.done()")).contains(&least.to_string()));
    }
}

#[test]
fn a_spider_has_the_legs_it_is_given() {
    for n in [4u32, 6, 8] {
        let b = Robot { legs: n, ..robot("spider", 60_000) }.built();
        assert_eq!(b.bones.iter().filter(|j| j.name.starts_with("foot_")).count(), n as usize);
    }
}

#[test]
fn the_same_robot_twice_is_the_same_to_the_byte() {
    let text = "f = Figure('SK_A')\nf.robot('drone', tris=12000, size=256)\nf.done()\nf.clip('Walk', loop=True).robot('walk')";
    let (a, b) = (figure(text), figure(text));
    assert_eq!(a.mesh.positions, b.mesh.positions);
    assert_eq!(a.skin, b.skin);
    assert_eq!(format!("{:?}", a.clips[0].frames), format!("{:?}", b.clips[0].frames));
}

#[test]
fn a_word_it_does_not_know_is_answered_with_those_it_does() {
    let all = |said: String, of: &[&str]| for w in of { assert!(said.contains(w), "{w} is not in: {said}") };
    all(fault("f = Figure('SK_A')\nf.robot('tank')"), &KINDS);
    all(fault("f = Figure('SK_A')\nf.robot('mech', paint='olives')"), &["olive", "sand", "teal", "did you mean"]);
    all(fault("f = Figure('SK_A')\nf.robot('mech', glow='pink')"), &["cyan", "amber", "violet"]);
    all(fault("f = Figure('SK_A')\nf.robot('mech')\nf.done()\nf.clip('A').robot('dance')"), &ACTS);
    all(fault("f = Figure('SK_A')\nf.robot('mech', legs=6)"), &["spider"]);
    all(fault("f = Figure('SK_A')\nf.robot('spider', legs=5)"), &["4, 6 or 8"]);
    all(fault("f = Figure('SK_A')\nf.robot('mech', number='12345')"), &["4 letters"]);
    all(fault("f = Figure('SK_A')\nf.human()\nf.robot('mech')"), &["comes first"]);
    all(fault("f = Figure('SK_A')\nf.human(tris=8000)\nf.done()\nf.clip('A').robot('walk')"), &[".robot("]);
    all(fault("f = Figure('SK_A')\nf.robot('mech')\nf.done()\nf.clip('A').robot('idle', speed=2)"), &["walk"]);
}

/// Feet that carry stay where they are, nothing goes through the ground, and what goes round ends as it began.
fn moves_well(kind: &str) {
    let f = moving(kind);
    let size = mech::kind(kind).unwrap().height as f32;
    for c in &f.clips {
        let (first, last) = (globals(&f.joints, &c.frames[0]), globals(&f.joints, c.frames.last().unwrap()));
        if ["idle", "walk"].contains(&c.name.as_str()) {
            for (j, (a, b)) in first.iter().zip(&last).enumerate() { assert!(len(sub(a.t, b.t)) < size * 0.004, "{kind} {}: {} ends {} from where it began", c.name, f.joints[j].name, len(sub(a.t, b.t))) }
        }
        let rams: Vec<(usize, usize)> = f.joints.iter().enumerate().filter_map(|(i, j)| {
            let n = j.name.strip_prefix("piston_")?;
            let k = n.rfind("_a")?;
            Some((i, f.joint(&format!("piston_{}_b{}", &n[..k], &n[k + 2..]))?))
        }).collect();
        assert!(!rams.is_empty() || kind == "drone");
        let rest = globals(&f.joints, &f.rest());
        for (n, p) in c.frames.iter().enumerate() {
            let g = globals(&f.joints, p);
            for (a, b) in &rams {
                let (was, now) = (sub(rest[*b].t, rest[*a].t), sub(g[*b].t, g[*a].t));
                let far = len(now) / len(was);
                assert!((0.55..1.27).contains(&far), "{kind} {} frame {n}: {} is {far} of its length", c.name, f.joints[*a].name);
                // Each end looks at the other.
                let axis = relay_art::rig::math::turn(relay_art::rig::math::qmul(g[*a].r, relay_art::rig::math::inv(rest[*a].r)), unit(was));
                assert!(dot(axis, unit(now)) > 0.9995, "{kind} {} frame {n}: {} looks past its other end", c.name, f.joints[*a].name);
            }
        }
        // No part of it under the ground, the whole clip through.
        let low = c.frames.iter().step_by(4).map(|p| f.posed(p, &[]).iter().map(|v| v[2]).fold(f32::MAX, f32::min)).fold(f32::MAX, f32::min);
        assert!(low > -0.02 * size, "{kind} {}: {low} under the ground", c.name);
    }
}
#[test] fn a_drone_moves_well() { moves_well("drone") }
#[test] fn a_spider_moves_well() { moves_well("spider") }
#[test] fn a_humanoid_moves_well() { moves_well("humanoid") }
#[test] fn a_mech_moves_well() { moves_well("mech") }

#[test]
fn a_walk_goes_as_fast_as_it_is_told() {
    for (kind, speed) in [("humanoid", 1.6), ("mech", 3.), ("spider", 0.8)] {
        let r = robot(kind, mech::least(kind));
        let ask = moves::Ask { speed: Some(speed), seconds: None, much: 1., travel: true };
        let m = moves::moved(&r, "walk", &ask, 30.);
        assert!(m.looped && m.seconds > 0.2);
        let f = figure(&format!("f = Figure('SK_A')\nf.robot('{kind}', tris={}, size=256)\nf.done()\nf.clip('W').robot('walk', speed={speed}, travel=True)", mech::least(kind)));
        let c = &f.clips[0];
        let (a, b) = (globals(&f.joints, &c.frames[0])[0].t, globals(&f.joints, c.frames.last().unwrap())[0].t);
        let went = f64::from(a[1] - b[1]) / f64::from(c.length());
        assert!((went / speed - 1.).abs() < 0.03, "{kind}: {went} metres a second, not {speed}");
    }
}

#[test]
fn a_shut_down_puts_its_lights_out() {
    for k in KINDS {
        let f = moving(k);
        let c = f.clips.iter().find(|c| c.name == "shut_down").unwrap();
        let lit: Vec<usize> = f.joints.iter().enumerate().filter(|j| j.1.name.starts_with("light_")).map(|j| j.0).collect();
        assert!(!lit.is_empty());
        let end = globals(&f.joints, c.frames.last().unwrap());
        let start = globals(&f.joints, &c.frames[0]);
        for i in lit { let up = f.joints[i].parent.unwrap(); assert!((len(sub(end[i].t, end[up].t)) - len(sub(start[i].t, start[up].t))).abs() > 1e-4 || end[i].t[2] < start[i].t[2], "{k}: {} stays lit", f.joints[i].name) }
    }
}

#[test]
fn a_box_for_each_large_part_and_only_on_robots() {
    let f = moving("mech");
    let all = mech::collision(&f).unwrap();
    let all = all.as_array().unwrap();
    assert!((8..40).contains(&all.len()), "{} boxes", all.len());
    assert!(all.iter().all(|b| !b["bone"].as_str().unwrap().starts_with("piston_")));
    assert!(mech::collision(&figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.done()")).is_none());
}

#[test]
fn a_robot_that_stands_still_is_an_asset_with_its_hull() {
    let e = Engine::default();
    let text = "a = Asset('SM_A')\na.add(forge.robot('drone', tris=12000))\na.done('hull')";
    let (_, all, _) = e.build("t.star", text, &[]).unwrap();
    let o = &all[0];
    assert!(o.built.report.triangles > 3000 && o.built.finished.collision.len() == 1);
}

#[test]
fn the_topic_names_every_word_and_is_in_the_list() {
    let s = relay_art::spec::topic("robots").unwrap();
    for w in KINDS.iter().chain(&ACTS).copied().chain(mech::paint::COATS.iter().map(|c| c.0)).chain(mech::paint::GLOWS.iter().map(|c| c.0)) { assert!(s.contains(w), "{w}") }
    assert!(relay_art::spec::TOPICS.contains("robots") && relay_art::spec::CORE.contains("robots"));
}
