//! Armour that fits: plates over a body, how near they come, what they hang on, and what is said
//! when something comes through one.

use relay_art::engine::Engine;
use relay_art::rig::motion::measure;
use relay_art::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, len, mul, sub, V3};
use std::collections::HashMap;
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

const MAN: &str = "f = Figure('SK_Man')\nf.human(tris=9000)\n";

/// The faces of the plate of this name, its outer side alone when asked.
fn plate(f: &Figure, name: &str, outer: bool) -> Vec<usize> {
    let k = f.parts.iter().position(|p| p == name).unwrap_or_else(|| panic!("no {name} in {:?}", f.parts)) as u32;
    let (part, side) = (f.mesh.u32s("part").unwrap(), f.mesh.u32s("plate").unwrap());
    (0..f.mesh.faces()).filter(|t| part[*t] == k && (!outer || side[*t] != u32::MAX)).collect()
}

fn middle(f: &Figure, t: usize) -> V3 {
    mul(f.mesh.face_verts(t).iter().fold([0.; 3], |s, v| add(s, f.mesh.positions[*v as usize])), 1. / 3.)
}

#[test]
fn a_suit_stands_off_the_skin_and_hangs_on_its_bones() {
    let bare = made(&format!("{MAN}f.done()"));
    let f = made(&format!("{MAN}f.armor(['full', 'helm', 'mask'], 'Steel', trim='Gold')\nf.done()"));
    assert!(f.notes.is_empty(), "{:?}", f.notes);
    let skin = Bvh::of(&bare.in_strands().mesh);
    for (name, lo, hi) in [("breastplate", 0.004, 0.066), ("backplate", 0.004, 0.08), ("greave_l", 0.003, 0.05), ("cuisse_r", 0.003, 0.05), ("vambrace_l", 0.00299, 0.04), ("helm", 0.004, 0.1)] {
        let at: Vec<f32> = plate(&f, name, true).into_iter().map(|t| skin.nearest(middle(&f, t), 0.5).unwrap().0).collect();
        let (near, far) = at.iter().fold((f32::MAX, 0f32), |(a, b), d| (a.min(*d), b.max(*d)));
        assert!(near > lo - 1e-5 && far < hi, "{name} is {near} to {far} off the skin, at {:?}", plate(&f, name, true).into_iter().map(|t| middle(&f, t)).min_by(|a, b| skin.nearest(*a, 0.5).unwrap().0.total_cmp(&skin.nearest(*b, 0.5).unwrap().0)));
    }
    // Each plate of one piece hangs whole on what it is told; a pauldron's lames go from one bone to the other, and its strap is of the arm at one end.
    let hangs = |name: &str| { let mut all: HashMap<Vec<(u16, u32)>, usize> = HashMap::new(); for t in plate(&f, name, false) { for v in f.mesh.face_verts(t) { *all.entry(f.skin[*v as usize].iter().filter(|x| x.1 > 0.).map(|x| (x.0, (x.1 * 100.).round() as u32)).collect()).or_default() += 1 } } all };
    assert_eq!(hangs("greave_l").len(), 1);
let lames = hangs("pauldron_l").into_keys().filter(|h| f.joints[h[0].0 as usize].name.starts_with("pauldron")).collect::<Vec<_>>();
    assert!(lames.iter().filter(|h| h.len() == 1).count() == 5 && lames.iter().all(|h| h.len() == 1 || h.iter().any(|x| f.joints[x.0 as usize].name == "upperarm_l")), "{lames:?}");
    // The right side is the left one turned over.
    let ends = |name: &str| plate(&f, name, false).into_iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), t| { let p = middle(&f, t); (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))) });
    let ((l0, l1), (r0, r1)) = (ends("pauldron_l"), ends("pauldron_r"));
    // Near the neck they rest on a collar that laps over itself on one side.
    assert!((l0[0] + r1[0]).abs() < 0.006 && (l1[0] + r0[0]).abs() < 0.004 && (l1[2] - r1[2]).abs() < 0.004, "{l0:?} {l1:?} {r0:?} {r1:?}");
    // What is well under it is left out.
    assert!(f.mesh.positions.len() > bare.mesh.positions.len());
    let skins = |f: &Figure| { let p = f.mesh.u32s("part").unwrap(); let own = f.parts.iter().map(|n| n.is_empty() || !n.contains('_') && n != "breastplate").collect::<Vec<_>>(); (0..f.mesh.faces()).filter(|t| own[p[*t] as usize] && f.mesh.u32s("plate").is_none_or(|x| x[*t] == 0)).count() };
    assert!((skins(&f) as f32) < skins(&bare) as f32 * 0.8, "{} of {} faces of skin left", skins(&f), skins(&bare));
}

