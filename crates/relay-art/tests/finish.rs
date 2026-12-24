use relay_art::{build_asset, eval, gltf};

const HOME: &str = include_str!("../recipes/home.star");

fn home() -> relay_art::Recipe {
    eval("home.star", HOME).unwrap()
}

#[test]
fn finished_assets_have_colours_normals_and_collision() {
    let r = home();
    for name in ["SM_Knob", "SM_KShelf", "SM_Shell", "SM_Radiator"] {
        let a = r.assets.iter().find(|a| a.name == name).unwrap();
        let f = build_asset(a);
        let m = &f.mesh;
        assert_eq!(m.corners(), m.faces() * 3);
        let n = m.v3s("normal").unwrap();
        assert!(n.iter().all(|n| (n[0] * n[0] + n[1] * n[1] + n[2] * n[2] - 1.).abs() < 1e-3), "{name}: unit normals");
        let c = m.rgba8s("color").unwrap();
        assert_eq!(c.len(), m.corners());
        match a.done.as_ref().unwrap().collide {
            relay_art::recipe::Collide::Hull => {
                assert_eq!(f.collision.len(), 1, "{name}");
                assert!(f.collision[0].report().closed, "{name}: the hull is closed");
            }
            relay_art::recipe::Collide::Boxes => assert_eq!(f.collision.len(), a.hulls.len()),
            // Its own shape in convex pieces, each closed, for an engine that reads only hulls.
            relay_art::recipe::Collide::Mesh => assert!(!f.collision.is_empty() && f.collision.iter().all(|c| c.report().closed), "{name}"),
            relay_art::recipe::Collide::No => assert!(f.collision.is_empty()),
            _ => assert!(!f.collision.is_empty(), "{name}"),
        }
        if a.done.as_ref().unwrap().ao > 0. {
            assert!(c.iter().any(|c| c[1] > 0), "{name}: some dirt");
        }
        assert!(c.iter().any(|c| c[0] == 255) || name == "SM_Shell", "{name}: some wear");
    }
}

#[test]
fn the_knob_is_watertight_with_a_tight_hull() {
    let r = home();
    let f = build_asset(r.assets.iter().find(|a| a.name == "SM_Knob").unwrap());
    let h = f.collision[0].report();
    let k = f.mesh.weld(1e-6).report();
    assert!(h.volume >= k.volume * 0.95, "hull {} asset {}", h.volume, k.volume);
    assert!(f.collision[0].vertices() < 120, "thinned: {}", f.collision[0].vertices());
}

#[test]
fn glb_is_byte_identical_and_reads_back() {
    let r = home();
    let a = r.assets.iter().find(|a| a.name == "SM_DoorLeaf").unwrap();
    let (x, y) = (gltf::write_glb(&build_asset(a)), gltf::write_glb(&build_asset(a)));
    assert_eq!(x, y, "same recipe, same bytes");
    let back = gltf::read_glb(&x).unwrap();
    let f = build_asset(a);
    assert_eq!(back.faces(), f.mesh.faces());
    let (lo, hi) = (back.bounds().unwrap(), f.mesh.bounds().unwrap());
    for k in 0..3 {
        assert!((lo.0[k] - hi.0[k]).abs() < 1e-6 && (lo.1[k] - hi.1[k]).abs() < 1e-6);
    }
    // The drawing the v5 window uses can read it, and the preview too.
    // (The game file holds the UCX_ boxes too; the preview does not.)
    let ucx: usize = f.collision.iter().map(|c| c.faces()).sum();
    for (bytes, extra) in [(x, ucx), (gltf::write_preview(&f, gltf::Overlay::Parts), 0)] {
        let file = relay_solid::read(&bytes, &|_| None).unwrap();
        let mesh = relay_solid::Mesh::new(&Default::default(), Some(file));
        assert_eq!(mesh.faces(), f.mesh.faces() + extra);
    }
}

