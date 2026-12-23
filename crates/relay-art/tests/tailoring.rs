//! Clothes that crease where they bend, and panels and cords laid on a body inside an outline.

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, len, mul, sub, V3};
use std::collections::{BTreeSet, HashMap};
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
const SUIT: &str = "['spine', 'pelvis', 'clavicle', 'upperarm', 'lowerarm', 'thigh', 'calf']";

fn faces(f: &Figure, part: &str) -> Vec<usize> {
    let k = f.parts.iter().position(|p| p == part).unwrap_or_else(|| panic!("no {part} in {:?}", f.parts)) as u32;
    let of = f.mesh.u32s("part").unwrap();
    (0..f.mesh.faces()).filter(|t| of[*t] == k).collect()
}

fn only(f: &Figure, part: &str) -> Bvh {
    let of = faces(f, part);
    Bvh::of(&f.mesh.select_faces(|t| of.binary_search(&t).is_ok()))
}

fn middle(f: &Figure, t: usize) -> V3 {
    mul(f.mesh.face_verts(t).iter().fold([0.; 3], |s, v| add(s, f.mesh.positions[*v as usize])), 1. / 3.)
}

fn area(f: &Figure, t: usize) -> f32 {
    let v: Vec<V3> = f.mesh.face_verts(t).iter().map(|v| f.mesh.positions[*v as usize]).collect();
    len(cross(sub(v[1], v[0]), sub(v[2], v[0]))) / 2.
}

/// How often each edge is used, by place: 1 is a border.
fn borders(f: &Figure, of: &[usize]) -> usize {
    let mut names: HashMap<[i32; 3], usize> = HashMap::new();
    let mut edges: HashMap<(usize, usize), u32> = HashMap::new();
    for t in of {
        let v: Vec<usize> = f.mesh.face_verts(*t).iter().map(|v| { let n = names.len(); *names.entry(f.mesh.positions[*v as usize].map(|x| (x * 1e5).round() as i32)).or_insert(n) }).collect();
        for k in 0..3 { let (a, b) = (v[k], v[(k + 1) % 3]); *edges.entry((a.min(b), a.max(b))).or_default() += 1 }
    }
    let mut near: HashMap<usize, Vec<usize>> = HashMap::new();
    for ((a, b), n) in edges { if n == 1 { near.entry(a).or_default().push(b); near.entry(b).or_default().push(a) } }
    let (mut loops, mut seen) = (0, BTreeSet::new());
    for a in near.keys() { if !seen.insert(*a) { continue } loops += 1; let mut todo = vec![*a]; while let Some(x) = todo.pop() { for y in &near[&x] { if seen.insert(*y) { todo.push(*y) } } } }
    loops
}