/// A plate says it was beaten to its shape, and the body in it does not: its steel shows the hammer by itself.
#[test]
fn plates_are_marked_as_beaten() {
    let f = made("f = Figure('SK_Man')\nf.human(tris=6000)\nf.plate('pauldron', 'Steel', lames=2)\nf.done()");
    let on = f.mesh.f32s("mark:beaten").expect("no mark on the figure");
    let part = f.mesh.u32s("part").unwrap();
    let steel: std::collections::HashSet<usize> = (0..f.mesh.faces()).filter(|t| f.parts[part[*t] as usize].contains("pauldron")).flat_map(|t| f.mesh.face_verts(t).iter().map(|v| *v as usize).collect::<Vec<_>>()).collect();
    // Its rivets and straps were not beaten; the skin never was.
    let beaten = steel.iter().filter(|v| on[**v] == 1.).count();
    let skin = (0..on.len()).filter(|v| !steel.contains(v) && on[*v] != 0.).count();
    assert!(beaten * 2 > steel.len() && skin == 0, "{beaten} of {} points of plate, {skin} points of skin", steel.len());
}

#[test]
fn a_plate_of_ones_own_takes_the_shape_it_is_told() {
    let f = made(&format!("{MAN}f.plate('Guard_l', 'Steel', along=['lowerarm_l', 'hand_l'], over='lowerarm_l', hold='lowerarm_l', face=(.7, 0, .7), arc=120, reach=(.2, .8), lames=3, rivets=2, out=.01, both=True)\nf.done()"));
    let (l, r) = (plate(&f, "Guard_l", true), plate(&f, "Guard_r", true));
    assert_eq!(l.len(), r.len());
    let long = { let (a, b) = l.iter().map(|t| middle(&f, *t)).fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k])))); len(sub(b, a)) };
    assert!((0.12..0.26).contains(&long), "{long} m long");
    let lames: std::collections::BTreeSet<u32> = l.iter().map(|t| f.mesh.u32s("plate").unwrap()[*t]).collect();
    assert_eq!(lames.len(), 3);
    // With a hole in it there are two edges to go round.
    let (whole, holed) = (made(&format!("{MAN}f.plate('mask', 'Steel')\nf.done()")), made(&format!("{MAN}f.plate('mask', 'Steel', holes=[(-.35, .4, .2, .08), (.35, .4, .2, .08)])\nf.done()")));
    let rims = |f: &Figure| {
        let mut sides: HashMap<(u32, u32), u32> = HashMap::new();
        // By place: a corner with two directions is two points.
        let key = |v: u32| { let p = f.mesh.positions[v as usize]; p.map(|x| (x * 1e5).round() as i32) };
        let mut names: HashMap<[i32; 3], u32> = HashMap::new();
        for t in plate(f, "mask", true) { let v: Vec<u32> = f.mesh.face_verts(t).iter().map(|v| { let n = names.len() as u32; *names.entry(key(*v)).or_insert(n) }).collect(); for k in 0..3 { let (a, b) = (v[k], v[(k + 1) % 3]); *sides.entry((a.min(b), a.max(b))).or_default() += 1 } }
        let mut near: HashMap<u32, Vec<u32>> = HashMap::new();
        for ((a, b), n) in sides { if n == 1 { near.entry(a).or_default().push(b); near.entry(b).or_default().push(a); } }
        let (mut loops, mut seen) = (0, std::collections::HashSet::new());
        for a in near.keys() { if !seen.insert(*a) { continue } loops += 1; let mut todo = vec![*a]; while let Some(x) = todo.pop() { for y in &near[&x] { if seen.insert(*y) { todo.push(*y) } } } }
        loops
    };
    assert_eq!((rims(&whole), rims(&holed)), (1, 3));
}

#[test]
fn an_elbow_through_a_plate_is_said() {
    let guard = |to: &str| format!("{MAN}f.plate('Tube_l', 'Steel', along=['upperarm_l', 'lowerarm_l', 'hand_l'], over=['upperarm_l', 'lowerarm_l'], hold='{to}', face=(.7, 0, .7), arc=200, reach=(.1, .9), out=.004, hide=False)\nf.done()\nc = f.clip('Bend', seconds=1)\nc.key(0, 'lowerarm_l', rot=(0, 0, 0))\nc.key(.5, 'lowerarm_l', rot=(0, -80, 0))\nc.key(1, 'lowerarm_l', rot=(0, 0, 0))\n");
    let f = made(&guard("upperarm_l"));
    let m = measure(&f, &f.clips[0]);
    let said: Vec<_> = m.findings.iter().filter(|x| x.check == "poke").collect();
    assert!(said.iter().any(|x| x.message.contains("Tube_l")), "{:?}", m.findings);
}

