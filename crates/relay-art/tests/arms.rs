//! Weapons: every kind of them whole in every dress, the same each time, held where a hand can hold them, and moving
//! about their own pins.

use relay_art::engine::Engine;
use relay_art::forge::arms::{arm, Arm, Make, DRESS, TABLES};
use relay_art::rig::{globals, Figure};
use relay_art::rig::math::Trs;
use relay_mesh::math::{cross, dot, len, sub, unit, V3};
use relay_mesh::Mesh;
use std::sync::Arc;

/// A thing built twice from nothing, the same both times.
fn thing(text: &str) -> Mesh {
    let src = format!("a = Asset('SM_X')\na.add({text})\na.done(ao=0, collide='none')\n");
    let one = || Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{text}: {e}")).1;
    let (a, b) = (one(), one());
    assert!(a[0].built.glb == b[0].built.glb, "{text}: the same bytes each time");
    a[0].built.finished.mesh.clone()
}

fn fault(text: &str) -> String {
    let src = format!("a = Asset('SM_X')\n{text}\na.done(ao=0)\n");
    Engine::default().build("t.star", &src, &[]).err().unwrap_or_else(|| panic!("{text} should fail")).to_string()
}

fn figure(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("f = Figure('SK_X')\n{text}\nf.done()\n")).unwrap_or_else(|e| panic!("{text}: {e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{text}: {e}")).into_iter().next().unwrap().figure
}

fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap_or_else(|| panic!("no bone {name} in {:?}", f.joints.iter().map(|j| &j.name).collect::<Vec<_>>())) }

/// Where a place of the model at rest has gone, if it goes with a bone.
fn gone(p: V3, rest: &Trs, now: &Trs) -> V3 {
    now.point(Trs::at(p).from(rest).t)
}

fn all(weapon: &str) -> Vec<Arm> {
    let t = TABLES.iter().find(|t| t.weapon == weapon).unwrap();
    t.sorts.iter().flat_map(|s| DRESS.iter().map(move |d| Arm { dress: d.to_string(), ..arm(t.weapon, s.name).unwrap() })).collect()
}

/// Every kind in every dress: no face turned over against its neighbour, no edge with three faces, no place that is not a
/// number, no more triangles than a game has for what is in a hand, and something to hold it by.
fn whole(weapon: &str) {
    for a in all(weapon) {
        let call = format!("forge.{weapon}('{}', dress='{}')", a.kind, a.dress);
        let m = thing(&call);
        assert!(m.positions.iter().all(|p| p.iter().all(|x| x.is_finite())), "{call}");
        let r = m.report();
        assert_eq!((r.flipped_edges, r.non_manifold_edges), (0, 0), "{call}");
        assert!((600..42_000).contains(&m.faces()), "{call}: {} triangles", m.faces());
        held(&a, &m, &call);
    }
}

/// Where hands go there is something to close them on, no thicker than a hand can.
fn held(a: &Arm, m: &Mesh, call: &str) {
    let o = a.light();
    let hands: Vec<_> = o.points.iter().filter(|p| p.name.starts_with("grip")).collect();
    assert!(!hands.is_empty() || a.weapon == "arrow", "{call} is held nowhere");
    for h in hands {
        let near = m.positions.iter().map(|p| len(sub(*p, h.at))).fold(f32::MAX, f32::min);
        assert!(near < 0.045, "{call}: the nearest of it to {} is {near} m off", h.name);
    }
}

