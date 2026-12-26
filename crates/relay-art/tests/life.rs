//! A bird, a fish, a spider and a bare skeleton from one line each: whole, alive in all they do, the
//! same again, and plain about what they do not know.

use relay_art::engine::Engine;
use relay_art::life::{made as grown, LifeRecipe, KINDS};
use relay_art::rig::acting::{BLOCKS, DODGES, FALLS, GESTURES, STANCES, STRIKES};
use relay_art::rig::{check::check, globals, math::Trs, Figure};
use relay_art::service::Service;
use relay_mesh::math::{len, sub, V3};
use serde_json::json;
use std::sync::Arc;

fn made(text: &str) -> Vec<Arc<Figure>> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

fn right(what: &str, text: &str) -> Arc<Figure> {
    let f = made(text).remove(0);
    let found = check(&f);
    assert!(found.is_empty(), "{what}: {}", found.iter().map(|x| format!("{x:?}")).collect::<Vec<_>>().join("\n"));
    f
}

fn at(f: &Figure, p: &[Trs], n: &str) -> V3 { globals(&f.joints, p)[f.joint(n).unwrap_or_else(|| panic!("no {n}"))].t }

/// How often each edge of a mesh's points is gone along one way more than the other: none where it is closed.
fn open_edges(f: &Figure) -> usize {
    let mut ids = std::collections::HashMap::new();
    let of: Vec<u32> = f.mesh.positions.iter().map(|p| { let n = ids.len() as u32; *ids.entry(p.map(f32::to_bits)).or_insert(n) }).collect();
    let mut edges = std::collections::HashMap::<(u32, u32), i32>::new();
    // Hairs and small feathers stand open in what they grow from.
    let grown = |m: u32| ["Hair", "Plumage", "Feather"].contains(&f.mats[m as usize].as_str());
    for t in f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|t| !grown(*t.1)).map(|t| t.0) { for k in 0..3 { let (a, b) = (of[t[k] as usize], of[t[(k + 1) % 3] as usize]); *edges.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 } } }
    edges.values().filter(|n| **n != 0).count()
}

/// Each stands on the floor, as large and of about as many triangles as asked for, the same on both sides.
#[test]
fn every_kind_is_whole() {
    for k in KINDS {
        let f = right(k.name, &format!("f = Figure('SK_A')\nf.beast('{}')\n", k.name));
        let (lo, hi) = f.mesh.bounds().unwrap();
        let n = f.mesh.faces() as f32 / k.tris as f32;
        assert!((0.6..1.45).contains(&n), "{}: {} triangles of {}", k.name, f.mesh.faces(), k.tris);
        assert!((lo[0] + hi[0]).abs() < 0.03 * k.size.3 as f32, "{}: {lo:?} {hi:?}", k.name);
        if k.name != "fish" { assert!(lo[2].abs() < 0.02 * k.size.3 as f32, "{}: {lo:?}", k.name) }
        assert_eq!(open_edges(&f), 0, "{}", k.name);
    }
}

#[test]
fn the_same_again_is_the_same() {
    for k in KINDS {
        let one = |threads: usize| rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap().install(|| grown(&LifeRecipe { tris: k.least, ..LifeRecipe::of(k.name).unwrap() }).unwrap());
        let (a, b) = (one(1), one(3));
        assert_eq!(a.parts.len(), b.parts.len());
        for (a, b) in a.parts.iter().zip(&b.parts) { assert!(a.at == b.at && a.tris == b.tris && a.hang == b.hang, "{}", k.name) }
    }
}

/// Both ends of every slider, and few triangles, still make one that is right.
#[test]
fn sliders_hold_at_both_ends() {
    for k in KINDS {
        for end in 0..2 {
            let said: String = k.words.iter().map(|(w, lo, hi, _)| format!(", {w}={}", if end == 0 { lo } else { hi })).collect();
            right(&format!("{} {said}", k.name), &format!("f = Figure('SK_A')\nf.beast('{}', tris={}{said})\n", k.name, k.least));
        }
    }
}