/// How far the normals of a turned side are from round, in degrees: the worst of them.
fn off_round(solid: &str, r: f32) -> f32 {
    let one = eval("t.star", &format!("a = Asset('SM_T')\na.add({solid}, 'A')\na.done()\n")).unwrap();
    let f = build_asset(&one.assets[0]);
    let (m, n) = (&f.mesh, f.mesh.v3s("normal").unwrap());
    let mut worst = 0f32;
    let mut seen = 0;
    for t in 0..m.faces() {
        let (p, area) = (m.face_verts(t).iter().map(|v| m.positions[*v as usize]).collect::<Vec<_>>(), m.face_normal_raw(t));
        let up = m.face_normal(t)[2].abs();
        if area.iter().map(|x| x * x).sum::<f32>().sqrt() < 1e-9 || up > 0.02 || p.iter().any(|p| (p[0].hypot(p[1]) - r).abs() > r * 0.03) { continue }
        seen += 1;
        for (k, p) in p.iter().enumerate() {
            let (n, d) = (n[t * 3 + k], p[0].hypot(p[1]));
            worst = worst.max(((n[0] * p[0] + n[1] * p[1]) / d).clamp(-1., 1.).acos().to_degrees());
        }
    }
    assert!(seen > 30, "{solid}: {seen} triangles of its side");
    worst
}

#[test]
fn a_cut_leaves_a_round_side_round() {
    // 32 sides turn 11.25 degrees each: a point lit as its one flat side is up to 5.6 off.
    for (what, solid, most) in [
        ("never cut", "solid.cyl(.0115, .012, seg=32)", 0.5),
        ("bevelled", "solid.cyl(.0115, .012, seg=32).bevel(.0012)", 2.6),
        ("joined and bevelled", "solid.cyl(.0115, .012, seg=32).join(solid.cyl(.0145, .007, at=(0, 0, .008), seg=20)).bevel(.0012)", 2.6),
        ("holed", "solid.cyl(.05, .06, seg=32).cut(solid.cyl(.008, .2, rot=(90, 0, 0), seg=24))", 1.5),
    ] {
        let off = off_round(solid, if what == "holed" { 0.05 } else { 0.0115 });
        assert!(off < most, "{what}: {off} degrees");
    }
}

#[test]
fn a_flat_wall_with_one_slope_stays_flat() {
    let one = eval("t.star", "a = Asset('SM_T')\na.add(solid.sheet([(0, 0), (1, 0), (1, .8), (.8, 1), (0, 1)], [], 1).cut(solid.cyl(.1, 4, at=(.5, .5, .5), rot=(0, 90, 0), seg=24)), 'A')\na.done()\n").unwrap();
    let f = build_asset(&one.assets[0]);
    let n = f.mesh.v3s("normal").unwrap();
    let mut rim = 0;
    for t in 0..f.mesh.faces() {
        if f.mesh.face_normal(t)[0] < 0.999 { continue }
        for (k, v) in f.mesh.face_verts(t).iter().enumerate() {
            let p = f.mesh.positions[*v as usize];
            if p[1] > 0.05 && p[1] < 0.75 { rim += 1; assert!(n[t * 3 + k][0] > 0.9999, "{p:?} {:?}", n[t * 3 + k]) }
        }
    }
    assert!(rim > 20, "{rim} points round the hole");
}

#[test]
fn every_corner_has_a_normal() {
    let one = eval("t.star", "a = Asset('SM_T')\na.add(solid.cyl(.0115, .012, seg=32).join(solid.cyl(.0145, .007, at=(0, 0, .008), seg=20)).bevel(.0012), 'A')\na.done()\n").unwrap();
    let f = build_asset(&one.assets[0]);
    let none = f.mesh.v3s("normal").unwrap().iter().filter(|n| n.iter().map(|x| x * x).sum::<f32>() < 0.9).count();
    assert_eq!(none, 0, "corners with no normal");
}