macro_rules! each { ($($n:ident $w:literal),*) => { $(#[test] fn $n() { whole($w) })* } }
each!(axes "axe", maces "mace", hammers "hammer", spears "spear", halberds "halberd", daggers "dagger", bows "bow", arrows "arrow", crossbows "crossbow", staffs "staff", shields "shield");

#[test]
fn a_wrong_word_is_told_the_right_ones() {
    for (bad, says) in [
        ("forge.axe('beardd')", "did you mean \"bearded\""), ("forge.axe('beardd')", "felling"), ("forge.mace(dress='rich')", "plain, fine, ornate"), ("forge.spear(long=40)", "long"),
        ("forge.axe(edgee=.2)", "edge"), ("forge.bow(arrow='bodkn')", "bodkin"), ("forge.shield(rim='gold')", "iron, leather, none"), ("forge.staff('orb', wrap='rope')", "cord"),
    ] { let e = fault(&format!("a.add({bad})")); assert!(e.contains(says) && e.contains("t.star:2"), "{bad}: {e}") }
    for (bad, says) in [
        ("forge.paint(k, trim='tin')", "brass, gold, silver"), ("forge.paint(k, wood='oka')", "oak"), ("forge.paint(k, engrave='lilly')", "lily"), ("forge.paint(k, field='cross')", "color="),
        ("forge.moving(k, 'trigger')", "nothing on it moves"), ("forge.moving(forge.crossbow(), 'triger')", "did you mean \"trigger\""), ("forge.grips(3)", "takes a weapon"),
    ] { let e = fault(&format!("k = forge.shield()\nx = {bad}")); assert!(e.contains(says) && e.contains("t.star:3"), "{bad}: {e}") }
}

#[test]
fn more_or_less_of_it_as_it_is_told() {
    let n = |d: &str| thing(&format!("forge.halberd(dress='fine', detail={d})")).faces();
    let (low, own, high) = (n("0.3"), n("1"), n("2"));
    assert!(low * 2 < own && own * 3 < high * 2, "{low} {own} {high}");
}

#[test]
fn an_edge_is_thin_and_an_ornate_one_is_no_other_shape() {
    let size = |m: &Mesh| -> V3 { [0, 1, 2].map(|k| m.positions.iter().map(|p| p[k]).fold(f32::MIN, f32::max) - m.positions.iter().map(|p| p[k]).fold(f32::MAX, f32::min)) };
    let (a, b) = (thing("forge.axe('bearded')"), thing("forge.axe('bearded', dress='ornate')"));
    let (p, q) = (size(&a), size(&b));
    assert!((p[0] - q[0]).abs() < 0.03 && (p[2] - q[2]).abs() < 0.09, "{p:?} {q:?}");
    // Next to nothing thick where it cuts, at +X.
    let far = a.positions.iter().map(|p| p[0]).fold(f32::MIN, f32::max);
    let edge: Vec<f32> = a.positions.iter().filter(|p| p[0] > far - 0.0004).map(|p| p[1]).collect();
    let thick = edge.iter().copied().fold(f32::MIN, f32::max) - edge.iter().copied().fold(f32::MAX, f32::min);
    assert!(thick < 0.0012, "its edge is {thick} m thick");
}

/// A blade starts inside what holds it, all the way round, or there is a slot at its foot.
#[test]
fn a_blade_starts_inside_its_socket() {
    let sorts = [("spear", vec!["leaf", "winged", "javelin"]), ("halberd", vec!["glaive", "partisan"]), ("dagger", vec!["rondel", "stiletto", "parrying", "kris", "bowie", "karambit"])];
    for a in sorts.iter().flat_map(|(w, k)| all(w).into_iter().filter(move |a| k.contains(&a.kind.as_str()))) {
        let of = |names: &[&str]| -> Vec<[V3; 3]> { a.mats().into_iter().filter(|m| names.contains(&m.1)).flat_map(|m| { let m = a.mesh(m.0).unwrap(); m.tris().map(|t| t.map(|v| m.positions[v as usize])).collect::<Vec<_>>() }).collect() };
        let (blade, holds) = (of(&["Blade", "Edge"]), of(&["Steel", "Brass", "Iron"]));
        let foot = blade.iter().flatten().map(|p| p[2]).fold(f32::MAX, f32::min);
        // How far the one that holds it goes each way at that height.
        let cut = foot + 0.0004;
        let round: Vec<V3> = holds.iter().flat_map(|t| (0..3).filter_map(move |i| { let (p, q) = (t[i], t[(i + 1) % 3]); ((p[2] - cut) * (q[2] - cut) < 0.).then(|| relay_mesh::math::lerp(p, q, (cut - p[2]) / (q[2] - p[2]))) })).collect();
        for k in 0..2 {
            let (lo, hi) = (round.iter().map(|p| p[k]).fold(f32::MAX, f32::min), round.iter().map(|p| p[k]).fold(f32::MIN, f32::max));
            for p in blade.iter().flatten().filter(|p| p[2] < cut) { assert!(p[k] > lo && p[k] < hi, "{} {} {}: its blade's foot is at {p:?}, outside {lo} to {hi}", a.weapon, a.kind, a.dress) }
        }
    }
}

/// The two halves of a string, frame by frame: how far apart their ends are, and where their middle is.
fn string(f: &Figure, clip: &str, halves: [&str; 2], end: V3) -> Vec<(f32, V3)> {
    let rest = globals(&f.joints, &f.joints.iter().map(|j| j.rest).collect::<Vec<_>>());
    let c = f.clips.iter().find(|c| c.name == clip).unwrap_or_else(|| panic!("no clip {clip}"));
    c.frames.iter().map(|p| { let now = globals(&f.joints, p); let [a, b] = halves.map(|n| { let j = bone(f, n); gone(end, &rest[j], &now[j]) }); (len(sub(a, b)), relay_mesh::math::lerp(a, b, 0.5)) }).collect()
}

#[test]
fn a_bow_is_drawn_and_its_string_stays_one_string() {
    for kind in ["longbow", "flatbow", "recurve", "horse"] {
        let m = arm("bow", kind).unwrap().light();
        let nock = m.points.iter().find(|p| p.name == "nock").unwrap().at;
        let f = figure(&format!("forge.rig(f, forge.bow('{kind}', arrow='bodkin', detail=.3))"));
        let way = string(&f, "Draw", ["string_up", "string_low"], nock);
        let worst = way.iter().map(|w| w.0).fold(0f32, f32::max);
        assert!(worst < 0.004, "{kind}: its halves come {worst} m apart");
        let back = way[0].1[0] - way.last().unwrap().1[0];
        assert!((0.25..0.75).contains(&back), "{kind} is drawn {back} m");
        // The arrow's nock is on it all the way.
        let rest = globals(&f.joints, &f.joints.iter().map(|j| j.rest).collect::<Vec<_>>());
        let c = f.clips.iter().find(|c| c.name == "Draw").unwrap();
        let j = bone(&f, "arrow");
        for (p, w) in c.frames.iter().zip(&way) { let now = globals(&f.joints, p); let at = gone(nock, &rest[j], &now[j]); assert!(len(sub(at, w.1)) < 0.006, "{kind}: the arrow is {} m off its string", len(sub(at, w.1))) }
        // Let go, it comes back to where it was.
        let loose = string(&f, "Loose", ["string_up", "string_low"], nock);
        assert!(len(sub(loose.last().unwrap().1, nock)) < 0.004, "{kind}: {:?} is not {nock:?}", loose.last().unwrap().1);
    }
}

#[test]
fn a_crossbow_shoots() {
    for kind in ["hunting", "heavy", "hand"] {
        let f = figure(&format!("forge.rig(f, forge.crossbow('{kind}', detail=.3))"));
        let m = arm("crossbow", kind).unwrap().light();
        let rest = globals(&f.joints, &f.joints.iter().map(|j| j.rest).collect::<Vec<_>>());
        let now = globals(&f.joints, f.clips.iter().find(|c| c.name == "Shoot").unwrap().frames.last().unwrap());
        // Its string has gone from the nut to straight across, before the limbs' roots.
        let end = m.points.iter().find(|p| p.name == "nock").map(|p| p.at).unwrap_or_else(|| panic!("{kind} has no nock"));
        let [a, b] = ["string_r", "string_l"].map(|n| { let j = bone(&f, n); gone(end, &rest[j], &now[j]) });
        assert!(len(sub(a, b)) < 0.012, "{kind}: the halves end {} m apart", len(sub(a, b)));
        assert!(a[0] - end[0] > 0.06, "{kind}: it goes {} m", a[0] - end[0]);
        assert!(f.joints.iter().any(|j| j.name == "trigger") && f.joints.iter().any(|j| j.name == "grip_r"));
    }
}

#[test]
fn what_moves_turns_about_its_own_pin() {
    let parts = |o: &Make| o.joints.iter().filter(|j| o.has(j.name)).map(|j| j.name).collect::<Vec<_>>();
    for (w, k) in [("bow", "recurve"), ("crossbow", "heavy"), ("staff", "crescent")] {
        let a = arm(w, k).unwrap();
        for part in parts(&a.light()) {
            let m = thing(&format!("forge.moving(forge.{w}('{k}', detail=.4), '{part}')"));
            let near = m.positions.iter().map(|p| len(*p)).fold(f32::MAX, f32::min);
            assert!(near < 0.06, "{w} {k}: {part} is {near} m from what it turns about");
        }
    }
}

/// One of each in a man's hand: how many hands are on it, and every finger but the last on its skin and not in it.
fn in_hand(calls: &[(&str, usize)]) {
    for (call, hands) in calls {
        let f = figure(&format!("f.human(tris=9000)\nforge.hold(f, forge.{call})"));
        assert_eq!(f.holds.len(), *hands, "{call}");
        for h in &f.holds {
            // A strap is held in a fist, that is found by no measuring.
            if call.contains("'kite'") { assert!(h.on.is_none(), "{call}"); continue }
            let on = h.on.as_ref().unwrap_or_else(|| panic!("{call}: a hand holds nothing"));
            assert!(on.name.starts_with("grip_"), "{call}: it holds {}", on.name);
            for (i, d) in on.grip.off.iter().enumerate().take(4) { if let Some([off, deep]) = d { assert!(*off < 0.004 && *deep < 0.005, "{call}: digit {i} is {off} off, {deep} in") } }
        }
    }
}

#[test]
fn a_man_holds_what_is_for_one_hand() { in_hand(&[("axe('bearded')", 1), ("mace()", 1), ("dagger('kris')", 1), ("bow()", 1), ("shield('round')", 1), ("shield('kite')", 1), ("spear('javelin', wrap='cord')", 1)]) }

#[test]
fn a_man_holds_what_is_for_two() { in_hand(&[("hammer('maul')", 2), ("spear()", 2), ("halberd()", 2), ("crossbow('hunting')", 2), ("staff('orb')", 2)]) }

/// A gauntlet's plates hang on the hand too, and are not what it closes on.
#[test]
fn an_armoured_hand_closes_on_the_weapon() {
    // Plates are thicker than skin: a hand that comes at a stock the wrong way is pushed off it by them.
    for (call, hands) in [("dagger('kris')", 1), ("spear()", 2), ("crossbow('hunting')", 2), ("crossbow('heavy')", 2)] {
        let f = figure(&format!("f.human(tris=9000)\nf.armor('full', 'Steel')\nforge.hold(f, forge.{call})"));
        assert_eq!(f.holds.len(), hands, "{call}");
        for h in &f.holds {
            let on = h.on.as_ref().unwrap_or_else(|| panic!("{call}: a hand holds nothing"));
            assert!(on.name.starts_with("grip_"), "{call}: it holds {}", on.name);
            // The little finger is judged on a finer figure than this.
            for (i, d) in on.grip.off.iter().enumerate().take(4) { if let Some([off, _]) = d { assert!(*off < 0.006, "{call}: digit {i} is {off} off") } }
        }
    }
}

/// The string of a bow in the hand goes by the arm and not through it.
#[test]
fn a_bows_string_is_clear_of_the_arm() {
    for s in TABLES.iter().find(|t| t.weapon == "bow").unwrap().sorts {
        let f = figure(&format!("f.human(tris=9000)\nforge.hold(f, forge.bow('{}'))\nf.clip('Hold', seconds=1)", s.name));
        let m = &f.mesh;
        let mat = m.u32s("mat").unwrap();
        let at = f.posed(&f.clips[0].frames[0], &[]);
        let of = |n: &str| -> Vec<V3> { (0..m.faces()).filter(|t| f.mats[mat[*t] as usize] == n).flat_map(|t| m.face_verts(t).iter().map(|v| at[*v as usize]).collect::<Vec<_>>()).collect() };
        let bones = globals(&f.joints, &f.clips[0].frames[0]);
        let (hand, wood) = (bones[bone(&f, "hand_l")].t, bones[bone(&f, "grip_l")]);
        // The bow's own way up there, and the string's two places next to the hand's height.
        let up = unit(sub(wood.point([0., 0., 1.]), wood.t));
        let high = |p: V3| dot(sub(p, hand), up);
        let string = of("String");
        let near = |way: f32| string.iter().copied().filter(|p| high(*p) * way >= 0.).min_by(|a, b| high(*a).abs().total_cmp(&high(*b).abs())).unwrap();
        let (a, b) = (near(-1.), near(1.));
        let d = unit(sub(b, a));
        let gap = of("Skin").into_iter().filter(|p| len(sub(*p, hand)) < 0.34 && high(*p).abs() < 0.2).map(|p| { let r = sub(p, a); len(cross(r, d)) }).fold(f32::MAX, f32::min);
        assert!(gap > 0.02, "{}: its string is {gap} m from the arm", s.name);
    }
}

/// A shield on straps lies along the arm that has it, bare or in plates: none of the arm comes through the boards when the
/// elbow is bent.
#[test]
fn a_strapped_shield_lies_along_the_arm() {
    for (kind, plates) in [("kite", false), ("kite", true), ("heater", false), ("heater", true)] {
        let wear = if plates { "f.armor('full', 'Steel')\n" } else { "" };
        let f = figure(&format!("f.human(tris=9000)\n{wear}forge.hold(f, forge.shield('{kind}'), mats={{'Strap': 'Hung'}})\nf.clip('Hold', seconds=1).key(0, 'lowerarm_l', rot=(-85, -4, -80))"));
        let at = f.posed(&f.clips[0].frames[0], &[]);
        let m = &f.mesh;
        let mat = m.u32s("mat").unwrap();
        let is = |t: usize, n: &str| f.mats[mat[t] as usize] == n;
        // The boards, as their front is seen from before.
        let boards: Vec<[V3; 4]> = (0..m.faces()).filter(|t| is(*t, "Face")).filter_map(|t| {
            let [a, b, c] = [0, 1, 2].map(|k| at[m.face_verts(t)[k] as usize]);
            let n = cross(sub(b, a), sub(c, a));
            (len(n) > 1e-9).then(|| [a, b, c, unit(n)])
        }).collect();
        assert!(boards.len() > 500, "{kind}");
        let mut worst = (0f32, [0f32; 3]);
        for t in (0..m.faces()).filter(|t| !["Face", "Back", "Hung", "Iron"].iter().any(|n| is(*t, n))) {
            for v in m.face_verts(t) {
                let p = at[*v as usize];
                for [a, b, c, n] in &boards {
                    let d = dot(sub(p, *a), *n);
                    if d < worst.0 || d > 0.05 || len(sub(p, *a)) > 0.08 { continue }
                    let inside = [(a, b), (b, c), (c, a)].iter().all(|(q, r)| dot(cross(sub(**r, **q), sub(p, **q)), *n) >= 0.);
                    if inside { worst = (d, p) }
                }
            }
        }
        assert!(worst.0 < 0.001, "{kind}, plates {plates}: {} m through the boards at {:?}", worst.0, worst.1);
    }
}

/// The strong hand is behind the other, or a man's arms would cross; and it is the origin.
#[test]
fn the_other_hand_goes_ahead() {
    let mut two = 0;
    for t in TABLES.iter().filter(|t| t.weapon != "crossbow") {
        for s in t.sorts {
            let m = arm(t.weapon, s.name).unwrap().light();
            let at = |n: &str| m.points.iter().find(|p| p.name == n).map(|p| p.at);
            if let (Some(r), Some(l)) = (at("grip_r"), at("grip_l")) { two += 1; assert!(r == [0.; 3] && l[2] > 0.1, "{} {}: {r:?} {l:?}", t.weapon, s.name) }
        }
    }
    assert!(two > 15, "{two}");
}

#[test]
fn a_hold_that_cannot_be_is_said() {
    for (bad, says) in [("forge.hold(f, forge.arrow())", "with a grip"), ("forge.hold(f, forge.mace(), both=True)", "one hand"), ("forge.hold(f, forge.mace(), hand='rigth')", "right"), ("forge.hold(f, 3)", "takes a weapon"), ("forge.hold(f, forge.shield('kite'), hand='right')", "left arm")] {
        let e = Engine::default().recipe("t.star", &format!("f = Figure('SK_X')\nf.human(tris=9000)\n{bad}\nf.done()\n")).err().unwrap_or_else(|| panic!("{bad} should fail")).to_string();
        assert!(e.contains(says), "{bad}: {e}");
    }
}

/// What an agent copies out of `art_spec` works as it stands, in no more lines than were promised, painted small to be quick.
#[test]
fn the_examples_an_agent_reads_build() {
    let text = relay_art::spec::topic("weapons").unwrap();
    let codes: Vec<&str> = text.split("```").skip(1).step_by(2).collect();
    assert!(codes.len() >= 2);
    for code in codes {
        assert!(code.trim().lines().count() <= 25);
        let e = Engine::default();
        let r = e.recipe("t.star", &code.replace("size=2048", "size=128")).unwrap_or_else(|e| panic!("{code}: {e}"));
        if code.contains("Figure") { e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{code}: {e}")); } else {
            let (_, a, _) = Engine::default().build("t.star", &code.replace("size=2048", "size=128"), &[]).unwrap_or_else(|e| panic!("{code}: {e}"));
            assert!(a[0].built.finished.mesh.faces() > 1000);
        }
    }
    // Every kind there is stands in it.
    for t in TABLES { for s in t.sorts { assert!(text.contains(s.name), "{} {} is not told", t.weapon, s.name) } }
}

/// How deep a string is in what it goes by, at rest and in every frame of a clip: its own points against the faces of the rest.
/// Its last centimetres are not asked: there it lies in the tip's own groove and goes round it.
fn sunk(f: &Figure, clip: &str, of: &str, near_tip: f32) -> f32 {
    let own: Vec<bool> = f.skin.iter().map(|h| f.joints[h[0].0 as usize].name.starts_with(of)).collect();
    let c = f.clips.iter().find(|c| c.name == clip).unwrap();
    let mut worst = 0f32;
    for pose in std::iter::once(&f.joints.iter().map(|j| j.rest).collect::<Vec<_>>()).chain(c.frames.iter().step_by(4)) {
        let m = f.posed_mesh(pose, &[]);
        let mut tris = Vec::new();
        for k in 0..m.faces() {
            let v = &m.corner_verts[m.face_offsets[k] as usize..m.face_offsets[k + 1] as usize];
            if own[v[0] as usize] { continue }
            for i in 1..v.len() - 1 { tris.push([v[0], v[i], v[i + 1]].map(|x| m.positions[x as usize])) }
        }
        let ends: Vec<f32> = (0..3).map(|k| m.positions.iter().zip(&own).filter(|x| *x.1).map(|x| x.0[k].abs()).fold(0f32, f32::max)).collect();
        let long = if ends[2] > ends[1] { 2 } else { 1 };
        let all = relay_mesh::bvh::Bvh::new(tris.clone());
        for (p, _) in m.positions.iter().zip(&own).filter(|x| *x.1 && x.0[long].abs() < ends[long] - near_tip) {
            let Some((d, at, t)) = all.nearest(*p, 0.02) else { continue };
            let [a, b, c] = tris[t as usize];
            let n = relay_mesh::math::cross(sub(b, a), sub(c, a));
            if relay_mesh::math::dot(sub(*p, at), n) < 0. { worst = worst.max(d) }
        }
    }
    worst
}

#[test]
fn a_string_never_goes_through_its_bow() {
    for kind in ["longbow", "flatbow", "recurve", "horse"] {
        let f = figure(&format!("forge.rig(f, forge.bow('{kind}', dress='ornate', detail=.5))"));
        for clip in ["Draw", "Loose"] { let d = sunk(&f, clip, "string_", 0.08); assert!(d < 0.0035, "{kind}, {clip}: the string is {d} m in it") }
    }
}

/// It hooks behind the nut's claws and pushes the bolt's tail.
#[test]
fn a_bolt_lies_before_its_string() {
    for kind in ["hunting", "heavy", "hand"] {
        let f = figure(&format!("forge.rig(f, forge.crossbow('{kind}', detail=.5))"));
        let d = sunk(&f, "Shoot", "string_", 0.05);
        assert!(d < 0.004, "{kind}: the string is {d} m in the stock or the bolt");
    }
}

/// A rim goes round the edge of the boards: from wherever it is seen, nothing of them stands out past it. And no two places of their outline
/// lie on top of one another, or light breaks there.
#[test]
fn a_shields_boards_end_within_its_rim() {
    for a in all("shield").iter().filter(|a| a.kind != "buckler") {
        let mut o = a.made();
        let mut of = |mats: &[&'static str]| -> Vec<V3> { mats.iter().flat_map(|m| o.of(m).pts.clone()).collect() };
        let (wood, rim) = (of(&["Face", "Back"]), of(&["Iron", "Brass", "Strap"]));
        // And no board is turned over, at a corner above all.
        let b = o.of("Face");
        for f in b.tris() {
            let [p, q, r] = [0, 1, 2].map(|k| b.pts[f[k] as usize]);
            let n = cross(sub(q, p), sub(r, p));
            assert!(n[1] < 0. || len(n) < 1e-9, "{} {}: a board is turned over at {p:?}", a.kind, a.dress);
        }
        for i in 0..36 {
            let (s, c) = (i as f32 / 36. * std::f32::consts::TAU).sin_cos();
            let most = |l: &[V3]| l.iter().map(|p| p[0] * s + p[2] * c).fold(f32::MIN, f32::max);
            assert!(most(&rim) > most(&wood) + 0.001, "{} {}, side {i}: boards to {}, rim to {}", a.kind, a.dress, most(&wood), most(&rim));
        }
        if a.kind != "round" { continue }
        let far = wood.iter().map(|p| p[0].hypot(p[2])).fold(0., f32::max);
        let mut round: Vec<f32> = wood.iter().filter(|p| p[0].hypot(p[2]) > far - 0.004).map(|p| p[0].atan2(p[2])).collect();
        round.sort_by(f32::total_cmp);
        round.dedup_by(|a, b| (*a - *b).abs() < 1e-5);
        let gaps: Vec<f32> = round.windows(2).map(|w| w[1] - w[0]).collect();
        let (least, most) = (gaps.iter().copied().fold(f32::MAX, f32::min), gaps.iter().copied().fold(0., f32::max));
        assert!(round.len() > 60 && least > most * 0.5, "{}: {} places, {least} to {most} apart", a.dress, round.len());
    }
}

/// The hand that is under a crossbow's stock leaves the groove free: its fingers lie on the stock, and none of it, bare or in plates, comes
/// as high as the bolt, that lies there loaded, or in the way of the string.
#[test]
fn the_hand_under_a_stock_is_clear_of_the_bolt() {
    let bare = ["man", "woman", "strong man", "tall man"].iter().flat_map(|b| [("hunting", *b), ("heavy", *b)]).flat_map(|(k, b)| DRESS.iter().map(move |d| (k, *d, b, "right", false)));
    let more = [("hunting", "plain", "man", "left", false), ("heavy", "ornate", "man", "left", false), ("hunting", "ornate", "man", "right", true), ("heavy", "plain", "man", "right", true), ("heavy", "ornate", "man", "right", true)];
    let mut wrong = Vec::new();
    let mut ways: Vec<V3> = Vec::new();
    for (kind, dress, body, main, plates) in bare.chain(more) {
        let wear = if plates { "f.armor('full', 'Steel')\n" } else { "" };
        let human = match body { "woman" => "masc=0, height=1.64, ", "strong man" => "masc=1, muscle=1, weight=1.4, ", "tall man" => "masc=1, height=1.92, ", _ => "" };
        let f = figure(&format!("f.human({human}tris=9000)\n{wear}forge.hold(f, forge.crossbow('{kind}', dress='{dress}'), hand='{main}')\nf.clip('Hold', seconds=1)"));
        let what = format!("{kind} {dress}, {body}, {main} hand, plates {plates}");
        let on = f.holds.iter().find_map(|h| h.on.as_ref().filter(|o| o.follows)).unwrap_or_else(|| panic!("{what}: no hand under it"));
        for (i, d) in on.grip.off.iter().enumerate().take(4) { if let Some([off, _]) = d { if *off > 0.004 { wrong.push(format!("{what}: digit {i} is {off} off")) } } }
        let pose = &f.clips[0].frames[0];
        let at = f.posed(pose, &[]);
        let grip = globals(&f.joints, pose)[bone(&f, if main == "left" { "grip_l" } else { "grip_r" })];
        // They are all carried alike: the groove up and to the front.
        if main == "right" { ways.push(unit(sub(grip.point([0., 0., 1.]), grip.t))) }
        let m = Arm { dress: dress.into(), ..arm("crossbow", kind).unwrap() }.made();
        let high = |n: &str| m.points.iter().find(|p| p.name == n).unwrap().at[2];
        // From where it is held to the middle of its bolt.
        let bolt = high("muzzle") - high("grip_r");
        let end = if main == "left" { "_r" } else { "_l" };
        let hand = |v: usize| { let n = &f.joints[f.skin[v][0].0 as usize].name; n.ends_with(end) && ["thumb", "index", "middle", "ring", "pinky", "hand"].iter().any(|d| n.starts_with(d)) };
        let top = (0..at.len()).filter(|v| hand(*v)).map(|v| dot(sub(at[v], grip.t), unit(sub(grip.point([0., 0., 1.]), grip.t)))).fold(f32::MIN, f32::max);
        if top > bolt - 0.006 { wrong.push(format!("{what}: {} m from the middle of the bolt", top - bolt)) }
    }
    let least = ways.iter().map(|w| dot(*w, ways[0])).fold(1f32, f32::min);
    if least < 0.95 { wrong.push(format!("they are carried {} degrees round from one another", least.acos().to_degrees())) }
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}
