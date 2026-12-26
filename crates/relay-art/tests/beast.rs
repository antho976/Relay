//! Beasts made whole: closed, rigged and alive in every gait and act there is for them, painted
//! where they are, and sensible when asked for what they are not.

use relay_art::engine::Engine;
use relay_art::rig::beast::{head::SHAPES, kinds::KINDS};
use relay_art::rig::{check::check, globals, Figure};
use relay_art::tex::{paint::pixels, Kind};
use relay_mesh::math::{add, len, mul, sub, V3};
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

/// What a mesh holds that is closed: of which material, and how much room is in it, less than none inside out.
fn closed(m: &relay_mesh::Mesh) -> Vec<(u32, f32)> {
    let mut of: Vec<u32> = (0..m.positions.len() as u32).collect();
    fn top(of: &mut [u32], mut v: u32) -> u32 { while of[v as usize] != v { of[v as usize] = of[of[v as usize] as usize]; v = of[v as usize] } v }
    for t in m.tris() { for v in &t[1..] { let (a, b) = (top(&mut of, t[0]), top(&mut of, *v)); of[a.max(b) as usize] = a.min(b) } }
    // Its material, its room, and how often each of its edges is gone along one way more than the other.
    type Part = (u32, f32, std::collections::BTreeMap<(u32, u32), i32>);
    let mut parts: std::collections::BTreeMap<u32, Part> = Default::default();
    for (t, mat) in m.tris().zip(m.u32s("mat").unwrap()) {
        let p = parts.entry(top(&mut of, t[0])).or_insert((*mat, 0., Default::default()));
        // From a place of its own: from the floor's middle, a metre off, what a whisker holds is less than the last digit.
        let own = m.positions[top(&mut of, t[0]) as usize];
        let [a, b, c] = t.map(|v| sub(m.positions[v as usize], own));
        p.1 += relay_mesh::math::dot(a, relay_mesh::math::cross(b, c)) / 6.;
        for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); *p.2.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 } }
    }
    parts.into_values().filter(|p| p.2.values().all(|n| *n == 0)).map(|p| (p.0, p.1)).collect()
}

/// Every kind stands closed and rigged on the floor, of about as many triangles as were asked for;
/// its face moves, and no lip hangs on to the other.
#[test]
fn every_kind_is_whole() {
    let shapes: String = SHAPES.iter().map(|s| format!("f.face('{s}')\n")).collect();
    for k in KINDS {
        let kind = k.name;
        let f = made(&format!("f = Figure('SK_A')\nf.beast('{kind}', tris=16000)\n{shapes}")).remove(0);
        let found = check(&f);
        assert!(found.is_empty(), "{kind}: {found:?}");
        let (lo, hi) = f.mesh.bounds().unwrap();
        let tall = k.height as f32;
        assert!(lo[2].abs() < 0.02 * tall && (lo[0] + hi[0]).abs() < 0.04 * tall && (10_000..24_000).contains(&f.mesh.faces()), "{kind}: {lo:?} {hi:?} {}", f.mesh.faces());
        assert_eq!(f.morphs.len(), SHAPES.len());
        for (what, vol) in closed(&f.mesh) { assert!(vol > 0., "{kind}: a closed piece of {} is inside out: {vol}", f.mats[what as usize]) }
        let mouth = f.mats.iter().position(|m| m == "Mouth").unwrap() as u32;
        let skin: Vec<[u32; 3]> = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 != mouth).map(|x| x.0).collect();
        for (i, m) in f.morphs.iter().enumerate() {
            let by: Vec<f32> = (0..f.morphs.len()).map(|x| f32::from(x == i)).collect();
            let at = f.posed(&f.rest(), &by);
            if m.name == "jaw_open" { assert!(m.moves.iter().any(|x| x.1[2] < -0.05 * tall) && f.mesh.faces() > 0, "{kind}: its mouth stays shut") }
            assert!(m.moves.len() > 20 || (m.name == "ears_back" && k.skull.ear_size[0] <= 0.), "{kind} {}: {}", m.name, m.moves.len());
            for [a, b] in skin.iter().flat_map(|t| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]]) {
                let l = |p: &[V3]| len(sub(p[a as usize], p[b as usize]));
                let was = l(&f.mesh.positions);
                assert!(was > 0.03 * tall || l(&at) - was < 0.055 * tall, "{kind} {}: an edge at {:?} goes from {was} to {}", m.name, f.mesh.positions[a as usize], l(&at));
            }
        }
    }
}

/// The same recipe is the same beast, however often and on however many threads it is made.
#[test]
fn the_same_again_is_the_same() {
    let one = |threads: usize| rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap().install(|| relay_art::rig::beast::made(&relay_art::rig::beast::build::BeastRecipe { tris: 9000, ..relay_art::rig::beast::build::BeastRecipe::of("wolf").unwrap() }).unwrap());
    let (a, b) = (one(1), one(3));
    assert_eq!(a.parts.len(), b.parts.len());
    for (a, b) in a.parts.iter().zip(&b.parts) { assert!(a.at == b.at && a.tris == b.tris && a.hang == b.hang) }
}

