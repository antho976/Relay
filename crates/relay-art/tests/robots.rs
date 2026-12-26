//! Robots: every kind whole, moving as the clips' own checks ask, the same each time, and with errors that say what there is.

use relay_art::engine::Engine;
use relay_art::mech::{self, moves, Robot};
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::collections::{BTreeMap, HashMap};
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
    figure(&format!("f = Figure('SK_A')\nf.robot('{kind}', tris=32000, size=256)\nf.done()\n{}", ACTS.map(|a| format!("f.clip('{a}').robot('{a}')\n")).concat()))
}
fn robot(kind: &str, tris: u32) -> Robot { Robot { kind: kind.into(), height: mech::kind(kind).unwrap().height, tris, number: "07".into(), legs: 8 } }

#[test]
fn every_kind_is_whole_and_stands_on_the_ground() {
    for k in KINDS {
        let (own, b) = (mech::kind(k).unwrap(), robot(k, mech::kind(k).unwrap().tris).built());
        let n: usize = b.parts.iter().map(|p| p.2.tris.len()).sum();
        assert!(n as u32 <= own.tris && n as f32 > own.tris as f32 * 0.5, "{k}: {n} triangles of {}", own.tris);
        let (mut lo, mut hi) = (f32::MAX, f32::MIN);
        for p in b.parts.iter().flat_map(|p| &p.2.pts) { assert!(p.iter().all(|x| x.is_finite())); lo = lo.min(p[2]); hi = hi.max(p[2]) }
        assert!(lo.abs() < 0.01 * own.height as f32, "{k} stands at {lo}");
        assert!((hi / own.height as f32 - 1.).abs() < 0.12, "{k} is {hi} high");
        // Every part is on a bone there is, or finds its own.
        for (bone, _, _) in &b.parts { if let Some(x) = bone { assert!(b.bones.iter().any(|j| j.name == *x), "{k}: no bone {x}") } }
    }
}

