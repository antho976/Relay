//! Furniture and rooms: every piece in every style stands on its feet within its size, what opens has its origin on its
//! hinge, walls meet on the grid, and a whole room is one call.

use relay_art::engine::Engine;
use relay_mesh::Mesh;

const STYLES: [&str; 4] = ["medieval", "modern", "worn", "scifi"];

fn all_of(src: &str) -> Vec<(String, Mesh, Vec<u8>)> {
    let made = Engine::default().build("t.star", src, &[]).unwrap_or_else(|e| panic!("{src}: {e}")).1;
    made.iter().map(|a| (a.name.clone(), a.built.finished.mesh.clone(), a.built.glb.clone())).collect()
}

fn one(piece: &str) -> Mesh { all_of(&format!("a = Asset('SM_X')\na.add({piece})\na.done(ao=0, collide='none')\n")).remove(0).1 }

fn fault(line: &str) -> String { Engine::default().build("t.star", &format!("a = 1\n{line}\n"), &[]).err().unwrap_or_else(|| panic!("{line} should fail")).to_string() }

fn reach(m: &Mesh) -> [[f32; 3]; 2] { m.positions.iter().fold([[f32::MAX; 3], [f32::MIN; 3]], |b, p| [std::array::from_fn(|k| b[0][k].min(p[k])), std::array::from_fn(|k| b[1][k].max(p[k]))]) }

fn stands(call: &str, kinds: &[&str], most: usize) {
    for style in STYLES {
        for kind in kinds {
            let piece = format!("room.{call}('{style}', '{kind}')");
            let m = one(&piece);
            let [lo, hi] = reach(&m);
            assert!(m.positions.iter().flatten().all(|v| v.is_finite()), "{piece} has a point nowhere");
            assert!(m.faces() > 60 && m.faces() < most, "{piece} is {} triangles", m.faces());
            if !matches!(*kind, "ceiling" | "wall" | "chains") { assert!((-0.02..0.02).contains(&lo[2]), "{piece} stands at {}", lo[2]) }
            assert!(hi[2] - lo[2] < 3. && hi[0] - lo[0] < 3.2, "{piece} reaches {lo:?} to {hi:?}");
        }
    }
}

#[test]
fn seats_and_tables_stand_on_the_floor() {
    stands("chair", &["chair", "armchair", "stool", "bench", "office"], 60_000);
    stands("sofa", &["sofa"], 60_000);
    stands("table", &["dining", "round", "side", "coffee", "counter"], 40_000);
}

#[test]
fn what_things_are_kept_in_stands_on_the_floor() {
    stands("desk", &["writing", "work"], 60_000);
    stands("shelf", &["bookcase", "wall", "rack"], 90_000);
    stands("cupboard", &["wardrobe", "cabinet", "drawers", "locker", "chest"], 60_000);
}

#[test]
fn beds_lamps_and_rugs_stand_on_the_floor() {
    stands("bed", &["single", "double", "bunk", "pallet"], 90_000);
    stands("rug", &["woven", "plain", "round", "hide"], 60_000);
    stands("lamp", &["table", "floor", "ceiling", "wall", "candle", "lantern"], 60_000);
    stands("things", &["banner", "curtain", "supper", "papers", "glassware", "bottles", "barrel", "bucket", "plant", "picture", "chains", "tank", "monitor", "straw", "casks", "menu", "slippers", "bedside"], 90_000);
}

#[test]
fn the_same_call_gives_the_same_bytes_and_another_seed_others() {
    let src = |seed: u32| format!("room.build('A', room.chair('medieval', seed={seed}), size=256)\nroom.build('B', room.kitchen('worn', units=['base', 'sink'], seed={seed}), size=256)\n");
    let (a, b, c) = (all_of(&src(1)), all_of(&src(1)), all_of(&src(2)));
    assert_eq!(a.len(), b.len());
    for (x, y) in a.iter().zip(&b) { assert!(x.0 == y.0 && x.2 == y.2, "{} differs", x.0) }
    assert!(a[0].2 != c[0].2, "seed= changes nothing");
}