/// Every gait and act for four legs is right on every kind: the tool's own checks find nothing,
/// blades ride, tails follow and wings lie shut.
#[test]
fn every_kind_moves() {
    for k in KINDS {
        let kind = k.name;
        let s = (k.height as f32 / 0.8).sqrt();
        let f = made(&format!("f = Figure('SK_A')\nf.beast('{kind}', tris=7000)\nf.clip('Walk', loop=True).walk({:.2})\nf.clip('Trot', loop=True).walk({:.2})\nf.clip('Gallop', loop=True).walk({:.2})\nf.clip('Idle', 3).idle()\nf.clip('Bite').strike('bite')\nf.clip('Roar').gesture('roar')\nf.clip('Die').fall()\n", 1.1 * s, 2.9 * s, 7.5 * s)).remove(0);
        let found = check(&f);
        assert!(found.is_empty(), "{kind}: {found:?}");
        // What rides over its stride: a blade, or on two legs the tail that balances it.
        let four = f.joint("forefoot_l").is_some();
        let blade = f.joint(if four { "scapula_l" } else { "tail_03" }).unwrap();
        assert!(four || !f.joints.iter().any(|j| j.name.starts_with("scapula")));
        let turn = |c: &str| { let c = f.clip(c).unwrap(); let r = f.rest()[blade].r; c.frames.iter().map(|p| 1. - p[blade].r.iter().zip(r).map(|(a, b)| a * b).sum::<f32>().abs()).fold(0f32, f32::max) };
        assert!(turn("Walk") > if four { 1e-3 } else { 1e-4 } && (!four || turn("Gallop") >= turn("Walk")), "{kind}: the blades ride {} {}", turn("Walk"), turn("Gallop"));
        if k.wing.is_some() {
            // Of its wings alone: its tail swings.
            let on: Vec<usize> = (0..f.joints.len()).filter(|j| f.joints[*j].name.starts_with("wing_")).collect();
            let wide = |p: &[relay_art::rig::math::Trs]| { let g = globals(&f.joints, p); on.iter().map(|j| g[*j].t[0].abs()).fold(0f32, f32::max) };
            let spread = wide(&f.rest());
            for c in ["Walk", "Gallop", "Idle"] { for p in f.clip(c).unwrap().frames.iter().step_by(6) { let at = wide(p); assert!(at < 0.42 * spread, "{c}: wings are not shut: {at} of {spread}") } }
            let most = f.clip("Roar").unwrap().frames.iter().map(|p| wide(p)).fold(0f32, f32::max);
            assert!(most > 0.6 * spread, "a roar spreads its wings: {most} of {spread}");
        }
    }
}

/// On two legs it stands on its toes, is over its feet as it stands on one, and comes down on both from a leap.
#[test]
fn two_legs_and_a_tail_balance() {
    let f = made("f = Figure('SK_A')\nf.beast('raptor', tris=7000)\nf.clip('Walk', loop=True).walk(1.2)\nf.clip('Claw').strike('claw')\nf.clip('Pounce').strike('pounce', far=2.5)\n").remove(0);
    let at = |p: &[relay_art::rig::math::Trs], n: &str| globals(&f.joints, p)[f.joint(n).unwrap()].t;
    assert!(at(&f.rest(), "foot_l")[2] > 0.25 && at(&f.rest(), "hand_l")[2] > 0.4);
    // The hips go to the side of the foot that bears them.
    let side = |up: &str, on: &str, clip: &str| f.clip(clip).unwrap().frames.iter().filter(|p| at(p, up)[2] - at(p, on)[2] > 0.10).map(|p| at(p, "pelvis")[0]).fold([0f32; 2], |a, x| [a[0] + x, a[1] + 1.]);
    let (l, r) = (side("foot_r", "foot_l", "Walk"), side("foot_l", "foot_r", "Walk"));
    assert!(l[1] > 2. && r[1] > 2. && l[0] / l[1] > r[0] / r[1] + 0.01, "{l:?} {r:?}");
    let c = side("foot_r", "foot_l", "Claw");
    assert!(c[1] > 3. && c[0] / c[1] > 0.04, "{c:?}");
    let last = f.clip("Pounce").unwrap().frames.last().unwrap();
    assert!((at(last, "pelvis")[1] - at(&f.rest(), "pelvis")[1] + 2.5).abs() < 0.05);
    // A person with a tail is a person.
    assert!(!relay_art::rig::acting::beast::is(&made("f = Figure('SK_A')\nf.human()\n")[0]) && relay_art::rig::acting::beast::is(&f));
}

#[test]
fn what_has_wings_flies() {
    let w = made("f = Figure('SK_A')\nf.beast('wyvern', tris=7000)\nf.clip('Flap', loop=True).fly('flap')\nf.clip('Up').fly('take_off', high=4)\nf.clip('Down').fly('land', high=4)\n");
    let found = check(&w[0]);
    assert!(found.is_empty() && w[0].joint("hand_l").is_none(), "{found:?}");
    let f = made("f = Figure('SK_A')\nf.beast('dragon', tris=7000)\nf.clip('Flap', loop=True).fly('flap')\nf.clip('Hover', loop=True).fly('hover')\nf.clip('Glide', loop=True).fly('glide', bank=20)\nf.clip('Up').fly('take_off', high=4)\nf.clip('Down').fly('land', high=4)\n").remove(0);
    let found = check(&f);
    assert!(found.is_empty(), "{found:?}");
    let tip = f.joint("wing_a2_l").unwrap();
    let high = |c: &str| f.clip(c).unwrap().frames.iter().map(|p| globals(&f.joints, p)[tip].t[2]).collect::<Vec<_>>();
    let range = |v: &[f32]| v.iter().fold([f32::MAX, f32::MIN], |a, x| [a[0].min(*x), a[1].max(*x)]);
    let ([a, b], [c, d]) = (range(&high("Flap")), range(&high("Glide")));
    assert!(b - a > 3. && d - c < 1.2, "a beat goes {} m, a glide {} m", b - a, d - c);
    let pelvis = f.joint("pelvis").unwrap();
    let up = |c: &str, i: usize| { let c = f.clip(c).unwrap(); globals(&f.joints, &c.frames[if i == 0 { 0 } else { c.frames.len() - 1 }])[pelvis].t[2] };
    assert!(up("Up", 1) - up("Up", 0) > 3.5 && up("Down", 0) - up("Down", 1) > 3.5);
    assert!(fault("f = Figure('SK_X')\nf.beast('wolf')\nf.clip('A', loop=True).fly('flap')\n").contains("wings"));
}