#[test]
fn cloth_lies_over_armour() {
    let f = made(&format!("{MAN}f.armor(['breastplate', 'backplate', 'belt'], 'Steel')\nf.add(cloth.wear('cowl', on=f, hood='up'), 'Wool')\nf.done()"));
    let tree = Bvh::new(plate(&f, "breastplate", true).into_iter().map(|t| { let v = f.mesh.face_verts(t); [0, 1, 2].map(|k| f.mesh.positions[v[k] as usize]) }).collect());
    let k = f.parts.iter().position(|p| p == "Wool").unwrap() as u32;
    let wool: Vec<V3> = (0..f.mesh.faces()).filter(|t| f.mesh.u32s("part").unwrap()[*t] == k).map(|t| middle(&f, t)).collect();
    // Straight out from in front of the chest, every bit of the cloth is met before the steel.
    let (mut over, mut under) = (0, 0);
    for p in wool.iter().filter(|p| p[1] < 0. && p[0].abs() < 0.1) {
        if tree.ray(*p, [0., 1., 0.], 0.2).is_some() { over += 1 } else if tree.ray(*p, [0., -1., 0.], 0.2).is_some() { under += 1 }
    }
    assert!(over > 50 && under * 20 < over, "{over} over, {under} under");
}

#[test]
fn what_is_wrong_is_said() {
    assert!(fault(&format!("{MAN}f.armor('brestplate', 'Steel')")).contains("breastplate"));
    assert!(fault(&format!("{MAN}f.plate('Odd', 'Steel', along=['hand_l'], over='hand_l')")).contains("hold="));
    assert!(fault(&format!("{MAN}f.plate('Odd', 'Steel', along=['hnad_l'], over='hand_l', hold='hand_l')\nf.done()")).contains("hand_l"));
    assert!(fault("f = Figure('SK')\nf.skeleton('biped')\nf.plate('greave_l', 'Steel')\nf.done()").contains("needs a body"));
}

/// The points of a part and how far each is outside of the plates and the skin; under 0 inside.
fn off(f: &Figure, mat: &str) -> Vec<(V3, f32)> {
    let k = f.parts.iter().position(|p| p == mat).unwrap() as u32;
    let part = f.mesh.u32s("part").unwrap();
    let rest: Vec<[V3; 3]> = (0..f.mesh.faces()).filter(|t| part[*t] != k).map(|t| { let v = f.mesh.face_verts(t); [0, 1, 2].map(|c| f.mesh.positions[v[c] as usize]) }).collect();
    let (tree, whole) = (Bvh::new(rest.clone()), relay_mesh::Winding::new(rest));
    (0..f.mesh.faces()).filter(|t| part[*t] == k).step_by(7).map(|t| { let p = middle(f, t); let d = tree.nearest(p, 1.).map_or(1., |x| x.0); (p, if whole.inside(p) { -d } else { d }) }).collect()
}

#[test]
fn cloth_hangs_over_all_that_is_worn() {
    for (call, bone, lo, hi) in [("cloth.cape(1.1, on=f)", "spine_05", 1.05, 1.6), ("cloth.tabard(.7, on=f)", "pelvis", 0.6, 0.9), ("cloth.hang(.6, along=['pelvis+.12,.1,.03', 'pelvis+-.12,.1,.03'], on=f, w=.4)", "pelvis", 0.5, 0.75)] {
        let f = made(&format!("{MAN}f.armor(['full'], 'Steel')\nf.add({call}, 'Wool', bone='{bone}')\nf.done()"));
        let at = off(&f, "Wool");
        let deep = at.iter().map(|p| p.1).fold(f32::MAX, f32::min);
        assert!(deep > -0.004, "{call}: {deep} deep");
        let (z0, z1) = at.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p.0[2]), b.max(p.0[2])));
        assert!((lo..hi).contains(&(z1 - z0)), "{call}: {} m tall", z1 - z0);
        // Its right side is out: the first half of its faces look away from the body's middle.
        let side = if call.contains("tabard") { -1. } else { 1. };
        let k = f.parts.iter().position(|p| p == "Wool").unwrap() as u32;
        let own: Vec<usize> = (0..f.mesh.faces()).filter(|t| f.mesh.u32s("part").unwrap()[*t] == k).collect();
        let out = own[..own.len() / 3].iter().map(|t| f.mesh.face_normal(*t)[1] * side * f.mesh.face_area(*t)).sum::<f32>();
        assert!(out > 0., "{call} is inside out");
        assert!(at.iter().any(|p| p.0[1] * side > 0.05), "{call} is on the wrong side");
    }
    assert!(fault(&format!("{MAN}f.add(cloth.hang(.6, along=['pelvis'], on=f), 'Wool')")).contains("two places"));
}

