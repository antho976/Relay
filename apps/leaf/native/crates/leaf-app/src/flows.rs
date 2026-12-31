//! The app driven as a finger would, with no window and no GPU: taps and swipes in, routes and
//! state out.

use std::path::PathBuf;
use std::sync::Arc;

use leaf_proto::Series;

use crate::app::{App, Host, Route};
use crate::draw::WIDTH;
use crate::kit;
use crate::ui::{Phase, Touch};

struct TestHost(PathBuf);

/// Links each test's app asked the platform to open, by its data folder (tests run at once).
static OPENED: std::sync::Mutex<Vec<(PathBuf, String)>> = std::sync::Mutex::new(Vec::new());
/// Each test app's asks to hide (true) or show the phone's bars, in order.
static BARS: std::sync::Mutex<Vec<(PathBuf, bool)>> = std::sync::Mutex::new(Vec::new());

impl Host for TestHost {
    fn data_dir(&self) -> PathBuf {
        self.0.clone()
    }
    fn log(&self, _text: &str) {}
    fn open_url(&self, url: &str) -> bool {
        OPENED.lock().unwrap().push((self.0.clone(), url.to_string()));
        true
    }
    fn immersive(&self, on: bool) {
        BARS.lock().unwrap().push((self.0.clone(), on));
    }
}

/// How many times this app asked to hide the phone's bars.
/// What this app last asked of the phone's bars: true, hidden.
fn bars_last(app: &App) -> Option<bool> {
    BARS.lock().unwrap().iter().rev().find(|(d, _)| *d == app.data).map(|(_, on)| *on)
}

/// The links this app asked the platform to open.
fn opened(app: &App) -> Vec<String> {
    OPENED.lock().unwrap().iter().filter(|(d, _)| *d == app.data).map(|(_, u)| u.clone()).collect()
}

fn series(id: i64, title: &str) -> Series {
    Series {
        id,
        title: title.into(),
        author: None,
        source: "S".into(),
        status: "ongoing".into(),
        chapters: 10,
        read_upto: Some(4.0),
        unread: 6,
        latest: Some(10.0),
        gaps: vec![],
        updated_at: 1_700_000_000_000 + id,
        note: None,
        bell: false,
        added_at: 1_700_000_000_000,
        last_read_at: 1_700_000_000_000 + id * 1000,
        shelf: None,
    }
}

/// An app on a 1080 × 2340 screen with three series and no server, its first frame drawn.
fn app(name: &str) -> (App, u64, PathBuf) {
    app_with(name, 3, 2340.0)
}