/// What a call asks for is there: longer legs, no horns, no wings, no fur.
#[test]
fn sliders_do_what_they_say() {
    let one = |kind: &str, more: &str| made(&format!("f = Figure('SK_A')\nf.beast('{kind}', tris=7000{more})\n")).remove(0);
    let at = |f: &Figure, n: &str| globals(&f.joints, &f.rest())[f.joint(n).unwrap()].t;
    let (a, b) = (one("horse", ""), one("horse", ", legs=1.3"));
    let elbow = |f: &Figure| at(f, "foreleg_lower_l")[2];
    assert!(elbow(&b) > elbow(&a) * 1.05 && (at(&b, "scapula_l")[2] - at(&a, "scapula_l")[2]).abs() < 0.03, "{} {}", elbow(&a), elbow(&b));
    assert!(at(&one("horse", ", height=1.0"), "head")[2] < 0.7 * at(&a, "head")[2]);
    let has = |f: &Figure, m: &str| f.mats.iter().any(|x| x == m);
    let (d, bare) = (one("dragon", ""), one("dragon", ", horns=0, wings=0, claws=0"));
    assert!(has(&d, "Horn") && has(&d, "Membrane") && has(&d, "Claw") && !["Horn", "Membrane", "Claw"].iter().any(|m| has(&bare, m)), "{:?}", bare.mats);
    assert!(bare.joint("wing_01_l").is_none());
    let (w, shorn) = (one("wolf", ""), one("wolf", ", fur=0"));
    assert!(has(&w, "Fur") && !has(&shorn, "Fur"));
    assert!(has(&one("cat", ""), "Whisker") && !has(&d, "Whisker"));
    // At both ends of every slider it is still whole, a fat throat that runs into a short jaw too.
    for (kind, ends) in [("bear", "bulk=1, muzzle=.6"), ("wolf", "bulk=0, muscle=1, legs=1.5, neck=1.6, head=.6, muzzle=1.5, ears=2, tail=2, fur=2"), ("bear", "bulk=1, muscle=0, age=0, legs=.6, neck=.6, head=1.6, muzzle=.6, ears=.4, tail=.3"), ("dragon", "bulk=1, age=1, legs=.6, neck=1.6, muzzle=1.5, horns=2.5, wings=2, tail=2, claws=2.5"), ("horse", "bulk=1, age=0, legs=1.5, neck=.6, head=1.6, ears=2, tail=.3")] {
        let f = one(kind, &format!(", {ends}"));
        let found = check(&f);
        assert!(found.is_empty(), "{kind} {ends}: {found:?}");
    }
}

/// Paint lies where the body has it: black points on a bay, a dark nose, eyes of the colour asked for.
#[test]
fn a_beast_is_painted_where_it_is() {
    let f = made("f = Figure('SK_A')\nf.beast('horse', tris=8000)\nf.texture(tex.body(f, coat='bay', eyes='#20c040'), size=512)\n").remove(0);
    let found = check(&f);
    assert!(found.is_empty(), "{found:?}");
    let uv = f.mesh.v2s("uv").unwrap();
    let (side, png) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
    // The mean colour of its skin's triangles whose first point is there: its coat's layers and strips have pictures of their own.
    let mat = f.mesh.u32s("mat").unwrap();
    let mean = |on: &dyn Fn(V3) -> bool| -> [f32; 3] {
        let (mut sum, mut n) = ([0f32; 3], 0f32);
        for t in (0..f.mesh.faces()).filter(|t| !f.hairy.contains(&f.mats[mat[*t] as usize])) {
            if !on(f.mesh.positions[f.mesh.face_verts(t)[0] as usize]) { continue }
            let c: [usize; 2] = std::array::from_fn(|k| { let x = (0..3).map(|i| uv[t * 3 + i][k]).sum::<f32>() / 3.; ((if k == 1 { 1. - x } else { x } * side as f32) as usize).min(side - 1) });
            let a = len(f.mesh.face_normal_raw(t));
            (0..3).for_each(|k| sum[k] += png[c[1] * side + c[0]][k] as f32 * a);
            n += a;
        }
        assert!(n > 0.);
        sum.map(|x| x / n)
    };
    let (flank, shin) = (mean(&|p| p[2] > 1.1 && p[2] < 1.4 && p[1].abs() < 0.3), mean(&|p| p[2] > 0.25 && p[2] < 0.42 && p[1] < 0.));
    assert!(flank[0] > flank[2] * 1.8 && flank[0] > shin[0] * 1.7, "flank {flank:?} shin {shin:?}");
    let green = png.iter().filter(|c| c[1] as i32 > 60 && c[1] as i32 > 2 * c[0] as i32).count();
    assert!(green > 40, "{green} pixels of its eyes");
}