#[test]
fn a_cloth_is_laid_out_as_it_was_cut() {
    let (_, o, _) = Engine::default().build("t.star", "a = Asset('T')\na.add(cloth.rect(.6, .4, on=[solid.ball(.12, at=(0, 0, .3))], floor=0, time=1), 'M')\na.texture({'M': tex.mat(tex.layer(color='#eeeeee')).add(tex.engrave(border=['line'], size=.08, line=.004))}, size=512)\na.done()", &[]).unwrap();
    let said = &o[0].built.finished.maps.as_ref().unwrap().said;
    assert!(said.pieces <= 6, "{said:?}");
}

/// Bare arms leave gaps a level hem would have to go round one by one, and thinning a cloth may not
/// give a triangle a corner on another of its pieces.
#[test]
fn a_cowl_lies_over_bare_arms_and_keeps_its_seams() {
    let f = made(&format!("{MAN}f.add(cloth.wear('cowl', on=f, hood='up'), 'Wool')\nf.done()"));
    let k = f.parts.iter().position(|p| p == "Wool").unwrap() as u32;
    let own: Vec<usize> = (0..f.mesh.faces()).filter(|t| f.mesh.u32s("part").unwrap()[*t] == k).collect();
    let wide = own.iter().map(|t| middle(&f, *t)[0].abs()).fold(0., f32::max);
    assert!(wide > 0.25, "it reaches {wide} m out over the arms");
    let Some(relay_mesh::Data::V3(lay)) = f.mesh.layer(relay_art::ornament::STRIP).map(|l| &l.data) else { panic!("it has no layout") };
    let mut bad = 0;
    for t in &own {
        let v = f.mesh.face_verts(*t);
        for c in 0..3 {
            let (a, b) = (t * 3 + c, t * 3 + (c + 1) % 3);
            let l = relay_mesh::math::len(relay_mesh::math::sub(f.mesh.positions[v[c] as usize], f.mesh.positions[v[(c + 1) % 3] as usize]));
            bad += usize::from((lay[a][0] - lay[b][0]).hypot(lay[a][1] - lay[b][1]) > l * 3. + 0.01);
        }
    }
    assert_eq!(bad, 0, "edges far longer in the layout than on the cloth");
}

#[test]
fn a_scarf_lies_in_folds_under_the_chin_and_a_sash_stays_up() {
    let f = made(&format!("{MAN}f.add(cloth.scarf(on=f), 'Wool')\nf.add(cloth.scarf(.2, on=f, round='spine_02', fabric='silk'), 'Sash', bone='spine_02')\nf.done()"));
    for (name, lo, hi, tall, laid) in [("Wool", 1.2, 1.62, 0.33, 0.42), ("Sash", 0.95, 1.25, 0.2, 0.2)] {
        let at = off(&f, name);
        let deep = at.iter().map(|p| p.1).fold(f32::MAX, f32::min);
        assert!(deep > -0.004, "{name}: {deep} deep");
        let (z0, z1) = at.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p.0[2]), b.max(p.0[2])));
        assert!(z0 > lo && z1 < hi && z1 - z0 < tall, "{name}: from {z0} to {z1}");
        // On both sides, before and behind.
        for (k, s) in [(0, 1.), (0, -1.), (1, 1.), (1, -1.)] { assert!(at.iter().any(|p| p.0[k] * s > 0.06), "{name} is not all round") }
        // It is bunched up: far more cloth than a smooth band of its height has.
        let k = f.parts.iter().position(|p| p == name).unwrap() as u32;
        let own: Vec<usize> = (0..f.mesh.faces()).filter(|t| f.mesh.u32s("part").unwrap()[*t] == k).collect();
        let area = own.iter().map(|t| f.mesh.face_area(*t)).sum::<f32>() / 2.;
        let round = area / laid;
        assert!((0.5..1.3).contains(&round), "{name}: {area} square metres, {round} m round");
    }
    assert!(fault(&format!("{MAN}f.add(cloth.scarf(on=f, w=.2), 'Wool')")).contains("does not go round"));
}

