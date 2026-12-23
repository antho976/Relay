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