/// A coat's pattern is where it is in a picture of any size: only how fine it is drawn goes with that.
#[test]
fn a_pattern_does_not_go_by_the_pictures_size() {
    // How light the skin is, box by box of a thirtieth of its height along its flanks.
    let seen = |size: usize| -> std::collections::BTreeMap<[i32; 3], f32> {
        let f = made(&format!("f = Figure('SK_A')\nf.beast('wolf', tris=8000, hair='solid')\nf.texture(tex.body(f), size={size})\n")).remove(0);
        let uv = f.mesh.v2s("uv").unwrap();
        let mat = f.mesh.u32s("mat").unwrap();
        let (side, png) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
        let mut sums: std::collections::BTreeMap<[i32; 3], [f32; 2]> = Default::default();
        for t in (0..f.mesh.faces()).filter(|t| mat[*t] == mat[0]) {
            let v = f.mesh.face_verts(t);
            for (a, b) in (0..6).flat_map(|i| (0..6 - i).map(move |j| ((i as f32 + 0.33) / 6., (j as f32 + 0.33) / 6.))) {
                let w = [a, b, 1. - a - b];
                let p = (0..3).fold([0.; 3], |s, k| add(s, mul(f.mesh.positions[v[k] as usize], w[k])));
                if p[2] < 0.42 || p[1] < -0.30 || p[1] > 0.32 || p[0].abs() > 0.2 { continue }
                let c: [usize; 2] = std::array::from_fn(|k| { let x = (0..3).map(|i| uv[t * 3 + i][k] * w[i]).sum::<f32>(); ((if k == 1 { 1. - x } else { x } * side as f32) as usize).min(side - 1) });
                let e = sums.entry(p.map(|x| (x / 0.027).floor() as i32)).or_default();
                *e = [e[0] + png[c[1] * side + c[0]][..3].iter().map(|x| *x as f32 / 765.).sum::<f32>(), e[1] + 1.];
            }
        }
        sums.into_iter().filter(|x| x.1[1] > 60.).map(|(k, x)| (k, x[0] / x[1])).collect()
    };
    let (small, large) = (seen(256), seen(1024));
    let off: Vec<f32> = small.iter().filter_map(|(k, a)| large.get(k).map(|b| (a - b).abs() / b.max(0.02))).collect();
    let mean = off.iter().sum::<f32>() / off.len() as f32;
    println!("{} boxes of the coat, {mean:.3} apart", off.len());
    assert!(off.len() > 60 && mean < 0.12, "{} boxes, {mean} apart", off.len());
}

#[test]
fn fur_grows_as_strands_where_the_coat_is() {
    let of = |what: &str| made(&format!("f = Figure('SK_A')\n{what}\nf.done()\n")).remove(0);
    let f = of("f.beast('wolf', tris=9000)\nf.texture(tex.body(f, coat='grey'), size=512)\nf.groom('fur', thick=.2)");
    let g = f.grooms.iter().find(|g| g.kind == "fur").expect("a coat");
    // Its locks of solid mesh are gone, and strips of it for a game are there instead.
    assert!(!f.mats.iter().any(|m| m == "Fur") && f.mats.iter().any(|m| m == "M_A_Fur"), "{:?}", f.mats);
    assert!(g.roots.len() > 20_000 && g.tones.len() == g.roots.len(), "{} {}", g.roots.len(), g.tones.len());
    let long = |r: &relay_art::groom::Root| -> f32 { r.w.iter().zip(r.by).map(|(w, k)| w * g.tie[k as usize][2]).sum() };
    let mean = |on: &dyn Fn(V3) -> bool, of: &dyn Fn(usize) -> f32| { let v: Vec<f32> = g.roots.iter().enumerate().filter(|(_, r)| on(r.at)).map(|(i, _)| of(i)).collect(); assert!(v.len() > 100, "{}", v.len()); v.iter().sum::<f32>() / v.len() as f32 };
    let head = globals(&f.joints, &f.rest())[f.joint("head").unwrap()].t;
    let (face, neck, shank) = (|p: V3| p[1] < head[1] - 0.12, |p: V3| p[1] > head[1] + 0.04 && p[1] < head[1] + 0.14 && p[2] > 0.5, |p: V3| p[2] < 0.12);
    let far = |i: usize| long(&g.roots[i]);
    assert!(mean(&neck, &far) > 3. * mean(&face, &far) && mean(&neck, &far) > 3. * mean(&shank, &far), "{} {} {}", mean(&neck, &far), mean(&face, &far), mean(&shank, &far));
    // Dark along the back, pale under the belly, as it is painted.
    let light = |i: usize| g.tones[i].iter().sum::<f32>();
    let (back, under) = (|p: V3| p[1].abs() < 0.15 && p[2] > 0.72, |p: V3| p[1].abs() < 0.15 && p[2] > 0.3 && p[2] < 0.46);
    assert!(mean(&under, &light) > 1.3 * mean(&back, &light), "{} {}", mean(&under, &light), mean(&back, &light));
    let h = of("f.beast('horse', tris=9000)\nf.groom('mane', thick=.2)");
    assert!(h.grooms.len() == 1 && h.grooms[0].kind == "mane" && !h.mats.iter().any(|m| m == "Hair"));
    // Some of it is of the neck and some of the tail, and that of the tail goes with it.
    let tail = h.joint("tail_02").unwrap() as u16;
    assert!(h.grooms[0].hang.iter().any(|x| x.iter().any(|w| w.0 == tail && w.1 > 0.5)), "a tail's hair that stays behind");
    assert!(fault("f = Figure('SK_A')\nf.beast('dragon')\nf.groom('fur')\nf.done()\n").contains("scales, no fur"));
    assert!(fault("f = Figure('SK_A')\nf.beast('bear')\nf.groom('mane')\nf.done()\n").contains("no mane"));
}

