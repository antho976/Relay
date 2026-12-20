use relay_art::engine::Engine;

const HOME: &str = include_str!("../recipes/home.star");

#[test]
fn a_second_build_is_all_cache() {
    let e = Engine::default();
    let (_, first, _) = e.build("home.star", HOME, &[]).unwrap();
    assert!(first.iter().all(|o| !o.cached));
    let (_, again, _) = e.build("home.star", HOME, &[]).unwrap();
    assert!(again.iter().all(|o| o.cached));
    for (a, b) in first.iter().zip(&again) {
        assert_eq!(a.built.glb, b.built.glb);
    }
}

#[test]
fn one_changed_number_rebuilds_one_part_of_one_asset() {
    let e = Engine::default();
    let (_, first, _) = e.build("home.star", HOME, &[]).unwrap();
    // The knob's box: bev .0012 becomes .0015.
    let edited = HOME.replace("a.box((.004, .034, .012), (0, 0, .026), \"Steel\", bev = .0012)", "a.box((.004, .034, .012), (0, 0, .026), \"Steel\", bev = .0015)");
    assert_ne!(edited, HOME);
    let (_, second, _) = e.build("home.star", &edited, &[]).unwrap();
    let changed: Vec<_> = second.iter().filter(|o| !o.cached).collect();
    assert_eq!(changed.len(), 1);
    assert_eq!(changed[0].name, "SM_Knob");
    assert_eq!((changed[0].parts_built, changed[0].parts_cached), (1, 1));
    let before = first.iter().find(|o| o.name == "SM_Knob").unwrap();
    assert_ne!(before.built.glb, changed[0].built.glb);
}

#[test]
fn moving_a_line_changes_nothing() {
    let e = Engine::default();
    e.build("home.star", HOME, &[]).unwrap();
    let shifted = format!("# a comment that moves every line down\n\n{HOME}");
    let (_, second, _) = e.build("home.star", &shifted, &[]).unwrap();
    assert!(second.iter().all(|o| o.cached));
}

#[test]
fn one_thread_and_many_give_the_same_bytes() {
    let many = Engine::default().build("home.star", HOME, &[]).unwrap().1;
    let pool = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap();
    let one = pool.install(|| Engine::default().build("home.star", HOME, &[]).unwrap().1);
    for (a, b) in many.iter().zip(&one) {
        assert_eq!(a.name, b.name);
        assert!(a.built.glb == b.built.glb, "{} differs between thread counts", a.name);
    }
}

#[test]
fn disk_cache_keeps_finished_files() {
    let dir = std::env::temp_dir().join(format!("relay-art-test-{}", std::process::id()));
    let e = Engine::new(relay_art::cache::Cache::new(1 << 28, Some(dir.clone())));
    let (_, out, _) = e.build("home.star", HOME, &["SM_Knob".into()]).unwrap();
    assert_eq!(out.len(), 1);
    assert_eq!(e.cache.disk_get(&out[0].built.key).as_deref(), Some(out[0].built.glb.as_slice()));
    let _ = std::fs::remove_dir_all(dir);
}