#[test]
fn a_scarf_over_armour_goes_round_the_neck_and_is_reported() {
    // Between plates, a hood and the skin are gaps: what goes round them all does not go into them.
    let f = made(&format!("{MAN}f.plate('pauldron', 'Steel')\nf.add(cloth.scarf(on=f, h=.4), 'Wool')\nf.add(cloth.cape(1.1, on=f, step=.03), 'Red', bone='spine_05')\nf.done()"));
    let [scarf, cape] = &f.cloth[..] else { panic!("both are said: {:?}", f.cloth.len()) };
    assert!(scarf.points > 1500 && cape.points > 500, "in the order they are worn: {} and {}", scarf.points, cape.points);
    // Laid out torn, it went through itself in hundreds of places at the first step and never rested.
    assert!(scarf.settled && scarf.crossings < scarf.points / 60, "{} crossings of {} points", scarf.crossings, scarf.points);
}

#[test]
fn capes_fall_clean_on_anybody() {
    // Where the line bends in at the shoulder blades threads started through each other, on some heights only.
    for tall in [1.6, 1.75, 1.9] {
        let f = made(&format!("f = Figure('SK_Man')\nf.human(height={tall}, masc=.05, tris=9000)\nf.plate('pauldron', 'Steel', lames=2, reach=(0, .55))\nf.add(cloth.cape(1.3, on=f, fabric='silk', flare=.5), 'Veil', bone='spine_05')\nf.add(cloth.cape(1.1, on=f), 'Wool', bone='spine_05')\nf.done()"));
        for (c, n) in f.cloth.iter().zip(["the first", "the one over it"]) {
            assert!(c.settled && c.crossings < 12 && c.inside_mm < 2., "{tall} m, {n}: {} crossings, {} mm inside", c.crossings, c.inside_mm);
        }
        assert_eq!(f.cloth.len(), 2);
    }
}

#[test]
fn a_cape_over_shoulder_plates_hangs_down_her_back_as_she_moves() {
    // Thin plates have an inner side too: pushed by both it climbed, and lay round her neck after half a second.
    let f = made("f = Figure('SK_Man')\nf.human(height=1.78, masc=.05, tris=9000)\nf.plate('pauldron', 'Steel', lames=2, reach=(0, .55))\nf.add(cloth.cape(1.3, on=f, fabric='silk', flare=.5), 'Veil', bone='spine_05', swing=True)\nf.done()\nf.clip('Stand', loop=True).idle(2, stance='relaxed')\nf.clip('Walk', loop=True).walk(1.4)");
    let veil: Vec<usize> = { let (m, part) = (&f.mesh, f.mesh.u32s("swing").unwrap()); let mut v: Vec<usize> = m.tris().zip(part).filter(|(_, p)| **p > 0).flat_map(|(t, _)| t.map(|v| v as usize)).collect(); v.sort_unstable(); v.dedup(); v };
    let low = |at: &[V3]| veil.iter().map(|v| at[*v][2]).fold(f32::MAX, f32::min);
    let rest = low(&f.mesh.positions);
    for c in &f.clips {
        for (i, p) in c.frames.iter().enumerate().step_by(10) {
            let z = low(&f.posed(p, &[]));
            assert!((z - rest).abs() < 0.3, "{} at frame {i}: its hem is at {z:.2} m, {rest:.2} m at rest", c.name);
        }
    }
}

#[test]
fn a_scarf_on_a_bare_neck_stays_out_of_the_throat() {
    // A head comes out of a neck as another skin: between the two, cloth went two centimetres into the throat.
    for (worn, scarf) in [("", "h=.3, w=.95"), ("f.wear('Suit', ['spine', 'upperarm', 'clavicle'], out=.004)\n", "h=.45, w=.8")] {
        let f = made(&format!("f = Figure('SK_Man')\nf.human(height=1.78, masc=.8, tris=9000)\n{worn}f.add(cloth.scarf(on=f, {scarf}), 'Wool')\nf.done()"));
        let c = &f.cloth[0];
        assert!(c.settled && c.crossings < 60 && c.inside_mm < 1., "{scarf}: {} crossings, {} mm inside", c.crossings, c.inside_mm);
    }
}