/// A game's fur is the skin in layers over itself wherever hair grows, and where that is long strips cut along it, each many times
/// as long as wide. They leave none of the coat bare, and together are no more than was asked for.
#[test]
fn a_game_has_its_coat_in_layers_and_thin_strips() {
    let f = made("f = Figure('SK_A')\nf.beast('wolf', tris=9000)\nf.texture(tex.body(f), size=64)\nf.groom('fur', tris=24000)\nf.done()\n").remove(0);
    let slot = f.mats.iter().position(|m| m == "M_A_Fur").unwrap() as u32;
    let mat = f.mesh.u32s("mat").unwrap();
    let mut on: Vec<u32> = (0..f.mesh.faces()).filter(|t| mat[*t] == slot).flat_map(|t| f.mesh.face_verts(t).to_vec()).collect();
    let tris = on.len() / 3;
    let layer = f.mats.iter().position(|m| m == "M_A_Fur_Pelt").unwrap() as u32;
    let layers = mat.iter().filter(|m| **m == layer).count();
    println!("{layers} triangles in layers");
    assert!((2_000..=6_000).contains(&tris) && layers > 10_000 && layers + tris <= 24_000, "{tris} {layers}");
    on.sort_unstable();
    on.dedup();
    // Seven rows of two corners to a strip, one strip's after the other's.
    let at = |v: u32| f.mesh.positions[v as usize];
    let strips: Vec<&[u32]> = on.chunks(14).collect();
    assert_eq!((on.len() % 14, strips.len() * 12), (0, tris));
    let mids = |s: &[u32]| -> Vec<V3> { s.chunks(2).map(|v| mul(add(at(v[0]), at(v[1])), 0.5)).collect() };
    let mut thin: Vec<f32> = strips.iter().map(|s| {
        let long: f32 = mids(s).windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        long / s.chunks(2).map(|v| len(sub(at(v[0]), at(v[1])))).fold(1e-6, f32::max)
    }).collect();
    thin.sort_by(f32::total_cmp);
    println!("{} strips, {tris} triangles, {:.1} {:.1} {:.1} times as long as wide", strips.len(), thin[thin.len() / 20], thin[thin.len() / 2], thin[thin.len() * 19 / 20]);
    assert!(thin[thin.len() / 20] > 4. && thin[thin.len() / 2] < 16., "{} {}", thin[thin.len() / 20], thin[thin.len() / 2]);
    // Asked for far too few of them it keeps to that, with broad ones.
    let few = made("f = Figure('SK_A')\nf.beast('wolf', tris=6000)\nf.texture(tex.body(f), size=64)\nf.groom('fur', thick=.2, tris=600)\nf.done()\n").remove(0);
    let slot_few = few.mats.iter().position(|m| m == "M_A_Fur").unwrap() as u32;
    let many = few.mesh.u32s("mat").unwrap().iter().filter(|m| **m == slot_few).count();
    assert!((50..=600).contains(&many), "{many}");
    // Where a hair grows, long or short, there is a layer or a strip over it: what is seen through them all is no skin.
    let g = f.grooms.iter().find(|g| g.kind == "fur").unwrap();
    let long = |r: &relay_art::groom::Root| -> f32 { r.w.iter().zip(r.by).map(|(w, k)| w * g.tie[k as usize][2]).sum() };
    let near = relay_mesh::bvh::Bvh::new((0..f.mesh.faces()).filter(|t| mat[*t] == slot || mat[*t] == layer).map(|t| { let v = f.mesh.face_verts(t); [at(v[0]), at(v[1]), at(v[2])] }).collect());
    let of: Vec<_> = g.roots.iter().step_by(37).collect();
    // Out from the root, or from no more than half a finger's breadth beside it, no further than the coat is deep.
    let bare = of.iter().filter(|r| {
        let up = g.ground[r.by[0] as usize * g.n];
        let up = relay_mesh::math::unit([up[0], up[1], up[2]]);
        let side = relay_mesh::math::unit(relay_mesh::math::cross(up, [0.31, 0.88, 0.36]));
        let across = relay_mesh::math::cross(up, side);
        let from = |a: f32, b: f32| add(r.at, add(mul(side, a * 0.4 * g.cm), mul(across, b * 0.4 * g.cm)));
        ![(0., 0.), (1., 0.), (-1., 0.), (0., 1.), (0., -1.)].iter().any(|(a, b)| near.ray(from(*a, *b), up, long(r).max(g.cm)).is_some())
    }).count();
    println!("{bare} of {} hairs with nothing over them", of.len());
    assert!(of.len() > 500 && bare * 50 < of.len(), "{bare} of {}", of.len());
}