#[test]
fn a_bird_flies_glides_walks_and_lands() {
    let f = right("bird", "f = Figure('SK_A')\nf.beast('bird', tris=9000)\nf.clip('Flap', loop=True).fly('flap')\nf.clip('Glide', loop=True).fly('glide', bank=15)\nf.clip('Hover', loop=True).fly('hover')\nf.clip('Up').fly('take_off')\nf.clip('Down').fly('land')\nf.clip('Walk', loop=True).walk(.4)\nf.clip('Idle', 3).idle()\n");
    let frames = |c: &str| f.clip(c).unwrap().frames.clone();
    let tip = |p: &[Trs]| at(&f, p, "primary_01_l");
    let range = |c: &str| frames(c).iter().map(|p| tip(p)[2]).fold([f32::MAX, f32::MIN], |a, x| [a[0].min(x), a[1].max(x)]);
    let ([a, b], [c, d]) = (range("Flap"), range("Glide"));
    assert!(b - a > 0.15 && d - c < 0.06, "a beat goes {} m, a glide {} m", b - a, d - c);
    // Shut on the ground, wide in the air.
    let wide = |c: &str| frames(c).iter().map(|p| tip(p)[0]).fold(0f32, f32::max);
    assert!(wide("Walk") < 0.4 * wide("Glide"), "{} {}", wide("Walk"), wide("Glide"));
    let up = |c: &str, last: bool| { let v = frames(c); at(&f, if last { v.last().unwrap() } else { &v[0] }, "pelvis")[2] };
    assert!(up("Up", true) > up("Up", false) + 0.3 && up("Down", false) > up("Down", true) + 0.3);
}

/// Each bird has a body of its own, and goes and flies on it.
#[test]
fn birds_are_not_one_another() {
    let shape = |k: &str| {
        let f = right(k, &format!("f = Figure('SK_A')\nf.beast('{k}', height=1, tris=7000)\nf.clip('Flap', loop=True).fly('flap')\nf.clip('Down').fly('land')\nf.clip('Walk', loop=True).walk(.5)\n"));
        let p = f.rest();
        let far = |a: &str, b: &str| len(sub(at(&f, &p, a), at(&f, &p, b)));
        [far("foot_l", "ball_l"), far("head", "thigh_l"), far("wing_01_l", "primary_01_l"), far("wing_01_l", "wing_01_r")]
    };
    let all: Vec<[f32; 4]> = ["bird", "eagle", "gull", "robin", "parrot"].iter().map(|k| shape(k)).collect();
    // A parrot's bare legs are the shortest, a robin is the roundest.
    assert!((0..4).all(|i| all[i][0] > all[4][0]) && [0, 1, 2, 4].iter().all(|i| all[*i][3] < all[3][3]), "{all:?}");
    for i in 0..5 { for j in 0..i { assert!((0..4).any(|k| (all[i][k] / all[j][k] - 1.).abs() > 0.05), "{i} is as {j}: {all:?}") } }
}

#[test]
fn a_fish_swims() {
    let f = right("fish", "f = Figure('SK_A')\nf.beast('fish', tris=7000)\nf.clip('Cruise', loop=True).swim('cruise')\nf.clip('Dart', loop=True).swim('dart')\nf.clip('Hover', loop=True).swim('hover')\n");
    let side = |c: &str, n: &str| f.clip(c).unwrap().frames.iter().map(|p| at(&f, p, n)[0]).fold([f32::MAX, f32::MIN], |a, x| [a[0].min(x), a[1].max(x)]);
    let far = |c: &str, n: &str| { let [a, b] = side(c, n); b - a };
    // Its tail goes much further than its head, and further the harder it swims.
    assert!(far("Cruise", "tail_03") > 3. * far("Cruise", "head") && far("Dart", "tail_03") > far("Hover", "tail_03"), "{} {} {} {}", far("Cruise", "tail_03"), far("Cruise", "head"), far("Dart", "tail_03"), far("Hover", "tail_03"));
}

/// On eight legs and on six: no foot that bears it slides, on the way or on the spot.
#[test]
fn a_spider_walks_on_feet_that_stay() {
    for legs in [8, 6] {
        let f = right(&format!("{legs} legs"), &format!("f = Figure('SK_A')\nf.beast('spider', legs={legs}, tris=9000)\nf.clip('Walk', loop=True).walk(.4)\nf.clip('Run', loop=True).walk(1.2)\nf.clip('Turn').turn(90)\nf.clip('Start').walk(.4, start=True)\nf.clip('Stop').walk(.4, stop=True)\nf.clip('Idle', 3).idle()\n"));
        assert_eq!(f.joints.iter().filter(|j| j.name.starts_with("foot_")).count(), legs);
        let c = f.clip("Walk").unwrap();
        // At any time more than half its feet stand.
        for p in c.frames.iter().step_by(3) {
            let low = f.joints.iter().filter(|j| j.name.starts_with("claw_")).filter(|j| at(&f, p, &j.name)[2] < at(&f, &f.rest(), &j.name)[2] + 0.004).count();
            assert!(2 * low >= legs, "{low} of {legs} feet stand");
        }
    }
}