#[test]
fn a_suit_creases_where_it_bends_and_stays_as_light() {
    let plain = made(&format!("{MAN}f.wear('Suit', {SUIT}, out=.005)\nf.done()"));
    let f = made(&format!("{MAN}f.wear('Suit', {SUIT}, out=.005, folds=1)\nf.done()"));
    assert!(plain.fine.is_empty(), "one that does not ask for folds is as it was");
    let light = made(&format!("{MAN}f.wear('Suit', {SUIT}, out=.005, folds=1, fine=0)\nf.done()"));
    let (a, b) = (faces(&plain, "Suit").len(), faces(&f, "Suit").len());
    assert_eq!(a, faces(&light, "Suit").len(), "the folds are in its map, not in what a game draws");
    assert!(b > a * 3 && b <= a * 4, "one cut in four holds the broad ones: {a} faces and {b}");
    let (_, _, fine) = f.fine.first().expect("the cloth its map is made from");
    assert!(fine.faces() > b * 2, "{} faces to {b}", fine.faces());
    // Out of the skin everywhere, and further from a smooth suit at the elbow than along the calf.
    let bare = made(&format!("{MAN}f.done()"));
    let (skin, smooth) = (Bvh::of(&bare.mesh), only(&plain, "Suit"));
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let at = |n: &str| g[f.joints.iter().position(|j| j.name == n).unwrap()].t;
    // How steeply it goes up and down: the mean angle between its faces and those of the smooth one.
    let rough = |p: V3, r: f32| {
        let mut all = (0f32, 0);
        for t in fine.tris() {
            let [a, b, c] = t.map(|v| fine.positions[v as usize]);
            let m = mul(add(add(a, b), c), 1. / 3.);
            if len(sub(m, p)) > r { continue }
            let Some((.., k)) = smooth.nearest(m, 0.1) else { continue };
            let [x, y, z] = smooth.triangles()[k as usize];
            let (n, o) = (cross(sub(b, a), sub(c, a)), cross(sub(y, x), sub(z, x)));
            all = (all.0 + (relay_mesh::math::dot(n, o) / (len(n) * len(o)).max(1e-20)).clamp(-1., 1.).acos().to_degrees(), all.1 + 1);
        }
        assert!(all.1 > 100, "{} faces there", all.1);
        all.0 / all.1 as f32
    };
    let (elbow, shin) = (rough(at("lowerarm_l"), 0.07), rough(mul(add(at("thigh_l"), at("calf_l")), 0.5), 0.12));
    assert!(elbow > shin * 1.5, "{elbow} degrees at the elbow, {shin} at the thigh");
    let deep = fine.positions.iter().filter(|p| { let (d, q, t) = skin.nearest(**p, 0.1).unwrap(); let [a, b, c] = skin.triangles()[t as usize]; d > 0.0015 && relay_mesh::math::dot(sub(**p, q), cross(sub(b, a), sub(c, a))) < 0. }).count();
    assert!(deep * 200 < fine.positions.len(), "{deep} of {} points are in the skin", fine.positions.len());
    assert!(fault(&format!("{MAN}f.wear('Suit', {SUIT}, fabric='wool')\nf.done()")).contains("folds"), "what belongs to folds without them is said");
}

#[test]
fn a_pull_is_a_crease_where_it_is_drawn() {
    let line = "f.line(['spine_04:.5@60', 'spine_04:.3@20', 'spine_03:.8@5'])";
    let suit = |more: &str| made(&format!("{MAN}f.wear('Suit', {SUIT}, out=.005, folds=.4{more})\nf.done()"));
    let (plain, pulled) = (suit(""), suit(&format!(", pulls={line}")));
    let bare = made(&format!("{MAN}f.done()"));
    let skin = Bvh::of(&bare.mesh);
    // How uneven the cloth stands over the skin within 3 cm of a place.
    let uneven = |f: &Figure, at: V3| {
        let d: Vec<f32> = f.fine[0].2.positions.iter().filter(|p| len(sub(**p, at)) < 0.03).map(|p| skin.nearest(*p, 0.1).unwrap().0).collect();
        let m = d.iter().sum::<f32>() / d.len() as f32;
        (d.iter().map(|x| (x - m).powi(2)).sum::<f32>() / d.len() as f32).sqrt()
    };
    let g = relay_art::rig::globals(&bare.joints, &bare.rest());
    let bone = |n: &str| g[bare.joints.iter().position(|j| j.name == n).unwrap()].t;
    let chest = add(bone("spine_04"), mul(sub(bone("spine_05"), bone("spine_04")), 0.4));
    let front = bare.mesh.positions.iter().copied().filter(|p| (p[2] - chest[2]).abs() < 0.02 && (p[0] - 0.08).abs() < 0.02 && p[1] < 0.).min_by(|a, b| a[1].total_cmp(&b[1])).unwrap();
    let (a, b) = (uneven(&plain, front), uneven(&pulled, front));
    assert!(b > a * 1.2, "{a} without it, {b} with it");
    let missed = made(&format!("{MAN}f.wear('Top', ['spine'], out=.005, folds=.4, pulls=f.line(['calf_l:.2@0', 'calf_l:.6@0']))\nf.done()"));
    assert!(missed.notes.iter().any(|n| n.contains("pulls= line 1")) && !pulled.notes.iter().any(|n| n.contains("pulls=")), "{:?}", missed.notes);
}