/// Its coat grows unasked once it is painted, and goes where its skin goes: with its bones, with the
/// shapes of its face, and on a figure read back from its file, whose bones are in another order.
#[test]
fn its_coat_goes_with_it() {
    let f = made("f = Figure('SK_A')\nf.beast('wolf', tris=9000)\nf.face('ears_back')\nf.clip('Walk', loop=True).walk(1.1)\nf.texture(tex.body(f), size=256)\nf.groom('fur', thick=.1)\nf.done()\n").remove(0);
    let g = &f.grooms[0];
    let c = f.clips.iter().find(|c| c.name == "Walk").unwrap();
    let pose = &c.frames[c.frames.len() / 3];
    let read = Figure::read(&relay_art::rig::glb::write(&f), "SK_A").unwrap_or_else(|e| panic!("{e}"));
    let read = relay_art::groom::kept(read, &f, f.grooms.clone());
    let told = &read.grooms[0];
    let by_name: Vec<_> = read.joints.iter().map(|j| pose[f.joints.iter().position(|k| k.name == j.name).unwrap()]).collect();
    let (own, back) = (g.posed(Some(&f.moves(pose)), g.n), told.posed(Some(&read.moves(&by_name)), g.n));
    let off = own.points().iter().zip(back.points()).map(|(a, b)| len(sub(*a, *b))).fold(0f32, f32::max);
    assert!(off < 0.002, "its fur is {off} m beside it once read back");
    let skin = relay_mesh::bvh::Bvh::of(&f.in_strands().posed_mesh(pose, &[]));
    let far = own.points().chunks(g.n).map(|p| skin.nearest(p[0], 1.).map_or(1., |h| len(sub(h.1, p[0])))).fold(0f32, f32::max);
    assert!(far < 0.012, "a hair's root is {far} m off its skin");
    // Its ears laid back take their fur along, as strands and as strips.
    let (still, laid) = (g.posed(None, g.n), g.posed_with(None, &[1.], g.n));
    let most = still.points().iter().zip(laid.points()).map(|(a, b)| len(sub(*a, *b))).fold(0f32, f32::max);
    assert!(most > 0.03, "{most}");
    let slot = f.mats.iter().position(|m| f.hairy.contains(m)).unwrap() as u32;
    let mat = f.mesh.u32s("mat").unwrap();
    let strips: std::collections::HashSet<u32> = (0..f.mesh.faces()).filter(|t| mat[*t] == slot).flat_map(|t| f.mesh.face_verts(t).to_vec()).collect();
    assert!(f.morphs[0].moves.iter().any(|(v, d)| strips.contains(v) && len(*d) > 0.03), "strips that stay where the ear was");
    // Long hair at the edge of a sole lies on the floor, not in it.
    let bear = made("f = Figure('SK_A')\nf.beast('bear', tris=9000)\nf.clip('Idle', 1).idle()\nf.texture(tex.body(f), size=64)\nf.done()\n").remove(0);
    assert!(check(&bear).is_empty(), "{:?}", check(&bear));
    // Painted, it has it unasked; as locks of mesh where that is said.
    let of = |x: &str| made(&format!("f = Figure('SK_A')\n{x}\nf.done()\n")).remove(0);
    assert!(of("f.beast('rat', tris=6000)\nf.texture(tex.body(f), size=64)").grooms.iter().any(|g| g.kind == "fur"));
    assert!(of("f.beast('horse', tris=6000)\nf.texture(tex.body(f), size=64)").grooms.iter().any(|g| g.kind == "mane"));
    assert!(of("f.beast('dragon', tris=6000)\nf.texture(tex.body(f), size=64)").grooms.is_empty());
    assert!(of("f.beast('wolf', tris=6000, hair='solid')\nf.texture(tex.body(f), size=64)").grooms.is_empty());
}

/// The opening between the lids is cut along the way an eye looks: what of the head stands before it would be cut too.
#[test]
fn an_eye_looks_past_its_own_nose() {
    use relay_art::rig::beast::{build::BeastRecipe, coat::Hide};
    for k in KINDS {
        let h = Hide::new(&BeastRecipe::of(k.name).unwrap()).unwrap();
        let f = made(&format!("f = Figure('SK_A')\nf.beast('{}', tris=12000)\nf.done()\n", k.name)).remove(0);
        let mat = f.mesh.u32s("mat").unwrap();
        let skin = |t: usize| matches!(f.mats[mat[t] as usize].as_str(), "Head" | "Skin");
        let ball = h.head.ball();
        let far = (0..f.mesh.faces()).filter(|t| skin(*t)).flat_map(|t| f.mesh.face_verts(t).to_vec()).map(|v| f.mesh.positions[v as usize].map(|x| x / h.size))
            .filter(|p| h.head.in_eye(*p).abs() < 0.1 * ball).map(|p| h.head.at_eye(p)[2] / ball).fold(0f32, f32::max);
        assert!((0.3..1.9).contains(&far), "{}: its lids are cut {far} balls deep", k.name);
    }
}

/// Bald or in its coat, coarse or fine, a beast keeps both its ears: nothing carved into them cuts them off.
#[test]
fn a_beast_keeps_its_ears() {
    use relay_art::rig::beast::{build::BeastRecipe, coat::Hide};
    for kind in ["bear", "boar", "wolf", "lion"] { for more in ["fur=0", "fur=0, tris=12000", "bulk=.7, seed=5, fur=0"] {
        let h = Hide::new(&BeastRecipe::of(kind).unwrap()).unwrap();
        let f = made(&format!("f = Figure('SK_A')\nf.beast('{kind}', {more})\nf.done()\n")).remove(0);
        let ([along, ..], root) = (h.head.ear_axes(), h.head.ear_root());
        for side in [1f32, -1.] {
            let up = f.mesh.positions.iter().map(|p| p.map(|x| x / h.size)).filter(|q| q[0] * side > 0.).map(|q| sub([q[0].abs(), q[1], q[2]], root))
                .filter(|d| len(*d) < 1.3 * h.head.ear_long()).map(|d| (0..3).map(|k| d[k] * along[k]).sum::<f32>() / h.head.ear_long()).fold(0f32, f32::max);
            assert!(up > 0.7, "{kind}, {more}: its ear at side {side} ends {up:.2} of the way up");
        }
    } }
}

