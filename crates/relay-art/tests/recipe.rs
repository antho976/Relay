use relay_art::recipe::Shape;

const KITCHEN: &str = r#"
def shelf(name, w):
    a = Asset(name)
    a.sheet(rr(w, .235, .012, 5), [], .030, "Walnut", at=(0, .1205, 0), bev=.0035)
    for x in (-1.0, 0, 1.0):
        a.tube([(x, .004, -.12), (x, .004, .004), (x, .215, .004)], .0055, "BlackSteel", bend=.012, at=(0, 0, -.008))
    a.box((w - .12, .016, .010), (0, .16, -.005), "Steel", bev=.001)
    a.done("mesh", ao=.08)

shelf("SM_KShelf", 2.4)
put("SM_KShelf", (1.0, 2.0, 1.5), yaw=90, kind="Static", note="above the hob")
"#;

#[test]
fn a_recipe_records_parts_with_their_lines() {
    let r = relay_art::eval("kitchen.star", KITCHEN).unwrap();
    assert_eq!(r.assets.len(), 1);
    let a = &r.assets[0];
    assert_eq!(a.name, "SM_KShelf");
    assert_eq!(a.parts.len(), 5);
    assert!(matches!(a.parts[0].shape, Shape::Sheet { .. }));
    assert_eq!(a.parts[0].mat, "Walnut");
    assert_eq!((a.parts[0].span.line, a.parts[0].span.col), (4, 5), "{:?}", a.parts[0].span);
    assert_eq!(a.parts[1].span.line, 6);
    assert_eq!(a.parts[4].span.line, 7);
    match &a.parts[1].shape {
        Shape::Tube { pts, radii, .. } => {
            assert_eq!(pts.len(), 2 + 9, "the corner is turned in 9 points");
            assert!(radii.iter().all(|r| (*r - 0.0055).abs() < 1e-12));
        }
        s => panic!("{s:?}"),
    }
    assert_eq!(a.done.as_ref().unwrap().ao, 0.08);
    assert_eq!(r.placed.len(), 1);
    assert_eq!(r.placed[0].rot, [0., 0., 90.]);
    assert_eq!(r.placed[0].props["note"], "above the hob");
}

#[test]
fn an_unknown_option_names_the_nearest() {
    let e = relay_art::eval("x.star", "a = Asset('SM_A')\na.box((1, 1, 1), bevel=.01)\n").unwrap_err();
    assert_eq!(e.at.line, 2, "{e}");
    assert!(e.message.contains("did you mean `bev`"), "{e}");
    assert_eq!(e.fix.as_deref(), Some("use `bev`"));
}

#[test]
fn a_syntax_error_has_its_place() {
    let e = relay_art::eval("x.star", "a = Asset('SM_A')\na.box((1, 1, 1)\n").unwrap_err();
    assert!(e.at.line >= 2, "{e}");
}

#[test]
fn recipes_cannot_reach_out() {
    for src in ["load('x.star', 'y')", "open('/etc/passwd')", "import os"] {
        assert!(relay_art::eval("x.star", src).is_err(), "{src}");
    }
}

#[test]
fn callable_radius_and_rng() {
    let src = "a = Asset('SM_T')\nr = Rng('SM_T')\nv = r.random()\na.tube([(0,0,0),(0,0,1)], lambda t: .01 - .005 * t, 'Steel')\na.done()\nprint(v < 1.0, math.sqrt(4))\n";
    let r = relay_art::eval("t.star", src).unwrap();
    match &r.assets[0].parts[0].shape {
        Shape::Tube { radii, .. } => assert_eq!(radii, &vec![0.01, 0.005]),
        s => panic!("{s:?}"),
    }
    assert_eq!(r.printed, vec!["True 2.0"]);
}

#[test]
fn unfinished_assets_warn() {
    let r = relay_art::eval("t.star", "a = Asset('SM_T')\na.box((1,1,1))\n").unwrap();
    assert_eq!(r.warnings.len(), 1);
    assert!(r.warnings[0].message.contains("never done()"));
}

/// The examples the guide names are read by agents as what is right, so not one may have gone stale.
#[test]
fn every_example_reads_without_a_warning() {
    let mut n = 0;
    for e in std::fs::read_dir(concat!(env!("CARGO_MANIFEST_DIR"), "/recipes")).unwrap() {
        let p = e.unwrap().path();
        if p.extension().is_some_and(|x| x == "star") {
            let r = relay_art::eval(p.file_name().unwrap().to_str().unwrap(), &std::fs::read_to_string(&p).unwrap()).unwrap_or_else(|e| panic!("{}: {e}", p.display()));
            assert!(r.warnings.is_empty() && r.assets.len() + r.figures.len() > 0, "{}: {:?}", p.display(), r.warnings);
            n += 1;
        }
    }
    assert!(n >= 8, "{n}");
}

const HOME: &str = include_str!("../recipes/home.star");

#[test]
fn the_home_port_runs_and_builds() {
    let r = relay_art::eval("home.star", HOME).unwrap_or_else(|e| panic!("{e}"));
    assert!(r.warnings.is_empty(), "{:?}", r.warnings);
    let names: Vec<&str> = r.assets.iter().map(|a| a.name.as_str()).collect();
    assert_eq!(names.len(), 22, "{names:?}");
    for a in &r.assets {
        let built = relay_art::build::assemble(a).unwrap();
        let m = built.mesh.weld(1e-6);
        let rep = m.report();
        assert!(rep.triangles > 0, "{}", a.name);
        assert_eq!(rep.flipped_edges, 0, "{} has faces turned over: {rep:?}", a.name);
        assert!(rep.inside_out_shells == 0, "{}", a.name);
    }
}