#[test]
fn fewer_triangles_when_asked_and_never_fewer_than_said() {
    for k in KINDS {
        let of = |t: u32| robot(k, t).built().parts.iter().map(|p| p.2.tris.len()).sum::<usize>() as u32;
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
    let text = "f = Figure('SK_A')\nf.robot('drone', tris=14000, size=256)\nf.done()\nf.clip('Walk', loop=True).robot('walk')";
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
    assert_eq!(f.joint("kneecap_l").is_some(), kind == "humanoid");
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
                assert!((0.55..1.30).contains(&far), "{kind} {} frame {n}: {} is {far} of its length", c.name, f.joints[*a].name);
                // Each end looks at the other.
                let axis = relay_art::rig::math::turn(relay_art::rig::math::qmul(g[*a].r, relay_art::rig::math::inv(rest[*a].r)), unit(was));
                assert!(dot(axis, unit(now)) > 0.9995, "{kind} {} frame {n}: {} looks past its other end", c.name, f.joints[*a].name);
            }
        }
        // A hose keeps to both its ends, is never drawn out, and does not fold.
        let hoses: Vec<Vec<usize>> = (1..).map_while(|n| (1..=mech::kit::LINKS).map(|i| f.joint(&format!("hose_{n}_{i}"))).collect::<Option<Vec<_>>>()).collect();
        assert!(!hoses.is_empty() || kind == "drone");
        for (n, p) in c.frames.iter().enumerate() {
            let g = globals(&f.joints, p);
            for h in &hoses {
                for e in [h[0], h[h.len() - 1]] {
                    let up = f.joints[e].parent.unwrap();
                    assert!(len(sub(g[e].t, g[up].then(&f.joints[e].rest).t)) < size * 1e-3, "{kind} {} frame {n}: {} left its end", c.name, f.joints[e].name);
                }
                let far = |g: &[relay_art::rig::math::Trs]| h.windows(2).map(|w| len(sub(g[w[1]].t, g[w[0]].t))).sum::<f32>();
                let k = far(&g) / far(&rest);
                assert!((0.85..1.20).contains(&k), "{kind} {} frame {n}: {} is {k} of its length", c.name, f.joints[h[0]].name);
            }
        }
        // A kneecap goes half as far round as its knee.
        for (cap, knee) in ["l", "r"].iter().filter_map(|s| Some((f.joint(&format!("kneecap_{s}"))?, f.joint(&format!("calf_{s}"))?))) {
            for (n, p) in c.frames.iter().enumerate() {
                let turned = |j: usize| { let (a, b) = (p[j].r, f.joints[j].rest.r); 2. * (0..4).map(|i| a[i] * b[i]).sum::<f32>().abs().min(1.).acos() };
                assert!((turned(cap) - turned(knee) / 2.).abs() < 0.01, "{kind} {} frame {n}: the cap {} and the knee {}", c.name, turned(cap), turned(knee));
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
        // From in front of each face of a light: is there something over it, whichever way one looks at it?
        let seen = |frame: usize| {
            let at = f.posed(&c.frames[frame], &[]);
            let (mut glows, mut rest) = (Vec::new(), Vec::new());
            for t in f.mesh.tris() { let q = t.map(|v| at[v as usize]); if lit.contains(&(f.skin[t[0] as usize][0].0 as usize)) { glows.push(q) } else { rest.push(q) } }
            let tree = relay_mesh::bvh::Bvh::new(rest);
            let size = mech::kind(k).unwrap().height as f32;
            let big = |t: &[V3; 3]| len(cross(sub(t[1], t[0]), sub(t[2], t[0])));
            let (mut out, mut all) = (0f32, 0f32);
            for t in &glows {
                let n = unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
                let mid = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
                all += big(t);
                let side = unit(cross(n, if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
                let other = cross(n, side);
                let ways = [n, unit(add(n, side)), unit(sub(n, side)), unit(add(n, other)), unit(sub(n, other))];
                if ways.iter().any(|w| tree.ray(add(mid, mul(*w, size * 2e-5)), *w, size * 3.).is_none()) { out += big(t) }
            }
            out / all
        };
        assert!(seen(0) > 0.03, "{k}: its lights are not seen to begin with");
        let left = seen(c.frames.len() - 1);
        assert!(left < 0.004, "{k}: {:.1} % of its lights still show", left * 100.);
    }
}

#[test]
fn a_box_for_each_large_part_and_only_on_robots() {
    let f = moving("mech");
    let all = mech::collision(&f).unwrap();
    let all = all.as_array().unwrap();
    assert!((8..44).contains(&all.len()), "{} boxes", all.len());
    assert!(all.iter().all(|b| !["piston_", "hose_", "missile_"].iter().any(|w| b["bone"].as_str().unwrap().starts_with(w))));
    assert!(mech::collision(&figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.done()")).is_none());
}

#[test]
fn a_robot_that_stands_still_is_an_asset_with_its_hull() {
    let e = Engine::default();
    let text = "a = Asset('SM_A')\na.add(forge.robot('drone', tris=14000))\na.done('hull')";
    let (_, all, _) = e.build("t.star", text, &[]).unwrap();
    let o = &all[0];
    assert!(o.built.report.triangles > 3000 && o.built.finished.collision.len() == 1);
    assert!(o.built.finished.mesh.v2s("uv").is_some_and(|u| u.iter().any(|x| *x != [0.; 2])), "an asset is not let out without UVs");
    // As it comes, none is over what an asset may have.
    for k in KINDS {
        let (_, all, _) = e.build("t.star", &format!("a = Asset('SM_A')\na.add(forge.robot('{k}'))\na.done('hull')"), &[]).unwrap();
        assert!(all[0].built.report.triangles <= 120_000, "{k}: {}", all[0].built.report.triangles);
    }
}

#[test]
fn the_topic_names_every_word_and_is_in_the_list() {
    let s = relay_art::spec::topic("robots").unwrap();
    for w in KINDS.iter().chain(&ACTS).copied().chain(mech::paint::COATS.iter().map(|c| c.0)).chain(mech::paint::GLOWS.iter().map(|c| c.0)) { assert!(s.contains(w), "{w}") }
    assert!(relay_art::spec::TOPICS.contains("robots") && relay_art::spec::topic("core").unwrap().contains("robots ("));
}

/// How far a point is from a triangle.
fn off(p: V3, t: &[V3; 3]) -> f32 {
    let n = cross(sub(t[1], t[0]), sub(t[2], t[0]));
    let edge = |a: V3, b: V3| { let d = sub(b, a); let k = (dot(sub(p, a), d) / dot(d, d).max(1e-18)).clamp(0., 1.); len(sub(p, add(a, mul(d, k)))) };
    if len(n) > 1e-12 && (0..3).all(|i| dot(cross(sub(t[(i + 1) % 3], t[i]), sub(p, t[i])), n) >= 0.) { return dot(unit(n), sub(p, t[0])).abs() }
    edge(t[0], t[1]).min(edge(t[1], t[2])).min(edge(t[2], t[0]))
}
/// Whether the line from the one point to the other goes through a triangle.
fn through(a: V3, b: V3, t: &[V3; 3]) -> bool {
    let (d, e, g) = (sub(b, a), sub(t[1], t[0]), sub(t[2], t[0]));
    let p = cross(d, g);
    let det = dot(e, p);
    if det.abs() < 1e-14 { return false }
    let s = sub(a, t[0]);
    let (u, q) = (dot(s, p) / det, cross(s, e));
    let (v, k) = (dot(d, q) / det, dot(g, q) / det);
    u >= 0. && v >= 0. && u + v <= 1. && (0. ..=1.).contains(&k)
}
struct Island { bone: Option<String>, what: &'static str, tris: Vec<[V3; 3]>, lo: V3, hi: V3 }
fn root(up: &[usize], mut i: usize) -> usize { while up[i] != i { i = up[i] } i }

/// Each piece of one touches another of its own bone, down to the last bolt, and what is on a bone touches what is on one
/// next to that: so nothing floats, and in no clip either, since a piece goes with its bone.
#[test]
fn nothing_on_them_floats() {
    for k in KINDS {
        let r = robot(k, mech::kind(k).unwrap().tris);
        let (b, near) = (r.built(), 0.004 * r.height as f32);
        let mut all: Vec<Island> = Vec::new();
        for (bone, stuff, skin) in &b.parts {
            let (mut up, mut at): (Vec<usize>, HashMap<[i32; 3], usize>) = ((0..skin.tris.len()).collect(), HashMap::new());
            for (i, v) in skin.tris.iter().enumerate().flat_map(|(i, t)| t.map(|v| (i, v))) {
                let j = *at.entry(skin.pts[v as usize].map(|x| (x / near * 800.).round() as i32)).or_insert(i);
                let (x, y) = (root(&up, i), root(&up, j));
                up[x] = y;
            }
            let mut of: BTreeMap<usize, Vec<[V3; 3]>> = BTreeMap::new();
            for (i, t) in skin.tris.iter().enumerate() { of.entry(root(&up, i)).or_default().push(t.map(|v| skin.pts[v as usize])) }
            all.extend(of.into_values().map(|tris| {
                let side = |f: fn(f32, f32) -> f32, from: f32| tris.iter().flatten().fold([from; 3], |a, p| std::array::from_fn(|k| f(a[k], p[k])));
                Island { bone: bone.clone(), what: stuff.name(), lo: side(f32::min, f32::MAX), hi: side(f32::max, f32::MIN), tris }
            }));
        }
        let over: HashMap<&str, Option<&str>> = b.bones.iter().map(|j| (j.name.as_str(), j.parent.as_deref())).collect();
        let kin = |a: &Island, b: &Island| match (&a.bone, &b.bone) { (Some(x), Some(y)) => x == y || over[x.as_str()] == Some(y) || over[y.as_str()] == Some(x), _ => true };
        let meet = |a: &Island, b: &Island, near: f32| {
            if (0..3).any(|k| a.lo[k] - near > b.hi[k] || b.lo[k] - near > a.hi[k]) { return false }
            let cut = |a: &Island, b: &Island| a.tris.iter().any(|t| (0..3).any(|i| b.tris.iter().any(|q| through(t[i], t[(i + 1) % 3], q))));
            let lies = |a: &Island, b: &Island| a.tris.iter().flatten().any(|p| b.tris.iter().any(|t| off(*p, t) < near));
            cut(a, b) || cut(b, a) || lies(a, b) || lies(b, a)
        };
        let mut up: Vec<usize> = (0..all.len()).collect();
        for i in 0..all.len() { for j in 0..i {
            let (x, y) = (root(&up, i), root(&up, j));
            if x != y && kin(&all[i], &all[j]) && meet(&all[i], &all[j], near) { up[x] = y }
        } }
        // And on each bone by itself, four times as near.
        let mut own: Vec<usize> = (0..all.len()).collect();
        for i in 0..all.len() { for j in 0..i {
            let (x, y) = (root(&own, i), root(&own, j));
            if x != y && all[i].bone.is_some() && all[i].bone == all[j].bone && meet(&all[i], &all[j], near / 4.) { own[x] = y }
        } }
        let mut groups: BTreeMap<&str, BTreeMap<usize, (usize, usize)>> = BTreeMap::new();
        for (i, a) in all.iter().enumerate() { if let Some(n) = a.bone.as_deref().filter(|n| !n.starts_with("light_")) { let e = groups.entry(n).or_default().entry(root(&own, i)).or_insert((0, i)); e.0 += a.tris.len() } }
        for (n, g) in &groups {
            let most = g.values().map(|x| x.0).max().unwrap();
            let off: Vec<String> = g.values().filter(|x| x.0 < most).map(|x| format!("{} at {:?}", all[x.1].what, all[x.1].lo)).collect();
            assert!(off.is_empty(), "{k}: on {n} {} stand off the rest: {:?}", off.len(), &off[..off.len().min(6)]);
        }
        let whole = root(&up, 0);
        let loose: Vec<String> = (0..all.len()).filter(|i| root(&up, *i) != whole).map(|i| format!("{} on {:?} at {:?}", all[i].what, all[i].bone, all[i].lo)).collect();
        assert!(loose.is_empty(), "{k}: {} of {} float: {:?}", loose.len(), all.len(), &loose[..loose.len().min(6)]);
    }
}

/// How large the largest spot is where one sees the inside of something, in pixels, and where: from `turn` and `tilt`
/// degrees, a face's back being what is nearest.
fn inside(tris: &[[u32; 3]], at: &[V3], [turn, tilt]: [f32; 2], px: f32) -> (usize, V3) {
    let ((ts, tc), (us, uc)) = (turn.to_radians().sin_cos(), tilt.to_radians().sin_cos());
    let (eye, right) = ([ts * uc, -tc * uc, us], [tc, ts, 0.]);
    let up = cross(eye, right);
    let q: Vec<V3> = at.iter().map(|p| [dot(*p, right) / px, dot(*p, up) / px, dot(*p, eye)]).collect();
    let side = |k: usize| q.iter().fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[k]), h.max(p[k])));
    let ((x0, x1), (y0, y1)) = (side(0), side(1));
    let (w, h) = ((x1 - x0) as usize + 4, (y1 - y0) as usize + 4);
    let mut seen = vec![(f32::MIN, 0usize, false); w * h];
    for (n, t) in tris.iter().enumerate() {
        let [a, b, c] = t.map(|v| { let p = q[v as usize]; [p[0] - x0 + 1., p[1] - y0 + 1., p[2]] });
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if area.abs() < 1e-9 { continue }
        let range = |k: usize| (a[k].min(b[k]).min(c[k]) as usize)..=(a[k].max(b[k]).max(c[k]) as usize);
        for y in range(1) { for x in range(0) {
            let (i, j) = (x as f32 + 0.5, y as f32 + 0.5);
            let u = ((i - a[0]) * (c[1] - a[1]) - (j - a[1]) * (c[0] - a[0])) / area;
            let v = ((b[0] - a[0]) * (j - a[1]) - (b[1] - a[1]) * (i - a[0])) / area;
            let z = a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v;
            if u >= 0. && v >= 0. && u + v <= 1. && z > seen[y * w + x].0 { seen[y * w + x] = (z, n, area < 0.) }
        } }
    }
    let mut most = (0, [0.; 3]);
    for i in 0..seen.len() {
        if !std::mem::take(&mut seen[i].2) { continue }
        let (mut spot, mut k) = (vec![i], 0);
        while k < spot.len() { for j in [spot[k] - 1, spot[k] + 1, spot[k] - w, spot[k] + w] { if std::mem::take(&mut seen[j].2) { spot.push(j) } } k += 1 }
        if spot.len() > most.0 { most = (spot.len(), at[tris[seen[i].1][0] as usize]) }
    }
    most
}

/// Nobody sees into any part of them, standing or in a clip: no form folds over itself, and none has a hole.
fn is_shut(kind: &str) {
    let least = mech::least(kind);
    for t in [mech::kind(kind).unwrap().tris, 32_000.max(least), least] { is_shut_at(kind, t) }
}
fn is_shut_at(kind: &str, t: u32) {
    let whole = t == mech::kind(kind).unwrap().tris;
    // Coarse, it is looked at as it stands and in one clip.
    let acts = if whole { &ACTS[..] } else { &ACTS[2..3] };
    let f = figure(&format!("f = Figure('SK_A')\nf.robot('{kind}', tris={t}, size=256)\nf.done()\n{}", acts.iter().map(|a| format!("f.clip('{a}').robot('{a}')\n")).collect::<String>()));
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    // As fine as what is 1.8 m high is looked at with 4 mm to a pixel.
    let px = 0.004 * (mech::kind(kind).unwrap().height as f32 / 1.8).max(1.);
    let views: Vec<[f32; 2]> = (0..8).map(|i| [45. * i as f32, if i % 2 == 0 { 8. } else { 25. }]).chain([[20., 62.], [200., -20.]]).collect();
    let mut poses = vec![("standing".to_string(), f.mesh.positions.to_vec())];
    for c in &f.clips { for i in (0..c.frames.len()).step_by(c.frames.len().div_ceil(6)) { poses.push((format!("{} frame {i}", c.name), f.posed(&c.frames[i], &[]))) } }
    let bad: Vec<String> = std::thread::scope(|s| {
        let jobs: Vec<_> = poses.chunks(poses.len().div_ceil(4)).map(|l| { let (tris, views) = (&tris, &views); s.spawn(move || l.iter().flat_map(|(name, at)| views.iter().filter_map(move |v| { let (n, p) = inside(tris, at, *v, px); (n > 18).then(|| format!("{name} from {v:?}: {n} pixels at {p:.2?}")) })).collect::<Vec<_>>()) }).collect();
        jobs.into_iter().flat_map(|j| j.join().unwrap()).collect()
    });
    assert!(bad.is_empty(), "{kind} of {t}: one sees into it, {} times: {:#?}", bad.len(), &bad[..bad.len().min(12)]);
}
#[test] fn a_drone_is_shut() { is_shut("drone") }
#[test] fn a_spider_is_shut() { is_shut("spider") }
#[test] fn a_humanoid_is_shut() { is_shut("humanoid") }
#[test] fn a_mech_is_shut() { is_shut("mech") }