#[test]
fn what_opens_is_a_part_with_its_origin_on_its_hinge() {
    let e = Engine::default();
    let r = e.recipe("t.star", "w = room.build('Robe', room.cupboard('modern', 'wardrobe', open=.5), at=(1, 2, 0, 90))\nd = room.build('Desk', room.desk('modern', 'work', open=1), at=None)\n").unwrap_or_else(|e| panic!("{e}"));
    let doors: Vec<_> = r.placed.iter().filter(|p| p.kind == "Moves").collect();
    assert!(doors.len() >= 2, "{:?}", r.placed.iter().map(|p| &p.mesh).collect::<Vec<_>>());
    assert!(doors.iter().all(|p| p.props.contains_key("axis") && (p.props.contains_key("turns") || p.props.contains_key("slides"))), "{:?}", doors[0].props);
    assert!(doors.iter().any(|p| (p.rot[2] - 90.).abs() > 30.), "none is open: {:?}", doors.iter().map(|p| p.rot).collect::<Vec<_>>());
    assert!(r.assets.iter().any(|a| a.name.starts_with("SM_Desk_Drawer")) && !r.placed.iter().any(|p| p.mesh.starts_with("SM_Desk")));
    for (name, m, _) in all_of("room.build('Robe', room.cupboard('modern', 'wardrobe'), size=256)\n") {
        if !name.contains("Door") { continue }
        // Its hinge is at one side of it, at its foot.
        let [lo, hi] = reach(&m);
        assert!((lo[0].abs() < 0.03 || hi[0].abs() < 0.03) && lo[2].abs() < 0.03 && hi[2] > 0.5, "{name}: {lo:?} to {hi:?}");
    }
}

#[test]
fn walls_fill_their_grid_and_leave_room_for_what_goes_in_them() {
    for (style, of) in [("medieval", "timber"), ("medieval", "stone"), ("modern", "plaster"), ("modern", "panelled"), ("worn", "brick"), ("scifi", "tile"), ("scifi", "panel")] {
        for kind in ["solid", "door", "window"] {
            let piece = format!("room.wall('{style}', '{kind}', of='{of}')");
            let m = one(&piece);
            let [lo, hi] = reach(&m);
            assert!(lo[0] > -0.10 && lo[0] < 0.01 && hi[0] > 1.99 && hi[0] < 2.20, "{piece}: {lo:?} to {hi:?}");
            assert!(lo[1] > -0.12 && hi[1] < 0.26 && lo[2] > -0.03 && (hi[2] - 3.).abs() < 0.03, "{piece}: {lo:?} to {hi:?}");
            assert!(m.faces() < 60_000, "{piece} is {} triangles", m.faces());
            if kind == "door" {
                // Nobody walks into it: no point in the hole.
                let inside: Vec<_> = m.positions.iter().filter(|p| p[0] > 0.56 && p[0] < 1.44 && p[2] > 0.1 && p[2] < 2.0).collect();
                assert!(inside.is_empty(), "{piece} has points in its door: {inside:?}");
            }
        }
    }
    for (what, kinds) in [("door", ["plank", "bars", "flush", "glazed", "slide"]), ("window", ["leaded", "barred", "casement", "sash", "slit"])] {
        for kind in kinds {
            let m = one(&format!("room.{what}('modern', '{kind}')"));
            let [lo, hi] = reach(&m);
            assert!(lo[0] > 0. && hi[0] < 2. && hi[2] < 3., "{what} {kind}: {lo:?} to {hi:?}");
        }
    }
}

#[test]
fn there_is_less_of_it_far_away_and_a_simple_body_to_run_into() {
    let made = Engine::default().build("t.star", "room.build('Chair', room.chair('worn'), size=256)\nroom.build('Wall', room.wall('medieval', 'door'), size=256)\n", &[]).unwrap_or_else(|e| panic!("{e}")).1;
    for a in &made {
        let f = &a.built.finished;
        let n: Vec<usize> = a.built.lods.iter().map(|l| l.0).collect();
        assert!(!n.is_empty() && n[0] < f.mesh.faces() * 3 / 4 && n.windows(2).all(|w| w[1] < w[0]), "{}: {} then {n:?}", a.name, f.mesh.faces());
        assert!(!f.collision.is_empty() && f.collision.len() <= 8, "{}: {} bodies", a.name, f.collision.len());
    }
    let few = one("room.chair('worn', detail='low')").faces();
    assert!(few * 2 < one("room.chair('worn')").faces(), "detail='low' is {few} triangles");
}