/// An ear is not cut out of tin: long hair goes out over its edge, and none long enough for a strip lies in its hollow.
#[test]
fn hair_grows_over_an_ears_edge() {
    use relay_art::rig::beast::{build::BeastRecipe, coat::Hide};
    for kind in ["wolf", "lion"] {
        let h = Hide::new(&BeastRecipe::of(kind).unwrap()).unwrap();
        let f = made(&format!("f = Figure('SK_A')\nf.beast('{kind}', tris=40000)\nf.done()\n")).remove(0);
        let (mut edge, mut hollow) = (0, 0);
        for p in f.mesh.positions.iter() {
            let q = p.map(|x| x / h.size);
            let ((rim, out), [_, _, face]) = (h.head.ear_rim(q), h.head.ear_axes());
            let long = h.long(*p) / h.size;
            if rim > 0.95 {
                edge += 1;
                let way = h.way(q, [0., 0., 1.]);
                assert!(long > 0.031 && (0..3).map(|k| way[k] * out[k]).sum::<f32>() > 0.8, "{kind}: {long} long at its ear's edge, {way:?} not {out:?}");
            } else if rim < 0.05 && h.head.in_ear(q) > 0.5 && h.head.ear_deep(q) > 0.5 {
                hollow += 1;
                assert!(long < 0.030, "{kind}: {long} long in its ear, which opens to {face:?}");
            }
        }
        assert!(edge > 10 && hollow > 10, "{kind}: {edge} {hollow}");
    }
}

/// Locks of solid mesh are seen from one side only in a game: that side is the outer one.
#[test]
fn locks_of_mesh_face_out() {
    use relay_mesh::math::{cross, dot};
    let f = made("f = Figure('SK_A')\nf.beast('wolf', tris=12000)\nf.done()\n").remove(0);
    let mat = f.mesh.u32s("mat").unwrap();
    let is = |m: &str| f.mats.iter().position(|x| x == m).unwrap() as u32;
    let (fur, skin) = (is("Fur"), is("Skin"));
    let face = |t: usize| { let v = f.mesh.face_verts(t); [0, 1, 2].map(|k| f.mesh.positions[v[k] as usize]) };
    let out = |t: usize| { let [a, b, c] = face(t); cross(sub(b, a), sub(c, a)) };
    let on: Vec<usize> = (0..f.mesh.faces()).filter(|t| mat[*t] == skin).collect();
    let near = relay_mesh::bvh::Bvh::new(on.iter().map(|t| face(*t)).collect());
    let (mut with, mut against) = (0., 0.);
    for t in (0..f.mesh.faces()).filter(|t| mat[*t] == fur) {
        let [a, b, c] = face(t);
        let Some(h) = near.nearest(mul(add(add(a, b), c), 1. / 3.), 0.05) else { continue };
        let (n, m) = (out(t), out(on[h.2 as usize]));
        if dot(n, m) > 0. { with += len(n) } else { against += len(n) }
    }
    assert!(with > 20. * against, "{with} of its locks face out and {against} in");
}

/// Where its short hair is only in the picture there is more of the picture, and less where long hair lies over the skin.
#[test]
fn what_is_seen_has_more_of_the_picture() {
    use relay_art::rig::beast::{build::BeastRecipe, coat::Hide};
    let f = made("f = Figure('SK_A')\nf.beast('wolf', tris=12000)\nf.texture(tex.body(f), size=256)\nf.done()\n").remove(0);
    let h = Hide::new(&BeastRecipe::of("wolf").unwrap()).unwrap();
    let uv = f.mesh.v2s("uv").unwrap();
    let mat = f.mesh.u32s("mat").unwrap();
    let slot = f.mats.iter().position(|m| m == "M_A").unwrap() as u32;
    // Metres of the model to the whole width of the picture, by the median of the faces there.
    let wide = |is: &dyn Fn(V3) -> bool| -> f32 {
        let mut all: Vec<f32> = (0..f.mesh.faces()).filter(|t| mat[*t] == slot && f.mesh.face_verts(*t).iter().all(|v| is(f.mesh.positions[*v as usize]))).map(|t| {
            let u = [0, 1, 2].map(|k| uv[t * 3 + k]);
            let flat = ((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[1][1] - u[0][1]) * (u[2][0] - u[0][0])).abs() / 2.;
            (f.mesh.face_area(t) / flat.max(1e-12)).sqrt()
        }).collect();
        all.sort_by(f32::total_cmp);
        assert!(all.len() > 100, "{}", all.len());
        all[all.len() / 2]
    };
    let under = wide(&|p| h.long(p) > 0.05 * h.size && p[1] > -0.2 * h.size && p[2] > 0.6 * h.size);
    let leg = wide(&|p| h.long(p) < 0.04 * h.size && p[2] > 0.15 * h.size && p[2] < 0.45 * h.size);
    println!("{under} under long hair, {leg} on a leg");
    assert!(under > 2.2 * leg, "{under} {leg}");
}

/// Shares that are known of the real ones: how long a lion's tail is, how high a wolf's elbow, and what they weigh.
#[test]
fn its_measures_are_a_real_ones() {
    let long = |f: &Figure, a: &str| -> f32 {
        let g = globals(&f.joints, &f.rest());
        let mut on: Vec<usize> = (0..f.joints.len()).filter(|j| f.joints[*j].name.starts_with(a)).collect();
        on.sort_by(|a, b| f.joints[*a].name.cmp(&f.joints[*b].name));
        on.windows(2).map(|w| len(sub(g[w[1]].t, g[w[0]].t))).sum()
    };
    let one = |kind: &str| made(&format!("f = Figure('SK_A')\nf.beast('{kind}', tris=12000)\nf.done()\n")).remove(0);
    let kg = |f: &Figure| relay_art::physics::flesh::said(f).unwrap().bodies.iter().map(|b| b.mass_kg).sum::<f64>();
    let (lion, wolf, horse) = (one("lion"), one("wolf"), one("horse"));
    let tail = long(&lion, "tail") / 1.1;
    assert!((0.50..0.82).contains(&tail), "a lion's tail of {tail} of its height");
    let of = [kg(&wolf), kg(&lion), kg(&horse)];
    println!("tail {tail:.2}, wolf, lion and horse {of:.0?} kg");
    // Nor does it weigh more for its coat: the layers a game has of it are no flesh, nor is what hair takes up under them.
    let furred = made("f = Figure('SK_A')\nf.beast('wolf', height=.82, bulk=.75, muscle=.55, tris=12000)\nf.groom('fur', length=.1, thick=.3)\nf.done()\n").remove(0);
    assert!(furred.fluff > 0.005 && !furred.hairy.is_empty() && (35. ..65.).contains(&kg(&furred)), "a wolf in its winter coat weighs {} kg, {} m3 of it hair", kg(&furred), furred.fluff);
    assert!((30. ..80.).contains(&of[0]) && (130. ..260.).contains(&of[1]) && (350. ..750.).contains(&of[2]), "{of:?} kg");
}