/// Every move a person has.
fn moves() -> String {
    let (mut text, mut n) = (String::new(), 0);
    let mut say = |s: String| { n += 1; text += &format!("f.clip('C{n}'{s}\n") };
    for s in STRIKES { say(format!(").strike('{s}')")) }
    for s in GESTURES { say(format!(").gesture('{s}')")) }
    for s in STANCES { say(format!(", loop=True).idle(stance='{s}')")) }
    for s in BLOCKS { say(format!(").block('{s}')")) }
    for s in DODGES { say(format!(").dodge('{s}')")) }
    for s in FALLS { say(format!(").fall('{s}')")) }
    say(", loop=True).walk(1.4)".into());
    say(", loop=True).walk(3.8)".into());
    say(", loop=True).walk(6.5)".into());
    text
}

/// Of the size and as fine as each comes with nothing said, in all it can do: an export refuses what a check of the clips alone lets by.
#[test]
fn every_animal_exports_as_it_comes_with_all_it_does() { exports("animals", |k| k != "skeleton") }

#[test]
fn a_skeleton_exports_as_it_comes_with_all_it_does() { exports("bones", |k| k == "skeleton") }

fn exports(tag: &str, of: impl Fn(&str) -> bool) {
    let flies: String = ["flap", "glide", "hover", "take_off", "land"].iter().map(|m| format!("f.clip('{m}'{}).fly('{m}')\n", if m.ends_with('d') || *m == "take_off" { "" } else { ", loop=True" })).collect();
    let swims: String = ["cruise", "dart", "hover"].iter().map(|m| format!("f.clip('{m}', loop=True).swim('{m}')\n")).collect();
    let walks = |speed: f32| format!("f.clip('Walk', loop=True).walk({speed})\nf.clip('Start').walk({speed}, start=True)\nf.clip('Stop').walk({speed}, stop=True)\nf.clip('Turn').turn(90)\nf.clip('Idle', loop=True).idle()\n");
    let root = std::env::temp_dir().join(format!("relay-art-life-{tag}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&root);
    std::fs::create_dir_all(&root).unwrap();
    let s = Service::new(Default::default());
    let mut bad = Vec::new();
    for k in KINDS.iter().filter(|k| of(k.name)) {
        let does = match k.name { "fish" => swims.clone(), "spider" => walks(0.5), "skeleton" => walks(1.4) + &moves(), _ => format!("{flies}{}f.clip('Bite').strike('bite')\n", walks(if k.name == "robin" { 0.12 } else { 0.25 })) };
        for (more, tag) in [("", ""), (", legs=6", "_6")].into_iter().take(if k.name == "spider" { 2 } else { 1 }) {
            let name = format!("{}{tag}", k.name);
            std::fs::write(root.join(format!("{name}.star")), format!("f = Figure('SK_A')\nf.beast('{}'{more})\n{does}", k.name)).unwrap();
            let a = s.handle(&json!({"op": "export", "root": root, "recipe": format!("{name}.star"), "dir": format!("out_{name}")}));
            if a["ok"] != true { bad.push(format!("{name}: {} {}", a["error"]["message"], a["failed"])) }
        }
    }
    let _ = std::fs::remove_dir_all(&root);
    assert!(bad.is_empty(), "{}", bad.join("\n"));
}

/// Every move a person has, on bare bones.
#[test]
fn a_skeleton_does_what_a_person_does() {
    let text = format!("f = Figure('SK_A')\nf.beast('skeleton', tris=16000)\n{}", moves());
    let person = |t: &str| t.replace("f.beast('skeleton', tris=16000)", "f.human()");
    let (bones, flesh) = (made(&text).remove(0), made(&person(&text)).remove(0));
    // Nothing is wrong that is not wrong of a person in the same clip. Bare bones weigh elsewhere than flesh does.
    let of = |f: &Figure| -> Vec<String> { check(f).iter().filter(|x| x.check != "balance").map(|x| format!("{x:?}")).collect() };
    let known = of(&flesh);
    let new: Vec<String> = of(&bones).into_iter().filter(|x| !known.contains(x)).collect();
    assert!(new.is_empty(), "{}", new.join("\n"));
    assert!(flesh.joints.iter().all(|j| j.name.contains("eye") || bones.joint(&j.name).is_some()), "a bone of a person's is missing");
}

/// A body of one's own with wings and no legs beats them; one on eight legs walks with none of them named.
#[test]
fn bodies_of_ones_own_fly_and_crawl() {
    let f = right("wings", "f = Figure('SK_W')\nf.bone('root')\nf.bone('body', 'root', at=(0, 0, .07))\nfor s, k in (('l', 1), ('r', -1)):\n    f.bone('wing_01_' + s, 'body', at=(k * .06, 0, .1))\n    f.bone('wing_02_' + s, 'wing_01_' + s, at=(k * .3, 0, .1))\nf.egg('body', (.07, .15, .07))\nf.cap('wing_01_l', 'wing_01_l+.24,0,0', .03, .025, both=True)\nf.cap('wing_02_l', 'wing_02_l+.25,0,0', .025, .01, both=True)\nf.grow(.012, tris=3000)\nf.done()\nf.clip('Flap', loop=True).fly('flap')\nf.clip('Glide', loop=True).fly('glide')\n");
    let z: Vec<f32> = f.clip("Flap").unwrap().frames.iter().map(|p| at(&f, p, "wing_02_l")[2] - at(&f, p, "body")[2]).collect();
    assert!(z.iter().fold(f32::MIN, |a, x| a.max(*x)) - z.iter().fold(f32::MAX, |a, x| a.min(*x)) > 0.1, "{z:?}");
    let s = right("crawler", "f = Figure('SK_S')\nf.bone('root')\nf.bone('body', 'root', at=(0, 0, .3))\nfor i in range(4):\n    y = (i - 1.5) * .12\n    for s, k in (('l', 1), ('r', -1)):\n        n = '_%d_%s' % (i, s)\n        f.bone('hip' + n, 'body', at=(k * .1, y, .3))\n        f.bone('knee' + n, 'hip' + n, at=(k * .3, y * 1.6, .45))\n        f.bone('tip' + n, 'knee' + n, at=(k * .5, y * 2.2, .02))\nf.egg('body', (.13, .25, .08))\nfor i in range(4):\n    f.cap('hip_%d_l' % i, 'knee_%d_l' % i, .025, .02, both=True)\n    f.cap('knee_%d_l' % i, 'tip_%d_l' % i, .02, .012, both=True)\nf.grow(.015, tris=4000)\nf.done()\nf.clip('Walk', loop=True).walk(.4)\n");
    let moved = s.clip("Walk").unwrap().frames.iter().map(|p| at(&s, p, "tip_0_l")[1]).fold([f32::MAX, f32::MIN], |a, x| [a[0].min(x), a[1].max(x)]);
    assert!(moved[1] - moved[0] > 0.05, "{moved:?}");
}

#[test]
fn unknown_words_are_answered_with_the_known() {
    let of = |x: &str| fault(&format!("f = Figure('SK_A')\n{x}\n"));
    for (said, told) in [
        ("f.beast('brid')", "bird"), ("f.beast('bird', wing=2)", "wings"), ("f.beast('fish', legs=2)", "fins"), ("f.beast('spider', legs=7)", "8 or 6"), ("f.beast('skeleton', height=40)", "metres"),
        ("f.beast('bird')\nf.texture(tex.body(f, coat='pigeon'))", "crow"), ("f.beast('fish')\nf.texture(tex.body(f, mane='#fff'))", "coat"),
        ("f.beast('fish')\nf.clip('A').swim('butterfly')", "cruise"), ("f.beast('spider')\nf.clip('A').fly('flap')", "wing"),
    ] { let e = of(said); assert!(e.contains(told), "{said}: {e}") }
}

/// Every coat of every kind paints, and no two are alike.
#[test]
fn every_coat_paints() {
    use relay_art::tex::{paint::pixels, Kind};
    for k in KINDS {
        let mut seen: Vec<(&str, V3)> = Vec::new();
        // The other birds have a crow's coats: only their own is painted again.
        for coat in k.coats.iter().take(if ["eagle", "gull", "robin", "parrot"].contains(&k.name) { 1 } else { 9 }) {
            let f = made(&format!("f = Figure('SK_A')\nf.beast('{}', tris={})\nf.texture(tex.body(f, coat='{coat}'), size=256)\n", k.name, k.least)).remove(0);
            let (_, png) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
            let mean: V3 = std::array::from_fn(|c| png.iter().map(|p| p[c] as f32).sum::<f32>() / png.len() as f32);
            assert!(seen.iter().all(|s| len(sub(s.1, mean)) > 2.), "{} {coat} is as {seen:?}: {mean:?}", k.name);
            seen.push((coat, mean));
        }
    }
}