#[test]
fn trim_goes_on_a_solid_and_a_shut_one_hides_what_is_in_it() {
    let shell = "f.add(solid.ball((.13, .15, .17), seg=48), 'Helm', at='head+0,-.01,.09', bone='head'";
    let rim = "['head:1.2@30!', 'head:.6@30!', 'head:.6@-30!', 'head:1.2@-30!']";
    let f = made(&format!("{MAN}{shell}, hide=True)\nf.panel('Visor', 'White', {rim}, trim='Gold', on='Helm')\nf.cord('Gold', f.line(['head:1.5@0', 'head:1.4@60']), wide=.004, on='Helm')\nf.done()"));
    let open = made(&format!("{MAN}{shell})\nf.done()"));
    let helm = only(&f, "Helm");
    let visor = faces(&f, "Visor");
    assert!(visor.len() > 50);
    let far = visor.iter().map(|t| helm.nearest(middle(&f, *t), 0.1).map_or(1., |n| n.0)).fold(0f32, f32::max);
    assert!(far < 0.012, "{far} m off the helmet");
    let skins = |f: &Figure| { let mats = f.mesh.u32s("mat").unwrap(); mats.iter().filter(|m| !["Helm", "White", "Gold"].contains(&f.mats[**m as usize].as_str())).count() };
    assert!(skins(&open) > skins(&f) + 500, "the head in it is left out: {} and {}", skins(&open), skins(&f));
}

const FRONT: &str = "['spine_04:.35@0!', 'spine_03:.5@50', 'spine_01@52', 'pelvis:-.9@0!', 'spine_01@-52', 'spine_03:.5@-50']";

#[test]
fn a_panel_fills_its_outline_with_a_rolled_edge() {
    let f = made(&format!("{MAN}f.wear('Suit', {SUIT}, out=.005)\nf.panel('Bodice', 'White', {FRONT}, trim='Gold', layers=2, step=.02)\nf.done()"));
    let (own, inner) = (faces(&f, "Bodice"), faces(&f, "Bodice_2"));
    let (big, small) = (own.iter().map(|t| area(&f, *t)).sum::<f32>(), inner.iter().map(|t| area(&f, *t)).sum::<f32>());
    assert!((0.05..0.16).contains(&big) && small < big * 0.9 && small > big * 0.4, "{big} and {small} square metres");
    // One piece without holes: its foot is its only border.
    assert_eq!((borders(&f, &own), borders(&f, &inner)), (1, 1));
    // Its rim is of the other material, all along its edge.
    let mat = f.mesh.u32s("mat").unwrap();
    let gold = f.mats.iter().position(|s| s == "Gold").unwrap() as u32;
    let share = own.iter().filter(|t| mat[**t] == gold).map(|t| area(&f, *t)).sum::<f32>() / big;
    assert!((0.03..0.3).contains(&share), "{share} of it is rim");
    // Over the suit, and the second over the first.
    let suit = only(&f, "Suit");
    let off = |of: &[usize]| { let mut d: Vec<f32> = of.iter().filter(|t| mat[**t] != gold).map(|t| suit.nearest(middle(&f, *t), 0.1).unwrap().0).collect(); d.sort_by(f32::total_cmp); d[d.len() / 2] };
    assert!(off(&own) > 0.002 && off(&inner) > off(&own) + 0.001, "{} and {} off the suit", off(&own), off(&inner));
    // It bends with the back: not all of it hangs on one bone.
    let bones: BTreeSet<u16> = own.iter().flat_map(|t| f.mesh.face_verts(*t)).flat_map(|v| f.skin[*v as usize].iter().filter(|w| w.1 > 0.3).map(|w| w.0)).collect();
    assert!(bones.len() > 2, "{bones:?}");
}

#[test]
fn both_hips_and_a_band_round_a_limb() {
    let f = made(&format!("{MAN}f.wear('Suit', {SUIT}, out=.005)\nf.panel('Hip', 'White', ['pelvis:.6@50!', 'pelvis:.3@95', 'thigh_l:.2@100', 'thigh_l:.42@70!', 'thigh_l:.15@30'], trim='Gold', both=True)\nf.panel('Cuff', 'White', f.ring('lowerarm_l:.6') + f.ring('lowerarm_l:.85'), trim='Gold')\nf.done()"));
    let of = |n: &str| faces(&f, n);
    let (l, r) = (of("Hip_l").iter().map(|t| area(&f, *t)).sum::<f32>(), of("Hip_r").iter().map(|t| area(&f, *t)).sum::<f32>());
    assert!(l > 0.01 && (l / r - 1.).abs() < 0.05, "{l} {r}");
    assert!(of("Hip_l").iter().all(|t| middle(&f, *t)[0] > 0.02), "from the back to the leg the line stays on its side");
    let cuff = of("Cuff");
    assert_eq!(borders(&f, &cuff), 2, "a band all the way round has two edges");
}