/// An app on a screen 1080 px wide and `h_px` tall with `n` series and no server.
fn app_with(name: &str, n: i64, h_px: f32) -> (App, u64, PathBuf) {
    let dir = std::env::temp_dir().join(format!("leaf-flows-{name}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let mut app = App::new(Arc::new(TestHost(dir.clone())), 0);
    app.shot = true;
    // The offline prompt has tests of its own: on a server that isn't there it stays out of these.
    app.st.online.off = true;
    app.resize(1080.0, h_px, 0.0, 0.0);
    app.library.data = Some((1..=n).map(|i| series(i, &format!("Series {i}"))).collect());
    // Home's Wrapped card leads the page in a month's first week: opened already here, so Home is
    // laid out alike whatever day the tests run (three of them failed from the 1st to the 7th).
    app.wrapped_seen = crate::wrapped_stats::offered(crate::shelf::day_of(crate::shelf::now_ms())).iter().map(|p| p.key()).collect();
    let mut t = 1_000_000_000;
    app.frame(t);
    t += 16_000_000;
    app.frame(t);
    (app, t, dir)
}

/// A frame later.
fn step(app: &mut App, t: &mut u64) {
    *t += 16_000_000;
    app.frame(*t);
}

/// A tap at (x, y) in layout units (the layout is centred on a screen wider than it).
fn tap(app: &mut App, t: &mut u64, x: f32, y: f32) {
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    app.touch(Touch { id: 1, phase: Phase::Down, x: x0 + x * u, y: y * u, t_ns: *t });
    app.touch(Touch { id: 1, phase: Phase::Up, x: x0 + x * u, y: y * u, t_ns: *t + 50_000_000 });
    step(app, t);
}

#[test]
fn a_tap_on_the_plus_menu_never_reaches_the_row_under_it() {
    let (mut app, mut t, dir) = app("menu");
    app.st.space.tab = crate::space::RECENT;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // The + key, then the menu's second item low down, where it lies over the first row (rows
    // start at 146; the item spans 108 to 156).
    tap(&mut app, &mut t, 390.0 - 6.0 - 88.0 + 22.0, 10.0 + 22.0);
    assert!(app.st.space.add_menu, "the + opened its menu");
    tap(&mut app, &mut t, 390.0 - 12.0 - 100.0, 56.0 + 4.0 + 48.0 + 42.0);
    assert_eq!(app.route(), &Route::Search, "the menu's own item took the tap");
    // And a tap outside it, on a row, only closes it.
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    app.st.space.add_menu = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 60.0, 300.0);
    assert!(!app.st.space.add_menu);
    assert_eq!(app.route(), &Route::Space, "the row under the menu was not opened");
    let _ = std::fs::remove_dir_all(dir);
}

/// The tab bar's middle, in layout units: (x of tab `i`, y).
fn tab_at(app: &App, i: usize) -> (f32, f32) {
    let (y, _) = kit::tabs_area(&app.canvas);
    (WIDTH / 3.0 * (i as f32 + 0.5), y + kit::TABS_H / 2.0)
}

/// Tapping tab `to` from `from` (scrolled `off` units) lands on the tab only. First proves the
/// page has something tappable right under the tab bar there: a tap just above the bar opens it.
fn tab_over_content(app: &mut App, t: &mut u64, from: Route, off: f32, to: usize, want: Route) {
    let (x, y) = tab_at(app, to);
    let (top, _) = kit::tabs_area(&app.canvas);
    let go = |app: &mut App, t: &mut u64| {
        app.reset_to(from.clone());
        step(app, t);
        app.scroll().off = off;
        step(app, t);
        step(app, t);
    };
    go(app, t);
    tap(app, t, x, top - 3.0);
    // A pick opens once its page has come (App::open_held), within a quarter second.
    let opened = until(app, t, 1.0, |a| a.route() != &from);
    assert!(opened, "something under the tab bar at {x},{} opens", top - 3.0);
    go(app, t);
    tap(app, t, x, y);
    assert_eq!(app.route(), &want, "the tab took the tap");
    assert_eq!(app.nav.len(), 1, "and nothing under it opened");
    // Deep in the bar too, by the gesture bar.
    go(app, t);
    tap(app, t, x, top + kit::TABS_H - 4.0);
    assert_eq!(app.route(), &want);
    assert_eq!(app.nav.len(), 1);
}

#[test]
fn each_tab_keeps_its_scroll_and_its_own_tab_tapped_goes_to_the_top() {
    let (mut app, mut t, dir) = app_with("tabs-keep", 12, 2340.0);
    nowhere(&mut app);
    app.recs.data = Some(picks(9, Some(5)));
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    app.scroll().off = 300.0;
    step(&mut app, &mut t);
    let (x, y) = tab_at(&app, 2);
    tap(&mut app, &mut t, x, y);
    assert_eq!(app.route(), &Route::Space);
    assert_eq!(app.scroll().off, 0.0, "My space opens at its top the first time");
    let (x, y) = tab_at(&app, 0);
    tap(&mut app, &mut t, x, y);
    assert_eq!(app.route(), &Route::Home);
    assert!((app.scroll().off - 300.0).abs() < 1.0, "Home is where it was left: {}", app.scroll().off);
    // Home tapped again: its top.
    tap(&mut app, &mut t, x, y);
    assert_eq!(app.route(), &Route::Home);
    assert_eq!(app.scroll().off, 0.0);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn home_pulled_down_at_its_top_asks_again_and_never_moves() {
    let fake = fake::Fake::start();
    let (mut app, mut t, dir) = app_with("pull-refresh", 6, 2340.0);
    app.server = Some(fake.server());
    app.st.online.off = true;
    app.reset_to(Route::Home);
    assert!(until(&mut app, &mut t, 5.0, |a| a.library.live && !a.library.loading));
    let asked = |fake: &fake::Fake| fake.state.lock().unwrap().hits.iter().filter(|h| h.starts_with("GET /v1/library")).count();
    let before = asked(&fake);
    // A short pull, not past the line: nothing asked.
    slide(&mut app, &mut t, (200.0, 300.0), (0.0, 60.0), 6);
    for _ in 0..20 {
        step(&mut app, &mut t);
    }
    assert_eq!(app.scroll().off, 0.0, "the page itself never moves past its top");
    assert_eq!(asked(&fake), before);
    // A long one: the library is asked again.
    slide(&mut app, &mut t, (200.0, 300.0), (0.0, 260.0), 12);
    assert_eq!(app.scroll().off, 0.0);
    assert!(until(&mut app, &mut t, 5.0, |_| asked(&fake) > before), "asked again: {:?}", fake.state.lock().unwrap().hits);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn search_with_nothing_typed_shows_whats_popular_and_a_tap_opens_its_page() {
    let fake = fake::Fake::start();
    let (mut app, mut t, dir) = app_with("search-popular", 3, 2340.0);
    app.server = Some(fake.server());
    app.st.online.off = true;
    let mut r = picks(0, None);
    r.popular = picks(6, None).top.into_iter().map(|mut p| {
        p.reason = "Popular now".into();
        p
    }).collect();
    app.recs.data = Some(r.clone());
    app.reset_to(Route::Search);
    step(&mut app, &mut t);
    // Opened, Search asks for the day's picks; this server has none (404). Once that answer is in,
    // the picks are put back, so it can't land mid-way through the taps.
    assert!(until(&mut app, &mut t, 5.0, |a| !a.recs.loading), "the picks were asked for");
    app.recs = crate::app::Loaded { data: Some(r), live: true, error: None, loading: false };
    step(&mut app, &mut t);
    // Down the first column until a pick takes the tap.
    let mut opened = false;
    for y in (120..900).step_by(24) {
        tap(&mut app, &mut t, crate::theme::PAD + 30.0, y as f32);
        // A pick's page opens once its answer is in or its hold ran out (App::open_held).
        while app.opening.is_some() {
            step(&mut app, &mut t);
        }
        if matches!(app.route(), Route::Series(_)) {
            opened = true;
            break;
        }
    }
    assert!(opened, "a pick under Popular now opens its page");
    assert!(matches!(app.route(), Route::Series(id) if *id < 0), "as a preview, nothing added: {:?}", app.route());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_tab_tap_never_reaches_the_page_under_the_tab_bar() {
    // Top picks lie under the bar on a tall screen (picks already yours open their series).
    let (mut app, mut t, dir) = app_with("tabs-rows", 12, 2340.0);
    nowhere(&mut app);
    app.recs.data = Some(picks(9, Some(5)));
    tab_over_content(&mut app, &mut t, Route::Home, 0.0, 2, Route::Space);
    tab_over_content(&mut app, &mut t, Route::Home, 120.0, 1, Route::Search);
    // My space's Recent list and Following's series rows.
    app.st.space.tab = crate::space::RECENT;
    tab_over_content(&mut app, &mut t, Route::Space, 0.0, 0, Route::Home);
    app.st.space.tab = crate::space::FOLLOWING;
    tab_over_content(&mut app, &mut t, Route::Space, 0.0, 1, Route::Search);
    // Updates' rows: each opens the reader once its series is at hand.
    app.updates.data = Some(updates(12));
    for i in 1..=12 {
        app.series.insert(i, loaded(detail(i, 10)));
    }
    app.st.space.tab = crate::space::UPDATES;
    tab_over_content(&mut app, &mut t, Route::Space, 0.0, 0, Route::Home);
    let _ = std::fs::remove_dir_all(dir);
    // Continue reading's rail of covers lies under it on a short one.
    let (mut app, mut t, dir) = app_with("tabs-rail", 12, 1500.0);
    tab_over_content(&mut app, &mut t, Route::Home, 0.0, 2, Route::Space);
    tab_over_content(&mut app, &mut t, Route::Home, 0.0, 1, Route::Search);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_tap_on_a_fixed_top_never_reaches_what_scrolled_under_it() {
    let (mut app, mut t, dir) = app_with("top", 12, 2340.0);
    // Scrolled so the rail's covers pass under Home's fixed top, then the gear over one.
    app.scroll().off = 476.0;
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 200.0, 40.0);
    assert_eq!(app.route(), &Route::Home, "the band over the rail takes a tap for nothing");
    tap(&mut app, &mut t, WIDTH - 6.0 - 22.0, 28.0);
    assert_eq!(app.route(), &Route::Connect, "the gear, not the cover under it");
    assert_eq!(app.nav.len(), 2);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn settings_is_an_index_whose_rows_open_their_pages_and_back_returns_to_it() {
    let (mut app, mut t, dir) = app("settings");
    nowhere(&mut app);
    app.push(Route::Connect);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // The server's card first, then the groups: This phone (4 rows), Your server (3).
    let top = app.canvas.inset_top + 56.0 + 8.0;
    tap(&mut app, &mut t, 200.0, top + 36.0);
    assert_eq!(app.route(), &Route::Setting(crate::settings::Part::Server), "the server's card");
    app.back();
    step(&mut app, &mut t);
    assert_eq!(app.route(), &Route::Connect, "Back returns to the index");
    let group2 = top + 72.0 + 26.0 + 26.0 + 4.0 * 56.0 + 6.0 + 26.0 + 26.0;
    tap(&mut app, &mut t, 200.0, group2 + 58.0 + 28.0);
    assert_eq!(app.route(), &Route::Setting(crate::settings::Part::Anilist), "the second row of Your server");
    // The page's own Back key.
    let inset = app.canvas.inset_top;
    tap(&mut app, &mut t, 28.0, inset + 28.0);
    assert_eq!(app.route(), &Route::Connect);
    assert_eq!(app.nav.len(), 2);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_tap_on_a_source_shows_its_keys_and_turn_off_and_move_change_the_list_sent() {
    let (mut app, mut t, dir) = app("sources");
    nowhere(&mut app);
    let row = |name: &str, on: bool| leaf_proto::SourceRow { name: name.into(), on, installed: true };
    app.push(Route::Connect);
    app.push(Route::Setting(crate::settings::Part::Sources));
    step(&mut app, &mut t);
    app.sources.data = Some(vec![row("Asura Scans", true), row("MangaDex", true), row("Dead Site", true)]);
    step(&mut app, &mut t);
    let top = app.canvas.inset_top + 56.0 + 8.0;
    tap(&mut app, &mut t, 200.0, top + 29.0);
    assert_eq!(app.st.connect.source_open.as_deref(), Some("Asura Scans"), "its keys show");
    // The keys under it, right to left: Turn off, Move down (the first has no Move up).
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 20.0, top + 58.0 + 4.0 + 16.0);
    let on: Vec<(String, bool)> = app.sources.data.as_ref().unwrap().iter().map(|r| (r.name.clone(), r.on)).collect();
    assert_eq!(on[0], ("Asura Scans".to_string(), false), "turned off at once, before the server answers");
    assert_eq!(app.route(), &Route::Setting(crate::settings::Part::Sources), "a key is not a tap on the row under it");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_spotlight_cannot_be_dragged_and_a_vertical_drag_on_it_scrolls_the_page() {
    let (mut app, mut t, dir) = app_with("swipe", 12, 2340.0);
    // Picks under it, so the page is long enough to scroll.
    nowhere(&mut app);
    app.recs.data = Some(picks(9, Some(5)));
    step(&mut app, &mut t);
    assert_eq!(app.route(), &Route::Home);
    let (pos, target) = (app.st.home.pos, app.st.home.target);
    let u = app.canvas.u;
    let drag = |app: &mut App, t: &mut u64, from: (f32, f32), by: (f32, f32)| {
        app.touch(Touch { id: 1, phase: Phase::Down, x: from.0 * u, y: from.1 * u, t_ns: *t });
        for i in 1..=6 {
            let f = i as f32 / 6.0;
            app.touch(Touch { id: 1, phase: Phase::Move, x: (from.0 + by.0 * f) * u, y: (from.1 + by.1 * f) * u, t_ns: *t + i * 10_000_000 });
            step(app, t);
        }
        app.touch(Touch { id: 1, phase: Phase::Up, x: (from.0 + by.0) * u, y: (from.1 + by.1) * u, t_ns: *t + 70_000_000 });
        step(app, t);
    };
    drag(&mut app, &mut t, (300.0, 200.0), (-180.0, 0.0));
    for _ in 0..90 {
        step(&mut app, &mut t);
    }
    assert_eq!((app.st.home.pos, app.st.home.target), (pos, target), "a sideways swipe does not turn it");
    assert_eq!(app.route(), &Route::Home, "nor is it a tap");
    drag(&mut app, &mut t, (200.0, 320.0), (0.0, -200.0));
    assert!(app.scroll().off > 100.0, "a drag up from the spotlight scrolls the page: {}", app.scroll().off);
    assert_eq!((app.st.home.pos, app.st.home.target), (pos, target));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_spotlight_turns_slowly_by_itself_and_a_dot_chooses_one() {
    let (mut app, mut t, dir) = app("turn");
    app.shot = false;
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert_eq!(app.st.home.target, 0.0);
    t += 17_000_000_000;
    app.frame(t);
    assert_eq!(app.st.home.target, 0.0, "not before eighteen seconds");
    t += 1_100_000_000;
    app.frame(t);
    assert_eq!(app.st.home.target, 1.0, "then the next one");
    step(&mut app, &mut t);
    assert!(app.st.home.pos > 0.0 && app.st.home.pos < 0.2, "sliding gently: {}", app.st.home.pos);
    for _ in 0..90 {
        step(&mut app, &mut t);
    }
    assert_eq!(app.st.home.pos, 1.0, "and settles on it");
    // Three dots, centred under the card: the last one, tapped, is shown.
    let dots_y = app.canvas.inset_top + 56.0 + 4.0 + 412.0 + 14.0;
    tap(&mut app, &mut t, WIDTH / 2.0 + 18.0, dots_y + 2.0);
    assert_eq!(app.st.home.target, 2.0, "the dot tapped");
    assert_eq!(app.route(), &Route::Home, "a dot is not the picture");
    for _ in 0..90 {
        step(&mut app, &mut t);
    }
    assert_eq!(app.st.home.pos, 2.0);
    let _ = std::fs::remove_dir_all(dir);
}

/// A server nothing answers at: the app asks, nothing comes, nothing is written anywhere.
fn nowhere(app: &mut App) {
    app.server = Some(crate::net::Server { base: "http://127.0.0.1:9".into(), token: None, alt: None });
}

/// `n` made-up picks, each `in_space` when given, with two genres.
fn picks(n: i64, in_space: Option<i64>) -> leaf_proto::Recs {
    let rec = |i: i64| leaf_proto::Rec {
        anilist_id: 100 + i,
        title: format!("Pick {i}"),
        reason: "More like Series 1".into(),
        genres: vec!["Action".into(), "Murim".into()],
        chapters: Some(80),
        status: "ongoing".into(),
        hits: vec![leaf_proto::Hit { manga_id: 500 + i, source: "S".into() }],
        cover: String::new(),
        in_space,
        description: None,
    };
    leaf_proto::Recs { top: (1..=n).map(rec).collect(), made_at: 1, ..Default::default() }
}

/// A series' chapters, 1 to `n`, the first four read, as the series page has them.
fn detail(id: i64, n: usize) -> leaf_proto::SeriesDetail {
    let chapters = (1..=n)
        .map(|k| leaf_proto::Chapter { id: id * 1000 + k as i64, number: k as f64, name: format!("Chapter {k}"), group: None, pages: 30, read: k <= 4, last_page: 0, downloaded: true, uploaded_at: 0, from: None })
        .collect();
    leaf_proto::SeriesDetail { series: series(id, &format!("Series {id}")), description: None, chapters }
}

fn loaded<T>(data: T) -> crate::app::Loaded<T> {
    crate::app::Loaded { data: Some(data), live: true, error: None, loading: false }
}

/// One update per series 1..=n, each its chapter 10, newest first, belled: all from today, around
/// local noon (whatever the hour the test runs at, they stay one day).
fn updates(n: i64) -> Vec<leaf_proto::Update> {
    let today = crate::shelf::day_of(crate::shelf::now_ms());
    let noon = (today * 86_400 - crate::shelf::zone_offset() + 12 * 3600) * 1000;
    (1..=n).map(|i| leaf_proto::Update { series: i, title: format!("Series {i}"), chapter: i * 1000 + 10, number: 10.0, name: String::new(), at: noon - i * 600_000, read: false, bell: true }).collect()
}

/// A finger held at (x, y) past a long press, then lifted.
fn hold(app: &mut App, t: &mut u64, x: f32, y: f32) {
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    app.touch(Touch { id: 1, phase: Phase::Down, x: x0 + x * u, y: y * u, t_ns: *t });
    step(app, t);
    *t += crate::series::LONG_PRESS_NS + 80_000_000;
    step(app, t);
    step(app, t);
    app.touch(Touch { id: 1, phase: Phase::Up, x: x0 + x * u, y: y * u, t_ns: *t + 600_000_000 });
    step(app, t);
}

#[test]
fn updates_come_first_and_a_row_opens_its_chapter() {
    let (mut app, mut t, dir) = app("updates");
    app.updates.data = Some(updates(3));
    app.series.insert(2, loaded(detail(2, 10)));
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert_eq!(app.st.space.tab, crate::space::UPDATES, "Updates is My space's first tab");
    // Under the tabs, the field, the count and Belled only / All: the day's heading at 214, then
    // rows of 76 from 248. The second is series 2.
    tap(&mut app, &mut t, 200.0, 248.0 + 76.0 + 38.0);
    assert_eq!(app.route(), &Route::Reader, "the update opened the reader");
    let r = app.reader.as_ref().unwrap();
    assert_eq!((r.series, r.chapters.len()), (2, 10));
    assert!(matches!(r.pos.item, crate::strip::Item::Head(9)), "at chapter 10: {:?}", r.pos.item);
    // A series not at hand yet: asked for, opened once it comes.
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 200.0, 248.0 + 38.0);
    assert_eq!(app.route(), &Route::Space);
    assert_eq!(app.open_after, Some((1, 1010)));
    app.series.insert(1, loaded(detail(1, 10)));
    step(&mut app, &mut t);
    assert_eq!(app.route(), &Route::Reader);
    // Belled only hides series whose bell is off.
    app.reset_to(Route::Space);
    let mut list = updates(3);
    list[0].bell = false;
    app.updates.data = Some(list);
    app.updates_all = false;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 200.0, 248.0 + 38.0);
    assert_eq!(app.reader.as_ref().map(|r| r.series), Some(2), "series 1 is hidden: its bell is off");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_filter_takes_its_tap_and_narrows_the_list() {
    let (mut app, mut t, dir) = app_with("filter", 12, 2340.0);
    app.library.data.as_mut().unwrap()[10].title = "Pokémon Adventures".into();
    app.st.space.tab = crate::space::FOLLOWING;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    // Scrolled so rows pass under the field, then the field tapped: it takes the keyboard, no row
    // opens.
    app.scroll().off = 300.0;
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 150.0, 104.0 + 8.0 + 20.0);
    assert_eq!(app.route(), &Route::Space, "the field is not the row under it");
    assert!(app.focus.is("space-filter"));
    app.set_text("POKEMON adv");
    step(&mut app, &mut t);
    assert_eq!(app.st.space.query, "POKEMON adv");
    app.finish_typing();
    *app.scroll() = Default::default();
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // One row is left: the first under the chips (rows start at 158 + 54 + 46 = 258).
    tap(&mut app, &mut t, 200.0, 258.0 + 40.0);
    assert_eq!(app.route(), &Route::Series(11));
    app.pop();
    step(&mut app, &mut t);
    // The clear key empties it.
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 20.0, 104.0 + 8.0 + 20.0);
    assert_eq!(app.st.space.query, "");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_long_press_on_a_row_puts_it_on_a_shelf_and_the_chips_filter_by_it() {
    let (mut app, mut t, dir) = app("shelves");
    app.st.space.tab = crate::space::FOLLOWING;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    // Following sorts by last read: series 3 first, its row at 258.
    hold(&mut app, &mut t, 200.0, 258.0 + 50.0);
    assert_eq!(app.st.space.shelf_for, Some(3), "the long press opened the shelf sheet");
    assert_eq!(app.route(), &Route::Space, "and did not open the series");
    // The sheet: title and line (76), then Reading, Plan to read, On hold, Dropped, Done; 52 each.
    let h = app.canvas.h;
    let top = h - (76.0 + 52.0 * 5.0 + 12.0);
    tap(&mut app, &mut t, 120.0, top + 76.0 + 52.0 * 3.0 + 26.0);
    assert_eq!(app.st.space.shelf_for, None);
    assert_eq!(app.library.data.as_ref().unwrap().iter().find(|s| s.id == 3).unwrap().shelf.as_deref(), Some("dropped"));
    assert_eq!(app.route(), &Route::Space, "the row under the sheet was not opened");
    // Dropped is the fifth chip: only series 3 is left.
    app.st.space.shelf = Some(crate::logic::Shelf::Dropped);
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 200.0, 258.0 + 50.0);
    assert_eq!(app.route(), &Route::Series(3));
    let _ = std::fs::remove_dir_all(dir);
}

/// Where the series page's first chapter row starts for a series from [`detail`] (no cover, no
/// description; the status tag), and where the bottom bar's keys are.
fn first_row(app: &App) -> f32 {
    // Back row 56, the poster 6 + 212, 22 under it, the title, 12, the tag 28 + 20, the tabs 43,
    // 14, "N chapters" and 12.
    let title = crate::draw::Text::new(24.0, crate::theme::INK).brand().line(1.18).lh();
    let head = crate::draw::Text::new(crate::theme::ty::UI, crate::theme::INK).semi().lh();
    app.canvas.inset_top + 56.0 + 6.0 + 212.0 + 22.0 + title + 12.0 + 48.0 + 43.0 + 14.0 + head + 12.0
}

#[test]
fn a_long_press_on_a_chapter_selects_it_and_the_bar_marks_the_selection() {
    let (mut app, mut t, dir) = app("chapter");
    app.series.insert(1, loaded(detail(1, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let y0 = first_row(&app);
    let row = crate::series::ROW_H;
    // Newest first: chapter 10, 9, 8... Hold the third (chapter 8).
    hold(&mut app, &mut t, 200.0, y0 + row * 2.0 + row / 2.0);
    assert_eq!(app.route(), &Route::Series(1), "the long press did not open the reader");
    let sel = app.st.series.select.clone().expect("selecting");
    assert_eq!(sel.into_iter().collect::<Vec<_>>(), vec![1008]);
    // A tap now adds a chapter instead of opening it.
    tap(&mut app, &mut t, 200.0, y0 + row * 3.0 + row / 2.0);
    assert_eq!(app.route(), &Route::Series(1));
    assert_eq!(app.st.series.select.as_ref().unwrap().len(), 2, "chapter 7 too");
    // Mark read, the bar's third key: rows lie under the bar, and none of them takes the tap.
    let h = app.canvas.h;
    let ky = h - (50.0 + 24.0) + 8.0 + 25.0;
    let gw = (WIDTH - 2.0 * crate::theme::PAD - 16.0) / 3.0;
    tap(&mut app, &mut t, crate::theme::PAD + 2.0 * (gw + 8.0) + gw / 2.0, ky);
    let d = app.series[&1].data.as_ref().unwrap();
    assert!(d.chapters.iter().filter(|c| c.id == 1007 || c.id == 1008).all(|c| c.read), "both marked read at once");
    assert!(!d.chapters.iter().find(|c| c.id == 1006).unwrap().read, "and nothing else");
    assert_eq!(app.st.series.select, None, "the selection is done");
    assert_eq!(app.route(), &Route::Series(1));
    // Back stops selecting before it leaves the page. (Chapters 1 to 6 are now unread below a
    // read one: their row sits above the list.)
    let y0 = y0 + crate::series::WATCH_H;
    hold(&mut app, &mut t, 200.0, y0 + row / 2.0);
    assert!(app.st.series.select.is_some());
    assert!(app.back());
    assert_eq!((app.st.series.select.clone(), app.route().clone()), (None, Route::Series(1)));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_long_list_with_your_place_off_screen_jumps_to_it_from_the_count() {
    let (mut app, mut t, dir) = app("jump");
    app.series.insert(1, loaded(detail(1, 200)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // Newest first, chapter 5 (after the four read) is 195 rows down: "Ch. 5 ↓" by "200 chapters".
    let ht = crate::draw::Text::new(crate::theme::ty::UI, crate::theme::INK).semi();
    let x = crate::theme::PAD + app.canvas.measure("200 chapters", ht) + 12.0 + 20.0;
    let y = first_row(&app) - 12.0 - ht.lh() / 2.0;
    assert_eq!(app.scroll().off, 0.0);
    tap(&mut app, &mut t, x, y);
    assert_eq!(app.route(), &Route::Series(1), "the jump stays on the page");
    let row = crate::series::ROW_H;
    let place = first_row(&app) + 195.0 * row;
    let off = app.scroll().off;
    assert!(place > off && place + row < off + app.canvas.h, "chapter 5's row is on screen: row at {place}, scrolled {off}");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn mark_read_on_a_selection_says_so_with_undo_and_undo_puts_it_back() {
    let (mut app, mut t, dir) = app("mark-undo");
    app.series.insert(1, loaded(detail(1, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let y0 = first_row(&app);
    let row = crate::series::ROW_H;
    // Chapters 8 and 7 selected, then the bar's Mark read.
    hold(&mut app, &mut t, 200.0, y0 + row * 2.0 + row / 2.0);
    tap(&mut app, &mut t, 200.0, y0 + row * 3.0 + row / 2.0);
    let h = app.canvas.h;
    let gw = (WIDTH - 2.0 * crate::theme::PAD - 16.0) / 3.0;
    tap(&mut app, &mut t, crate::theme::PAD + 2.0 * (gw + 8.0) + gw / 2.0, h - (50.0 + 24.0) + 8.0 + 25.0);
    let read = |app: &App, id: i64| app.series[&1].data.as_ref().unwrap().chapters.iter().find(|c| c.id == id).unwrap().read;
    assert!(read(&app, 1007) && read(&app, 1008));
    let words = app.toast_words().expect("a toast").to_string();
    assert_eq!(words, "2 chapters marked read");
    // Undo, at the toast's end: the rows under it never take the tap.
    let bottom = app.canvas.h - app.canvas.inset_bottom;
    let (_, _, _, key) = crate::kit::toast_layout(&mut app.canvas, &words, Some("Undo"), bottom);
    let [kx, ky, kw, kh] = key.unwrap();
    tap(&mut app, &mut t, kx + kw / 2.0, ky + kh / 2.0);
    assert!(!read(&app, 1007) && !read(&app, 1008), "both unread again");
    assert!(read(&app, 1004), "and the four read before stay read");
    assert_eq!(app.route(), &Route::Series(1));
    assert_eq!(app.toast_words(), None);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_continue_key_at_the_bottom_takes_its_tap_not_the_row_under_it() {
    let (mut app, mut t, dir) = app("continue-key");
    app.series.insert(1, loaded(detail(1, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let h = app.canvas.h;
    tap(&mut app, &mut t, 60.0, h - (50.0 + 24.0) + 8.0 + 25.0);
    assert_eq!(app.route(), &Route::Reader);
    let r = app.reader.as_ref().unwrap();
    assert!(matches!(r.pos.item, crate::strip::Item::Head(4)), "chapter 5, after the four read: {:?}", r.pos);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn paid_episodes_ahead_open_their_link_from_a_row_at_the_newest_end() {
    let (mut app, mut t, dir) = app("paid");
    app.series.insert(1, loaded(detail(1, 10)));
    app.paid.insert(1, leaf_proto::PaidAhead { from: 11.0, to: 23.0, url: "https://www.webtoons.com/x".into() });
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let y0 = first_row(&app);
    // The paid row is first; Open at its right.
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 30.0, y0 + 35.0);
    assert_eq!(opened(&app), vec!["https://www.webtoons.com/x".to_string()]);
    assert_eq!(app.route(), &Route::Series(1), "no chapter opened");
    // The chapters come after it: chapter 10 is the second row.
    tap(&mut app, &mut t, 200.0, y0 + 70.0 + crate::series::ROW_H / 2.0);
    assert_eq!(app.route(), &Route::Reader);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_picks_sheet_takes_every_tap() {
    let (mut app, mut t, dir) = app("picks");
    nowhere(&mut app);
    app.recs.data = Some(picks(6, None));
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // The first pick, under the spotlight and its heading.
    let grid_top = app.canvas.inset_top + 56.0 + 4.0 + 412.0 + 14.0 + 32.0 + 22.5 + 14.0;
    hold(&mut app, &mut t, 60.0, grid_top + 60.0);
    assert_eq!(app.st.recs.sheet.as_ref().map(|s| s.rec.anilist_id), Some(101), "held: the sheet, not a page");
    assert_eq!(app.route(), &Route::Home);
    // A tap above the sheet, on the spotlight, only closes it.
    tap(&mut app, &mut t, 200.0, 200.0);
    assert!(app.st.recs.sheet.is_none());
    assert_eq!((app.route(), app.nav.len()), (&Route::Home, 1), "the spotlight under it did not open");
    step(&mut app, &mut t);
    // Again, then Not interested, the row above the last (Fewer like Action): gone from the picks.
    hold(&mut app, &mut t, 60.0, grid_top + 60.0);
    assert!(app.st.recs.sheet.is_some());
    let h = app.canvas.h;
    tap(&mut app, &mut t, 120.0, h - 8.0 - 52.0 - 26.0);
    assert!(app.st.recs.sheet.is_none());
    let top: Vec<i64> = app.recs.data.as_ref().unwrap().top.iter().map(|r| r.anilist_id).collect();
    assert!(!top.contains(&101), "hidden: {top:?}");
    assert_eq!((app.route(), app.nav.len()), (&Route::Home, 1));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn an_update_sheet_holds_the_page_and_later_puts_that_build_off() {
    let (mut app, mut t, dir) = app("update");
    let build = crate::update::BUILD + 1;
    crate::update::offered(&mut app, leaf_proto::AppLatest { build, version: String::new(), size: 18_000_000, sha256: String::new(), made_at: 0 });
    assert!(app.st.update.open);
    step(&mut app, &mut t);
    // The gear under the sheet's veil takes nothing.
    tap(&mut app, &mut t, WIDTH - 6.0 - 22.0, 28.0);
    assert_eq!(app.route(), &Route::Home, "the gear under the sheet did not open Settings");
    assert!(!app.st.update.open, "a tap outside it closes it");
    crate::update::offered(&mut app, leaf_proto::AppLatest { build, version: String::new(), size: 18_000_000, sha256: String::new(), made_at: 0 });
    step(&mut app, &mut t);
    // Later, the left key at the sheet's foot.
    let h = app.canvas.h;
    tap(&mut app, &mut t, 60.0, h - 18.0 - 24.0);
    assert!(!app.st.update.open);
    assert_eq!(app.update_later.map(|l| l.0), Some(build), "that build is put off");
    crate::update::offered(&mut app, leaf_proto::AppLatest { build, version: String::new(), size: 1, sha256: String::new(), made_at: 0 });
    assert!(!app.st.update.open, "and not offered again today");
    crate::update::offered(&mut app, leaf_proto::AppLatest { build: build + 1, version: String::new(), size: 1, sha256: String::new(), made_at: 0 });
    assert!(app.st.update.open, "a newer one is");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_chapter_saved_blank_on_the_phone_is_dropped_and_read_from_the_server() {
    let (mut app, mut t, dir) = app("saved-blank");
    let d = detail(1, 3);
    let c = d.chapters[1].clone();
    // MangaFire's chapter 58 as the phone saved it (2026-11-26): every page zeros. Written once
    // the saver has read its folder (it clears half-done ones).
    for _ in 0..200 {
        if app.saver.scanned() {
            break;
        }
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    let folder = crate::offline::chapter_dir(&app.data, c.id);
    std::fs::create_dir_all(&folder).unwrap();
    for n in 0..5 {
        std::fs::write(folder.join(n.to_string()), vec![0u8; 5000]).unwrap();
    }
    let m = crate::offline::Manifest { series: 1, title: "Series 1".into(), chapter: c.clone(), pages: 5, skipped: vec![], bytes: 25_000, saved_at: 0, auto: false };
    std::fs::write(folder.join("manifest.json"), serde_json::to_vec(&m).unwrap()).unwrap();
    app.saver.shot_saved(vec![m]);
    app.open_chapter(&d, 1, 0);
    let mut dropped = false;
    for _ in 0..40 {
        step(&mut app, &mut t);
        std::thread::sleep(std::time::Duration::from_millis(5));
        if app.saver.manifest(c.id).is_none() {
            dropped = true;
            break;
        }
    }
    assert!(dropped, "the broken copy is dropped");
    assert!(!folder.exists(), "its folder goes at once");
    assert_eq!(app.toast_words(), Some("The copy saved on this phone was broken: reading it from your server"));
    assert!(app.images.failed(c.id, 0).is_none_or(|w| !w.contains("decode")), "no page says it didn't decode");
    let _ = std::fs::remove_dir_all(dir);
}

/// A chapter saved on this phone with these page bytes, the saver told of it.
fn saved_with(app: &mut App, c: &leaf_proto::Chapter, page: impl Fn(u32) -> Vec<u8>) -> std::path::PathBuf {
    for _ in 0..200 {
        if app.saver.scanned() {
            break;
        }
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    let folder = crate::offline::chapter_dir(&app.data, c.id);
    std::fs::create_dir_all(&folder).unwrap();
    for n in 0..5 {
        std::fs::write(folder.join(n.to_string()), page(n)).unwrap();
    }
    let m = crate::offline::Manifest { series: 1, title: "Series 1".into(), chapter: c.clone(), pages: 5, skipped: vec![], bytes: 25_000, saved_at: 0, auto: false };
    std::fs::write(folder.join("manifest.json"), serde_json::to_vec(&m).unwrap()).unwrap();
    app.saver.shot_saved(vec![m]);
    folder
}

#[test]
fn a_broken_download_is_kept_while_offline_and_dropped_once_back() {
    let (mut app, mut t, dir) = app("saved-blank-offline");
    let d = detail(1, 3);
    let c = d.chapters[1].clone();
    let folder = saved_with(&mut app, &c, |_| vec![0u8; 5000]);
    app.st.online.off = true;
    app.st.online.reach = Some(false);
    app.open_chapter(&d, 1, 0);
    for _ in 0..40 {
        step(&mut app, &mut t);
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    assert!(app.saver.manifest(c.id).is_some(), "offline, the copy stays: its other pages still open");
    assert!(folder.exists());
    assert_eq!(app.toast_words(), Some("A page of this download is broken: it's read from your server once you're online"));
    app.st.online.reach = Some(true);
    step(&mut app, &mut t);
    assert!(app.saver.manifest(c.id).is_none(), "back online, it goes");
    assert!(!folder.exists());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_saved_page_that_wont_decode_keeps_the_rest_of_the_download() {
    let (mut app, mut t, dir) = app("saved-undecodable");
    let d = detail(1, 3);
    let c = d.chapters[1].clone();
    // Page 0 is not a picture (cut short, or a format the phone can't read); the rest are.
    let folder = saved_with(&mut app, &c, |n| if n == 0 { b"not a picture at all".to_vec() } else { png() });
    app.st.online.off = true;
    app.open_chapter(&d, 1, 0);
    for _ in 0..60 {
        step(&mut app, &mut t);
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    assert!(app.saver.manifest(c.id).is_some(), "one page is no reason to drop the copy");
    assert!(folder.join("1").exists());
    assert!(app.images.failed(c.id, 0).is_some(), "the page itself says it didn't open");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_page_that_did_not_load_offers_another_source_beside_retry() {
    let (mut app, mut t, dir) = app("blank-page");
    let d = detail(1, 3);
    let id = d.chapters[1].id;
    app.open_chapter(&d, 1, 0);
    // With no server here the pages fail as out of reach first (no other source helps that),
    // then as the source's.
    for _ in 0..20 {
        step(&mut app, &mut t);
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    assert!(app.images.failed(id, 0).is_some_and(|w| w.starts_with("Can't reach")), "out of reach first");
    for n in 0..30 {
        app.images.fake_failed(id, n, "Your server says: The source sent this page blank");
    }
    step(&mut app, &mut t);
    // Down the right of the middle, where "Other source" sits beside Retry, until it takes a tap.
    let mut found = false;
    let mut y = 60.0;
    while y < 700.0 && !found {
        tap(&mut app, &mut t, WIDTH / 2.0 + 65.0, y);
        found = app.toast_words() == Some("Looking for this chapter on another source");
        if app.reader.as_ref().is_some_and(|r| r.overlay) {
            let mid = app.canvas.h * 0.5;
            tap(&mut app, &mut t, 200.0, mid);
        }
        y += 8.0;
    }
    assert!(found, "the failed page's Other source asks the server for another copy");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_tap_in_the_reader_only_shows_the_overlay_and_auto_scrolls_until_tapped() {
    let (mut app, mut t, dir) = app("reader");
    let d = detail(1, 3);
    for c in &d.chapters {
        for n in 0..30 {
            app.images.fake_size(c.id, n, 800, 1600);
        }
    }
    app.open_chapter(&d, 1, 0);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let h = app.canvas.h;
    let at = |app: &App| app.reader.as_ref().map(|r| r.pos).unwrap();
    // The top and bottom thirds turn no page (the owner, 2026-11-23): a tap there shows the
    // overlay, and the next one puts it away.
    for y in [h * 0.1, h * 0.85] {
        let before = at(&app);
        tap(&mut app, &mut t, 200.0, y);
        for _ in 0..30 {
            step(&mut app, &mut t);
        }
        assert_eq!(at(&app), before, "the page stays put");
        assert!(app.reader.as_ref().unwrap().overlay, "the overlay shows");
        tap(&mut app, &mut t, 200.0, h * 0.5);
        assert!(!app.reader.as_ref().unwrap().overlay, "and goes away");
    }
    // The middle shows the overlay; its play key starts auto-scroll and puts the overlay away.
    tap(&mut app, &mut t, 200.0, h * 0.5);
    assert!(app.reader.as_ref().unwrap().overlay);
    let bar_top = h - 156.0;
    tap(&mut app, &mut t, WIDTH / 2.0, bar_top + 10.0 + 22.0);
    let r = app.reader.as_ref().unwrap();
    assert!(r.auto && !r.overlay, "playing");
    let from = at(&app);
    for _ in 0..30 {
        step(&mut app, &mut t);
    }
    assert_ne!(at(&app), from, "it moves by itself");
    // Any tap stops it and shows the overlay.
    tap(&mut app, &mut t, 200.0, h * 0.85);
    let r = app.reader.as_ref().unwrap();
    assert!(!r.auto && r.overlay);
    // − and + set the series' speed, kept.
    let speed = app.speed_of(1);
    tap(&mut app, &mut t, WIDTH / 2.0 + 26.0 + 22.0, bar_top + 10.0 + 22.0);
    assert_eq!(app.speed_of(1), speed + 1);
    let _ = std::fs::remove_dir_all(dir);
}

// The comics reader

/// A Leaf server on loopback for the reader's flows: chapter lengths, pages (a small picture),
/// progress kept; anything else is a 404. Chapters in `fail_counts` or `fail_pages` answer 503.
mod fake {
    use std::collections::{HashMap, HashSet};
    use std::io::{Read, Write};
    use std::sync::{Arc, Mutex};

    #[derive(Default)]
    pub struct State {
        /// Every request, as "GET /v1/...".
        pub hits: Vec<String>,
        pub progress: Vec<(i64, leaf_proto::Progress)>,
        pub counts: HashMap<i64, u32>,
        pub fail_counts: HashSet<i64>,
        /// Chapters no source sends: `500` with the server's words, as leaf-server answers.
        pub refused: HashSet<i64>,
        pub fail_pages: HashSet<i64>,
        /// Answers that were only "nothing changed" (`304`).
        pub unchanged: usize,
        /// Chapters whose pages the source sent blank (`502`, the server's words).
        pub blank_pages: HashSet<i64>,
        /// Pages answered as a scanlator's promo page: `204`, `x-leaf-skip: 1`.
        pub skip_pages: HashSet<(i64, u32)>,
        /// Series answered by `/v1/series/{id}`.
        pub details: HashMap<i64, leaf_proto::SeriesDetail>,
        /// Chapters put in the server's download line (`POST /v1/downloads`): downloaded at once.
        pub queued: Vec<i64>,
        /// What a search finds (each broad source, "A" and "B", answers the same).
        pub found: Vec<leaf_proto::Candidate>,
        /// "Did you mean".
        pub meant: Option<String>,
        /// What `/v1/preview` answers (id 0, as the server sends one).
        pub preview: Option<leaf_proto::SeriesDetail>,
        /// The series a follow makes (added to `details` too), and the follows asked.
        pub follow_as: Option<leaf_proto::SeriesDetail>,
        pub follows: Vec<leaf_proto::Follow>,
        /// Bells set: (series, on).
        pub bells: Vec<(i64, bool)>,
        /// Collections' pictures, by slug (the rest are a 404).
        pub tagart: HashSet<String>,
        /// Chapters read and when (`/v1/history`).
        pub history: Vec<leaf_proto::HistoryRead>,
        /// The phone's copy of its books (`/v1/phone/files`), by (kind, name).
        pub phone: std::collections::BTreeMap<(String, String), Vec<u8>>,
    }

    pub struct Fake {
        pub base: String,
        pub state: Arc<Mutex<State>>,
    }

    impl Fake {
        pub fn start() -> Fake {
            let listener = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
            let base = format!("http://{}", listener.local_addr().unwrap());
            let state = Arc::new(Mutex::new(State::default()));
            // 80 × 160, a flat colour: drawn 390 wide it is 780 tall, nothing for the trim to cut.
            let mut png = Vec::new();
            image::RgbaImage::from_pixel(80, 160, image::Rgba([120, 90, 160, 255])).write_to(&mut std::io::Cursor::new(&mut png), image::ImageFormat::Png).unwrap();
            let png = Arc::new(png);
            let st = state.clone();
            std::thread::spawn(move || {
                for conn in listener.incoming() {
                    let (Ok(mut s), st, png) = (conn, st.clone(), png.clone()) else { continue };
                    std::thread::spawn(move || answer(&mut s, &st, &png));
                }
            });
            Fake { base, state }
        }

        pub fn server(&self) -> crate::net::Server {
            crate::net::Server { base: self.base.clone(), token: None, alt: None }
        }

        pub fn hits(&self, path: &str) -> usize {
            self.state.lock().unwrap().hits.iter().filter(|h| h.ends_with(&format!(" {path}"))).count()
        }
    }

    fn answer(s: &mut std::net::TcpStream, st: &Mutex<State>, png: &[u8]) {
        let mut buf = Vec::new();
        let mut chunk = [0u8; 4096];
        let head_end = loop {
            let Ok(n) = s.read(&mut chunk) else { return };
            if n == 0 {
                return;
            }
            buf.extend_from_slice(&chunk[..n]);
            if let Some(i) = buf.windows(4).position(|w| w == b"\r\n\r\n") {
                break i + 4;
            }
        };
        let head = String::from_utf8_lossy(&buf[..head_end]).to_string();
        let len = head.lines().find_map(|l| l.to_ascii_lowercase().strip_prefix("content-length:").and_then(|v| v.trim().parse::<usize>().ok())).unwrap_or(0);
        while buf.len() < head_end + len {
            let Ok(n) = s.read(&mut chunk) else { return };
            if n == 0 {
                break;
            }
            buf.extend_from_slice(&chunk[..n]);
        }
        let body = buf[head_end..].to_vec();
        let first = head.lines().next().unwrap_or("").to_string();
        let mut parts = first.split(' ');
        let (method, path) = (parts.next().unwrap_or(""), parts.next().unwrap_or("").to_string());
        let seg: Vec<&str> = path.trim_start_matches('/').split('/').collect();
        let mut extra = String::new();
        let (code, kind, out): (u16, &str, Vec<u8>) = {
            let mut st = st.lock().unwrap();
            st.hits.push(format!("{method} {path}"));
            match (method, seg.as_slice()) {
                ("GET", ["v1", "chapters", id, "pages"]) => {
                    let id: i64 = id.parse().unwrap_or(0);
                    match st.counts.get(&id) {
                        Some(n) if !st.fail_counts.contains(&id) => (200, "application/json", format!("{{\"chapter_id\":{id},\"count\":{n}}}").into_bytes()),
                        _ if st.refused.contains(&id) => (500, "application/json", br#"{"error":"HTTP error 522"}"#.to_vec()),
                        _ => (503, "text/plain", b"busy".to_vec()),
                    }
                }
                ("GET", ["v1", "chapters", id, "pages", n]) => {
                    let page = (id.parse().unwrap_or(0), n.split('?').next().unwrap_or("").parse().unwrap_or(u32::MAX));
                    if st.skip_pages.contains(&page) {
                        extra.push_str("x-leaf-skip: 1\r\n");
                        (204, "image/png", Vec::new())
                    } else if st.blank_pages.contains(&page.0) {
                        (502, "application/json", br#"{"error":"The source sent this page blank"}"#.to_vec())
                    } else if st.fail_pages.contains(&page.0) {
                        (503, "text/plain", b"busy".to_vec())
                    } else {
                        (200, "image/png", png.to_vec())
                    }
                }
                ("GET", ["v1", "series", id]) => match st.details.get(&id.parse().unwrap_or(0)) {
                    Some(d) => (200, "application/json", serde_json::to_vec(d).unwrap()),
                    None => (404, "text/plain", b"no".to_vec()),
                },
                ("POST", ["v1", "downloads"]) => {
                    let ids = serde_json::from_slice::<leaf_proto::DownloadIds>(&body).map(|d| d.ids).unwrap_or_default();
                    st.queued.extend(&ids);
                    for d in st.details.values_mut() {
                        for c in d.chapters.iter_mut().filter(|c| ids.contains(&c.id)) {
                            c.downloaded = true;
                        }
                    }
                    (200, "application/json", format!("{{\"ok\":true,\"count\":{}}}", ids.len()).into_bytes())
                }
                ("GET", ["v1", q]) if q.starts_with("history") => (200, "application/json", serde_json::to_vec(&st.history).unwrap()),
                ("GET", ["v1", "ping"]) => (200, "application/json", b"{\"ok\":true}".to_vec()),
                ("GET", ["v1", "library"]) => {
                    let list: Vec<&leaf_proto::Series> = st.details.values().map(|d| &d.series).collect();
                    (200, "application/json", serde_json::to_vec(&list).unwrap())
                }
                ("GET", ["v1", "search", q]) if q.starts_with("sources") => (200, "application/json", br#"{"broad":["A","B"],"all":3}"#.to_vec()),
                ("GET", ["v1", "search", q]) if q.starts_with("suggest") => (200, "application/json", serde_json::to_vec(&serde_json::json!({ "title": st.meant })).unwrap()),
                ("GET", ["v1", q]) if q.starts_with("search?") => (200, "application/json", serde_json::to_vec(&st.found).unwrap()),
                ("GET", ["v1", q]) if q.starts_with("preview?") => match &st.preview {
                    Some(d) => (200, "application/json", serde_json::to_vec(d).unwrap()),
                    None => (502, "application/json", br#"{"error":"no entry answered"}"#.to_vec()),
                },
                ("POST", ["v1", "follow"]) => {
                    if let Ok(f) = serde_json::from_slice::<leaf_proto::Follow>(&body) {
                        st.follows.push(f);
                    }
                    match st.follow_as.clone() {
                        Some(d) => {
                            st.details.insert(d.series.id, d.clone());
                            (200, "application/json", serde_json::to_vec(&d.series).unwrap())
                        }
                        None => (502, "application/json", br#"{"error":"no source has chapters of it"}"#.to_vec()),
                    }
                }
                ("POST", ["v1", "series", id, "bell"]) => {
                    let on = serde_json::from_slice::<leaf_proto::Bell>(&body).map(|b| b.on).unwrap_or(false);
                    let id: i64 = id.parse().unwrap_or(0);
                    st.bells.push((id, on));
                    if let Some(d) = st.details.get_mut(&id) {
                        d.series.bell = on;
                    }
                    (200, "application/json", b"{\"ok\":true}".to_vec())
                }
                ("POST", ["v1", "series", _, "watch"]) => (200, "application/json", b"{\"ok\":true}".to_vec()),
                ("GET", ["v1", "recs", "tagart", slug]) if st.tagart.contains(*slug) => (200, "image/png", png.to_vec()),
                ("POST", ["v1", "chapters", id, "progress"]) => {
                    if let Ok(p) = serde_json::from_slice::<leaf_proto::Progress>(&body) {
                        st.progress.push((id.parse().unwrap_or(0), p));
                    }
                    (200, "application/json", b"{\"ok\":true}".to_vec())
                }
                ("POST", ["v1", "chapters", id, "elsewhere"]) => {
                    let id: i64 = id.parse().unwrap_or(0);
                    st.blank_pages.remove(&id);
                    (200, "application/json", br#"{"ok":true,"count":2}"#.to_vec())
                }
                ("GET", ["v1", "duplicates"]) => (200, "application/json", b"[]".to_vec()),
                ("POST", ["v1", "series", _, "merge"]) | ("POST", ["v1", "duplicates", "dismiss"]) => (200, "application/json", b"{\"ok\":true}".to_vec()),
                ("GET", ["v1", "phone", "files"]) => {
                    let list: Vec<leaf_proto::PhoneFile> = st.phone.iter().map(|((k, n), b)| leaf_proto::PhoneFile { kind: k.clone(), name: n.clone(), size: b.len() as u64, at_ms: 1_700_000_000_000 }).collect();
                    (200, "application/json", serde_json::to_vec(&list).unwrap())
                }
                ("PUT", ["v1", "phone", "files", kind, name]) => {
                    st.phone.insert((kind.to_string(), name.to_string()), body.clone());
                    (200, "application/json", b"{\"ok\":true}".to_vec())
                }
                // "Readers also like": nine picks, whatever the series.
                ("GET", ["v1", "series", _, "also"]) => (200, "application/json", serde_json::to_vec(&super::picks(9, None).top).unwrap()),
                ("GET", ["v1", "phone", "files", kind, name]) => match st.phone.get(&(kind.to_string(), name.to_string())) {
                    Some(b) => (200, "application/octet-stream", b.clone()),
                    None => (404, "text/plain", b"no".to_vec()),
                },
                _ => (404, "text/plain", b"no".to_vec()),
            }
        };
        // As leaf-server: a copy the phone holds already is not sent again.
        let tag = leaf_proto::body_tag(&out);
        let (code, out) = if code == 200 && method == "GET" && head.lines().any(|l| l.to_ascii_lowercase().starts_with("if-none-match:") && l.ends_with(&tag)) { (304, Vec::new()) } else { (code, out) };
        if code == 304 {
            st.lock().unwrap().unchanged += 1;
        }
        let _ = write!(s, "HTTP/1.1 {code} X\r\nContent-Type: {kind}\r\n{extra}Content-Length: {}\r\nConnection: close\r\n\r\n", out.len());
        let _ = s.write_all(&out);
    }
}

/// A series of chapters 1.. with these page counts as the server lists them (0: not known yet),
/// none read, ids 1000 + number.
fn comic(id: i64, pages: &[u32]) -> leaf_proto::SeriesDetail {
    let chapters = pages
        .iter()
        .enumerate()
        .map(|(i, &p)| leaf_proto::Chapter { id: 1000 + i as i64 + 1, number: i as f64 + 1.0, name: String::new(), group: None, pages: p, read: false, last_page: 0, downloaded: true, uploaded_at: 0, from: None })
        .collect();
    leaf_proto::SeriesDetail { series: series(id, &format!("Series {id}")), description: None, chapters }
}

/// Every page of these chapters measured as 800 × 1600 (780 units tall on the strip).
fn measure(app: &mut App, d: &leaf_proto::SeriesDetail) {
    for c in &d.chapters {
        for n in 0..c.pages {
            app.images.fake_size(c.id, n, 800, 1600);
        }
    }
}

/// Frames, with the workers given time, until `done` or about `secs` of real time.
fn until(app: &mut App, t: &mut u64, secs: f32, done: impl Fn(&App) -> bool) -> bool {
    for _ in 0..(secs * 200.0) as usize {
        step(app, t);
        if done(app) {
            return true;
        }
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    false
}

fn reader(app: &App) -> &crate::reader::Reader {
    app.reader.as_ref().expect("the reader is open")
}

/// The strip moved by `dy` units, as a finger would, then a few frames.
fn scroll(app: &mut App, t: &mut u64, dy: f32) {
    let h = app.canvas.h;
    if let Some(r) = &mut app.reader {
        r.scroll_by(&app.images, dy, h);
    }
    step(app, t);
    step(app, t);
}

#[test]
fn chapters_read_through_are_finished_and_a_peek_at_the_one_before_is_not() {
    let (mut app, mut t, dir) = app("reader-done");
    app.shot = false;
    // Three pages, one page, three pages.
    let d = comic(1, &[3, 1, 3]);
    measure(&mut app, &d);
    // Opened at chapter 3's heading, then pulled down a little: chapter 2's single page shows its
    // bottom above the heading. It was not read.
    app.open_chapter(&d, 2, 0);
    step(&mut app, &mut t);
    scroll(&mut app, &mut t, -300.0);
    assert!(matches!(reader(&app).pos.item, crate::strip::Item::Page(1, 0)), "{:?}", reader(&app).pos);
    assert!(!reader(&app).chapters[1].read, "a glance at a chapter's last page does not finish it");
    assert!(app.reported.iter().all(|(_, p)| !p.done), "{:?}", app.reported);
    app.pop();
    // Read from chapter 1's heading down into chapter 3: chapters 1 and 2 are finished, each once,
    // and chapter 3 is not.
    app.reported.clear();
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    for _ in 0..12 {
        scroll(&mut app, &mut t, 300.0);
    }
    assert!(matches!(reader(&app).pos.item, crate::strip::Item::Page(2, _)), "{:?}", reader(&app).pos);
    let done: Vec<i64> = app.reported.iter().filter(|(_, p)| p.done).map(|(c, _)| *c).collect();
    assert_eq!(done, vec![1001, 1002], "{:?}", app.reported);
    let r = reader(&app);
    assert!(r.chapters[0].read && r.chapters[1].read && !r.chapters[2].read);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_chapter_reopened_partway_down_its_last_page_is_finished_from_there() {
    let (mut app, mut t, dir) = app("reader-done-reopened");
    app.shot = false;
    let d = comic(1, &[3, 3]);
    measure(&mut app, &d);
    // Closed last time 500 units down chapter 1's last page (780 tall): its top was read then.
    app.places.put(crate::places::Place { series: 1, chapter: 1001, number: 1.0, page: 2, head: false, off: 500.0, at_ms: i64::MAX / 2, pages: 0 });
    app.open_chapter(&d, 0, 2);
    step(&mut app, &mut t);
    assert!(matches!(reader(&app).pos.item, crate::strip::Item::Page(0, 2)), "{:?}", reader(&app).pos);
    for _ in 0..4 {
        scroll(&mut app, &mut t, 300.0);
    }
    t += 10_000_000_000;
    step(&mut app, &mut t);
    assert!(reader(&app).chapters[0].read, "its bottom came on screen: chapter 1 is read");
    assert!(app.reported.iter().any(|(c, p)| *c == 1001 && p.done), "{:?}", app.reported);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_reader_never_reports_a_chapter_it_has_left() {
    let (mut app, mut t, dir) = app("reader-order");
    app.shot = false;
    let d = comic(1, &[20, 20]);
    measure(&mut app, &d);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    // A few pages down chapter 1 within the debounce: the last of them is held back.
    for _ in 0..4 {
        scroll(&mut app, &mut t, 780.0);
    }
    let held = app.reported.len();
    // The overlay's next key: chapter 2's heading. The held report for chapter 1 goes first.
    let h = app.canvas.h;
    tap(&mut app, &mut t, 200.0, h * 0.5);
    assert!(reader(&app).overlay);
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 20.0, h - 156.0 + 10.0 + 22.0);
    assert!(matches!(reader(&app).pos.item, crate::strip::Item::Head(1)), "{:?}", reader(&app).pos);
    for _ in 0..3 {
        scroll(&mut app, &mut t, 780.0);
    }
    t += 10_000_000_000;
    step(&mut app, &mut t);
    app.pop();
    let after: Vec<i64> = app.reported[held..].iter().map(|(c, _)| *c).collect();
    assert!(!after.is_empty() && after[0] == 1001, "chapter 1's last word goes as chapter 2 opens: {:?}", app.reported);
    assert!(after.iter().skip_while(|c| **c == 1001).all(|c| *c == 1002), "nothing for chapter 1 after it: {:?}", app.reported);
    assert!(app.reported.iter().all(|(_, p)| !p.done), "skipped, not finished: {:?}", app.reported);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn back_after_a_break_the_strip_opens_a_little_above_the_place_and_says_how_long() {
    let (mut app, mut t, dir) = app("reader-back-cue");
    app.shot = false;
    let d = comic(1, &[3, 3]);
    measure(&mut app, &d);
    let twelve_days = crate::shelf::now_ms() - 12 * 86_400_000;
    app.places.put(crate::places::Place { series: 1, chapter: 1001, number: 1.0, page: 1, head: false, off: 300.0, at_ms: twelve_days, pages: 0 });
    app.open_chapter(&d, 0, 1);
    step(&mut app, &mut t);
    let r = reader(&app);
    assert!(matches!(r.pos.item, crate::strip::Item::Page(0, 1)), "{:?}", r.pos);
    assert!((r.pos.off - 140.0).abs() < 1.0, "160 units above the place: {:?}", r.pos);
    assert_eq!(r.back_cue.map(|c| c.0), Some(12));
    assert_eq!(crate::logic::days_ago_words(12), "12 days ago");
    t += 6_000_000_000;
    step(&mut app, &mut t);
    assert!(reader(&app).back_cue.is_none(), "it says so a moment, then goes");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn night_hours_keep_their_own_brightness_and_warmth() {
    let mut p = crate::app::ReadPrefs { night: true, night_from: 21 * 60, night_to: 7 * 60, ..Default::default() };
    assert!(p.is_night(23 * 60) && p.is_night(3 * 60) && !p.is_night(7 * 60) && !p.is_night(12 * 60), "across midnight");
    p.night_from = 13 * 60;
    p.night_to = 15 * 60;
    assert!(p.is_night(14 * 60) && !p.is_night(16 * 60), "within a day");
    p.night = false;
    assert!(!p.is_night(14 * 60), "off is never night");
    // Every hour is night: what the sliders set goes to the night's pair, the day's untouched.
    let mut all = crate::app::ReadPrefs { night: true, night_from: 0, night_to: 1439, warm: 0.1, ..Default::default() };
    all.night_to = 0;
    assert!(!all.is_night(600), "from and to the same is no night");
    all.night_to = 1439;
    all.night_from = 0;
    if all.is_night(crate::app::local_minute()) {
        all.set_tint(Some(0.5), Some(0.9));
        assert_eq!((all.night_dim, all.night_warm, all.warm), (0.5, 0.9, 0.1));
        assert_eq!(all.tint(), (0.5, 0.9));
    }
}

#[test]
fn the_strip_says_which_chapters_no_source_has_where_it_skips_them() {
    let mut d = comic(1, &[2, 2, 2]);
    d.chapters[2].number = 7.0;
    let r = crate::reader::Reader::open(&d, 0, 0);
    assert_eq!(r.gap_before(1), None);
    assert_eq!(r.gap_before(2), Some(leaf_proto::Gap { from: 3.0, to: 6.0 }));
    let words = crate::logic::gap_words(&r.gap_before(2).unwrap()).replace(" available in English", " on any source yet");
    assert_eq!(words, "Chapters 3–6 aren't on any source yet");
}

#[test]
fn a_finger_along_the_progress_line_moves_through_the_chapter() {
    let (mut app, mut t, dir) = app("reader-scrub");
    let d = comic(1, &[10, 5]);
    measure(&mut app, &d);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    let h = app.canvas.h;
    tap(&mut app, &mut t, 200.0, h * 0.5);
    assert!(reader(&app).overlay);
    // Along the line from its start to three quarters across, held there: the strip glides to
    // halfway down page 8 of 10, passing through the pages between rather than landing on tops.
    let by = h - crate::reader::BAR_H - app.canvas.inset_bottom;
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    let at = |x: f32, phase: Phase, t: u64| Touch { id: 1, phase, x: x0 + x * u, y: (by - 4.0) * u, t_ns: t };
    app.touch(at(40.0, Phase::Down, t));
    step(&mut app, &mut t);
    app.touch(at(WIDTH * 0.75, Phase::Move, t));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let on_the_way = reader(&app).pos;
    assert!(matches!(on_the_way.item, crate::strip::Item::Page(0, n) if n < 7), "a frame in, not there yet: {on_the_way:?}");
    for _ in 0..60 {
        step(&mut app, &mut t);
    }
    let held = reader(&app).pos;
    assert!(matches!(held.item, crate::strip::Item::Page(0, 7)) && (held.off - 390.0).abs() < 3.0, "{held:?}");
    // Let go: it stays where the finger left it, and a scroll moves it as ever.
    app.touch(at(WIDTH * 0.75, Phase::Up, t));
    for _ in 0..5 {
        step(&mut app, &mut t);
    }
    assert_eq!(reader(&app).pos, held);
    scroll(&mut app, &mut t, 100.0);
    assert!((reader(&app).pos.off - 490.0).abs() < 3.0, "{:?}", reader(&app).pos);
    assert!(reader(&app).overlay, "moving along the line keeps the overlay");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_chapter_key_lands_on_the_chapter_heading() {
    let (mut app, mut t, dir) = app("reader-jump");
    let d = comic(1, &[5, 5]);
    measure(&mut app, &d);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    let h = app.canvas.h;
    tap(&mut app, &mut t, 200.0, h * 0.5);
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 20.0, h - 156.0 + 10.0 + 22.0);
    for _ in 0..40 {
        step(&mut app, &mut t);
    }
    let r = reader(&app);
    assert_eq!(r.pos, crate::strip::Pos { item: crate::strip::Item::Head(1), off: 0.0 }, "at chapter 2's heading");
    assert!(!r.overlay);
    // And the previous key, back to chapter 1's.
    tap(&mut app, &mut t, 200.0, h * 0.5);
    tap(&mut app, &mut t, crate::theme::PAD + 20.0, h - 156.0 + 10.0 + 22.0);
    assert_eq!(reader(&app).pos, crate::strip::Pos { item: crate::strip::Item::Head(0), off: 0.0 });
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn back_puts_the_reader_overlay_away_before_leaving() {
    let (mut app, mut t, dir) = app("reader-back");
    let d = comic(1, &[5, 5]);
    measure(&mut app, &d);
    app.series.insert(1, loaded(d.clone()));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    let h = app.canvas.h;
    tap(&mut app, &mut t, 200.0, h * 0.5);
    assert!(reader(&app).overlay);
    assert!(app.back());
    assert_eq!(app.route(), &Route::Reader, "Back closed the overlay only");
    assert!(!reader(&app).overlay);
    assert!(app.back());
    assert_eq!(app.route(), &Route::Series(1), "then left, to the series");
    assert!(app.reader.is_none());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn an_update_waiting_for_its_series_does_not_open_after_you_moved_on() {
    let (mut app, mut t, dir) = app("reader-late");
    app.shot = false;
    let fake = fake::Fake::start();
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    // An update tapped for series 1, not at hand: it waits for the series to load.
    app.open_chapter_of(1, 1001);
    assert_eq!(app.open_after, Some((1, 1001)));
    // Meanwhile the person reads series 2, a few pages in (the last held back by the debounce).
    let d2 = comic(2, &[20]);
    let d2 = leaf_proto::SeriesDetail { chapters: d2.chapters.into_iter().map(|mut c| { c.id += 1000; c }).collect(), ..d2 };
    measure(&mut app, &d2);
    app.open_chapter(&d2, 0, 0);
    step(&mut app, &mut t);
    scroll(&mut app, &mut t, 780.0 * 2.0);
    scroll(&mut app, &mut t, 780.0 * 2.0);
    // Series 1 arrives: the reader stays on series 2.
    app.series.insert(1, loaded(comic(1, &[5])));
    step(&mut app, &mut t);
    assert_eq!(reader(&app).series, 2, "the late update did not take over the reader");
    // Opening another chapter while the reader is open closes it properly first: its held-back
    // place is sent, not lost.
    let held = reader(&app).pos;
    assert!(matches!(held.item, crate::strip::Item::Page(0, n) if n >= 3), "{held:?}");
    let before = app.reported.len();
    app.open_chapter(&comic(1, &[5]), 0, 0);
    assert_eq!(reader(&app).series, 1);
    assert!(app.reported[before..].iter().any(|(c, p)| *c == 2001 && p.page >= 3), "{:?}", app.reported);
    assert_eq!(app.nav.iter().filter(|(r, _)| *r == Route::Reader).count(), 1, "one reader on the stack");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn back_from_the_reader_shows_what_was_read_at_once() {
    let (mut app, mut t, dir) = app("reader-marks");
    app.shot = false;
    let fake = fake::Fake::start();
    let d = comic(1, &[3, 3, 3]);
    // The copy on disk is the one from before reading (the cached answer comes first).
    crate::net::write_atomic(&dir.join("series").join("1.json"), &serde_json::to_vec(&d).unwrap()).unwrap();
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    app.series.insert(1, loaded(d.clone()));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    measure(&mut app, &d);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    // Chapter 1 read to its end and a page into chapter 2.
    for _ in 0..13 {
        scroll(&mut app, &mut t, 300.0);
    }
    assert!(matches!(reader(&app).pos.item, crate::strip::Item::Page(1, 1)), "{:?}", reader(&app).pos);
    assert!(app.back());
    assert_eq!(app.route(), &Route::Series(1));
    // The server is slow to answer (here it never does: 404): the page shows the place now.
    assert!(until(&mut app, &mut t, 3.0, |a| a.series.get(&1).is_some_and(|l| !l.loading)));
    let got = app.series[&1].data.as_ref().unwrap();
    assert!(got.chapters[0].read, "chapter 1 shows read");
    assert_eq!(got.chapters[1].last_page, 1, "chapter 2 shows its page");
    assert_eq!(crate::logic::continue_point(&got.chapters).map(|c| (c.index, c.page)), Some((1, 1)), "Continue goes on in chapter 2");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_chapter_whose_length_will_not_come_is_not_asked_for_every_frame() {
    let (mut app, mut t, dir) = app("reader-count");
    let fake = fake::Fake::start();
    fake.state.lock().unwrap().fail_counts.insert(1001);
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    // Listed without a length.
    let d = comic(1, &[0, 0]);
    fake.state.lock().unwrap().counts.insert(1002, 4);
    app.open_chapter(&d, 0, 0);
    for _ in 0..150 {
        step(&mut app, &mut t);
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    let asked = fake.hits("/v1/chapters/1001/pages");
    assert!((1..=2).contains(&asked), "asked {asked} times in 2.4 s");
    // Later it answers: the reader asks again by itself, and the chapter opens.
    fake.state.lock().unwrap().fail_counts.clear();
    fake.state.lock().unwrap().counts.insert(1001, 3);
    t += 60_000_000_000;
    assert!(until(&mut app, &mut t, 3.0, |a| a.reader.as_ref().is_some_and(|r| r.count(0) == Some(3))), "the length came");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_chapter_no_source_sends_is_asked_for_a_few_times_then_waits_for_retry() {
    let (mut app, mut t, dir) = app("reader-given-up");
    let fake = fake::Fake::start();
    fake.state.lock().unwrap().refused.insert(1001);
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    app.open_chapter(&comic(1, &[0, 4]), 0, 0);
    // Two hours with the chapter open.
    for _ in 0..120 {
        for _ in 0..4 {
            step(&mut app, &mut t);
            std::thread::sleep(std::time::Duration::from_millis(2));
        }
        t += 60_000_000_000;
    }
    assert_eq!(fake.hits("/v1/chapters/1001/pages"), 3, "asked, and twice more");
    fake.state.lock().unwrap().counts.insert(1001, 3);
    // Retry, under the words.
    let y = reader(&app).top_pad + 64.0 + 210.0 - 10.0 + 64.0;
    tap(&mut app, &mut t, WIDTH / 2.0, y);
    assert!(until(&mut app, &mut t, 3.0, |a| a.reader.as_ref().is_some_and(|r| r.count(0) == Some(3))), "the length came");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_page_whose_early_fetch_failed_still_loads_when_reached() {
    let (mut app, mut t, dir) = app("reader-prefetch");
    let fake = fake::Fake::start();
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    // Chapter 2's pages are kept ahead on disk while chapter 1 is read; the server can't yet.
    fake.state.lock().unwrap().fail_pages.insert(1002);
    let d = comic(1, &[12, 3]);
    // Chapter 1's pages are measured, so chapter 2 is far ahead from the start (on a slow run,
    // pages not yet measured put it near, and its failure would be one shown).
    for n in 0..12 {
        app.images.fake_size(1001, n, 800, 1600);
    }
    // Past its middle: the next chapter is kept ahead from there on.
    app.open_chapter(&d, 0, 6);
    assert!(until(&mut app, &mut t, 5.0, |_| fake.hits("/v1/chapters/1002/pages/2") > 0 && !fake.state.lock().unwrap().hits.is_empty()));
    assert!(until(&mut app, &mut t, 5.0, |a| !a.images.pending()));
    // Now it can, and the person reaches chapter 2.
    fake.state.lock().unwrap().fail_pages.clear();
    if let Some(r) = &mut app.reader {
        r.pos = crate::strip::Pos { item: crate::strip::Item::Head(1), off: 0.0 };
    }
    assert!(until(&mut app, &mut t, 5.0, |a| (0..3).all(|n| a.images.size(1002, n).is_some())), "its pages load: {:?}", (0..3).map(|n| app.images.failed(1002, n)).collect::<Vec<_>>());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_page_its_source_sent_blank_moves_the_chapter_to_another_source_by_itself() {
    let (mut app, mut t, dir) = app("reader-blank");
    // Not a shot: the request for another source is sent.
    app.shot = false;
    let fake = fake::Fake::start();
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    fake.state.lock().unwrap().blank_pages.insert(1001);
    let d = comic(1, &[2]);
    app.open_chapter(&d, 0, 0);
    assert!(until(&mut app, &mut t, 5.0, |_| fake.hits("/v1/chapters/1001/elsewhere") == 1), "asked for another source without a tap");
    assert!(until(&mut app, &mut t, 5.0, |a| a.images.size(1001, 0).is_some()), "and its pages load from there");
    for _ in 0..20 {
        step(&mut app, &mut t);
    }
    assert_eq!(fake.hits("/v1/chapters/1001/elsewhere"), 1, "once");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_failed_page_is_tried_again_when_the_chapter_is_opened_again() {
    let (mut app, mut t, dir) = app("reader-reopen");
    let fake = fake::Fake::start();
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    fake.state.lock().unwrap().fail_pages.insert(1001);
    let d = comic(1, &[2]);
    app.open_chapter(&d, 0, 0);
    assert!(until(&mut app, &mut t, 5.0, |a| a.images.failed(1001, 0).is_some()), "the page failed");
    app.pop();
    fake.state.lock().unwrap().fail_pages.clear();
    app.open_chapter(&d, 0, 0);
    assert!(until(&mut app, &mut t, 5.0, |a| a.images.size(1001, 0).is_some()), "and loads when the chapter opens again");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn only_the_tiles_near_the_screen_go_to_the_gpu() {
    let (mut app, mut t, dir) = app("reader-tiles");
    // A webtoon strip: 80 × 16 320 pixels, sixteen tiles, each nearly five thousand units tall.
    let d = comic(1, &[1]);
    app.images.fake_page(1001, 0, 80, 16 * crate::logic::TILE_H);
    app.canvas.image_uploads.clear();
    app.open_chapter(&d, 0, 0);
    for _ in 0..10 {
        step(&mut app, &mut t);
    }
    let sent = app.canvas.image_uploads.len();
    assert!((1..=2).contains(&sent), "{sent} tiles uploaded for a screen that shows one");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn pages_trimmed_anew_are_not_drawn_from_their_old_tiles() {
    let (mut app, mut t, dir) = app("reader-retrim");
    let d = comic(1, &[1]);
    app.images.fake_page(1001, 0, 80, 400);
    app.open_chapter(&d, 0, 0);
    for _ in 0..5 {
        step(&mut app, &mut t);
    }
    app.pop();
    // Settings: trimming turned off. The page decodes taller now.
    app.images.retrim(false);
    app.images.fake_page(1001, 0, 80, 600);
    app.canvas.image_uploads.clear();
    app.open_chapter(&d, 0, 0);
    for _ in 0..5 {
        step(&mut app, &mut t);
    }
    assert!(app.canvas.image_uploads.iter().any(|u| u.h == 600), "the new page went up, not the old tile");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn auto_scroll_waits_at_a_chapter_still_opening_and_goes_on_into_it() {
    let (mut app, mut t, dir) = app("reader-auto");
    let d = comic(1, &[2, 0]);
    measure(&mut app, &d);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    let h = app.canvas.h;
    tap(&mut app, &mut t, 200.0, h * 0.5);
    tap(&mut app, &mut t, WIDTH / 2.0, h - 156.0 + 10.0 + 22.0);
    assert!(reader(&app).auto);
    // At full speed for a while: it reaches chapter 2's heading and waits there.
    app.set_speed(1, crate::logic::SPEEDS);
    if let Some(r) = &mut app.reader {
        r.speed = crate::logic::SPEEDS;
    }
    for _ in 0..600 {
        step(&mut app, &mut t);
    }
    let r = reader(&app);
    assert!(r.auto && r.waiting, "waiting, still on: {:?}", r.pos);
    let at = r.pos;
    for _ in 0..30 {
        step(&mut app, &mut t);
    }
    assert_eq!(reader(&app).pos, at, "still while it waits");
    // Chapter 2's length and pages come: it goes on into them, then stops at the end.
    if let Some(r) = &mut app.reader {
        r.page_count(1002, Some(2), t);
    }
    app.images.fake_size(1002, 0, 800, 1600);
    app.images.fake_size(1002, 1, 800, 1600);
    for _ in 0..900 {
        step(&mut app, &mut t);
    }
    let r = reader(&app);
    assert!(!r.auto, "stopped at the end of the last chapter");
    assert!(matches!(r.pos.item, crate::strip::Item::Page(1, _)), "in chapter 2, its end on screen: {:?}", r.pos);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn back_to_the_series_at_the_end_goes_to_the_series_wherever_the_reader_was_opened() {
    let (mut app, mut t, dir) = app("reader-end");
    let d = comic(1, &[2, 2]);
    measure(&mut app, &d);
    app.series.insert(1, loaded(d.clone()));
    // Nothing else to offer next, and the bell already on: the end is its key alone.
    app.library.data = Some(vec![Series { bell: true, ..series(1, "Series 1") }]);
    // Continue from Home: the series page is not under the reader.
    app.continue_series(1);
    assert_eq!(app.route(), &Route::Reader);
    step(&mut app, &mut t);
    scroll(&mut app, &mut t, 1e5);
    let h = app.canvas.h;
    tap(&mut app, &mut t, WIDTH / 2.0, h - 240.0 + 124.0 + 22.0);
    assert_eq!(app.route(), &Route::Series(1), "the end's key went to the series");
    assert_eq!(app.nav.iter().map(|(r, _)| r.clone()).collect::<Vec<_>>(), vec![Route::Home, Route::Series(1)], "and Back from there goes Home");
    assert!(app.reader.is_none());
    // From the series page itself it only goes back to it.
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    scroll(&mut app, &mut t, 1e5);
    tap(&mut app, &mut t, WIDTH / 2.0, h - 240.0 + 124.0 + 22.0);
    assert_eq!(app.nav.len(), 2);
    assert_eq!(app.route(), &Route::Series(1));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_end_of_the_newest_chapter_offers_the_series_nearest_its_end_and_opens_it() {
    let (mut app, mut t, dir) = app_with("next-up", 8, 2340.0);
    let d = comic(1, &[2, 2]);
    measure(&mut app, &d);
    app.series.insert(1, loaded(d.clone()));
    // Series 7 has one chapter left; the rest six. Series 1's bell is on: no bell key at its end.
    if let Some(l) = &mut app.library.data {
        l[0].bell = true;
        let s = l.iter_mut().find(|s| s.id == 7).unwrap();
        s.read_upto = Some(9.0);
        s.unread = 1;
    }
    let mut next = comic(7, &[2; 10]);
    for c in &mut next.chapters {
        c.read = c.number <= 9.0;
    }
    measure(&mut app, &next);
    app.series.insert(7, loaded(next));
    app.open_chapter(&d, 0, 0);
    assert_eq!(reader(&app).next_up.as_ref().map(|(s, n)| (s.id, *n)), Some((7, 1)));
    step(&mut app, &mut t);
    scroll(&mut app, &mut t, 1e5);
    // The row under the end's key, the strip's last 352 units: Next up's row is 232 to 304 of them.
    let h = app.canvas.h;
    tap(&mut app, &mut t, WIDTH / 2.0, h - 352.0 + 268.0);
    assert_eq!(app.route(), &Route::Reader, "it opened in the reader");
    let r = reader(&app);
    assert_eq!(r.series, 7);
    assert!(matches!(r.pos.item, crate::strip::Item::Head(9) | crate::strip::Item::Page(9, _)), "at chapter 10, where reading got to: {:?}", r.pos);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_series_read_to_its_end_is_counted_at_once_and_not_offered_back_as_a_chapter_left() {
    let (mut app, mut t, dir) = app_with("next-up-read", 8, 2340.0);
    app.shot = false;
    // Series 1 and 7 each have their last chapter left (progress that came with them); the rest six.
    let mut d = comic(1, &[2, 2]);
    d.chapters[0].read = true;
    measure(&mut app, &d);
    let mut next = comic(7, &[2; 10]);
    for c in &mut next.chapters {
        c.id += 7000;
        c.read = c.number <= 9.0;
    }
    measure(&mut app, &next);
    if let Some(l) = &mut app.library.data {
        l[0].bell = true;
        (l[0].chapters, l[0].read_upto, l[0].unread, l[0].latest, l[0].last_read_at) = (2, Some(1.0), 1, Some(2.0), 0);
        let s = l.iter_mut().find(|s| s.id == 7).unwrap();
        (s.read_upto, s.unread) = (Some(9.0), 1);
    }
    d.series = app.library.data.as_ref().unwrap()[0].clone();
    app.series.insert(1, loaded(d.clone()));
    app.series.insert(7, loaded(next));
    app.open_chapter(&d, 1, 0);
    assert_eq!(reader(&app).next_up.as_ref().map(|(s, n)| (s.id, *n)), Some((7, 1)));
    step(&mut app, &mut t);
    scroll(&mut app, &mut t, 1e5);
    assert!(app.reported.iter().any(|(c, p)| *c == 1002 && p.done), "read to its end: {:?}", app.reported);
    // Next up's row: the other series opens, and the one just finished is counted before the
    // server says anything (there is none here).
    let h = app.canvas.h;
    tap(&mut app, &mut t, WIDTH / 2.0, h - 352.0 + 268.0);
    assert_eq!(reader(&app).series, 7);
    let one = app.library.data.as_ref().unwrap()[0].clone();
    assert_eq!((one.unread, one.read_upto), (0, Some(2.0)), "nothing left of it");
    assert!(one.last_read_at > 0, "and it was read here now");
    assert_eq!(crate::logic::left_to_read(&one), 0);
    assert_eq!(app.series[&1].data.as_ref().unwrap().series.unread, 0, "its page says the same");
    let offered = reader(&app).next_up.as_ref().map(|(s, n)| (s.id, *n));
    assert!(offered.is_some_and(|(id, n)| id != 1 && n == 6), "not offered back as a chapter left: {offered:?}");
    // Closed and counted once: leaving the reader takes nothing more off.
    app.pop();
    assert_eq!(app.library.data.as_ref().unwrap()[0].unread, 0);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_end_of_a_completed_series_says_it_is_over_and_offers_no_bell() {
    let (mut app, mut t, dir) = app("end-over");
    let d = comic(1, &[2, 2]);
    measure(&mut app, &d);
    app.series.insert(1, loaded(d.clone()));
    let mut s = series(1, "Series 1");
    s.status = "completed".into();
    app.library.data = Some(vec![s]);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    let e = reader(&app).end.clone();
    assert_eq!(e.over, Some("The series is completed."));
    assert_eq!(e.bell_for, None, "no chapter is coming to be told of");
    // On hiatus more may come: the end is the usual one.
    app.pop();
    app.library.data.as_mut().unwrap()[0].status = "hiatus".into();
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    assert_eq!(reader(&app).end.over, None);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_end_of_the_newest_chapter_offers_the_bell_says_when_the_next_comes_and_shows_paid_chapters() {
    let (mut app, mut t, dir) = app("end-extras");
    let d = comic(1, &[2, 2]);
    measure(&mut app, &d);
    app.series.insert(1, loaded(d.clone()));
    app.library.data = Some(vec![series(1, "Series 1")]);
    // Chapters each Wednesday for weeks, the last one this week.
    let now = crate::shelf::now_ms();
    let week = 7 * 86_400_000;
    let uploads: Vec<i64> = (0..8).map(|i| now - 86_400_000 - i * week).collect();
    app.more.insert(1, crate::net::More { uploads, ..Default::default() });
    app.paid.insert(1, leaf_proto::PaidAhead { from: 3.0, to: 9.0, url: "https://webtoons.example/s".into() });
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    let e = reader(&app).end.clone();
    assert_eq!(e.bell_for, Some(3.0), "the chapter after the newest");
    assert!(e.usual.as_deref().is_some_and(|w| w.starts_with("New chapter")), "{:?}", e.usual);
    assert!(e.paid.is_some());
    scroll(&mut app, &mut t, 1e5);
    // The end's last 240 + 56 + 64 units: the bell's row is 192 to 248 of them, the paid row next.
    let h = app.canvas.h;
    let end_top = h - (240.0 + 56.0 + 64.0);
    let overlay = reader(&app).overlay;
    tap(&mut app, &mut t, WIDTH / 2.0, end_top + 192.0 + 28.0);
    assert!(app.library.data.as_ref().unwrap()[0].bell, "the key turned the bell on");
    assert_eq!(reader(&app).overlay, overlay, "a tap on the key is not a tap on the strip");
    step(&mut app, &mut t);
    for _ in 0..70 {
        step(&mut app, &mut t);
    }
    assert_eq!(reader(&app).end.bell_for, None, "the key goes once the bell is on");
    // A finished series offers no bell and no day.
    if let Some(l) = &mut app.library.data {
        l[0].bell = false;
        l[0].status = "completed".into();
    }
    let r = reader(&app);
    let e = crate::reader::EndExtras::of(&app, r, now);
    assert_eq!((e.bell_for, e.usual.is_some()), (None, false));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn back_from_webtoon_its_page_asks_once_and_mark_read_counts_what_was_read_there() {
    let (mut app, mut t, dir) = app("webtoon-read");
    let d = comic(1, &[2; 8]);
    app.series.insert(1, loaded(d.clone()));
    app.paid.insert(1, leaf_proto::PaidAhead { from: 6.0, to: 23.0, url: "https://webtoons.example/s".into() });
    app.opened_webtoon(1);
    let at = app.webtoon_opened.unwrap().2;
    assert_eq!(app.webtoon_asks(1, at + 5_000), None, "not while still going there");
    assert_eq!(app.webtoon_asks(1, at + 60_000), Some(23.0));
    assert_eq!(app.webtoon_asks(2, at + 60_000), None, "another series' page");
    assert_eq!(app.webtoon_asks(1, at + 3 * 3_600_000), None, "hours later it doesn't ask");
    app.read_on_webtoon(1, 23.0);
    step(&mut app, &mut t);
    let d = app.series.get(&1).and_then(|l| l.data.as_ref()).unwrap();
    assert!(d.chapters.iter().all(|c| c.read), "the chapters here to 23 read at once");
    assert_eq!(app.webtoon_opened, None, "asked once");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn wrapped_share_asks_for_the_summary_as_a_picture_and_it_is_cut_from_the_frame() {
    let (mut app, mut t, dir) = app("wrapped-share");
    app.st.online.off = true;
    let key = "month:2026-11".to_string();
    let p = crate::wrapped_stats::Period::parse(&key).unwrap();
    let day = 86_400_000;
    app.history.data = Some((0..20).map(|d| leaf_proto::HistoryRead { series: 1 + d % 3, number: d as f64, at: (p.from + d) * day + 72_000_000 }).collect());
    app.history.live = true;
    app.st.wrapped.period = Some(p);
    app.st.wrapped.at = 99;
    app.push(Route::Wrapped(key));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // The Share key, on the last card: the left half of the keys 112 units above the bottom.
    let h = app.canvas.h;
    let ky = h - app.canvas.inset_bottom - 112.0;
    tap(&mut app, &mut t, crate::theme::PAD + 40.0, ky + 24.0);
    let c = app.capture.clone().expect("Share asked for a picture of the summary");
    assert_eq!(c.name, "leaf-wrapped-2026-11.png");
    assert!(!c.text.is_empty(), "the words kept for when no picture can be made");
    // The platform's frame, read back: the summary cut out and shared as a PNG.
    let (w, hp) = (app.canvas.px_w as u32, app.canvas.px_h as u32);
    let pixels = vec![200u8; (w * hp * 4) as usize];
    app.captured(&pixels, w, hp, false);
    assert!(app.capture.is_none());
    let _ = std::fs::remove_dir_all(dir);
}

/// The places kept in a data folder, once the writer's thread has written one for `series`.
fn kept_place(dir: &std::path::Path, series: i64, done: impl Fn(&crate::places::Place) -> bool) -> Option<crate::places::Place> {
    for _ in 0..400 {
        let p = crate::places::Places::load(dir);
        if let Some(p) = p.get(series).filter(|p| done(p)) {
            return Some(*p);
        }
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    None
}

#[test]
fn the_app_closed_mid_chapter_reopens_at_the_same_page_and_offset() {
    let (mut app, mut t, dir) = app("reader-place");
    app.shot = false;
    let d = comic(1, &[20, 20]);
    measure(&mut app, &d);
    app.series.insert(1, loaded(d.clone()));
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    // Chapter 1's heading (64), five pages (780 each) and a third of the sixth.
    scroll(&mut app, &mut t, 64.0 + 780.0 * 5.0 + 333.0);
    let at = reader(&app).pos;
    assert_eq!(at.item, crate::strip::Item::Page(0, 5), "{at:?}");
    assert!((at.off - 333.0).abs() < 0.5, "{at:?}");
    // A new page is kept at once, before anything else happens.
    assert!(kept_place(&dir, 1, |p| p.page == 5).is_some(), "kept on the page change");
    // Within the page, a little further: held back (two seconds), then the app goes to the
    // background and Android ends it.
    scroll(&mut app, &mut t, 40.0);
    let at = reader(&app).pos;
    app.paused();
    drop(app);
    let kept = kept_place(&dir, 1, |p| (p.off - at.off).abs() < 0.5).expect("the exact place is on disk");
    assert_eq!((kept.chapter, kept.page), (1001, 5));
    // Started again; the server's copy knows nothing of the page (its report never landed).
    let mut app = App::new(Arc::new(TestHost(dir.clone())), 0);
    app.resize(1080.0, 2340.0, 0.0, 0.0);
    app.library.data = Some(vec![series(1, "Series 1")]);
    app.series.insert(1, loaded(d.clone()));
    measure(&mut app, &d);
    let mut t = 1_000_000_000;
    app.frame(t);
    app.continue_series(1);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let back = reader(&app).pos;
    assert_eq!(back.item, at.item, "the same page");
    assert!((back.off - at.off).abs() < 0.5, "the same offset: {back:?} against {at:?}");
    // The overlay says where the place is kept.
    let h = app.canvas.h;
    tap(&mut app, &mut t, 200.0, h * 0.5);
    assert!(reader(&app).overlay);
    assert_eq!(reader(&app).saved.map(|p| p.page), Some(5));
    // Closing the reader keeps it too; the next Continue opens there again.
    scroll(&mut app, &mut t, 780.0);
    let moved = reader(&app).pos;
    app.pop();
    assert!(kept_place(&dir, 1, |p| p.page == 6 && (p.off - moved.off).abs() < 0.5).is_some(), "kept as the reader closed");
    let _ = std::fs::remove_dir_all(dir);
}

/// Where `item` is on screen (its top's y), if it is.
fn on_screen(app: &App, item: crate::strip::Item) -> Option<f32> {
    reader(app).visible_items(&app.images, app.canvas.h).into_iter().find(|(i, _)| *i == item).map(|(_, y)| y)
}

#[test]
fn a_promo_page_the_server_skips_leaves_the_strip_without_moving_the_place() {
    let (mut app, mut t, dir) = app("reader-skip");
    app.shot = false;
    let fake = fake::Fake::start();
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    // Chapter 1's third page is a promo page; so is chapter 2's last.
    fake.state.lock().unwrap().skip_pages.extend([(1001, 2), (1002, 2)]);
    let d = comic(1, &[6, 3]);
    // Every other page is measured as it will be (780 tall).
    for (c, n) in [(1001, 0), (1001, 1), (1001, 3), (1001, 4), (1001, 5), (1002, 0), (1002, 1)] {
        app.images.fake_size(c, n, 800, 1600);
    }
    app.open_chapter(&d, 0, 2);
    // The screen's top 200 units down the promo page, still a placeholder: page 4 is 360 down.
    if let Some(r) = &mut app.reader {
        r.pos = crate::strip::Pos { item: crate::strip::Item::Page(0, 2), off: 200.0 };
    }
    step(&mut app, &mut t);
    let before = on_screen(&app, crate::strip::Item::Page(0, 3)).expect("page 4 on screen");
    assert!((before - 360.0).abs() < 0.5, "{before}");
    assert!(until(&mut app, &mut t, 5.0, |a| a.images.skipped(1001, 2)), "the server said to skip it");
    step(&mut app, &mut t);
    assert!(app.images.failed(1001, 2).is_none(), "not a page that didn't load");
    let after = on_screen(&app, crate::strip::Item::Page(0, 3)).expect("page 4 still on screen");
    assert!((after - before).abs() < 0.5, "nothing below it moved: {before} then {after}");
    assert_ne!(reader(&app).pos.item, crate::strip::Item::Page(0, 2), "the place is no longer in it");
    assert!(dir.join("cache").join("1001").join("2.skip").is_file(), "kept on disk, not asked for again");
    // Read on to chapter 2's end, its promo page left out: chapter 2 is finished all the same.
    for _ in 0..14 {
        scroll(&mut app, &mut t, 500.0);
        std::thread::sleep(std::time::Duration::from_millis(10));
    }
    assert!(until(&mut app, &mut t, 5.0, |a| a.reported.iter().any(|(c, p)| *c == 1002 && p.done)), "chapter 2 finished: {:?}", app.reported);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_long_press_on_a_page_offers_to_hide_it_and_the_sheet_holds_every_tap() {
    let (mut app, mut t, dir) = app("reader-hide");
    nowhere(&mut app);
    let d = comic(1, &[6]);
    measure(&mut app, &d);
    app.open_chapter(&d, 0, 2);
    if let Some(r) = &mut app.reader {
        r.pos = crate::strip::Pos { item: crate::strip::Item::Page(0, 2), off: 100.0 };
    }
    step(&mut app, &mut t);
    let h = app.canvas.h;
    let at = reader(&app).pos;
    // Held on the page: the sheet, not the overlay.
    hold(&mut app, &mut t, 200.0, 300.0);
    assert_eq!(reader(&app).hide_sheet, Some((0, 2)), "the page under the finger");
    assert!(!reader(&app).overlay);
    // A tap above the sheet only closes it: no overlay, no page turn.
    tap(&mut app, &mut t, 200.0, h * 0.1);
    for _ in 0..30 {
        step(&mut app, &mut t);
    }
    let r = reader(&app);
    assert!(r.hide_sheet.is_none() && !r.overlay, "closed, and nothing under it took the tap");
    assert_eq!(r.pos, at, "the strip did not move");
    // Again, then Hide: the page leaves at once, page 4 staying where it was on screen.
    let below = on_screen(&app, crate::strip::Item::Page(0, 3)).unwrap();
    hold(&mut app, &mut t, 200.0, 300.0);
    assert!(reader(&app).hide_sheet.is_some());
    // Save picture, Read it elsewhere, Hide, Cancel: Hide is the third.
    tap(&mut app, &mut t, 200.0, h - 278.0 + 58.0 + 104.0 + 26.0);
    assert!(reader(&app).hide_sheet.is_none());
    assert!(app.images.skipped(1001, 2), "hidden");
    let moved = on_screen(&app, crate::strip::Item::Page(0, 3)).unwrap();
    assert!((moved - below).abs() < 0.5, "{below} then {moved}");
    assert!(reader(&app).undo.is_some(), "Undo offered");
    // Undo, at the bottom (a frame on, as the screen draws after the sheet goes): the page is back.
    step(&mut app, &mut t);
    tap(&mut app, &mut t, WIDTH / 2.0, h - 16.0 - 24.0);
    assert!(!app.images.skipped(1001, 2), "shown again");
    assert!(reader(&app).undo.is_none());
    assert!(!reader(&app).overlay, "the Undo took the tap, not the strip");
    let _ = std::fs::remove_dir_all(dir);
}

// Downloads: chapters kept on this phone

/// A small page picture (a flat colour), as the fake server sends.
fn png() -> Vec<u8> {
    let mut png = Vec::new();
    image::RgbaImage::from_pixel(80, 160, image::Rgba([120, 90, 160, 255])).write_to(&mut std::io::Cursor::new(&mut png), image::ImageFormat::Png).unwrap();
    png
}

/// A chapter downloaded to this phone, on disk as the line leaves one: `pages` pictures and its
/// manifest. Returns its bytes.
fn saved_on_disk(dir: &std::path::Path, series: i64, chapter: i64, number: f64, pages: u32, read: bool) -> u64 {
    let d = crate::offline::chapter_dir(dir, chapter);
    std::fs::create_dir_all(&d).unwrap();
    let p = png();
    for n in 0..pages {
        std::fs::write(d.join(n.to_string()), &p).unwrap();
    }
    let bytes = p.len() as u64 * pages as u64;
    let chapter = leaf_proto::Chapter { id: chapter, number, name: String::new(), group: None, pages, read, last_page: 0, downloaded: false, uploaded_at: 0, from: None };
    let m = crate::offline::Manifest { series, title: format!("Series {series}"), chapter, pages, skipped: vec![], bytes, saved_at: 1_700_000_000_000 + series * 1000 + number as i64, auto: false };
    std::fs::write(d.join("manifest.json"), serde_json::to_vec(&m).unwrap()).unwrap();
    bytes
}

/// An app whose data folder already holds what `fill` puts there, on a 1080 × 2340 screen, with no
/// library and a server that isn't there; its downloads read.
fn app_on(name: &str, fill: impl Fn(&std::path::Path)) -> (App, u64, PathBuf) {
    let dir = std::env::temp_dir().join(format!("leaf-flows-{name}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    fill(&dir);
    let mut app = App::new(Arc::new(TestHost(dir.clone())), 0);
    app.shot = true;
    app.st.online.off = true;
    nowhere(&mut app);
    app.resize(1080.0, 2340.0, 0.0, 0.0);
    let mut t = 1_000_000_000;
    app.frame(t);
    assert!(until(&mut app, &mut t, 5.0, |a| a.saver.scanned()), "the downloads were read");
    (app, t, dir)
}

/// Waits (real time) until `done`.
fn eventually(secs: f32, done: impl Fn() -> bool) -> bool {
    for _ in 0..(secs * 200.0) as usize {
        if done() {
            return true;
        }
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    false
}

#[test]
fn a_download_survives_the_page_cache_cleanup() {
    let dir = std::env::temp_dir().join(format!("leaf-flows-kept-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    saved_on_disk(&dir, 1, 1001, 1.0, 2, false);
    // The same chapter in the page cache, and another, both read long ago: the cleanup takes both.
    for c in [1001, 1002] {
        let cache = crate::images::chapter_dir(&dir, c);
        std::fs::create_dir_all(&cache).unwrap();
        std::fs::write(cache.join("0"), png()).unwrap();
        std::fs::write(cache.join(".used"), "1").unwrap();
    }
    crate::images::prune_cache(dir.clone(), Vec::new());
    assert!(eventually(5.0, || !crate::images::chapter_dir(&dir, 1001).exists() && !crate::images::chapter_dir(&dir, 1002).exists()), "the cache was trimmed");
    let kept = crate::offline::chapter_dir(&dir, 1001);
    assert!(kept.join("0").is_file() && kept.join("1").is_file() && kept.join("manifest.json").is_file(), "the download is all there");
    let saver = crate::offline::Saver::with_timing(dir.clone(), crate::offline::quick());
    assert!(eventually(5.0, || saver.scanned()));
    assert_eq!(saver.state(1001), crate::offline::Kept::Saved);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn downloads_wait_their_turn_survive_a_restart_and_resume_where_they_stopped() {
    let dir = std::env::temp_dir().join(format!("leaf-flows-line-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let fake = fake::Fake::start();
    {
        let mut st = fake.state.lock().unwrap();
        let mut d = comic(1, &[3, 2]);
        // The server has chapter 2 already; chapter 1 it must download first.
        d.chapters[0].downloaded = false;
        st.details.insert(1, d);
        st.counts.extend([(1001, 3), (1002, 2)]);
        // Chapter 1's second page is a scanlator's promo page.
        st.skip_pages.insert((1001, 1));
    }
    let chapters = comic(1, &[3, 2]).chapters;
    // Asked for with no server: they wait in line, kept on disk.
    let first = crate::offline::Saver::with_timing(dir.clone(), crate::offline::quick());
    assert!(eventually(5.0, || first.scanned()));
    assert_eq!(first.add(1, "Series 1", &chapters), 2);
    assert_eq!(first.add(1, "Series 1", &chapters), 0, "asked twice, in line once");
    assert_eq!(first.state(1001), crate::offline::Kept::Waiting);
    assert!(eventually(5.0, || std::fs::read_to_string(dir.join("offline").join("queue.json")).is_ok_and(|q| q.contains("1002"))), "the line is on disk");
    // Chapter 2 was half saved when the app stopped: its first page is here.
    let part = crate::offline::chapter_dir(&dir, 1002);
    std::fs::create_dir_all(&part).unwrap();
    std::fs::write(part.join("0"), png()).unwrap();
    drop(first);
    // The app starts again, with its server.
    let saver = crate::offline::Saver::with_timing(dir.clone(), crate::offline::quick());
    saver.set_server(Some(fake.server()));
    assert!(eventually(10.0, || saver.is_saved(1001) && saver.is_saved(1002)), "both saved: {:?} {:?}", saver.state(1001), saver.state(1002));
    // Chapter 1 went through the server's own line first; its pages came after.
    assert_eq!(fake.state.lock().unwrap().queued.first(), Some(&1001));
    let hits = fake.state.lock().unwrap().hits.clone();
    let queued_at = hits.iter().position(|h| h == "POST /v1/downloads").expect("the server was asked to download it");
    let first_page = hits.iter().position(|h| h.starts_with("GET /v1/chapters/1001/pages/")).expect("its pages were fetched");
    assert!(queued_at < first_page, "{hits:?}");
    // One chapter at a time: every page of chapter 1 before any of chapter 2.
    let last_of_1 = hits.iter().rposition(|h| h.starts_with("GET /v1/chapters/1001/pages/")).unwrap();
    assert!(hits.iter().position(|h| h.starts_with("GET /v1/chapters/1002/pages/")).is_some_and(|i| i > last_of_1), "{hits:?}");
    // The promo page is left out, not a failure; the page already here wasn't fetched again.
    let m = saver.manifest(1001).unwrap();
    assert_eq!((m.pages, m.skipped.clone()), (3, vec![1]));
    assert!(crate::offline::chapter_dir(&dir, 1001).join("1.skip").is_file());
    assert_eq!(fake.hits("/v1/chapters/1002/pages/0"), 0, "resumed where it stopped");
    assert_eq!(fake.hits("/v1/chapters/1002/pages/1"), 1);
    assert!(m.bytes > 0 && saver.manifest(1002).unwrap().bytes > 0);
    assert!(eventually(5.0, || !dir.join("offline").join("queue.json").exists()), "nothing left in line");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_download_that_fails_says_so_and_goes_again_on_retry() {
    let dir = std::env::temp_dir().join(format!("leaf-flows-retry-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let fake = fake::Fake::start();
    {
        let mut st = fake.state.lock().unwrap();
        st.details.insert(1, comic(1, &[2]));
        st.counts.insert(1001, 2);
        st.fail_pages.insert(1001);
    }
    let saver = crate::offline::Saver::with_timing(dir.clone(), crate::offline::quick());
    saver.set_server(Some(fake.server()));
    saver.add(1, "Series 1", &comic(1, &[2]).chapters);
    assert!(eventually(10.0, || matches!(saver.state(1001), crate::offline::Kept::Failed(_))), "{:?}", saver.state(1001));
    assert_eq!(saver.running().failed, 1);
    fake.state.lock().unwrap().fail_pages.clear();
    saver.retry(&[]);
    assert!(eventually(10.0, || saver.is_saved(1001)));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn reading_a_downloaded_chapter_asks_the_server_nothing() {
    let (mut app, mut t, dir) = app_on("offline-read", |d| {
        saved_on_disk(d, 1, 1001, 1.0, 3, false);
    });
    // A server that answers, and counts what it is asked.
    let fake = fake::Fake::start();
    app.server = Some(fake.server());
    app.images.set_server(app.server.clone());
    // The series as listed, its length not known yet.
    let d = comic(1, &[0]);
    app.open_chapter(&d, 0, 0);
    assert_eq!(reader(&app).count(0), Some(3), "its length is the download's");
    assert!(until(&mut app, &mut t, 5.0, |a| (0..3).all(|n| a.images.size(1001, n).is_some())), "the pages came from this phone");
    assert_eq!(fake.state.lock().unwrap().hits, Vec::<String>::new(), "no request at all");
    let _ = std::fs::remove_dir_all(dir);
}

/// A finger put down at `from` and moved by `by` in `n` steps, then lifted.
fn slide(app: &mut App, t: &mut u64, from: (f32, f32), by: (f32, f32), n: u64) {
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    app.touch(Touch { id: 1, phase: Phase::Down, x: x0 + from.0 * u, y: from.1 * u, t_ns: *t });
    step(app, t);
    for i in 1..=n {
        let f = i as f32 / n as f32;
        app.touch(Touch { id: 1, phase: Phase::Move, x: x0 + (from.0 + by.0 * f) * u, y: (from.1 + by.1 * f) * u, t_ns: *t });
        step(app, t);
    }
    app.touch(Touch { id: 1, phase: Phase::Up, x: x0 + (from.0 + by.0) * u, y: (from.1 + by.1) * u, t_ns: *t });
    step(app, t);
}

#[test]
fn a_swipe_from_the_phones_edges_never_moves_the_strip() {
    let (mut app, mut t, dir) = app("edge-swipe");
    let d = comic(1, &[8]);
    for n in 0..8 {
        app.images.fake_size(1001, n, 800, 1200);
    }
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    let h = app.canvas.h;
    let at = |a: &App| a.reader.as_ref().map(|r| r.pos).unwrap();
    let before = at(&app);
    // Up from the gesture strip at the bottom (to go home).
    slide(&mut app, &mut t, (200.0, h - 6.0), (0.0, -400.0), 12);
    for _ in 0..30 {
        step(&mut app, &mut t);
    }
    assert_eq!(at(&app), before, "the page stays where it was");
    assert!(app.reader.as_ref().is_some_and(|r| !r.overlay), "and no overlay came up");
    // The same swipe from the middle reads on.
    slide(&mut app, &mut t, (200.0, h / 2.0 + 200.0), (0.0, -400.0), 12);
    for _ in 0..30 {
        step(&mut app, &mut t);
    }
    let read_on = at(&app);
    assert_ne!(read_on, before);
    // Down from the top edge (the shade): it stays.
    slide(&mut app, &mut t, (200.0, 6.0), (0.0, 400.0), 12);
    for _ in 0..30 {
        step(&mut app, &mut t);
    }
    assert_eq!(at(&app), read_on, "the shade's swipe leaves it too");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_phones_bars_show_with_the_overlay_and_hide_with_it() {
    let (mut app, mut t, dir) = app("overlay-bars");
    let d = comic(1, &[3]);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    assert_eq!(bars_last(&app), Some(true), "reading, the time and the battery are hidden");
    tap(&mut app, &mut t, 200.0, 400.0);
    assert!(app.reader.as_ref().is_some_and(|r| r.overlay));
    assert_eq!(bars_last(&app), Some(false), "the overlay brings them");
    tap(&mut app, &mut t, 200.0, 400.0);
    assert!(app.reader.as_ref().is_some_and(|r| !r.overlay));
    assert_eq!(bars_last(&app), Some(true), "and takes them away");
    let asked = BARS.lock().unwrap().iter().filter(|(d, _)| *d == app.data).count();
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert_eq!(BARS.lock().unwrap().iter().filter(|(d, _)| *d == app.data).count(), asked, "the phone is asked once a change, not every frame");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_series_followed_twice_is_merged_into_the_one_read_further() {
    let (mut app, mut t, dir) = app("dupes");
    let fake = fake::Fake::start();
    app.shot = false;
    app.server = Some(fake.server());
    // Series 2 is read further than series 1: it is the one kept. The server's library says so.
    if let Some(l) = &mut app.library.data {
        l[1].read_upto = Some(8.0);
        for sr in l.iter() {
            fake.state.lock().unwrap().details.insert(sr.id, leaf_proto::SeriesDetail { series: sr.clone(), description: None, chapters: vec![] });
        }
    }
    app.duplicates.data = Some(vec![[1, 2]]);
    app.st.space.tab = crate::space::RECENT;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    app.st.space.dupes = true;
    step(&mut app, &mut t);
    // The sheet: its head 104, the two rows 120 and 8, then Merge at the left.
    let top = app.canvas.h - app.canvas.inset_bottom - (104.0 + 196.0 + 8.0);
    tap(&mut app, &mut t, 100.0, top + 104.0 + 128.0 + 22.0);
    assert!(until(&mut app, &mut t, 5.0, |_| fake.hits("/v1/series/2/merge") == 1), "{:?}", fake.state.lock().unwrap().hits);
    assert_eq!(app.duplicates.data, Some(vec![]), "the pair is gone at once");
    assert!(!app.st.space.dupes, "and the sheet with it");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn auto_downloads_keep_the_series_read_lately_and_swap_read_chapters_for_newer_ones() {
    let (mut app, mut t, dir) = app("auto-downloads");
    let fake = fake::Fake::start();
    app.shot = false;
    app.server = Some(fake.server());
    app.st.online.reach = Some(true);
    let now = crate::shelf::now_ms();
    // Series 2: chapters 1 to 8 read yesterday. Series 3: read far, long ago (its last read in 2023).
    let mut d = comic(2, &[3; 20]);
    for c in &mut d.chapters {
        c.read = c.number <= 8.0;
    }
    d.series.read_upto = Some(8.0);
    d.series.latest = Some(20.0);
    let mut old = comic(3, &[3; 20]);
    old.series.read_upto = Some(15.0);
    old.series.latest = Some(20.0);
    for c in &mut old.chapters {
        c.id += 100;
    }
    {
        let mut st = fake.state.lock().unwrap();
        st.details.insert(2, d.clone());
        st.details.insert(3, old);
        st.history = (1..=8).map(|n| leaf_proto::HistoryRead { series: 2, number: n as f64, at: now - 86_400_000 }).collect();
    }
    let kept = |app: &App, id: i64| !matches!(app.saver.state(id), crate::offline::Kept::None);
    for _ in 0..30 {
        step(&mut app, &mut t);
    }
    assert!(!kept(&app, 1009), "off until turned on");
    app.prefs.smart = crate::smart::SmartPrefs { on: true, per_series: 3, wifi_only: false, ..Default::default() };
    app.smart_now = true;
    assert!(until(&mut app, &mut t, 5.0, |a| kept(a, 1009) && kept(a, 1010) && kept(a, 1011)), "chapters 9 to 11 in the line");
    assert!(!kept(&app, 1012) && !kept(&app, 1008), "three, none read");
    assert!(!(1101..=1120).any(|id| kept(&app, id)), "not the one slowed down on");
    // 9 and 10 read since: tonight they go and 12 and 13 come.
    {
        let mut st = fake.state.lock().unwrap();
        let s2 = st.details.get_mut(&2).unwrap();
        s2.series.read_upto = Some(10.0);
        for c in &mut s2.chapters {
            c.read = c.number <= 10.0;
        }
    }
    app.smart_now = true;
    app.smart_at = 0;
    let swapped = until(&mut app, &mut t, 5.0, |a| !kept(a, 1009) && !kept(a, 1010) && kept(a, 1012) && kept(a, 1013));
    assert!(swapped, "read ones swapped for newer ones: {:?} {:?}", (1009..=1014).map(|id| app.saver.state(id)).collect::<Vec<_>>(), crate::smart::last_night(&app.data));
    assert!(kept(&app, 1011));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_cover_opens_full_screen_and_two_fingers_zoom_it() {
    let (mut app, mut t, dir) = app("zoom");
    app.series.insert(50, loaded(detail(50, 10)));
    app.push(Route::Series(50));
    // The cover, as if fetched: 400 x 600.
    let of = crate::images::CoverOf::Series(50);
    std::fs::create_dir_all(app.data.join("covers")).unwrap();
    let mut png = Vec::new();
    image::RgbaImage::from_pixel(400, 600, image::Rgba([200, 80, 60, 255])).write_to(&mut std::io::Cursor::new(&mut png), image::ImageFormat::Png).unwrap();
    std::fs::write(of.file(&app.data), &png).unwrap();
    assert!(until(&mut app, &mut t, 5.0, |a| a.canvas.has_image(&of.key())), "the cover is in");
    // The cover sits under the top row, in the middle.
    let cover_y = app.canvas.inset_top + 56.0 + 6.0 + 100.0;
    tap(&mut app, &mut t, WIDTH / 2.0, cover_y);
    assert!(app.st.series.zoom.is_some(), "a tap on the cover opens it");
    assert!(until(&mut app, &mut t, 5.0, |a| a.canvas.has_image(&of.full_key())), "at its own size");
    // Two fingers spread apart: it zooms in.
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    let at = |x: f32, y: f32| (x0 + x * u, y * u);
    let (cx_, cy_) = (WIDTH / 2.0, app.canvas.h / 2.0);
    let (a, b) = (at(cx_ - 30.0, cy_), at(cx_ + 30.0, cy_));
    app.touch(Touch { id: 1, phase: Phase::Down, x: a.0, y: a.1, t_ns: t });
    app.touch(Touch { id: 2, phase: Phase::Down, x: b.0, y: b.1, t_ns: t });
    step(&mut app, &mut t);
    for k in 1..=10 {
        let d = 30.0 + 6.0 * k as f32;
        let (a, b) = (at(cx_ - d, cy_), at(cx_ + d, cy_));
        app.touch(Touch { id: 1, phase: Phase::Move, x: a.0, y: a.1, t_ns: t });
        app.touch(Touch { id: 2, phase: Phase::Move, x: b.0, y: b.1, t_ns: t });
        step(&mut app, &mut t);
    }
    let z = app.st.series.zoom.as_ref().unwrap().z;
    assert!((z - 3.0).abs() < 0.05, "60 apart to 180: three times, {z}");
    app.touch(Touch { id: 2, phase: Phase::Up, x: b.0, y: b.1, t_ns: t });
    app.touch(Touch { id: 1, phase: Phase::Up, x: a.0, y: a.1, t_ns: t });
    step(&mut app, &mut t);
    assert!(app.st.series.zoom.is_some(), "lifting the fingers is not a tap that closes it");
    assert!(app.back());
    assert!(app.st.series.zoom.is_none() && app.route() == &Route::Series(50), "Back puts it away, the page stays");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_pick_opens_with_what_it_knows_before_the_server_answers() {
    let (mut app, mut t, dir) = app("pick-now");
    let mut rec = picks(1, None).top.remove(0);
    rec.description = Some("A hunter wakes up ten years in the past.".into());
    app.open_pick(&rec);
    step(&mut app, &mut t);
    let id = -rec.hits[0].manga_id;
    assert_eq!(app.route(), &Route::Series(id));
    let p = &app.previews[&id];
    assert_eq!(p.stand_in(id).title, "Pick 1", "the title shows at once");
    assert_eq!(p.about.as_deref(), Some("A hunter wakes up ten years in the past."), "and AniList's description");
    assert_eq!(p.stand_in(id).status, "ongoing");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_place_moves_only_down_the_strip() {
    let (mut app, mut t, dir) = app("place-forward");
    app.shot = false;
    let d = comic(1, &[20]);
    measure(&mut app, &d);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    for _ in 0..8 {
        scroll(&mut app, &mut t, 400.0);
    }
    t += 3_000_000_000;
    step(&mut app, &mut t);
    let far = *app.places.get(1).expect("a place kept");
    assert!(far.page >= 3, "{far:?}");
    let told = app.reported.last().copied();
    // Back up two pages to look at something, a while: the place stays, and so does the server's.
    scroll(&mut app, &mut t, -1600.0);
    t += 3_000_000_000;
    step(&mut app, &mut t);
    assert!(app.places.get(1).is_some_and(|p| p.same_spot(&far)), "{:?} after {far:?}", app.places.get(1));
    assert_eq!(app.reported.last().copied(), told, "no page behind it is sent");
    // Closed up there: still where reading got to.
    app.pop();
    assert!(app.places.get(1).is_some_and(|p| p.same_spot(&far)), "{:?} after {far:?}", app.places.get(1));
    // Reading on past it moves it again.
    app.open_chapter(&d, 0, far.page);
    step(&mut app, &mut t);
    for _ in 0..4 {
        scroll(&mut app, &mut t, 400.0);
    }
    t += 3_000_000_000;
    step(&mut app, &mut t);
    assert!(app.places.get(1).is_some_and(|p| p.page > far.page), "{:?} after {far:?}", app.places.get(1));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_swipe_home_over_the_brightness_slider_leaves_it_alone() {
    let (mut app, mut t, dir) = app("dim-swipe");
    let d = comic(1, &[4]);
    app.open_chapter(&d, 0, 0);
    step(&mut app, &mut t);
    app.reader.as_mut().unwrap().overlay = true;
    step(&mut app, &mut t);
    let (h, inset) = (app.canvas.h, app.canvas.inset_bottom);
    let slider_y = h - inset - 84.0;
    let before = app.prefs.dim;
    // Up from the phone's gesture strip, across the slider, a little to the side as thumbs go.
    slide(&mut app, &mut t, (300.0, h - 4.0), (-30.0, -260.0), 12);
    assert_eq!(app.prefs.dim, before, "the swipe was the phone's");
    // Up from the slider's own row: still not a brightness change.
    if let Some(r) = app.reader.as_mut() {
        r.overlay = true;
    }
    step(&mut app, &mut t);
    slide(&mut app, &mut t, (300.0, slider_y + 6.0), (-20.0, -200.0), 12);
    assert_eq!(app.prefs.dim, before, "up is not along the slider");
    // Along it: it sets the brightness.
    if let Some(r) = app.reader.as_mut() {
        r.overlay = true;
    }
    step(&mut app, &mut t);
    slide(&mut app, &mut t, (300.0, slider_y), (-120.0, 4.0), 8);
    assert!(app.prefs.dim > before, "dragged left along it, darker: {} after {before}", app.prefs.dim);
    let _ = std::fs::remove_dir_all(dir);
}

/// A book on this app's shelf: its file in `books/`, its row, and one highlight.
fn shelve_book(app: &mut App, t: &mut u64, file: &str, title: &str) -> i64 {
    std::fs::write(app.data.join("books").join(file), format!("the words of {title}")).unwrap();
    let book = crate::shelf::Book {
        id: 0,
        kind: crate::shelf::Kind::Txt,
        title: title.into(),
        author: String::new(),
        file: file.into(),
        added_ms: 1,
        opened_ms: 0,
        place: Default::default(),
        progress: 0.0,
        cpm: 0.0,
        pages: 0,
        has_cover: false,
        chapter: String::new(),
        chars: 0,
    };
    let before = app.shelf.books.len();
    app.shelf.send(crate::shelf::Op::Add { import: 0, book, cover: None });
    assert!(until(app, t, 5.0, |a| a.shelf.books.len() > before), "added");
    let id = app.shelf.books.iter().find(|b| b.title == title).unwrap().id;
    let p = crate::shelf::Place { section: 0, block: 1, byte: 0 };
    let h = crate::shelf::Highlight { id: 0, book: id, from: p, to: crate::shelf::Place { byte: 5, ..p }, text: "words".into(), colour: 0, note: "kept".into(), chapter: String::new(), created_ms: 1, due_ms: 1, interval_d: 0, retired: false };
    app.shelf.send(crate::shelf::Op::AddHighlight(h));
    assert!(until(app, t, 5.0, |a| a.shelf.highlights.iter().any(|h| h.book == id)), "highlighted");
    id
}

#[test]
fn books_copied_from_one_phone_come_back_on_a_new_one_and_never_the_other_way() {
    let fake = fake::Fake::start();
    // The first phone: a book and a highlight, copied once the server has answered.
    let (mut a, mut t, dir_a) = app("books-a");
    a.shot = false;
    a.server = Some(fake.server());
    assert!(until(&mut a, &mut t, 5.0, |a| a.shelf.loaded));
    shelve_book(&mut a, &mut t, "1-Dune.txt", "Dune");
    a.st.online.reach = Some(true);
    assert!(until(&mut a, &mut t, 10.0, |a| a.books_copied.at_ms > 1), "the day's copy made: {:?}", a.booksync.error);
    {
        let st = fake.state.lock().unwrap();
        let kept: Vec<_> = st.phone.keys().cloned().collect();
        assert_eq!(kept, vec![("books".to_string(), "1-Dune.txt".to_string()), ("shelf".to_string(), "shelf.db".to_string())]);
    }
    // A new phone with a book of its own: it finds the copy and sends nothing over it.
    let (mut b, mut tb, dir_b) = app("books-b");
    b.shot = false;
    b.server = Some(fake.server());
    assert!(until(&mut b, &mut tb, 5.0, |b| b.shelf.loaded));
    shelve_book(&mut b, &mut tb, "2-Emma.txt", "Emma");
    let shelf_before = fake.state.lock().unwrap().phone[&("shelf".to_string(), "shelf.db".to_string())].clone();
    b.st.online.reach = Some(true);
    assert!(until(&mut b, &mut tb, 10.0, |b| b.booksync.found.is_some()), "found: {:?}", b.booksync.error);
    assert_eq!(fake.state.lock().unwrap().phone[&("shelf".to_string(), "shelf.db".to_string())], shelf_before, "the first phone's copy stands");
    assert!(!fake.state.lock().unwrap().phone.contains_key(&("books".to_string(), "2-Emma.txt".to_string())));
    // Restore: asked twice, as Emma is replaced; then Dune, its highlight and its file are here.
    b.restore_books();
    assert!(b.restore_asked && !b.booksync.busy(), "the first tap only asks");
    b.restore_books();
    assert!(until(&mut b, &mut tb, 10.0, |b| b.shelf.books.iter().any(|x| x.title == "Dune")), "restored: {:?}", b.booksync.error);
    assert_eq!(b.shelf.books.iter().map(|x| x.title.as_str()).collect::<Vec<_>>(), vec!["Dune"]);
    assert!(b.shelf.highlights.iter().any(|h| h.note == "kept"));
    assert_eq!(std::fs::read_to_string(b.data.join("books").join("1-Dune.txt")).unwrap(), "the words of Dune");
    // From then on this phone's copies are the ones kept.
    assert!(until(&mut b, &mut tb, 10.0, |b| b.books_copied.at_ms > 1), "copied after the restore");
    let _ = std::fs::remove_dir_all(dir_a);
    let _ = std::fs::remove_dir_all(dir_b);
}

#[test]
fn a_downloaded_chapter_reads_beside_a_server_that_hangs() {
    let (mut app, mut t, dir) = app_on("offline-hang", |d| {
        saved_on_disk(d, 1, 1002, 2.0, 3, false);
    });
    // A server that takes requests and never answers: every request worker is held by it.
    let listener = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    app.server = Some(crate::net::Server { base: format!("http://{}", listener.local_addr().unwrap()), token: None, alt: None });
    app.images.set_server(app.server.clone());
    for _ in 0..4 {
        app.ask(crate::net::Job::Library);
    }
    // Chapter 1 is read from the server; chapter 2, below it, is on this phone.
    let d = comic(1, &[2, 0]);
    app.open_chapter(&d, 0, 0);
    if let Some(r) = &mut app.reader {
        r.pos = crate::strip::Pos { item: crate::strip::Item::Head(1), off: 0.0 };
    }
    assert!(until(&mut app, &mut t, 2.0, |a| a.reader.as_ref().is_some_and(|r| r.count(1) == Some(3))), "its length is the download's");
    assert!(until(&mut app, &mut t, 5.0, |a| (0..3).all(|n| a.images.size(1002, n).is_some())), "and its pages come from this phone");
    drop(listener);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_series_only_webtoon_has_can_be_watched_for_another_source() {
    let (mut app, mut t, dir) = app("watch");
    let fake = fake::Fake::start();
    app.server = Some(fake.server());
    app.shot = false;
    app.series.insert(1, loaded(detail(1, 10)));
    app.watch.insert(1, false);
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let y0 = first_row(&app);
    // No paid row: the watch row is first; Watch at its right.
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 30.0, y0 + 28.0);
    assert_eq!(app.watch.get(&1), Some(&true), "watching at once");
    assert_eq!(app.route(), &Route::Series(1), "no chapter opened");
    assert!(until(&mut app, &mut t, 5.0, |_| fake.hits("/v1/series/1/watch") == 1), "the server is told: {:?}", fake.state.lock().unwrap().hits);
    // The chapters come after it.
    tap(&mut app, &mut t, 200.0, y0 + 56.0 + crate::series::ROW_H / 2.0);
    assert_eq!(app.route(), &Route::Reader);
    let _ = std::fs::remove_dir_all(dir);
}

/// Where Downloads' first series row starts: under the tabs (104), the size line (12 + 36) and 4.
const DOWNLOADS_ROW: f32 = 104.0 + 12.0 + 36.0 + 4.0;

#[test]
fn downloads_show_and_read_with_the_server_down() {
    let (mut app, mut t, dir) = app_on("offline-list", |d| {
        saved_on_disk(d, 5, 5001, 1.0, 2, true);
        saved_on_disk(d, 5, 5002, 2.0, 2, false);
        saved_on_disk(d, 6, 6001, 1.0, 1, false);
    });
    app.library = Default::default();
    app.st.space.tab = crate::space::DOWNLOADS;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // Two series, the one saved to last first, from the folder alone.
    let groups = app.saver.groups();
    assert_eq!(groups.iter().map(|g| (g.series, g.chapters)).collect::<Vec<_>>(), vec![(6, 1), (5, 2)]);
    tap(&mut app, &mut t, 200.0, DOWNLOADS_ROW + crate::space::ROW_H + 40.0);
    assert_eq!(app.route(), &Route::Saved(5), "the row opened its series' downloads");
    step(&mut app, &mut t);
    // Newest first: chapter 2's row, under the top (60) and the line (8 + its height + 14).
    let line = crate::draw::Text::new(crate::theme::ty::UI, crate::theme::INK).lh();
    tap(&mut app, &mut t, 150.0, 60.0 + 8.0 + line + 14.0 + 35.0);
    assert_eq!(app.route(), &Route::Reader);
    let r = reader(&app);
    assert_eq!((r.series, r.chapters.iter().map(|c| c.id).collect::<Vec<_>>()), (5, vec![5001, 5002]), "the saved chapters, read offline");
    assert!(matches!(r.pos.item, crate::strip::Item::Head(1)), "{:?}", r.pos);
    assert!(until(&mut app, &mut t, 5.0, |a| (0..2).all(|n| a.images.size(5002, n).is_some())));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn selected_downloads_are_deleted_and_nothing_else() {
    let mut sizes = std::collections::HashMap::new();
    let (mut app, mut t, dir) = app_on("delete", |d| {
        saved_on_disk(d, 5, 5001, 1.0, 2, true);
        saved_on_disk(d, 5, 5002, 2.0, 3, false);
        saved_on_disk(d, 6, 6001, 1.0, 1, false);
        saved_on_disk(d, 7, 7001, 1.0, 1, true);
    });
    for id in [5001, 5002, 6001, 7001] {
        sizes.insert(id, app.saver.manifest(id).unwrap().bytes);
    }
    app.st.space.tab = crate::space::DOWNLOADS;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    // Rows: 7, 6, 5. A long press selects series 7; a tap adds 5.
    let row = crate::space::ROW_H;
    hold(&mut app, &mut t, 200.0, DOWNLOADS_ROW + row / 2.0);
    assert_eq!(app.route(), &Route::Space, "the long press opened nothing");
    tap(&mut app, &mut t, 200.0, DOWNLOADS_ROW + 2.0 * row + row / 2.0);
    assert_eq!(app.st.space.select.clone().unwrap().into_iter().collect::<Vec<_>>(), vec![5, 7]);
    // "Delete read", the bar's second key: only the read chapters of those two.
    let h = app.canvas.h;
    let key_y = h - crate::saved::BAR_H + 12.0 + 25.0;
    let kw = (WIDTH - 2.0 * crate::theme::PAD - 8.0) / 2.0;
    tap(&mut app, &mut t, crate::theme::PAD + kw + 8.0 + kw / 2.0, key_y);
    let mut asked = app.st.space.confirm.clone().expect("the confirm");
    asked.sort();
    assert_eq!(asked, vec![5001, 7001]);
    // Cancel, then the whole of both with Delete 2.
    app.st.space.confirm = None;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, crate::theme::PAD + kw / 2.0, key_y);
    let mut asked = app.st.space.confirm.clone().expect("the confirm");
    asked.sort();
    assert_eq!(asked, vec![5001, 5002, 7001]);
    // What the confirm's Delete does (its key is tapped in the test after this one).
    app.st.space.confirm = None;
    let (n, freed) = app.saver.delete(&asked);
    assert_eq!((n, freed), (3, sizes[&5001] + sizes[&5002] + sizes[&7001]));
    assert!(eventually(5.0, || [5001, 5002, 7001].iter().all(|c| !crate::offline::chapter_dir(&dir, *c).exists())), "their folders are gone");
    assert!(crate::offline::chapter_dir(&dir, 6001).join("manifest.json").is_file(), "the other stays");
    assert_eq!(app.saver.groups().iter().map(|g| g.series).collect::<Vec<_>>(), vec![6]);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_confirm_deletes_and_the_select_bars_hold_their_taps() {
    let (mut app, mut t, dir) = app_on("delete-bar", |d| {
        // Enough rows to lie under the bar at the bottom.
        for s in 1..=30 {
            saved_on_disk(d, s, s * 1000 + 1, 1.0, 1, false);
        }
    });
    app.st.space.tab = crate::space::DOWNLOADS;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    app.st.space.select = Some([30].into_iter().collect());
    step(&mut app, &mut t);
    let h = app.canvas.h;
    // Just above the bar's keys, inside the bar: a row lies under it, and is not toggled.
    let bar_top = h - crate::saved::BAR_H;
    tap(&mut app, &mut t, 200.0, bar_top + 4.0);
    assert_eq!(app.st.space.select.clone().unwrap().len(), 1, "the row under the bar took no tap");
    assert_eq!(app.route(), &Route::Space);
    // Delete 1, then the confirm's Delete (right half of its keys).
    tap(&mut app, &mut t, crate::theme::PAD + 40.0, bar_top + 12.0 + 25.0);
    assert_eq!(app.st.space.confirm, Some(vec![30001]));
    step(&mut app, &mut t);
    let w = WIDTH - 48.0;
    let bt = crate::draw::Text::new(crate::theme::ty::UI, crate::theme::INK2).line(1.45);
    let bytes = app.saver.manifest(30001).unwrap().bytes;
    let body = format!("That frees {} on this phone. Your server keeps its own copies as before; download them again any time.", crate::space::size_words(bytes));
    let bh = app.canvas.para_h(&body, w - 40.0, bt, 6);
    let ch = 22.0 + 24.0 + 10.0 + bh + 22.0 + 44.0 + 20.0;
    let by = (h - ch) / 2.0 + ch - 20.0 - 44.0;
    tap(&mut app, &mut t, 24.0 + w - 20.0 - 30.0, by + 22.0);
    assert!(!app.saver.is_saved(30001), "deleted");
    assert_eq!(app.st.space.select, None, "selecting is done");
    assert_eq!(app.saver.groups().len(), 29);
    // A series' own downloads: the same bar holds its taps from the rows under it.
    app.push(Route::Saved(29));
    step(&mut app, &mut t);
    app.st.saved.select = Some(std::collections::BTreeSet::new());
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 200.0, bar_top + 4.0);
    assert_eq!(app.route(), &Route::Saved(29));
    assert!(app.st.saved.select.as_ref().is_some_and(|s| s.is_empty()));
    let _ = std::fs::remove_dir_all(dir);
}

// Search, previews and picks

/// An app on a fake server that writes (not a screenshot), with Search open and its field focused.
fn searching(name: &str, fake: &fake::Fake) -> (App, u64, PathBuf) {
    let (mut app, mut t, dir) = app(name);
    app.shot = false;
    app.server = Some(fake.server());
    app.reset_to(Route::Search);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert!(app.focus.is("search"), "the field takes the keyboard");
    (app, t, dir)
}

/// The keyboard sends the field's whole text (Android's input state), then the typing pauses.
fn type_words(app: &mut App, t: &mut u64, words: &str) {
    app.set_text(words);
    step(app, t);
}

#[test]
fn the_field_still_takes_typing_after_nothing_was_found() {
    let fake = fake::Fake::start();
    fake.state.lock().unwrap().meant = Some("The Awakening Contract".into());
    let (mut app, mut t, dir) = searching("search-type", &fake);
    type_words(&mut app, &mut t, "aweking contract");
    assert!(until(&mut app, &mut t, 5.0, |a| matches!(&a.st.search.results, Some(Ok(l)) if l.is_empty()) && !a.st.search.more), "nothing found");
    assert!(until(&mut app, &mut t, 5.0, |a| a.st.search.meant().is_some()), "AniList was asked what it meant");
    step(&mut app, &mut t);
    // The empty state and its keys are up: typing goes on reaching the field.
    for words in ["aweking contrac", "aweking contra", "awakening contra"] {
        type_words(&mut app, &mut t, words);
        assert!(app.focus.is("search"), "the field kept the keyboard");
        assert_eq!(app.st.search.query, words);
    }
    // Enter searches and lets the keyboard go; text the keyboard still sends after that (some
    // keep it up) reaches the field again, rather than nowhere.
    app.done_typing();
    step(&mut app, &mut t);
    type_words(&mut app, &mut t, "awakening contract");
    assert!(app.focus.is("search"), "focused again by what was typed");
    assert_eq!(app.st.search.query, "awakening contract");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn did_you_mean_searches_what_it_offers() {
    let fake = fake::Fake::start();
    fake.state.lock().unwrap().meant = Some("The Awakening Contract".into());
    let (mut app, mut t, dir) = searching("search-meant", &fake);
    type_words(&mut app, &mut t, "aweking contract");
    assert!(until(&mut app, &mut t, 5.0, |a| a.st.search.meant() == Some("The Awakening Contract")));
    let asked = fake.hits("/v1/search/suggest?q=aweking+contract");
    assert_eq!(asked, 1, "AniList asked once");
    // The line sits under the notice: find it by tapping down the page until the search changes.
    let mut y = 120.0;
    while app.st.search.asked.as_deref() == Some("aweking contract") && y < 500.0 {
        tap(&mut app, &mut t, WIDTH / 2.0, y);
        y += 8.0;
    }
    assert_eq!(app.st.search.asked.as_deref(), Some("The Awakening Contract"), "the title it offered, searched");
    assert_eq!(app.st.search.query, "The Awakening Contract", "and in the field");
    assert_eq!(app.route(), &Route::Search, "nothing else under it took the tap");
    let _ = std::fs::remove_dir_all(dir);
}

/// A title the fake finds: entry 77 previews with chapters 1–5 (ids 7701…); following it makes
/// series 9, whose chapters (ids 9001…) are another entry's.
fn awakening(fake: &fake::Fake) {
    let mut st = fake.state.lock().unwrap();
    st.found = vec![leaf_proto::Candidate { title: "The Awakening Contract".into(), cover_of: Some(77), hits: vec![leaf_proto::Hit { manga_id: 77, source: "A".into() }, leaf_proto::Hit { manga_id: 78, source: "B".into() }], followed: None, paid: None }];
    let mut d = comic(0, &[20; 5]);
    d.series.title = "The Awakening Contract".into();
    for c in &mut d.chapters {
        c.id += 6700;
    }
    d.series.read_upto = None;
    d.series.last_read_at = 0;
    st.preview = Some(d.clone());
    let mut f = d;
    f.series.id = 9;
    for c in &mut f.chapters {
        c.id += 9000 - 7700;
    }
    st.follow_as = Some(f);
}

#[test]
fn a_search_result_opens_a_preview_that_adds_nothing_until_a_download() {
    let fake = fake::Fake::start();
    awakening(&fake);
    let (mut app, mut t, dir) = searching("preview-get", &fake);
    let before = app.library.data.as_ref().map(|l| l.len());
    type_words(&mut app, &mut t, "awakening contract");
    assert!(until(&mut app, &mut t, 5.0, |a| matches!(&a.st.search.results, Some(Ok(l)) if l.len() == 1) && !a.st.search.more));
    // The row opens the title's page: a preview, under its first entry.
    tap(&mut app, &mut t, 200.0, 60.0 + 8.0 + 26.0 + 54.0);
    assert_eq!(app.route(), &Route::Series(-77));
    assert!(until(&mut app, &mut t, 5.0, |a| a.series.get(&-77).is_some_and(|l| l.data.as_ref().is_some_and(|d| d.chapters.len() == 5))));
    assert!(fake.hits("/v1/preview?manga_id=77,78") >= 1, "its entries, in order");
    assert!(fake.state.lock().unwrap().follows.is_empty(), "opening it added nothing");
    assert_eq!(app.library.data.as_ref().map(|l| l.len()), before);
    // The download key beside Follow, then "The next 5 chapters".
    tap(&mut app, &mut t, WIDTH - 6.0 - 88.0 + 22.0, 28.0);
    assert!(app.st.series.download, "the download choices");
    let top = app.canvas.h - (76.0 + 52.0 * 4.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 52.0 * 2.0 + 26.0);
    // Added now, and its page is the series' own; the chapters go by number into the line.
    assert!(until(&mut app, &mut t, 5.0, |a| a.route() == &Route::Series(9)), "the page became the series': {:?}", app.route());
    let f = fake.state.lock().unwrap().follows.clone();
    assert_eq!(f.iter().map(|f| f.manga_ids.clone()).collect::<Vec<_>>(), vec![vec![77, 78]], "added once, with its entries");
    assert!(until(&mut app, &mut t, 5.0, |a| (9001..=9005).all(|c| a.saver.state(c) != crate::offline::Kept::None)), "the series' own chapters are in the line");
    assert!(app.saver.series_ids().contains(&9));
    assert!(!app.previews.contains_key(&-77));
    let _ = app.saver.delete(&(9001..=9005).collect::<Vec<_>>());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_preview_followed_is_added_with_its_bell_on() {
    let fake = fake::Fake::start();
    awakening(&fake);
    let (mut app, mut t, dir) = searching("preview-follow", &fake);
    app.open_preview("The Awakening Contract", &fake.state.lock().unwrap().found[0].hits.clone(), None);
    assert!(until(&mut app, &mut t, 5.0, |a| a.series.get(&-77).is_some_and(|l| l.data.is_some())));
    // Follow: the pill left of the download key.
    let ft = crate::draw::Text::new(13.5, crate::theme::INK).medium();
    let fw = app.canvas.measure("Follow", ft) + 44.0;
    tap(&mut app, &mut t, WIDTH - 6.0 - 88.0 - 4.0 - fw / 2.0, 28.0);
    assert!(until(&mut app, &mut t, 5.0, |a| a.route() == &Route::Series(9)));
    assert!(until(&mut app, &mut t, 5.0, |_| fake.state.lock().unwrap().bells == vec![(9, true)]), "its bell on: {:?}", fake.state.lock().unwrap().bells);
    let s = app.library.data.as_ref().and_then(|l| l.iter().find(|s| s.id == 9).cloned()).expect("in the library");
    assert!(s.bell && crate::logic::in_space(&s, false), "in My space by its bell");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn home_asks_its_top_picks_pages_ahead_two_at_a_time_and_a_tap_opens_one_whole() {
    let fake = fake::Fake::start();
    fake.state.lock().unwrap().preview = Some(comic(0, &[20; 5]));
    let (mut app, mut t, dir) = app("pick-ahead");
    app.server = Some(fake.server());
    app.recs.data = Some(picks(6, None));
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    let asked = app.series.keys().filter(|id| **id < 0).count();
    assert_eq!(asked, crate::app::PREFETCH_AT_ONCE, "two at a time, so a tap's own request never waits behind them");
    assert!(until(&mut app, &mut t, 5.0, |a| a.series.iter().filter(|(id, l)| **id < 0 && !l.loading).count() == 6), "then the rest, as each answers");
    let id = -501;
    assert_eq!(app.series[&id].data.as_ref().map(|d| d.chapters.len()), Some(5), "its chapters, ahead of any tap");
    let rec = picks(6, None).top.remove(0);
    app.open_pick(&rec);
    assert_eq!(app.route(), &Route::Series(id), "the tap opens it at once, whole");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_pick_not_in_hand_waits_for_its_page_but_never_long() {
    let (mut app, mut t, dir) = app("pick-hold");
    // A server that takes the connection and never answers.
    let quiet = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    app.server = Some(crate::net::Server { base: format!("http://{}", quiet.local_addr().unwrap()), token: None, alt: None });
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    let rec = picks(1, None).top.remove(0);
    app.open_pick(&rec);
    step(&mut app, &mut t);
    assert_eq!(app.route(), &Route::Home, "held while its page comes");
    for _ in 0..(crate::app::OPEN_HOLD_NS / 16_000_000 + 1) {
        step(&mut app, &mut t);
    }
    assert_eq!(app.route(), &Route::Series(-rec.hits[0].manga_id), "and opened with what the pick knows when it doesn't");
    drop(quiet);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_pick_tapped_opens_its_page_and_held_opens_its_sheet() {
    let (mut app, mut t, dir) = app("pick-tap");
    nowhere(&mut app);
    app.recs.data = Some(picks(6, None));
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let grid_top = app.canvas.inset_top + 56.0 + 4.0 + 412.0 + 14.0 + 32.0 + 22.5 + 14.0;
    tap(&mut app, &mut t, 60.0, grid_top + 60.0);
    assert!(until(&mut app, &mut t, 1.0, |a| a.route() == &Route::Series(-501)), "its page, a preview of its first entry");
    assert!(app.st.recs.sheet.is_none());
    assert_eq!(app.previews.get(&-501).and_then(|p| p.anilist), Some(101));
    app.pop();
    step(&mut app, &mut t);
    hold(&mut app, &mut t, 60.0, grid_top + 60.0);
    assert_eq!(app.st.recs.sheet.as_ref().map(|s| s.rec.anilist_id), Some(101), "held: the sheet");
    assert_eq!(app.route(), &Route::Home);
    let _ = std::fs::remove_dir_all(dir);
}

/// A finger put down at (x, y), moved `dy` in `steps` moves `ms` apart, then lifted.
fn pull(app: &mut App, t: &mut u64, x: f32, y: f32, dy: f32, steps: u64, ms: u64) {
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    let start = *t;
    app.touch(Touch { id: 1, phase: Phase::Down, x: x0 + x * u, y: y * u, t_ns: start });
    step(app, t);
    for i in 1..=steps {
        let f = i as f32 / steps as f32;
        app.touch(Touch { id: 1, phase: Phase::Move, x: x0 + x * u, y: (y + dy * f) * u, t_ns: start + i * ms * 1_000_000 });
        step(app, t);
    }
    // A slow pull rests before it lifts (no fling); a flick lifts at once.
    let lift = start + steps * ms * 1_000_000 + if ms >= 50 { 200_000_000 } else { 5_000_000 };
    app.touch(Touch { id: 1, phase: Phase::Up, x: x0 + x * u, y: (y + dy) * u, t_ns: lift });
    step(app, t);
}

#[test]
fn a_sheet_follows_its_grip_down_and_closes_or_springs_back() {
    let (mut app, mut t, dir) = app_with("sheet-drag", 12, 2340.0);
    nowhere(&mut app);
    app.recs.data = Some(picks(9, None));
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    let open = |app: &mut App, t: &mut u64| {
        let r = app.recs.data.as_ref().unwrap().top[0].clone();
        crate::recs::hit(app, &r, None, true);
        step(app, t);
        step(app, t);
    };
    open(&mut app, &mut t);
    let h = app.canvas.h;
    let scrolled = app.scroll().off;
    let rail = app.st.home.rail.off;
    // A short pull from the sheet's middle: it follows, then springs back and stays open.
    pull(&mut app, &mut t, 200.0, h - 150.0, 60.0, 6, 60);
    assert!(app.st.recs.sheet.is_some(), "a short pull springs back");
    for _ in 0..60 {
        step(&mut app, &mut t);
    }
    assert!(app.st.recs.sheet.is_some());
    // Mid-pull it is drawn lower, with the finger.
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    app.touch(Touch { id: 1, phase: Phase::Down, x: x0 + 200.0 * u, y: (h - 150.0) * u, t_ns: t });
    step(&mut app, &mut t);
    app.touch(Touch { id: 1, phase: Phase::Move, x: x0 + 200.0 * u, y: (h - 90.0) * u, t_ns: t + 100_000_000 });
    step(&mut app, &mut t);
    app.touch(Touch { id: 1, phase: Phase::Cancel, x: 0.0, y: 0.0, t_ns: t + 200_000_000 });
    for _ in 0..60 {
        step(&mut app, &mut t);
    }
    assert!(app.st.recs.sheet.is_some());
    // Past a third of its height, let go slowly: it closes.
    pull(&mut app, &mut t, 200.0, h - 300.0, 280.0, 8, 60);
    assert!(app.st.recs.sheet.is_none(), "pulled far enough, it closes");
    assert_eq!(app.route(), &Route::Home, "and nothing under it opened");
    assert_eq!(app.scroll().off, scrolled, "the page under it never moved");
    assert_eq!(app.st.home.rail.off, rail);
    // A quick flick down a little way closes it too.
    open(&mut app, &mut t);
    pull(&mut app, &mut t, 200.0, h - 150.0, 50.0, 3, 8);
    assert!(app.st.recs.sheet.is_none(), "flicked, it closes");
    assert_eq!(app.scroll().off, scrolled);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn an_id_given_to_another_series_lets_go_of_what_was_kept_for_the_old_one() {
    let fake = fake::Fake::start();
    let (mut app, mut t, dir) = app("reused-id");
    app.shot = false;
    app.server = Some(fake.server());
    // The phone knew 172 as Invincible Romance: its cover, its place.
    let mut old = detail(172, 3);
    old.series.title = "Invincible Romance".into();
    app.known.see(&old.series, true);
    let cover = crate::images::CoverOf::Series(172).file(&app.data);
    std::fs::create_dir_all(cover.parent().unwrap()).unwrap();
    std::fs::write(&cover, png()).unwrap();
    app.places.put(crate::places::Place { series: 172, chapter: 172_002, number: 2.0, page: 4, head: false, off: 0.0, at_ms: 1, pages: 0 });
    app.oldest_first.insert(172);
    // The server now names 172 The Awakening Contract.
    let mut new = detail(172, 3);
    new.series.title = "The Awakening Contract".into();
    new.series.added_at += 99;
    fake.state.lock().unwrap().details.insert(172, new);
    app.library.data = None;
    app.ask(crate::net::Job::Library);
    assert!(until(&mut app, &mut t, 5.0, |a| a.library.live));
    assert!(!cover.exists(), "the old cover is gone");
    assert!(app.places.get(172).is_none(), "and its place");
    assert!(!app.oldest_first.contains(&172));
    // Told once: the new one's own cover, kept from now on, stays.
    std::fs::write(&cover, png()).unwrap();
    app.ask(crate::net::Job::Library);
    step(&mut app, &mut t);
    assert!(until(&mut app, &mut t, 5.0, |a| !a.library.loading));
    assert!(cover.exists());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn home_shows_no_binge_and_no_because_rail_of_one() {
    let (mut app, mut t, dir) = app("home-rails");
    nowhere(&mut app);
    let mut r = picks(3, None);
    let one = r.top[0].clone();
    r.because = vec![leaf_proto::Because { series: 1, title: "Series 1".into(), recs: vec![one.clone()], finished: false }, leaf_proto::Because { series: 2, title: "Series 2".into(), recs: r.top.clone(), finished: false }];
    r.binge = Some(one);
    app.recs.data = Some(r);
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert_eq!(app.st.home.because.len(), 1, "only the rail of two or more");
    let _ = std::fs::remove_dir_all(dir);
}

// Out of reach: the prompt

/// The offline prompt's keys at the sheet's foot: (y, the left key's x, the right key's x).
fn prompt_keys(app: &App) -> (f32, f32, f32) {
    let x = crate::theme::PAD + 4.0;
    let bw = (WIDTH - 2.0 * x - 10.0) / 2.0;
    (app.canvas.h - app.canvas.inset_bottom - 18.0 - 24.0, x + bw / 2.0, x + bw + 10.0 + bw / 2.0)
}

#[test]
fn out_of_reach_the_prompt_shows_once_a_spell_and_opens_downloads() {
    let (mut app, mut t, dir) = app_on("offline-prompt", |d| {
        saved_on_disk(d, 5, 5001, 1.0, 2, false);
        saved_on_disk(d, 5, 5002, 2.0, 2, false);
    });
    app.st.online.off = false;
    app.reset_to(Route::Home);
    assert!(until(&mut app, &mut t, 10.0, |a| a.st.online.open), "the server out of reach: the prompt");
    assert_eq!(app.route(), &Route::Home);
    // It holds every tap: the gear under its veil opens nothing (the tap only closes it).
    tap(&mut app, &mut t, WIDTH - 6.0 - 22.0, 28.0);
    assert_eq!((app.route(), app.nav.len()), (&Route::Home, 1), "the gear under the prompt did not open Settings");
    assert!(!app.st.online.open);
    // Not again in this spell, however many asks fail.
    app.ask(crate::net::Job::Library);
    assert!(until(&mut app, &mut t, 10.0, |a| !a.library.loading));
    step(&mut app, &mut t);
    assert!(!app.st.online.open, "once a spell");
    // The server answers: a quiet word, and the next loss shows it again. Being back asks for
    // the library again, and here that ask fails: on a slow machine its answer is in before the
    // next frame and the prompt is up again by then, so what "back" closed is read before it.
    crate::online::heard(&mut app, true);
    assert!(!app.st.online.open);
    step(&mut app, &mut t);
    assert_eq!(app.toast_words(), Some("Back online"));
    // One request failing is no loss: nothing is said.
    crate::online::heard(&mut app, false);
    assert!(!app.st.online.offline(), "only a doubt");
    // Lost again soon after: not said twice within the half hour, nor is being back.
    app.toast = None;
    crate::online::lose(&mut app);
    step(&mut app, &mut t);
    assert!(app.st.online.offline() && !app.st.online.open, "said a moment ago");
    crate::online::heard(&mut app, true);
    assert_eq!(app.toast_words(), None, "back is said only when offline was");
    crate::online::forget_prompt(&mut app);
    crate::online::lose(&mut app);
    step(&mut app, &mut t);
    assert!(app.st.online.open, "lost again later: shown again");
    // Open downloads goes to My space › Downloads.
    let (y, _, right) = prompt_keys(&app);
    tap(&mut app, &mut t, right, y);
    assert!(!app.st.online.open);
    assert_eq!((app.route(), app.nav.len(), app.st.space.tab), (&Route::Space, 1, crate::space::DOWNLOADS));
    // A third spell: Not now only closes it.
    crate::online::heard(&mut app, true);
    crate::online::forget_prompt(&mut app);
    crate::online::lose(&mut app);
    step(&mut app, &mut t);
    assert!(app.st.online.open);
    let (y, left, _) = prompt_keys(&app);
    tap(&mut app, &mut t, left, y);
    assert!(!app.st.online.open);
    assert_eq!(app.route(), &Route::Space);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_request_that_fails_while_the_server_answers_is_not_offline() {
    // A chapter no source sends (a gateway's error in front of the server, with no words) said
    // "You're offline" and "Back online" over and over (the owner, 2026-12-31).
    let srv = fake::Fake::start();
    let (mut app, mut t, dir) = app_on("not-offline", |_| {});
    app.server = Some(srv.server());
    // (Before the server was set, nothing answered.)
    app.st.online = Default::default();
    srv.state.lock().unwrap().fail_counts.insert(1001);
    for i in 1..=3 {
        app.ask(crate::net::Job::PageCount(1001));
        assert!(until(&mut app, &mut t, 10.0, |_| srv.hits("/v1/ping") >= i), "the server is pinged");
        assert!(until(&mut app, &mut t, 10.0, |a| a.jobs.running() == 0));
        step(&mut app, &mut t);
        assert_ne!(app.st.online.reach, Some(false));
        assert!(!app.st.online.open && app.toast_words().is_none(), "nothing is said");
    }
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_library_that_did_not_change_is_not_sent_again() {
    let srv = fake::Fake::start();
    let d = comic(1, &[3, 3]);
    srv.state.lock().unwrap().details.insert(1, d);
    let dir = std::env::temp_dir().join(format!("leaf-unchanged-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let c = crate::net::Client::new();
    let first = c.get_since(&srv.server(), "/v1/library", None).unwrap();
    assert_eq!(c.get_since(&srv.server(), "/v1/library", Some(&first)).unwrap(), first);
    assert_eq!(srv.state.lock().unwrap().unchanged, 1);
    assert_eq!(c.get_since(&srv.server(), "/v1/library", Some(b"[]")).unwrap(), first, "an old copy is replaced");
    assert_eq!(srv.state.lock().unwrap().unchanged, 1);
}

#[test]
fn the_offline_prompt_leaves_the_reader_alone_and_says_ok_with_nothing_downloaded() {
    let (mut app, mut t, dir) = app_on("offline-reader", |d| {
        saved_on_disk(d, 5, 5001, 1.0, 2, false);
    });
    assert!(until(&mut app, &mut t, 10.0, |a| a.st.online.offline()), "the server is out of reach");
    // Reading a saved chapter when it is noticed: nothing over the strip.
    crate::saved::open(&mut app, 5, 5001);
    assert_eq!(app.route(), &Route::Reader);
    app.st.online.off = false;
    for _ in 0..5 {
        step(&mut app, &mut t);
    }
    assert!(!app.st.online.open && !app.st.online.prompted, "the reader is left alone");
    while app.route() == &Route::Reader {
        app.back();
        step(&mut app, &mut t);
    }
    step(&mut app, &mut t);
    assert!(app.st.online.open, "out of the reader, it shows");
    let _ = std::fs::remove_dir_all(dir);
    // Nothing downloaded: the line says so, and its one key is OK.
    let (mut app, mut t, dir) = app_on("offline-none", |_| {});
    app.st.online.off = false;
    assert!(until(&mut app, &mut t, 10.0, |a| a.st.online.open));
    assert_eq!(crate::online::line(0, false), "Nothing is downloaded on this phone yet.");
    let (y, _, _) = prompt_keys(&app);
    tap(&mut app, &mut t, WIDTH / 2.0, y);
    assert!(!app.st.online.open);
    assert_eq!(app.route(), &Route::Home);
    let _ = std::fs::remove_dir_all(dir);
}

// Drag to select in bulk

/// A long press at (x, y), then, without lifting, the finger through each of `path` (layout units),
/// a frame every 10 units.
fn press_and_drag(app: &mut App, t: &mut u64, x: f32, y: f32, path: &[f32]) {
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    app.touch(Touch { id: 1, phase: Phase::Down, x: x0 + x * u, y: y * u, t_ns: *t });
    step(app, t);
    *t += crate::series::LONG_PRESS_NS + 80_000_000;
    step(app, t);
    step(app, t);
    let mut at = y;
    for &to in path {
        let n = ((to - at).abs() / 10.0).ceil().max(1.0) as usize;
        for i in 1..=n {
            let yy = at + (to - at) * i as f32 / n as f32;
            app.touch(Touch { id: 1, phase: Phase::Move, x: x0 + x * u, y: yy * u, t_ns: *t });
            step(app, t);
        }
        at = to;
    }
}

/// The finger lifts at (x, y).
fn lift(app: &mut App, t: &mut u64, x: f32, y: f32) {
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    app.touch(Touch { id: 1, phase: Phase::Up, x: x0 + x * u, y: y * u, t_ns: *t + 200_000_000 });
    step(app, t);
}

fn selected(app: &App) -> Vec<i64> {
    app.st.series.select.clone().unwrap_or_default().into_iter().collect()
}

/// How far [`forty`] scrolls its page, so its first rows are on screen under the fixed top.
const FORTY_OFF: f32 = 350.0;

/// A series page of 40 chapters (newest first: row `k` is chapter 40 − k, id 1040 − k), scrolled
/// [`FORTY_OFF`]: where its first row is on screen.
fn forty(name: &str) -> (App, u64, PathBuf, f32) {
    let (mut app, mut t, dir) = app(name);
    app.series.insert(1, loaded(detail(1, 40)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    app.scroll().off = FORTY_OFF;
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let y0 = first_row(&app) - FORTY_OFF;
    (app, t, dir, y0)
}

#[test]
fn a_long_press_and_drag_selects_the_chapters_it_passes_and_dragging_back_lets_go() {
    let (mut app, mut t, dir, y0) = forty("sweep");
    let row = crate::series::ROW_H;
    let mid = |k: f32| y0 + row * k + row / 2.0;
    // From chapter 38 down to 35.
    press_and_drag(&mut app, &mut t, 200.0, mid(2.0), &[mid(5.0)]);
    assert_eq!(selected(&app), vec![1035, 1036, 1037, 1038]);
    // Back up to 37: 36 and 35 let go.
    press_and_drag_on(&mut app, &mut t, 200.0, &[mid(3.0)]);
    assert_eq!(selected(&app), vec![1037, 1038]);
    lift(&mut app, &mut t, 200.0, mid(3.0));
    assert_eq!(selected(&app), vec![1037, 1038], "lifting is not a tap");
    let off = app.scroll().off;
    assert_eq!((app.route(), off), (&Route::Series(1), FORTY_OFF), "nothing opened, nothing scrolled");
    // Taps add 34 and 33; a sweep starting on 33 (selected) lets go of 33 and 34.
    tap(&mut app, &mut t, 200.0, mid(6.0));
    tap(&mut app, &mut t, 200.0, mid(7.0));
    assert_eq!(selected(&app), vec![1033, 1034, 1037, 1038]);
    press_and_drag(&mut app, &mut t, 200.0, mid(7.0), &[mid(6.0)]);
    lift(&mut app, &mut t, 200.0, mid(6.0));
    assert_eq!(selected(&app), vec![1037, 1038], "a sweep from a selected row de-selects");
    // The bar still takes its own taps: Mark read, its third key.
    let h = app.canvas.h;
    let gw = (WIDTH - 2.0 * crate::theme::PAD - 16.0) / 3.0;
    tap(&mut app, &mut t, crate::theme::PAD + 2.0 * (gw + 8.0) + gw / 2.0, h - (50.0 + 24.0) + 8.0 + 25.0);
    let d = app.series[&1].data.as_ref().unwrap();
    assert!(d.chapters.iter().filter(|c| c.id == 1037 || c.id == 1038).all(|c| c.read));
    assert!(!d.chapters.iter().find(|c| c.id == 1036).unwrap().read);
    assert_eq!(app.st.series.select, None);
    let _ = std::fs::remove_dir_all(dir);
}

/// The finger already down moves on through `path`.
fn press_and_drag_on(app: &mut App, t: &mut u64, x: f32, path: &[f32]) {
    let u = app.canvas.u;
    let x0 = ((app.canvas.px_w - WIDTH * u) * 0.5).max(0.0);
    let mut at = app.ui.finger().expect("a finger down").1;
    for &to in path {
        let n = ((to - at).abs() / 10.0).ceil().max(1.0) as usize;
        for i in 1..=n {
            let yy = at + (to - at) * i as f32 / n as f32;
            app.touch(Touch { id: 1, phase: Phase::Move, x: x0 + x * u, y: yy * u, t_ns: *t });
            step(app, t);
        }
        at = to;
    }
}

#[test]
fn a_sweep_held_at_the_bottom_edge_scrolls_the_list_and_takes_what_comes() {
    let (mut app, mut t, dir, y0) = forty("sweep-edge");
    let row = crate::series::ROW_H;
    let edge = app.canvas.h - (50.0 + 24.0) - 10.0;
    press_and_drag(&mut app, &mut t, 200.0, y0 + row * 2.0 + row / 2.0, &[edge]);
    let fit = selected(&app).len();
    for _ in 0..40 {
        step(&mut app, &mut t);
    }
    let off = app.scroll().off;
    assert!(off > FORTY_OFF + 200.0, "the list scrolled by itself: {off}");
    let sel = selected(&app);
    assert!(sel.len() > fit + 3, "and the rows it brought were taken: {} after {fit}", sel.len());
    assert_eq!(sel.last(), Some(&1038), "from where it began");
    assert!(sel.windows(2).all(|w| w[1] == w[0] + 1), "one run: {sel:?}");
    lift(&mut app, &mut t, 200.0, edge);
    step(&mut app, &mut t);
    let after = app.scroll().off;
    step(&mut app, &mut t);
    assert_eq!(app.scroll().off, after, "it stops with the finger, and doesn't coast");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_plain_drag_on_the_chapters_scrolls_and_selects_nothing() {
    let (mut app, mut t, dir, y0) = forty("sweep-plain");
    pull(&mut app, &mut t, 200.0, y0 + crate::series::ROW_H * 4.0, -300.0, 10, 60);
    assert!(app.scroll().off > FORTY_OFF + 250.0, "scrolled: {}", app.scroll().off);
    assert_eq!(app.st.series.select, None);
    assert_eq!(app.route(), &Route::Series(1));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn downloads_and_a_series_downloads_select_by_sweeping_too() {
    let (mut app, mut t, dir) = app_on("sweep-downloads", |d| {
        for s in 1..=6 {
            saved_on_disk(d, s, s * 1000 + 1, 1.0, 1, false);
        }
        for n in 2..=5 {
            saved_on_disk(d, 6, 6000 + n, n as f64, 1, false);
        }
    });
    app.st.space.tab = crate::space::DOWNLOADS;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    // Rows: 6, 5, 4, 3, 2, 1 (saved last first). From the first to the third.
    let row = crate::space::ROW_H;
    press_and_drag(&mut app, &mut t, 200.0, DOWNLOADS_ROW + row / 2.0, &[DOWNLOADS_ROW + 2.0 * row + row / 2.0]);
    lift(&mut app, &mut t, 200.0, DOWNLOADS_ROW + 2.0 * row + row / 2.0);
    assert_eq!(app.st.space.select.clone().unwrap().into_iter().collect::<Vec<_>>(), vec![4, 5, 6]);
    assert_eq!(app.route(), &Route::Space, "nothing opened");
    // The bar's Delete takes its tap: their chapters wait for the confirm.
    let key_y = app.canvas.h - crate::saved::BAR_H + 12.0 + 25.0;
    tap(&mut app, &mut t, crate::theme::PAD + 40.0, key_y);
    let mut asked = app.st.space.confirm.clone().expect("the confirm");
    asked.sort();
    assert_eq!(asked, vec![4001, 5001, 6001, 6002, 6003, 6004, 6005]);
    app.st.space.confirm = None;
    app.st.space.select = None;
    // Series 6's own downloads: newest first, 5 down to 1.
    app.push(Route::Saved(6));
    step(&mut app, &mut t);
    let line = crate::draw::Text::new(crate::theme::ty::UI, crate::theme::INK).lh();
    let top = 60.0 + 8.0 + line + 14.0;
    let r = 70.0;
    press_and_drag(&mut app, &mut t, 150.0, top + r / 2.0, &[top + 3.0 * r + r / 2.0]);
    lift(&mut app, &mut t, 150.0, top + 3.0 * r + r / 2.0);
    assert_eq!(app.st.saved.select.clone().unwrap().into_iter().collect::<Vec<_>>(), vec![6002, 6003, 6004, 6005]);
    assert_eq!(app.route(), &Route::Saved(6));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_newer_app_is_asked_for_on_coming_back_at_most_once_a_minute() {
    let (mut app, mut t, dir) = app("update-check");
    nowhere(&mut app);
    app.shot = false;
    app.update_checked_ms = 0;
    app.resumed();
    let first = app.update_checked_ms;
    assert!(first > 0, "back to the front: asked");
    app.update_checked_ms = first - 59_000;
    app.resumed();
    assert_eq!(app.update_checked_ms, first - 59_000, "59 seconds after: not again");
    app.update_checked_ms = first - 60_000;
    app.resumed();
    assert!(app.update_checked_ms >= first, "a minute after: asked again");
    // Opening the app (Home's first frame) asks too.
    app.update_checked_ms = 0;
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    assert!(app.update_checked_ms > 0);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn opening_the_app_asks_for_a_newer_one_however_lately_it_asked() {
    // The time of the last ask isn't kept: a config that holds one (an older build wrote it) is
    // read without it, and the first Home of a run asks.
    let (mut app, mut t, dir) = app("update-open");
    nowhere(&mut app);
    app.shot = false;
    assert_eq!(app.update_checked_ms, 0, "a new run has asked nothing yet");
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    assert!(app.update_checked_ms > 0, "opened: asked");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn settings_checks_for_an_update_by_hand_and_says_how_it_went() {
    let (mut app, mut t, dir) = app("update-hand");
    nowhere(&mut app);
    let latest = |build| leaf_proto::AppLatest { build, version: String::new(), size: 18_000_000, sha256: String::new(), made_at: 0 };
    // An ask the app made by itself says nothing when there is nothing newer.
    crate::update::answered(&mut app, Ok(None));
    assert_eq!(app.toast_words(), None);
    // The key under Settings' rows (no build line in a build without a number): asked at once,
    // and with no server there, said so.
    app.push(Route::Connect);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let top = app.canvas.inset_top + 56.0 + 8.0;
    let key = top + 72.0 + 26.0 + 26.0 + 4.0 * 56.0 + 6.0 + 26.0 + 26.0 + 3.0 * 56.0 + 4.0 + 26.0 + 14.0;
    app.update_checked_ms = crate::shelf::now_ms();
    tap(&mut app, &mut t, WIDTH / 2.0, key + 20.0);
    assert!(app.st.update.by_hand, "the key asks, however lately the app asked");
    assert!(until(&mut app, &mut t, 10.0, |a| !a.st.update.by_hand));
    assert!(app.toast_words().is_some_and(|w| w.starts_with("Can't reach your server")), "{:?}", app.toast_words());
    assert_eq!(app.update_checked_ms, 0, "no answer: the next return to the front asks again");
    assert_eq!(app.route(), &Route::Connect);
    // Nothing newer: said in a word, no sheet.
    app.st.update.by_hand = true;
    crate::update::answered(&mut app, Ok(Some(latest(crate::update::BUILD))));
    assert!(!app.st.update.by_hand && !app.st.update.open);
    assert_eq!(app.toast_words(), Some("You have the newest Leaf"));
    // A build put off with Later is offered again when asked for by hand, not otherwise.
    let build = crate::update::BUILD + 1;
    app.update_later = Some((build, crate::shelf::now_ms() + 3_600_000));
    crate::update::answered(&mut app, Ok(Some(latest(build))));
    assert!(!app.st.update.open, "put off: not offered by itself");
    app.st.update.by_hand = true;
    crate::update::answered(&mut app, Ok(Some(latest(build))));
    assert!(app.st.update.open, "asked for by hand: offered");
    assert!(app.update_later.is_none());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn cancelling_downloads_empties_the_line_and_leaves_nothing_half_saved() {
    let dir = std::env::temp_dir().join(format!("leaf-flows-cancel-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let chapters = comic(1, &[3, 2, 2]).chapters;
    // No server: everything waits in line.
    let saver = crate::offline::Saver::with_timing(dir.clone(), crate::offline::quick());
    assert!(eventually(5.0, || saver.scanned()));
    assert_eq!(saver.add(1, "Series 1", &chapters), 3);
    // A half-saved chapter has a page on disk.
    let part = crate::offline::chapter_dir(&dir, 1002);
    std::fs::create_dir_all(&part).unwrap();
    std::fs::write(part.join("0"), png()).unwrap();
    // One stopped from its row.
    saver.delete(&[1001]);
    assert_eq!(saver.state(1001), crate::offline::Kept::None);
    assert_eq!(saver.state(1002), crate::offline::Kept::Waiting);
    // The rest from Downloads' Cancel all.
    assert_eq!(saver.cancel_all(), 2);
    assert_eq!((saver.state(1002), saver.state(1003)), (crate::offline::Kept::None, crate::offline::Kept::None));
    assert_eq!(saver.running().waiting, 0);
    assert!(eventually(5.0, || !part.exists()), "the half-saved folder is gone");
    // Given a server now, nothing is fetched.
    let fake = fake::Fake::start();
    saver.set_server(Some(fake.server()));
    std::thread::sleep(std::time::Duration::from_millis(300));
    assert!(fake.state.lock().unwrap().hits.iter().all(|h| !h.contains("/pages/")), "nothing fetched after cancelling");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_chapter_opened_by_mistake_does_not_move_continue() {
    let dir = std::env::temp_dir().join(format!("leaf-flows-slip-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let mut places = crate::places::Places::load(&dir);
    let mut d = comic(1, &[30, 30, 30, 30, 30]);
    d.chapters[0].read = true;
    d.chapters[1].read = true;
    let place = |chapter: i64, number: f64, page: u32| crate::places::Place { series: 1, chapter, number, page, head: false, off: 40.0, at_ms: i64::MAX / 2, pages: 0 };
    // Chapter 5 tapped by mistake and left on its first page: Continue stays on chapter 3.
    places.put(place(1005, 5.0, 0));
    assert_eq!(crate::places::resume(&places, &d).unwrap().index, 2);
    // Read into chapter 5 (its fourth page): that is where you are.
    places.put(place(1005, 5.0, 3));
    assert_eq!(crate::places::resume(&places, &d).unwrap().index, 4);
    // On chapter 3 itself, even its first page keeps the exact spot.
    places.put(place(1003, 3.0, 0));
    let c = crate::places::resume(&places, &d).unwrap();
    assert_eq!((c.index, c.page), (2, 0));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_server_out_of_reach_is_asked_at_its_second_address() {
    let fake = fake::Fake::start();
    // The public address blocked (nothing listens there); the Tailscale one answers.
    let s = crate::net::Server { base: "http://127.0.0.1:9".into(), token: None, alt: Some(fake.server().base) };
    let client = crate::net::Client::new();
    assert!(client.get(&s, "/v1/library").is_ok(), "answered at the second address");
    assert!(fake.hits("/v1/library") >= 1);
    // With no second address, out of reach stays out of reach.
    let lone = crate::net::Server { alt: None, ..s.clone() };
    assert_eq!(client.get(&lone, "/v1/library").err(), Some(crate::net::Fail::Unreachable));
}

#[test]
fn a_list_is_named_filled_ordered_and_put_on_home() {
    let (mut app, mut t, dir) = app("lists");
    app.lists.data = Some(Vec::new());
    app.st.space.tab = crate::space::LISTS;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    // New list: the name is typed, and Done on the keyboard makes it and opens its page.
    crate::lists::ask_name(&mut app, None, None);
    step(&mut app, &mut t);
    app.focus.text = "Next up".into();
    step(&mut app, &mut t);
    app.done_typing();
    step(&mut app, &mut t);
    assert_eq!(app.route(), &Route::List(1), "its page");
    assert_eq!(app.lists.data.as_ref().unwrap()[0].name, "Next up");
    assert!(app.st.lists.sheet.is_none() && app.focus.id.is_none(), "the sheet and the keyboard went");
    app.toggle_in_list(1, 2);
    app.toggle_in_list(1, 3);
    // A series held: Move to top. A tap outside a sheet only closes it.
    app.st.lists.sheet = Some(crate::lists::Sheet::Row(1, 3));
    step(&mut app, &mut t);
    let top = app.canvas.h - (76.0 + 52.0 * 2.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 26.0);
    assert_eq!(app.lists.data.as_ref().unwrap()[0].series, vec![3, 2], "moved to the top");
    app.st.lists.sheet = Some(crate::lists::Sheet::Row(1, 3));
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 200.0, 200.0);
    assert!(app.st.lists.sheet.is_none());
    assert_eq!((app.route(), app.lists.data.as_ref().unwrap()[0].series.len()), (&Route::List(1), 2), "the page under it took no tap");
    // On Home, and still in My space's Lists.
    crate::lists::tab_act(&mut app, crate::lists::TabAct::Home(1, true));
    assert!(app.lists.data.as_ref().unwrap()[0].home);
    app.reset_to(Route::Home);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let _ = std::fs::remove_dir_all(dir);
}

/// A list held opens its edit sheet (the owner, 2026-12-10: "list edit modal when holding it
/// down"), and its order is chosen there or from the key on its page: kept by list, shown on its
/// page, in My space and on Home alike, and read by the reader's Next up.
#[test]
fn a_list_held_opens_its_edit_sheet_and_shows_in_the_order_chosen() {
    use crate::lists::Sheet;
    use crate::logic::Order;
    let (mut app, mut t, dir) = app("list-order");
    // Series 1 has six chapters left, series 2 one, series 3 none.
    for s in app.library.data.as_mut().unwrap() {
        match s.id {
            2 => (s.unread, s.read_upto) = (1, Some(9.0)),
            3 => (s.unread, s.read_upto) = (0, Some(10.0)),
            _ => {}
        }
    }
    app.lists.data = Some(vec![leaf_proto::List { id: 1, name: "Wait list".into(), series: vec![1, 2, 3], home: true, ..Default::default() }]);
    app.st.space.tab = crate::space::LISTS;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // Held, the list's row opens the sheet (found from below: nothing lies under the one row).
    let mut y = 420.0;
    while app.st.lists.sheet.is_none() && y > 200.0 {
        hold(&mut app, &mut t, 200.0, y);
        y -= 20.0;
    }
    assert_eq!((app.st.lists.sheet.clone(), app.route()), (Some(Sheet::Edit(1)), &Route::Space), "the row took no tap");
    step(&mut app, &mut t);
    // Seven rows: Open list, Add series, Order, Remove from Home, Rename, Kind, and Delete apart.
    let top = app.canvas.h - (76.0 + 50.0 * 7.0 + 9.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 50.0 * 2.0 + 25.0);
    assert_eq!(app.st.lists.sheet, Some(Sheet::Order(1)));
    step(&mut app, &mut t);
    let top = app.canvas.h - (76.0 + 52.0 * 4.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 52.0 * 3.0 + 26.0);
    assert_eq!((app.list_order(1), app.st.lists.sheet.clone()), (Order::Fewest, None));
    let shown = |app: &App| {
        let (l, lib) = (app.lists.data.as_ref().unwrap()[0].clone(), app.library.data.clone().unwrap());
        crate::lists::in_order(&l, &lib, &app.list_orders, &app.taste()).iter().map(|s| s.id).collect::<Vec<_>>()
    };
    assert_eq!(shown(&app), vec![2, 1, 3], "fewest first, the one read through last");
    assert_eq!(app.lists.data.as_ref().unwrap()[0].series, vec![1, 2, 3], "your own order is not lost");
    // The key by the count on its page opens the same sheet: most unread.
    app.push(Route::List(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    tap(&mut app, &mut t, WIDTH - 40.0, 60.0 + 8.0 + 20.0);
    assert_eq!(app.st.lists.sheet, Some(Sheet::Order(1)));
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 52.0 * 2.0 + 26.0);
    assert_eq!((app.list_order(1), shown(&app)), (Order::Most, vec![1, 2, 3]));
    // While another order shows, a series held is not offered Move to top (it would do nothing
    // you could see): Remove alone.
    app.st.lists.sheet = Some(Sheet::Row(1, 2));
    step(&mut app, &mut t);
    let top = app.canvas.h - (76.0 + 52.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 26.0);
    assert_eq!(app.lists.data.as_ref().unwrap()[0].series, vec![1, 3], "removed");
    // On its page the sheet has no Open list; from ⋯ the order is offered too.
    app.st.lists.sheet = Some(Sheet::Edit(1));
    step(&mut app, &mut t);
    let top = app.canvas.h - (76.0 + 50.0 * 6.0 + 9.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 50.0 + 25.0);
    assert_eq!(app.st.lists.sheet, Some(Sheet::Order(1)));
    crate::lists::close(&mut app);
    let _ = std::fs::remove_dir_all(dir);
}

/// The reader's Next up reads the order: your Next up list's own, and Settings › Reading's for
/// the rule when no list says.
#[test]
fn next_up_after_a_chapter_follows_the_order_asked_for() {
    use crate::logic::Order;
    let (mut app, mut t, dir) = app_with("next-order", 4, 2340.0);
    for s in app.library.data.as_mut().unwrap() {
        match s.id {
            2 => (s.unread, s.read_upto) = (1, Some(9.0)),
            3 => (s.unread, s.read_upto) = (3, Some(7.0)),
            _ => {}
        }
    }
    let next = |app: &mut App, t: &mut u64| {
        let d = detail(1, 10);
        app.open_chapter(&d, 0, 0);
        step(app, t);
        let n = app.reader.as_ref().and_then(|r| r.next_up.as_ref().map(|(s, _)| s.id));
        app.pop();
        step(app, t);
        n
    };
    assert_eq!(next(&mut app, &mut t), Some(2), "the fewest left, as it always was");
    app.prefs.next_up = Order::Most;
    assert_eq!(next(&mut app, &mut t), Some(4), "six left, and read last");
    // A Next up list of yours leads, in the order its key says.
    app.lists.data = Some(vec![leaf_proto::List { id: 5, name: "Next up".into(), series: vec![4, 3, 2], kind: leaf_proto::ListKind::NextUp, ..Default::default() }]);
    assert_eq!(next(&mut app, &mut t), Some(4));
    app.set_list_order(5, Order::Fewest);
    assert_eq!(next(&mut app, &mut t), Some(2));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_next_up_list_is_made_by_kind_and_lets_go_of_what_you_picked_up() {
    use leaf_proto::ListKind;
    let (mut app, mut t, dir) = app("list-kinds");
    app.lists.data = Some(Vec::new());
    app.lists.live = true;
    app.library.live = true;
    app.st.space.tab = crate::space::LISTS;
    app.reset_to(Route::Space);
    step(&mut app, &mut t);
    // New list asks which kind first: five of them, each with what it does.
    crate::lists::tab_act(&mut app, crate::lists::TabAct::New);
    step(&mut app, &mut t);
    assert_eq!(app.st.lists.sheet, Some(crate::lists::Sheet::Kind { add: None, of: None }));
    let top = app.canvas.h - (58.0 + 62.0 * 5.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 58.0 + 62.0 + 31.0);
    // Next up: it comes named after its kind, to keep or type over.
    assert!(matches!(app.st.lists.sheet, Some(crate::lists::Sheet::Name { rename: None, add: None })), "{:?}", app.st.lists.sheet);
    assert_eq!((app.focus.text.as_str(), app.route()), ("Next up", &Route::Space), "the page under the sheet took no tap");
    step(&mut app, &mut t);
    app.done_typing();
    step(&mut app, &mut t);
    let list = |app: &App| app.lists.data.as_ref().unwrap()[0].clone();
    assert_eq!((list(&app).name.as_str(), list(&app).kind, app.route()), ("Next up", ListKind::NextUp, &Route::List(1)));
    // Two series put on it: each is marked with the four chapters read then.
    app.toggle_in_list(1, 2);
    app.toggle_in_list(1, 3);
    assert_eq!(list(&app).marks.iter().map(|m| (m.series, m.read)).collect::<Vec<_>>(), vec![(2, 4), (3, 4)]);
    step(&mut app, &mut t);
    // A chapter of series 2 is a look; two of series 3 is picking it up: it leaves, and is said.
    let later = crate::shelf::now_ms() + 60_000;
    for s in app.library.data.as_mut().unwrap() {
        match s.id {
            2 => (s.unread, s.read_upto, s.last_read_at) = (5, Some(5.0), later),
            3 => (s.unread, s.read_upto, s.last_read_at) = (4, Some(6.0), later),
            _ => {}
        }
    }
    app.settle_lists();
    assert_eq!(list(&app).series, vec![2]);
    assert_eq!(app.toast_words(), Some("Series 3 left Next up"));
    step(&mut app, &mut t);
    // Its kind changed from ⋯ › Change kind: a plain list keeps everything, and no marks.
    app.st.lists.sheet = Some(crate::lists::Sheet::Kind { add: None, of: Some(1) });
    step(&mut app, &mut t);
    let top = app.canvas.h - (76.0 + 62.0 * 3.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 76.0 + 31.0);
    assert_eq!((list(&app).kind, list(&app).series, list(&app).marks.len()), (ListKind::Plain, vec![2], 0));
    assert!(app.st.lists.sheet.is_none());
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_list_that_fills_itself_takes_nothing_by_hand() {
    use leaf_proto::ListKind;
    let (mut app, mut t, dir) = app("list-fills");
    app.lists.data = Some(Vec::new());
    // Series 1 has two chapters left, series 3 was never opened; series 2 is six behind.
    for s in app.library.data.as_mut().unwrap() {
        match s.id {
            1 => (s.unread, s.read_upto) = (2, Some(8.0)),
            3 => (s.unread, s.read_upto, s.last_read_at) = (10, None, 0),
            _ => {}
        }
    }
    let almost = app.new_list("Almost caught up", ListKind::AlmostDone, None);
    let unopened = app.new_list("Not started", ListKind::Unstarted, None);
    let library = app.library.data.clone().unwrap();
    let on = |app: &App, id: i64| {
        let l = app.lists.data.as_ref().unwrap().iter().find(|l| l.id == id).unwrap().clone();
        crate::lists::series_of(&l, &library).iter().map(|s| s.id).collect::<Vec<_>>()
    };
    assert_eq!((on(&app, almost), on(&app, unopened)), (vec![1], vec![3]));
    // Its page draws its series; a long press on one opens no sheet (nothing to move or remove).
    app.push(Route::List(almost));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    hold(&mut app, &mut t, 200.0, 200.0);
    assert!(app.st.lists.sheet.is_none(), "{:?}", app.st.lists.sheet);
    // "Add to list…" offers only lists you fill: with none, it goes to making one, of the three
    // kinds a series can be put on.
    app.pop();
    crate::lists::pick(&mut app, 2, "Series 2");
    assert_eq!(app.st.lists.sheet, Some(crate::lists::Sheet::Kind { add: Some(2), of: None }));
    step(&mut app, &mut t);
    let top = app.canvas.h - (58.0 + 62.0 * 3.0 + 12.0);
    tap(&mut app, &mut t, 200.0, top + 58.0 + 62.0 * 2.0 + 31.0);
    assert_eq!(app.focus.text, "Catching up");
    app.done_typing();
    step(&mut app, &mut t);
    let made = app.lists.data.as_ref().unwrap().last().unwrap().clone();
    assert_eq!((made.kind, made.series.clone(), made.marks.first().map(|m| m.behind)), (ListKind::CatchUp, vec![2], Some(true)));
    let _ = std::fs::remove_dir_all(dir);
}

/// Coming back to the front (`MainEvent::Resume`: `fresh`, then `resumed`) reads the series again
/// but keeps what was open on its page: a screen timeout or a look at another app doesn't drop a
/// selection made for Download/Delete/Mark read, a sheet, the full-screen cover or the tab. Opened
/// again, the page starts afresh. The same holds for a series' Downloads page.
#[test]
fn coming_back_to_the_front_keeps_a_selection_on_the_series_page() {
    let (mut app, mut t, dir) = app("resume-select");
    app.series.insert(1, loaded(detail(1, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    app.st.series.select = Some([1007, 1008].into_iter().collect());
    app.st.series.also = true;
    step(&mut app, &mut t);
    // The screen went off and on: Pause, then Resume, as android.rs has them.
    app.paused();
    app.fresh = true;
    app.resumed();
    step(&mut app, &mut t);
    assert_eq!(app.st.series.select.as_ref().map(|s| s.len()), Some(2), "the selection was dropped coming back to the front");
    assert!(app.st.series.also, "the tab flipped back");
    assert!(!app.back && !app.fresh, "for one frame only");
    // Back to it from another page: a page opened again starts afresh.
    app.push(Route::Saved(1));
    step(&mut app, &mut t);
    app.st.saved.select = Some([1005].into_iter().collect());
    app.fresh = true;
    app.resumed();
    step(&mut app, &mut t);
    assert_eq!(app.st.saved.select.as_ref().map(|s| s.len()), Some(1), "Downloads dropped its selection coming back to the front");
    while app.route() != &Route::Series(1) {
        assert!(app.back());
    }
    step(&mut app, &mut t);
    assert_eq!((app.st.series.select.clone(), app.st.series.also), (None, true), "shown again, it starts afresh but for its tab");
    let _ = std::fs::remove_dir_all(dir);
}

/// The autopilot moves a series to another source: its chapters get new ids and, from other
/// scans, other page counts. The phone's place, matched by number, opens inside the chapter as far
/// through as it was: never on a page past its end (each fetched, each "didn't load", between the
/// real last page and the next chapter).
#[test]
fn a_place_carried_across_a_source_move_stays_inside_the_chapter() {
    let (mut app, _t, dir) = app("moved-place");
    let mut d = detail(1, 10);
    for c in &mut d.chapters {
        c.pages = 25;
    }
    d.chapters[4].last_page = 24;
    // Chapter 5 was being read on the old source (id 999), page 41 of its 60.
    app.places.put(crate::places::Place { series: 1, chapter: 999, number: 5.0, page: 40, head: false, off: 10.0, at_ms: i64::MAX / 2, pages: 60 });
    let c = crate::places::resume(&app.places, &d).expect("somewhere to continue");
    assert_eq!((c.index, c.page), (4, 16), "two thirds through chapter 5");
    app.open_chapter(&d, c.index, c.page);
    let r = app.reader.as_ref().expect("the reader opened");
    assert_eq!(r.pos.item, crate::strip::Item::Page(4, 16));
    assert_eq!(r.place_now().map(|p| (p.chapter, p.page)), Some((1005, 16)), "kept under the chapter's new id");
    // A place kept before lengths were, and the server's own page: inside the chapter at least.
    app.places.put(crate::places::Place { series: 1, chapter: 999, number: 5.0, page: 40, head: false, off: 10.0, at_ms: i64::MAX / 2, pages: 0 });
    let c = crate::places::resume(&app.places, &d).unwrap();
    app.open_chapter(&d, c.index, c.page);
    assert_eq!(app.reader.as_ref().unwrap().pos.item, crate::strip::Item::Page(4, 24));
    app.open_chapter(&d, 4, 40);
    assert_eq!(app.reader.as_ref().unwrap().pos.item, crate::strip::Item::Page(4, 24));
    let _ = std::fs::remove_dir_all(dir);
}

/// A page hidden by hand (its mark beside it in the page cache) and then the chapter downloaded:
/// the download leaves it out as it does a promo page, rather than copy it from the cache.
#[test]
fn a_page_hidden_by_hand_stays_out_of_a_download_made_after() {
    let dir = std::env::temp_dir().join(format!("leaf-flows-hidden-saved-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let fake = fake::Fake::start();
    {
        let mut st = fake.state.lock().unwrap();
        st.details.insert(1, comic(1, &[3]));
        st.counts.insert(1001, 3);
    }
    let cache = crate::images::chapter_dir(&dir, 1001);
    std::fs::create_dir_all(&cache).unwrap();
    std::fs::write(cache.join("1"), png()).unwrap();
    std::fs::write(cache.join("1.skip"), b"").unwrap();
    let saver = crate::offline::Saver::with_timing(dir.clone(), crate::offline::quick());
    saver.set_server(Some(fake.server()));
    saver.add(1, "Series 1", &comic(1, &[3]).chapters);
    assert!(eventually(10.0, || saver.is_saved(1001)), "{:?}", saver.state(1001));
    let m = saver.manifest(1001).unwrap();
    assert_eq!(m.skipped, vec![1], "the page hidden by hand is in the download");
    let saved = crate::offline::chapter_dir(&dir, 1001);
    assert!(!saved.join("1").exists() && saved.join("1.skip").is_file());
    assert_eq!(fake.hits("/v1/chapters/1001/pages/1"), 0, "not asked for either");
    let _ = std::fs::remove_dir_all(dir);
}

/// Reading downloads offline, the strip is the chapters on this phone alone. With 5 and 9
/// downloaded, chapter 9's heading never says "Chapters 6–8 aren't on any source yet": they are on
/// the source, just not on this phone. The series' own gaps still say which really are missing.
#[test]
fn reading_downloads_offline_never_says_the_chapters_between_are_on_no_source() {
    let (mut app, _t, dir) = app_on("gap-offline", |d| {
        saved_on_disk(d, 1, 1005, 5.0, 2, false);
        saved_on_disk(d, 1, 1009, 9.0, 2, false);
    });
    crate::saved::open(&mut app, 1, 1005);
    let r = app.reader.as_ref().expect("the reader opened");
    assert_eq!(r.chapters.iter().map(|c| c.number).collect::<Vec<_>>(), vec![5.0, 9.0], "the strip is the downloads");
    assert_eq!(r.gap_before(1), None, "chapter 9's heading says chapters 6–8 are on no source");
    // The series says chapter 7 is on no source: that much is said.
    let mut s = series(1, "Series 1");
    s.gaps = vec![leaf_proto::Gap { from: 7.0, to: 7.0 }, leaf_proto::Gap { from: 12.0, to: 14.0 }];
    app.library.data = Some(vec![s]);
    crate::saved::open(&mut app, 1, 1005);
    assert_eq!(app.reader.as_ref().unwrap().gap_before(1), Some(leaf_proto::Gap { from: 7.0, to: 7.0 }));
    let _ = std::fs::remove_dir_all(dir);
}

/// "Only on Wi-Fi" holds Auto downloads past the start of a run: the chapters it put in line wait
/// while the phone is on mobile data (none of their pages asked for), chapters asked for by hand go
/// on, and the line counts as done for a job. Back on Wi-Fi, they save.
#[test]
fn on_mobile_data_auto_downloads_wait_in_line_and_yours_go_on() {
    let dir = std::env::temp_dir().join(format!("leaf-flows-wifi-wait-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let fake = fake::Fake::start();
    {
        let mut st = fake.state.lock().unwrap();
        st.details.insert(1, comic(1, &[2, 2]));
        st.counts.extend([(1001, 2), (1002, 2)]);
    }
    let chapters = comic(1, &[2, 2]).chapters;
    let saver = crate::offline::Saver::with_timing(dir.clone(), crate::offline::quick());
    assert!(eventually(5.0, || saver.scanned()));
    saver.set_wifi_wait(true);
    assert_eq!(saver.add_auto(1, "Series 1", &chapters[1..]), 1);
    assert_eq!(saver.add(1, "Series 1", &chapters[..1]), 1);
    saver.set_server(Some(fake.server()));
    assert!(eventually(10.0, || saver.is_saved(1001)), "yours saved on mobile data: {:?}", saver.state(1001));
    assert!(saver.wait_idle(5.0), "the line is done for now");
    assert_eq!((saver.state(1002), saver.waiting_for_wifi()), (crate::offline::Kept::Waiting, 1));
    assert_eq!(fake.hits("/v1/chapters/1002/pages/0"), 0, "an Auto downloads page fetched over mobile data");
    saver.set_wifi_wait(false);
    assert!(eventually(10.0, || saver.is_saved(1002)), "on Wi-Fi: {:?}", saver.state(1002));
    let _ = std::fs::remove_dir_all(dir);
}

/// A novel of `n` chapters for series 1, the first three read and the place in the fourth; the
/// first six texts on this phone.
fn novel(app: &mut App, n: u32) {
    let chapters: Vec<leaf_proto::NovelChapter> = (0..n).map(|i| leaf_proto::NovelChapter { n: i, key: format!("c{i}"), name: format!("Chapter {}: Name", i + 1), read: i < 3, kept: i < 6 }).collect();
    let _ = std::fs::create_dir_all(crate::novel::dir(&app.data, 1));
    let mut held = Vec::new();
    for c in chapters.iter().take(6) {
        let paras: Vec<String> = (0..30).map(|k| format!("Paragraph {k} of {}. It runs long enough to fill a few lines of the column, as a paragraph of a story does.", c.name)).collect();
        std::fs::write(crate::novel::text_file(&app.data, 1, &c.key).unwrap(), serde_json::to_vec(&crate::novel::Kept { name: c.name.clone(), paras }).unwrap()).unwrap();
        held.push(c.key.clone());
    }
    let place = Some(leaf_proto::NovelPlace { chapter: 3, block: 0, byte: 0, at: 1 });
    app.novels.seed(leaf_proto::NovelDetail { series: 1, title: "Series 1".into(), author: None, status: "completed".into(), chapters, place }, &held);
}

/// Where the series page's tab row starts, and the x of its second tab.
fn second_tab(app: &mut App) -> (f32, f32) {
    let head = crate::draw::Text::new(crate::theme::ty::UI, crate::theme::INK).semi().lh();
    let y = first_row(app) - (43.0 + 14.0 + head + 12.0);
    let w = app.canvas.measure("Chapters", crate::draw::Text::new(15.5, crate::theme::INK3).medium());
    (crate::theme::PAD + w + 24.0 + 8.0, y + 20.0)
}

#[test]
fn a_series_with_a_novel_has_a_novel_tab_and_its_bottom_key_reads_on_where_you_are() {
    let (mut app, mut t, dir) = app("novel-tab");
    app.series.insert(1, loaded(detail(1, 10)));
    novel(&mut app, 40);
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert!(!app.st.series.novel, "the comic's chapters first");
    let (x, y) = second_tab(&mut app);
    tap(&mut app, &mut t, x, y);
    assert!(app.st.series.novel && !app.st.series.also, "the second tab is the novel");
    step(&mut app, &mut t);
    // The bottom key takes its tap, not the row under it: the novel opens where you are.
    let h = app.canvas.h;
    tap(&mut app, &mut t, 60.0, h - (50.0 + 24.0) + 8.0 + 25.0);
    assert_eq!(app.route(), &Route::Book);
    assert_eq!(app.book.as_ref().and_then(|b| b.novel), Some(1));
    assert_eq!(app.novels.reading, Some((1, 3)), "the fourth chapter, where the place is");
    assert!(until(&mut app, &mut t, 5.0, |a| a.book.as_ref().is_some_and(|b| b.doc.is_some())), "the novel is read from this phone's files");
    let doc = app.book.as_ref().unwrap().doc.clone().unwrap();
    assert_eq!(doc.sections.len(), 40);
    assert!(crate::novel::loaded(&doc, 3) && !crate::novel::loaded(&doc, 20));
    drop(doc);
    // A long press selects nothing: a novel takes no highlights.
    let mid = app.canvas.h / 2.0;
    hold(&mut app, &mut t, 120.0, mid);
    assert!(app.book.as_ref().unwrap().sel.is_none());
    // Back leads to the series, still on its novel.
    assert!(app.back());
    while app.route() == &Route::Book && app.back() {}
    assert_eq!(app.route(), &Route::Series(1));
    step(&mut app, &mut t);
    assert!(app.st.series.novel);
    // A row opens its own chapter.
    let y0 = first_row(&app);
    tap(&mut app, &mut t, 60.0, y0 + 20.0);
    assert_eq!(app.route(), &Route::Book);
    assert_eq!(app.novels.reading, Some((1, 0)), "the first row is the first chapter");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_novels_chapters_turn_newest_first_and_a_row_still_opens_its_own_chapter() {
    let (mut app, mut t, dir) = app("novel-order");
    app.series.insert(1, loaded(detail(1, 10)));
    novel(&mut app, 40);
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    app.st.series.novel = true;
    step(&mut app, &mut t);
    // "Oldest", at the right of the count's line, just over the first row.
    let head = crate::draw::Text::new(crate::theme::ty::UI, crate::theme::INK).semi().lh();
    let y0 = first_row(&app);
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 20.0, y0 - 12.0 - head / 2.0);
    assert!(app.novel_newest.contains(&1), "the key turns the list round, and it is kept");
    assert_eq!(app.route(), &Route::Series(1), "and opens nothing");
    step(&mut app, &mut t);
    // Your place (the fourth chapter) is far down now: the page stays where it was, and the
    // first row is the last chapter.
    let y0 = first_row(&app);
    tap(&mut app, &mut t, 60.0, y0 + 20.0);
    assert_eq!(app.route(), &Route::Book);
    assert_eq!(app.novels.reading, Some((1, 39)), "newest first: the first row is the last chapter");
    assert!(app.back());
    while app.route() == &Route::Book && app.back() {}
    step(&mut app, &mut t);
    let y0 = first_row(&app);
    tap(&mut app, &mut t, WIDTH - crate::theme::PAD - 20.0, y0 - 12.0 - head / 2.0);
    assert!(!app.novel_newest.contains(&1), "and back again");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_novels_place_is_found_from_the_comic_by_asking_and_read_on_from_there() {
    let (mut app, mut t, dir) = app("novel-find");
    nowhere(&mut app);
    app.series.insert(1, loaded(detail(1, 10)));
    // Five chapters, all on this phone: the finder reads them here and asks no server.
    novel(&mut app, 5);
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    app.st.series.novel = true;
    step(&mut app, &mut t);
    // The series' menu has it under the novel's own item, and the rows after keep working.
    // Rows 48 tall from 4 under the menu's top.
    let item = |app: &App, i: f32| app.canvas.inset_top + 52.0 + 4.0 + 48.0 * i + 24.0;
    app.st.series.menu = true;
    step(&mut app, &mut t);
    let y = item(&app, 7.0);
    tap(&mut app, &mut t, 230.0, y);
    assert!(!app.st.series.menu);
    assert!(app.novels.find.as_ref().is_some_and(|f| f.series == 1), "Find my place in its novel");
    // Back closes it and leaves the page.
    assert!(app.back());
    assert!(app.novels.find.is_none());
    assert_eq!(app.route(), &Route::Series(1));
    app.st.series.menu = true;
    step(&mut app, &mut t);
    let y = item(&app, 8.0);
    tap(&mut app, &mut t, 230.0, y);
    assert!(app.st.series.alternatives, "the row after it is still Wrong series?");
    app.st.series.close_over();
    crate::novel::find_start(&mut app, 1);
    let h = app.canvas.h;
    let (no, yes, keys) = (60.0, WIDTH - 60.0, h - 18.0 - 24.0);
    let probe = |a: &App| a.novels.find.as_ref().and_then(|f| f.probe());
    // The middle chapter first; its opening comes from this phone.
    assert_eq!(probe(&app), Some(2));
    assert!(until(&mut app, &mut t, 5.0, |a| a.novels.find.as_ref().is_some_and(|f| f.ready())), "the chapter's opening shows");
    // The sheet holds the page: the bottom key under it opens nothing.
    tap(&mut app, &mut t, yes, keys);
    assert_eq!(app.route(), &Route::Series(1));
    assert_eq!(probe(&app), Some(4), "the comic has been there: the later half");
    assert!(until(&mut app, &mut t, 5.0, |a| a.novels.find.as_ref().is_some_and(|f| f.ready())));
    tap(&mut app, &mut t, no, keys);
    assert_eq!(probe(&app), Some(3));
    assert!(until(&mut app, &mut t, 5.0, |a| a.novels.find.as_ref().is_some_and(|f| f.ready())));
    tap(&mut app, &mut t, yes, keys);
    assert_eq!(app.novels.find.as_ref().and_then(|f| f.found()), Some(4), "found: the fifth chapter");
    step(&mut app, &mut t);
    // Start here: every chapter before it is read, the place is its start, and it opens.
    tap(&mut app, &mut t, yes, keys);
    assert!(app.novels.find.is_none());
    let d = app.novels.of(1).unwrap();
    assert_eq!(d.chapters.iter().map(|c| c.read).collect::<Vec<_>>(), vec![true, true, true, true, false]);
    assert_eq!(d.place.map(|p| (p.chapter, p.block)), Some((4, 0)));
    assert_eq!(app.route(), &Route::Book);
    assert_eq!(app.novels.reading, Some((1, 4)));
    // An earlier place takes back what was read after it.
    assert!(app.back());
    while app.route() == &Route::Book && app.back() {}
    crate::novel::start_at(&mut app, 1, 1);
    let d = app.novels.of(1).unwrap();
    assert_eq!(d.chapters.iter().map(|c| c.read).collect::<Vec<_>>(), vec![true, false, false, false, false]);
    assert_eq!(d.place.map(|p| p.chapter), Some(1));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_novel_not_begun_offers_to_find_your_place_once_the_comic_is_read() {
    let (mut app, mut t, dir) = app("novel-find-row");
    app.series.insert(1, loaded(detail(1, 10)));
    novel(&mut app, 40);
    if let Some(d) = app.novels.detail.get_mut(&1).and_then(|l| l.data.as_mut()) {
        d.place = None;
        d.chapters.iter_mut().for_each(|c| c.read = false);
    }
    // Series 1 has chapters read (the test library's): the row shows over the list.
    assert!(app.library.data.as_ref().unwrap().iter().any(|s| s.id == 1 && s.chapters > s.unread), "the comic is partly read");
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    app.st.series.novel = true;
    step(&mut app, &mut t);
    // The row sits where the list began, the list 60 lower for it.
    let y0 = first_row(&app);
    tap(&mut app, &mut t, 60.0, y0 - 12.0);
    assert!(app.novels.find.is_some(), "the row finds your place");
    assert_eq!(app.route(), &Route::Series(1));
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn your_rating_is_three_thumbs_and_a_tap_on_the_one_given_takes_it_back() {
    let (mut app, mut t, dir) = app("thumbs");
    app.series.insert(1, loaded(detail(1, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    app.st.series.stars = true;
    step(&mut app, &mut t);
    // Three keys in a row at the sheet's foot: down, up, two up.
    let h = app.canvas.h;
    let key = h - 20.0 - 42.0;
    tap(&mut app, &mut t, WIDTH / 2.0, key);
    assert_eq!(app.more.get(&1).and_then(|m| m.stars), Some(4), "a thumb up is kept as four stars, at once");
    // The thumb bounces where it is before the sheet goes; a tap meanwhile gives no other.
    assert!(app.st.series.stars && app.st.series.thumbed.is_some_and(|(th, _)| th == Some(crate::logic::Thumb::Up)));
    tap(&mut app, &mut t, 60.0, key);
    assert_eq!(app.more.get(&1).and_then(|m| m.stars), Some(4));
    let closed = |app: &mut App, t: &mut u64| {
        *t += 700_000_000;
        step(app, t);
        step(app, t);
        !app.st.series.stars && app.st.series.thumbed.is_none()
    };
    assert!(closed(&mut app, &mut t), "then the sheet closes by itself");
    assert_eq!(app.route(), &Route::Series(1));
    app.st.series.stars = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, WIDTH - 60.0, key);
    assert_eq!(app.more.get(&1).and_then(|m| m.stars), Some(5), "two thumbs up: five");
    assert!(closed(&mut app, &mut t));
    app.st.series.stars = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 60.0, key);
    assert_eq!(app.more.get(&1).and_then(|m| m.stars), Some(1), "a thumb down: one");
    assert!(closed(&mut app, &mut t));
    // The one that is on, tapped again, takes the rating back.
    app.st.series.stars = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 60.0, key);
    assert_eq!(app.more.get(&1).and_then(|m| m.stars), None);
    assert!(closed(&mut app, &mut t));
    // Back closes a sheet whose thumb is still bouncing, and nothing is left of it.
    app.st.series.stars = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, WIDTH / 2.0, key);
    assert!(app.back());
    assert!(!app.st.series.stars && app.st.series.thumbed.is_none());
    assert_eq!(app.route(), &Route::Series(1));
    let _ = std::fs::remove_dir_all(dir);
}

/// Back from a pick opened from Readers also like, the tab is still Readers also like (the
/// owner, 2026-12-10: it "sends you to chapters"); the picks are six, and the answer is kept on
/// the phone so coming back, or opening the app again, asks the server nothing.
#[test]
fn readers_also_like_is_six_picks_kept_on_the_phone_and_still_showing_on_the_way_back() {
    let fake = fake::Fake::start();
    let (mut app, mut t, dir) = app("also-kept");
    app.server = Some(fake.server());
    app.series.insert(1, loaded(detail(1, 10)));
    app.series.insert(2, loaded(detail(2, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let (x, y) = second_tab(&mut app);
    tap(&mut app, &mut t, x, y);
    assert!(app.st.series.also);
    assert!(until(&mut app, &mut t, 5.0, |a| a.also.get(&1).is_some_and(|l| l.data.is_some())));
    assert_eq!(fake.hits("/v1/series/1/also"), 1);
    assert_eq!(app.also[&1].data.as_ref().map(Vec::len), Some(9), "what the server sent is kept whole");
    assert_eq!(crate::series::ALSO_SHOWN, 6, "two rows of three are shown");
    // Another series' page opened from here, then Back (the gesture is Back): still this tab.
    app.push(Route::Series(2));
    step(&mut app, &mut t);
    assert!(!app.st.series.also, "the page opened starts on its chapters");
    assert!(app.back());
    step(&mut app, &mut t);
    assert_eq!((app.route(), app.st.series.also), (&Route::Series(1), true));
    // Opened afresh, the page starts on its chapters as ever.
    assert!(app.back());
    step(&mut app, &mut t);
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    assert!(!app.st.series.also);
    // The app's own copy gone (as after a restart), the phone's file answers: no request more.
    app.also.clear();
    app.st.series.also = true;
    step(&mut app, &mut t);
    assert!(until(&mut app, &mut t, 5.0, |a| a.also.get(&1).is_some_and(|l| l.data.is_some())));
    assert_eq!(fake.hits("/v1/series/1/also"), 1, "answered from the phone");
    // A pick followed or hidden lets go of the copies, which still show it.
    app.drop_rec(101);
    app.also.clear();
    step(&mut app, &mut t);
    assert!(until(&mut app, &mut t, 5.0, |a| a.also.get(&1).is_some_and(|l| l.data.is_some())));
    assert_eq!(fake.hits("/v1/series/1/also"), 2);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_series_without_a_novel_has_no_such_tab() {
    let (mut app, mut t, dir) = app("novel-none");
    app.series.insert(1, loaded(detail(1, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    let (x, y) = second_tab(&mut app);
    tap(&mut app, &mut t, x, y);
    assert!(app.st.series.also && !app.st.series.novel, "the second tab is Readers also like");
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_chapter_not_on_the_phone_fills_in_where_it_stands_when_its_text_comes() {
    let (mut app, mut t, dir) = app("novel-fill");
    app.series.insert(1, loaded(detail(1, 10)));
    novel(&mut app, 40);
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    crate::novel::open(&mut app, 1, 20);
    assert!(until(&mut app, &mut t, 5.0, |a| a.book.as_ref().is_some_and(|b| b.doc.is_some())));
    step(&mut app, &mut t);
    let words = |app: &App, s: usize| app.book.as_ref().unwrap().doc.as_ref().unwrap().sections[s].blocks.iter().map(|b| b.text.clone()).collect::<Vec<_>>();
    assert_eq!(words(&app, 20), vec!["Chapter 21: Name", "This chapter is on its way."], "the one being read says so");
    assert_eq!(words(&app, 21), vec!["Chapter 22: Name"], "the others are their names alone");
    // It didn't come: said in its place, in words.
    crate::novel::on_text(&mut app, 1, 20, Err(crate::net::Fail::Unreachable), "x");
    step(&mut app, &mut t);
    assert!(words(&app, 20)[1].starts_with("This chapter didn't come: you're offline"), "{:?}", words(&app, 20));
    // Its text comes: set where the stand-in stood, the screen on its heading.
    crate::novel::on_text(&mut app, 1, 20, Ok(Some(vec!["First.".into(), "Second.".into()])), "x");
    step(&mut app, &mut t);
    assert_eq!(words(&app, 20), vec!["Chapter 21: Name", "First.", "Second."]);
    let r = app.book.as_ref().unwrap();
    assert!(matches!(r.pos.item, crate::strip::Item::Head(20) | crate::strip::Item::Page(20, 0)), "{:?}", r.pos);
    assert!(app.novels.of(1).unwrap().chapters[20].kept);
    // A failure never takes a text's place.
    crate::novel::on_text(&mut app, 1, 20, Err(crate::net::Fail::Unreachable), "x");
    step(&mut app, &mut t);
    assert_eq!(words(&app, 20).len(), 3);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn scrolling_on_into_the_next_chapter_finishes_the_one_before_and_a_jump_finishes_nothing() {
    let (mut app, mut t, dir) = app("novel-read");
    app.series.insert(1, loaded(detail(1, 10)));
    novel(&mut app, 40);
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    crate::novel::open(&mut app, 1, 3);
    assert!(until(&mut app, &mut t, 5.0, |a| a.book.as_ref().is_some_and(|b| b.doc.is_some())));
    let doc = app.book.as_ref().unwrap().doc.clone().unwrap();
    let at = |s: u32| crate::shelf::Place { section: s, block: 2, byte: 0 };
    crate::novel::moved(&mut app, 1, at(3), &doc, false, false);
    assert!(!app.novels.of(1).unwrap().chapters[3].read, "still in it");
    crate::novel::moved(&mut app, 1, at(4), &doc, false, false);
    let d = app.novels.of(1).unwrap();
    assert!(d.chapters[3].read && !d.chapters[4].read, "the one scrolled out of is read");
    assert_eq!(d.place.map(|p| (p.chapter, p.block)), Some((4, 2)), "and the place follows");
    assert_eq!(app.novels.brief.get(&1).map(|b| b.read), Some(4));
    // Through Contents to a far chapter: nothing in between is read.
    crate::novel::moved(&mut app, 1, at(30), &doc, false, false);
    let d = app.novels.of(1).unwrap();
    assert!(!d.chapters[4].read && !d.chapters[29].read);
    // What the server heard of is no longer this phone's to send.
    crate::novel::on_progress(&mut app, 1, leaf_proto::NovelProgress { place: None, read: vec![3], unread: vec![] }, Ok(()));
    drop(doc);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn search_has_a_novels_option_and_a_novel_added_opens_its_series_on_the_novel() {
    let (mut app, mut t, dir) = app("novel-search");
    nowhere(&mut app);
    app.reset_to(Route::Search);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert!(!app.st.search.novels);
    // Under the field: Comics | Novels. The option is fixed chrome: it takes its own tap.
    let oy = app.canvas.inset_top + 60.0 + 18.0;
    tap(&mut app, &mut t, WIDTH * 0.75, oy);
    assert!(app.st.search.novels, "Novels chosen");
    step(&mut app, &mut t);
    let hit = leaf_proto::NovelHit { title: "Series 1".into(), author: Some("A. Writer".into()), url: "/series-1.html".into(), latest: Some("Chapter 40: The End".into()), series: Some(1), attached: false };
    app.novels.seed_search("series 1", vec![hit.clone(), leaf_proto::NovelHit { title: "Another".into(), series: None, url: "/another.html".into(), ..hit.clone() }]);
    app.st.search.query = "series 1".into();
    step(&mut app, &mut t);
    // The first result is series 1's novel: its row adds it there (a test sends nothing).
    let row = app.canvas.inset_top + crate::novel::SEARCH_TOP + 8.0 + 26.0 + 50.0;
    tap(&mut app, &mut t, 200.0, row);
    assert_eq!(app.novels.search.adding, Some((1, "/series-1.html".to_string())), "asked of the server, for series 1");
    // A second tap while it is being added asks nothing more; a row no series of yours names
    // adds nothing.
    tap(&mut app, &mut t, 200.0, row + 108.0);
    assert_eq!(app.novels.search.adding, Some((1, "/series-1.html".to_string())));
    // The server's answer: its page opens on the Novel tab.
    let chapters = (0..5).map(|i| leaf_proto::NovelChapter { n: i, key: format!("c{i}"), name: format!("Chapter {}", i + 1), read: false, kept: false }).collect();
    let d = leaf_proto::NovelDetail { series: 1, title: "Series 1".into(), author: None, status: "completed".into(), chapters, place: None };
    crate::novel::on_attached(&mut app, 1, "/series-1.html", Ok(d), "x");
    assert_eq!(app.route(), &Route::Series(1));
    app.series.insert(1, loaded(detail(1, 10)));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert!(app.st.series.novel, "on its novel");
    assert_eq!(app.novels.search.adding, None);
    assert_eq!(app.novels.brief.get(&1).map(|b| b.chapters), Some(5));
    // Back in Search, Comics is one tap away and searches as before.
    assert!(app.back());
    assert_eq!(app.route(), &Route::Search);
    step(&mut app, &mut t);
    tap(&mut app, &mut t, WIDTH * 0.25, oy);
    assert!(!app.st.search.novels);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn the_series_menu_finds_a_novel_or_removes_the_one_it_has_after_asking() {
    let (mut app, mut t, dir) = app("novel-menu");
    app.series.insert(1, loaded(detail(1, 10)));
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    // The menu's seventh item, under Shelf (items 44 tall from 6 under the menu's top).
    let item = app.canvas.inset_top + 52.0 + 6.0 + 44.0 * 6.0 + 22.0;
    app.st.series.menu = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 230.0, item);
    assert!(!app.st.series.menu);
    assert_eq!(app.route(), &Route::Search, "Find its novel: Search");
    assert!(app.st.search.novels, "on Novels");
    assert_eq!(app.st.search.query, "Series 1", "with the series' title typed");
    assert_eq!(app.novels.search.target, Some(1), "and what is found is for this series");
    // With a novel, the same item removes it, after asking.
    assert!(app.back());
    assert_eq!(app.route(), &Route::Series(1));
    novel(&mut app, 40);
    app.st.series.novel = true;
    step(&mut app, &mut t);
    app.st.series.menu = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 230.0, item);
    assert!(app.st.series.novel_confirm, "Remove its novel asks first");
    // The dialog holds the page: the bottom key under it opens nothing.
    let h = app.canvas.h;
    tap(&mut app, &mut t, 60.0, h - (50.0 + 24.0) + 8.0 + 25.0);
    assert_eq!(app.route(), &Route::Series(1), "the key under the dialog took no tap");
    // Down the dialog's right half to its Remove key.
    app.st.series.novel_confirm = true;
    step(&mut app, &mut t);
    let mut y = h / 2.0;
    while app.st.series.novel_confirm && y < h {
        tap(&mut app, &mut t, WIDTH * 0.75, y);
        y += 16.0;
    }
    assert!(!app.st.series.novel_confirm && y < h / 2.0 + 200.0, "Remove closed it");
    assert_eq!(app.route(), &Route::Series(1));
    // The server's answer: the novel is gone from the page.
    crate::novel::on_detached(&mut app, 1, Ok(()), "x");
    step(&mut app, &mut t);
    assert!(!app.novels.has(1) && !app.st.series.novel);
    let _ = std::fs::remove_dir_all(dir);
}

/// A made-up EPUB of `n` chapters with contents, imported: its id on the shelf.
fn epub_on_shelf(app: &mut App, t: &mut u64, n: usize) -> i64 {
    use std::io::Write;
    let path = app.data.join("made-up.epub");
    let _ = std::fs::create_dir_all(&app.data);
    let mut z = zip::ZipWriter::new(std::fs::File::create(&path).unwrap());
    let opts = zip::write::SimpleFileOptions::default();
    let mut put = |name: &str, body: String| {
        z.start_file(name, opts).unwrap();
        z.write_all(body.as_bytes()).unwrap();
    };
    put("mimetype", "application/epub+zip".into());
    put("META-INF/container.xml", r#"<?xml version="1.0"?><container><rootfiles><rootfile full-path="OEBPS/content.opf"/></rootfiles></container>"#.into());
    let items: String = (0..n).map(|i| format!(r#"<item id="c{i}" href="c{i}.xhtml" media-type="application/xhtml+xml"/>"#)).collect();
    let spine: String = (0..n).map(|i| format!(r#"<itemref idref="c{i}"/>"#)).collect();
    put("OEBPS/content.opf", format!(r#"<package xmlns="http://www.idpf.org/2007/opf" xmlns:dc="http://purl.org/dc/elements/1.1/"><metadata><dc:title>Series 1, the novel</dc:title><dc:creator>A. Writer</dc:creator></metadata><manifest><item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>{items}</manifest><spine>{spine}</spine></package>"#));
    let lis: String = (0..n).map(|i| format!(r#"<li><a href="c{i}.xhtml">Part {}</a></li>"#, i + 1)).collect();
    put("OEBPS/nav.xhtml", format!(r#"<html xmlns:epub="http://www.idpf.org/2007/ops"><body><nav epub:type="toc"><ol>{lis}</ol></nav></body></html>"#));
    for i in 0..n {
        let paras: String = (0..8).map(|k| format!("<p>Paragraph {k} of part {}, long enough to fill a few lines of the column as a story's does.</p>", i + 1)).collect();
        put(&format!("OEBPS/c{i}.xhtml"), format!("<html><body><h1>Part {}</h1>{paras}</body></html>", i + 1));
    }
    z.finish().unwrap();
    let host = app.host.clone();
    app.shelf.import(vec![(path, "made-up.epub".into(), false)], host);
    assert!(until(app, t, 10.0, |a| a.shelf.books.iter().any(|b| b.title == "Series 1, the novel")), "imported");
    app.shelf.books.iter().find(|b| b.title == "Series 1, the novel").unwrap().id
}

#[test]
fn a_book_of_yours_stands_as_a_series_novel_and_its_contents_are_the_tab() {
    let (mut app, mut t, dir) = app("novel-book");
    app.series.insert(1, loaded(detail(1, 10)));
    let book = epub_on_shelf(&mut app, &mut t, 6);
    // From the series' menu: Search on Novels, for this series, with a row for your own copy.
    app.push(Route::Series(1));
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    crate::novel::find_for(&mut app, 1);
    step(&mut app, &mut t);
    step(&mut app, &mut t);
    assert_eq!(app.route(), &Route::Search);
    let row = app.canvas.inset_top + crate::novel::SEARCH_TOP + 8.0 + 40.0 + 24.0;
    tap(&mut app, &mut t, 120.0, row);
    assert_eq!(app.novels.pick, Some(1), "the picker of shelf books");
    step(&mut app, &mut t);
    // The sheet holds the page: a tap above it only closes it.
    tap(&mut app, &mut t, 120.0, row);
    assert_eq!(app.novels.pick, None);
    assert_eq!(app.novels.book_of(1), None);
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 120.0, row);
    assert_eq!(app.novels.pick, Some(1), "open again");
    step(&mut app, &mut t);
    // Its one book, the first row of the sheet (two rows of 52 and 12 under them, a head of 76).
    let h = app.canvas.h;
    let first = h - (76.0 + 52.0 * 2.0 + 12.0) + 76.0 + 26.0;
    tap(&mut app, &mut t, 120.0, first);
    assert_eq!(app.novels.book_of(1), Some(book), "the book is the series' novel");
    assert_eq!(app.route(), &Route::Series(1), "back on its page");
    step(&mut app, &mut t);
    assert!(app.st.series.novel, "on the Novel tab");
    // Its contents are read on a worker and become the tab's rows.
    assert!(until(&mut app, &mut t, 10.0, |a| a.docs.contains_key(&book)), "the book's contents");
    step(&mut app, &mut t);
    // The fourth row opens the book at its fourth part.
    let y0 = first_row(&app);
    tap(&mut app, &mut t, 60.0, y0 + crate::novel::ROW_H * 3.0 + 20.0);
    assert_eq!(app.route(), &Route::Book);
    let r = app.book.as_ref().unwrap();
    assert_eq!((r.id, r.novel), (book, None), "the book itself, as from the shelf");
    assert_eq!(r.restore.map(|p| p.section), Some(3));
    // Back: still on the novel. The bottom key reads on where the book's place is.
    while app.route() == &Route::Book && app.back() {}
    assert_eq!(app.route(), &Route::Series(1));
    step(&mut app, &mut t);
    assert!(app.st.series.novel);
    let h = app.canvas.h;
    tap(&mut app, &mut t, 60.0, h - (50.0 + 24.0) + 8.0 + 25.0);
    assert_eq!(app.route(), &Route::Book);
    assert_eq!(app.book.as_ref().map(|r| r.id), Some(book));
    while app.route() == &Route::Book && app.back() {}
    step(&mut app, &mut t);
    // The menu's item lets go of it without asking: the book stays on the shelf.
    let item = app.canvas.inset_top + 52.0 + 6.0 + 44.0 * 6.0 + 22.0;
    app.st.series.menu = true;
    step(&mut app, &mut t);
    tap(&mut app, &mut t, 230.0, item);
    assert!(!app.st.series.novel_confirm, "nothing is lost: no dialog");
    assert_eq!(app.novels.book_of(1), None);
    assert!(app.shelf.book(book).is_some() && !app.novels.has(1) && !app.st.series.novel);
    let _ = std::fs::remove_dir_all(dir);
}

#[test]
fn a_series_let_go_of_frees_its_book_and_a_merge_carries_it() {
    let mut nv = crate::novel::Novels::with_books(&[(1, 7), (2, 9), (3, 4)]);
    assert!(nv.has(1) && nv.book_of(2) == Some(9));
    // What the library says of a series' novel on the server says nothing of your book.
    nv.said(1, None);
    assert_eq!(nv.book_of(1), Some(7));
    // Series 2 merged into 1, which has a book: 1 keeps its own. Into 5, which has none: carried.
    nv.merged(2, 1);
    assert_eq!((nv.book_of(1), nv.book_of(2)), (Some(7), None));
    nv.merged(3, 5);
    assert_eq!((nv.book_of(5), nv.book_of(3)), (Some(4), None));
    assert_eq!(nv.unlink(1), Some(7));
    assert!(!nv.has(1));
}
