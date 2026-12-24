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
fn the_disk_folder_is_kept_under_its_cap() {
    let dir = std::env::temp_dir().join(format!("relay-art-disk-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(dir.join("cloth")).unwrap();
    // What an older version left at the top: never read back, so it goes whatever the cap.
    std::fs::write(dir.join(format!("{}.glb", "ab".repeat(32))), vec![0u8; 1000]).unwrap();
    for i in 0..5 {
        std::fs::write(dir.join(format!("cloth/{i}.cloth")), vec![0u8; 1000]).unwrap();
        std::thread::sleep(std::time::Duration::from_millis(20));
    }
    std::fs::write(dir.join("cloth/.half.tmp"), vec![0u8; 5000]).unwrap();
    let (gone, freed) = relay_art::cache::trim_disk(&dir, 2500);
    assert_eq!((gone, freed), (4, 4000), "the old .glb and the three oldest cloths");
    assert!(dir.join("cloth/3.cloth").exists() && dir.join("cloth/4.cloth").exists() && !dir.join("cloth/0.cloth").exists());
    assert!(dir.join("cloth/.half.tmp").exists(), "a file being written is left alone");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_build_leaves_nothing_on_disk_but_what_is_read_back() {
    let dir = std::env::temp_dir().join(format!("relay-art-test-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let e = Engine::new(relay_art::cache::Cache::new(1 << 28, Some(dir.clone())));
    let (_, out, _) = e.build("home.star", HOME, &["SM_Knob".into()]).unwrap();
    assert_eq!(out.len(), 1);
    // What took long is kept to be read again (`shelf.rs`), and on a busy machine anything may take long; a finished file never is.
    let left: Vec<String> = std::fs::read_dir(&dir).into_iter().flatten().flatten().map(|f| f.file_name().to_string_lossy().into_owned()).collect();
    assert!(left.iter().all(|f| ["grown", "whole", "tiles", "cloth"].contains(&f.as_str())), "finished files are kept in memory only: {left:?}");
    let _ = std::fs::remove_dir_all(dir);
}

/// A figure is kept as it was put together, and known by all that was said of it: its clips and what hangs on it too.
#[test]
fn a_figure_that_was_kept_is_not_given_for_another() {
    let e = Engine::default();
    let said = |lamp: f64, long: f64, turn: f64, light: &str| format!("l = Asset('SM_Lamp')\nl.box((.1, .1, {lamp}), at=(0, 0, .08), mat='Iron')\nl.done()\nf = Figure('SK_Man')\nf.human(tris=4000)\nf.done()\nf.chain('hand_l', holds=l, long={long}, name='lamp')\nc = f.clip('Turn', 1)\nc.keys('upperarm_r', [(0, (0, 0, 0)), (1, (0, {turn}, 0))])\nrender('A', of='SK_Man', light='{light}')\n");
    let made = |e: &Engine, text: &str| { let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}")); e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0) };
    let bytes = |m: &relay_art::engine::Made| relay_art::rig::glb::write(&m.figure);
    let first = said(0.16, 0.3, 40., "soft");
    let a = made(&e, &first);
    let again = made(&e, &said(0.16, 0.3, 40., "icon"));
    assert!(again.cached && std::sync::Arc::ptr_eq(&a.figure, &again.figure), "a lamp changed puts it together again");
    for text in [said(0.16, 0.3, 50., "soft"), said(0.16, 0.4, 40., "soft"), said(0.2, 0.3, 40., "soft")] {
        let (kept, anew) = (made(&e, &text), made(&Engine::default(), &text));
        assert!(kept.key == anew.key && bytes(&kept) == bytes(&anew), "{text}");
        assert!(kept.key != a.key && bytes(&kept) != bytes(&a), "{text}");
    }
    assert!(bytes(&made(&e, &first)) == bytes(&a));
}