#[test]
fn a_cord_is_one_piece_as_wide_as_it_is_told() {
    let f = made(&format!("{MAN}f.wear('Suit', {SUIT}, out=.005)\nf.cord('Gold', ['spine_04@30', 'spine_02@34', 'pelvis@30'], wide=.004)\nf.done()"));
    let of = faces(&f, "Gold_cord");
    assert_eq!(borders(&f, &of), 1, "it is not broken up where it goes between two points of the body");
    let (lo, hi) = of.iter().map(|t| middle(&f, *t)[2]).fold((f32::MAX, f32::MIN), |(a, b), z| (a.min(z), b.max(z)));
    let long = hi - lo;
    let flat: f32 = of.iter().map(|t| area(&f, *t)).sum();
    assert!(long > 0.25 && (0.004..0.013).contains(&(flat / long)), "{long} m long, {} m over its top", flat / long);
}

#[test]
fn what_is_wrong_with_a_panel_is_said() {
    let say = |s: &str| fault(&format!("{MAN}{s}\nf.done()"));
    assert!(say("f.panel('P', 'White', ['spine_04@0', 'spine_02@20'])").contains("three"));
    assert!(say("f.panel('P', 'White', 'spine_04@0')").contains("places"));
    assert!(say("f.panel('P', 'White', f.ring('lowerarm_l:.5'))").contains("two rings"));
    assert!(say(&format!("f.panel('P', 'White', {FRONT}, inset=.25)")).contains("nothing is left"));
    assert!(say("f.panel('P', 'White', ['spine_09@0', 'spine_02@20', 'pelvis@0'])").contains("spine_0"));
}

/// Two bodies alike but for what their bones are called do not take each other's creases: the same recipe, the same bytes.
#[test]
fn creases_go_by_the_names_of_bones_too() {
    let recipe = |both: bool| {
        let one = |name: &str, thigh: &str, calf: &str, foot: &str| {
            let mut s = format!("f = Figure('{name}')\nf.bone('pelvis', at=(0, 0, 1))\nf.bone('spine_01', 'pelvis', at=(0, 0, 1.4))\n");
            for (k, x) in [("l", 0.1), ("r", -0.1)] {
                s += &format!("f.bone('{thigh}_{k}', 'pelvis', at=({x}, 0, .95))\nf.bone('{calf}_{k}', '{thigh}_{k}', at=({x}, .01, .5))\nf.bone('{foot}_{k}', '{calf}_{k}', at=({x}, .03, .08))\nf.cap('{thigh}_{k}', '{calf}_{k}', .08, .055)\nf.cap('{calf}_{k}', '{foot}_{k}', .055, .04)\n");
            }
            s + &format!("f.cap('pelvis', 'spine_01', .13, .13, melt=.04)\nf.grow(cell=.015, tris=4000)\nf.wear('Suit', ['pelvis', 'spine_01', '{thigh}_l', '{calf}_l', '{thigh}_r', '{calf}_r'], out=.005, folds=1)\nf.done()\n")
        };
        let b = one("SK_B", "tail", "fin", "horn");
        if both { one("SK_A", "thigh", "calf", "foot") + &b } else { b }
    };
    let of = |both: bool| { let e = Engine::default(); let r = e.recipe("t.star", &recipe(both)).unwrap(); let f = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).pop().unwrap().figure; (f.name.clone(), f.mesh.positions.to_vec()) };
    let (alone, after) = (of(false), of(true));
    assert_eq!(alone.0, "SK_B");
    assert!(alone == after, "SK_B is the same, whatever was made before it");
}