#[test]
fn what_is_wrong_is_said() {
    let head = "f = Figure('SK_X')\nf.beast('wolf')\n";
    for (text, says) in [
        ("f = Figure('SK_X')\nf.beast('wolff')\n", "did you mean \"wolf\""),
        ("f = Figure('SK_X')\nf.beast('wolf', height=90)\n", "from .02 to 30"),
        ("f = Figure('SK_X')\nf.beast('wolf', bulk=4)\n", "from 0 to 1"),
        ("f = Figure('SK_X')\nf.beast('wolf', tris=100)\n", "6000 at least"),
        ("f = Figure('SK_X')\nf.skeleton('quadruped')\nf.beast('wolf')\n", "comes first"),
        (&format!("{head}f.face('smile')\n"), "snarl"),
        (&format!("{head}f.texture(tex.body(f, skin='#ffffff'))\n"), "coat"),
        (&format!("{head}f.texture(tex.body(f, coat='bay'))\n"), "grey, black, white, tan"),
        (&format!("{head}f.texture(tex.body(f, pattern='stripe'))\n"), "stripes"),
        ("f = Figure('SK_X')\nf.human()\nf.texture(tex.body(f, coat='bay'))\n", "a beast's"),
    ] {
        let e = fault(text);
        assert!(e.contains(says), "{e}\nwanted: {says}");
        assert!(e.contains("t.star:"), "{e}");
    }
}

/// The whole lining of its mouth faced away from who looks into it: an engine that leaves out wrong sides drew none of it.
#[test]
fn an_open_mouth_shows_its_right_side() {
    use relay_mesh::{bvh::Bvh, math::*};
    for kind in ["bear", "wolf"] {
        let e = relay_art::engine::Engine::default();
        let r = e.recipe("t.star", &format!("f = Figure('SK_A')\nf.beast('{kind}', seed=5)\nf.face('jaw_open')\n")).unwrap();
        let f = e.figures(None, &r, &[]).unwrap().remove(0).figure.clone();
        let mut at: Vec<V3> = f.mesh.positions.to_vec();
        for m in f.morphs.iter().filter(|m| m.name == "jaw_open") { for (v, d) in &m.moves { at[*v as usize] = add(at[*v as usize], *d) } }
        let tris: Vec<[V3; 3]> = f.mesh.tris().map(|t| t.map(|v| at[v as usize])).collect();
        let mouth = f.mats.iter().position(|m| m == "Mouth").unwrap();
        let own: Vec<bool> = f.mesh.u32s("mat").unwrap().iter().map(|m| *m as usize == mouth).collect();
        let tree = Bvh::new(tris.clone());
        let mid = relay_art::rig::globals(&f.joints, &f.rest())[f.joint("jaw").unwrap()].t;
        let (mut all, mut wrong) = (0, 0);
        for to in [[0f32, -1., 0.], [0.5, -0.85, 0.15], [0.9, -0.4, 0.1]] {
            let to = unit(to);
            let side = unit(cross([0., 0., 1.], to));
            let up = cross(to, side);
            for u in -80..=80 { for v in -80..=80 {
                let from = add(add(mid, add(mul(side, 0.005 * u as f32), mul(up, 0.005 * v as f32))), mul(to, 3.));
                let Some(h) = tree.ray(from, mul(to, -1.), 5.).filter(|h| own[h.tri as usize]) else { continue };
                let [a, b, c] = tris[h.tri as usize];
                all += 1;
                wrong += usize::from(dot(cross(sub(b, a), sub(c, a)), to) < 0.);
            } }
        }

        assert!(all > 300 && wrong * 6 < all, "{kind}: {wrong} of {all} rays into its mouth meet the wrong side of it");
    }
}

/// An animal that looks about is not torn at its ears or its neck, whatever it looks at.
#[test]
fn an_idle_animal_is_not_torn() {
    let clips: String = (0..6).map(|i| format!("f.clip('Idle{i}', loop=True).idle(5, seed={i})\n")).collect();
    for kind in ["wolf", "bear"] {
        let f = made(&format!("f = Figure('SK_A')\nf.beast('{kind}')\n{clips}")).remove(0);
        for (clip, found) in f.clips.iter().zip(relay_art::rig::broken::all(&f).1) {
            let bad: Vec<_> = found.iter().filter(|x| x.severity == relay_art::check::Severity::Error).collect();
            assert!(bad.is_empty(), "{kind} {}: {bad:?}", clip.name);
        }
    }
}

/// Lids lie on a ball: an opening wider than it has nothing behind its corners.
#[test]
fn no_eye_opens_wider_than_its_ball() {
    for k in KINDS { assert!(k.skull.lids[0] <= 0.93, "{}: {:?}", k.name, k.skull.lids) }
}