#[test]
fn a_cord_along_what_hangs_moves_with_it() {
    let f = made("f = Figure('SK_Man')\nf.human(tris=9000)\nc = cloth.hang(.7, along=['pelvis+.15,-.15,0', 'pelvis+0,-.19,0', 'pelvis+-.15,-.15,0'], on=f, w=.36, fabric='silk')\nf.add(c.cord('bottom', .004), 'Gold')\nf.add(c, 'Silk', bone='pelvis', swing=True)\nf.done()\nw = f.clip('Walk', loop=True)\nw.walk(speed=1.6)");
    let part = f.mesh.u32s("part").unwrap();
    let of = |n: &str| { let k = f.parts.iter().position(|p| p == n).unwrap() as u32; (0..f.mesh.faces()).filter(|t| part[*t] == k).collect::<Vec<_>>() };
    let (silk, gold) = (of("Silk"), of("Gold"));
    let mut worst = 0f32;
    for p in f.clips[0].frames.iter().step_by(4) {
        let at = f.posed(p, &[]);
        let tri = |t: usize| { let v = f.mesh.face_verts(t); [0, 1, 2].map(|c| at[v[c] as usize]) };
        let cloth = Bvh::new(silk.iter().map(|t| tri(*t)).collect());
        worst = gold.iter().map(|t| cloth.nearest(tri(*t)[0], 0.5).map_or(0.5, |n| n.0)).fold(worst, f32::max);
    }
    assert!(worst < 0.012, "the cord is {worst} m off the cloth it edges");
}

#[test]
fn a_suit_held_to_its_triangles_keeps_its_pictures_whole() {
    // Thinned after it was laid out: a face with a corner on another piece of the picture shows all that lies between the two.
    let f = made(&format!("{MAN}f.armor(['breastplate', 'gorget', 'gauntlet', 'fingers'], 'Steel', trim='Gold')\nf.texture(tex.body(f) | {{'Steel': tex.like('steel'), 'Gold': tex.like('gold'), 'Strap': tex.like('leather')}}, size=512)\nf.done(tris=16000)"));
    let uv = f.mesh.v2s("uv").expect("it is laid out");
    // How long each face is in the picture against how long it is, and the usual of it.
    let side = f.mesh.u32s("plate").expect("it has plates");
    let mut all: Vec<(f32, f32)> = (0..f.mesh.faces()).filter(|t| side[*t] != 0).map(|t| {
        let v = f.mesh.face_verts(t);
        (0..3).fold((0f32, 0f32), |(a, b), k| { let (i, j) = (t * 3 + k, t * 3 + (k + 1) % 3); (a.max((uv[i][0] - uv[j][0]).hypot(uv[i][1] - uv[j][1])), b.max(len(sub(f.mesh.positions[v[k] as usize], f.mesh.positions[v[(k + 1) % 3] as usize])))) })
    }).collect();
    all.sort_by(|a, b| (a.0 / a.1.max(1e-6)).total_cmp(&(b.0 / b.1.max(1e-6))));
    let usual = { let m = all[all.len() / 2]; m.0 / m.1 };
    let far = all.iter().filter(|x| x.0 > 0.05 && x.0 > x.1 * usual * 6.).count();
    assert!(f.mesh.faces() < 17_000, "{} triangles", f.mesh.faces());
    assert_eq!(far, 0, "of {} faces, the usual {usual} a metre", all.len());
}

#[test]
fn a_knuckle_stays_shut_however_far_the_finger_closes() {
    // The upper end of a finger's scale is a ball about its knuckle: of all places there round the back of the joint, as far as it bends,
    // each is as far from it as the next.
    let f = made(&format!("{MAN}f.armor(['gauntlet', 'fingers'], 'Steel')\nf.done()"));
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let at = |n: &str| g[f.joints.iter().position(|j| j.name == n).unwrap()].t;
    let (o, tip) = (at("middle_02_l"), at("middle_03_l"));
    let along = mul(sub(tip, o), 1. / len(sub(tip, o)));
    let behind: Vec<f32> = plate(&f, "fingers_l_middle_2", true).into_iter().map(|t| sub(middle(&f, t), o)).filter(|d| relay_mesh::math::dot(*d, along) < -0.001).map(len).collect();
    let (near, far) = behind.iter().fold((f32::MAX, 0f32), |(a, b), d| (a.min(*d), b.max(*d)));
    assert!(behind.len() > 20 && far < near * 1.6 && near > 0.005, "{} faces, {near} to {far} from the joint", behind.len());
}