/// Whether a point is in a convex body.
fn within(m: &Mesh, at: [f32; 3]) -> bool {
    (0..m.faces()).all(|f| {
        let v = m.face_verts(f);
        let [a, b, c]: [[f32; 3]; 3] = std::array::from_fn(|k| m.positions[v[k] as usize]);
        let (u, v, w): ([f32; 3], [f32; 3], [f32; 3]) = (std::array::from_fn(|k| b[k] - a[k]), std::array::from_fn(|k| c[k] - a[k]), std::array::from_fn(|k| at[k] - a[k]));
        (u[1] * v[2] - u[2] * v[1]) * w[0] + (u[2] * v[0] - u[0] * v[2]) * w[1] + (u[0] * v[1] - u[1] * v[0]) * w[2] < 0.
    })
}

#[test]
fn a_player_can_walk_through_a_doorway_and_not_through_its_wall() {
    // What the exported collision says, not the picture: the wall and the frame are open, the leaf is a body of its own.
    let hits = |src: &str, at: [f32; 3]| -> Vec<String> {
        let made = Engine::default().build("t.star", src, &[]).unwrap_or_else(|e| panic!("{src}: {e}")).1;
        made.iter().filter(|a| a.built.finished.collision.iter().any(|h| within(h, at))).map(|a| a.name.clone()).collect()
    };
    let (shoulder, head) = ([0.62, 1.0, 1.38], [0.05, 1.0, 1.95]);
    for (style, of, door, window) in [("medieval", "timber", "plank", "leaded"), ("medieval", "stone", "bars", "leaded"), ("modern", "plaster", "flush", "casement"), ("worn", "brick", "glazed", "sash"), ("scifi", "panel", "slide", "casement")] {
        let way = format!("room.build('Wall', room.wall('{style}', 'door', of='{of}', hole='{door}'), size=256)\nroom.build('Door', room.door('{style}', '{door}'), size=256)\n");
        for x in shoulder { for z in head { let got: Vec<String> = hits(&way, [x, 0.12, z]).into_iter().filter(|n| !n.starts_with("SM_Door_")).collect(); assert!(got.is_empty(), "{style} {door}: {got:?} is in the way at {x}, {z}") } }
        assert_eq!(hits(&way, [0.2, 0.12, 1.]), ["SM_Wall"], "{style} {of}");
        let out = format!("room.build('Wall', room.wall('{style}', 'window', of='{of}', hole='{window}'), size=256)\nroom.build('Window', room.window('{style}', '{window}'), size=256)\n");
        let got: Vec<String> = hits(&out, [1.2, 0.12, 1.45]).into_iter().filter(|n| !n.starts_with("SM_Window_")).collect();
        assert!(got.is_empty(), "{style} {window}: {got:?} is in an open window");
    }
}

#[test]
fn a_whole_room_is_one_call() {
    for kind in ["tavern", "bedroom", "cell", "laboratory", "office"] {
        let r = Engine::default().recipe("t.star", &format!("room.whole('{kind}')\n")).unwrap_or_else(|e| panic!("{kind}: {e}"));
        assert!(r.warnings.is_empty(), "{kind}: {:?}", r.warnings.iter().map(|w| &w.message).collect::<Vec<_>>());
        assert_eq!(r.renders.len(), if kind == "cell" { 3 } else { 4 }, "{kind}");
        for want in ["Wall1", "Door", "Window", "Floor1", "Ceiling1"] { assert!(r.assets.iter().any(|a| a.name.ends_with(want)), "{kind} has no {want}") }
        assert!(r.placed.len() > 25 && r.placed.iter().all(|p| r.assets.iter().any(|a| a.name == p.mesh)), "{kind}: {} placed", r.placed.len());
    }
}

#[test]
fn a_wrong_word_is_told_the_right_ones() {
    for (bad, says) in [
        ("room.chair('mediaeval')", "medieval, modern, worn, scifi"), ("room.chair('modern', 'armchiar')", "did you mean \"armchair\""), ("room.cupboard('worn', size=(9, 9, 9))", "width"),
        ("room.kitchen('modern', units=['bse'])", "did you mean \"base\""), ("room.wall('modern', of='bricks')", "timber, stone"), ("room.wall('modern', 'window', length=1)", "length"),
        ("room.whole('pub')", "tavern, bedroom, cell, laboratory, office"), ("room.whole('cell', size=(5, 4))", "even numbers"), ("room.build('A', 3)", "room.chair()"), ("room.lamp('modern', detail='max')", "high, mid, low"), ("room.sofa(n=40)", "at most 12"),
    ] { let e = fault(bad); assert!(e.contains(says) && e.contains("t.star:2"), "{bad}: {e}") }
}
