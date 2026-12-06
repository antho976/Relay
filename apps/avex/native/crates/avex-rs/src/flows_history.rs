//! History and a workout's page driven as a person would: taps in pixels on the controls the pages
//! name ([`crate::ui::Ui::marks`]), a real store (the demo in memory, or one in a folder) behind
//! the real worker. Today is pinned; nothing reads the real clock or the network.

use std::sync::Arc;
use std::time::Duration;

use jiff::civil::{Date, Time, date};
use jiff::tz::TimeZone;
use relay_gym::avex::{Avex, HistoryKind, HistoryQuery, HistoryRow, Load, LogSet};

use crate::app::{App, Clock, Host, Page};
use crate::session::{From, Metric};
use crate::store::{Link, Source};
use crate::ui::{Phase, Touch};

struct Quiet;
impl Host for Quiet {
    fn log(&self, _: &str) {}
}

/// Tuesday 1 December 2026: the demo's five weeks lie before it.
const TUE: Date = date(2026, 12, 1);
const LIMIT: Duration = Duration::from_secs(20);
const FRAME: u64 = 16_000_000;

struct T {
    a: App,
    now: u64,
}

impl T {
    fn with(link: Link, today: Date) -> T {
        let mut a = App::new(Arc::new(Quiet), FRAME, link, Clock::pinned(today));
        a.resize(780.0, 1736.0, 0.0, 0.0);
        assert!(a.settle_store(LIMIT));
        let mut t = T { a, now: FRAME };
        t.frame();
        t
    }

    fn demo() -> T {
        T::with(Link::spawn(Source::Demo(48)), TUE)
    }

    fn frame(&mut self) {
        self.now += FRAME;
        crate::clock::pin(self.now);
        self.a.frame(self.now);
    }

    fn settle(&mut self) {
        assert!(self.a.settle_store(LIMIT), "the store answered");
        self.frame();
        self.frame();
    }

    fn mark(&self, name: &str) -> Option<[f32; 4]> {
        self.a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1)
    }

    fn names(&self) -> Vec<String> {
        self.a.ui.marks.iter().map(|m| m.0.clone()).collect()
    }

    /// Where a named control is, scrolled into view (clear of the tab bar) first.
    fn find(&mut self, name: &str) -> (f32, f32) {
        for _ in 0..6 {
            let r = self
                .mark(name)
                .unwrap_or_else(|| panic!("no control {name}: {:?}", self.names()));
            let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
            if (8.0..760.0).contains(&y) {
                return (x, y);
            }
            self.a.wheel((y - 400.0) * 2.0);
            self.frame();
        }
        panic!("{name} would not scroll into view");
    }

    fn touch(&mut self, phase: Phase, x: f32, y: f32) {
        crate::clock::pin(self.now);
        self.a.touch(Touch { id: 1, phase, x: x * 2.0, y: y * 2.0, t_ns: self.now });
    }

    fn press(&mut self, name: &str) {
        let (x, y) = self.find(name);
        self.touch(Phase::Down, x, y);
        self.now += 50_000_000;
        self.touch(Phase::Up, x, y);
        self.frame();
        self.frame();
    }

    /// Train's "ALL HISTORY →", then the first page in.
    fn history(&mut self) {
        self.press("all-history");
        assert_eq!(self.a.page, Page::History);
        self.settle();
    }

    fn h(&self) -> &crate::history::Local {
        self.a.hist.as_ref().expect("History is open")
    }

    fn s(&self) -> &crate::session::Local {
        self.a.sess.as_ref().expect("a workout's page is open")
    }

    fn ids(&self) -> Vec<i64> {
        self.h()
            .rows
            .iter()
            .map(|r| match r {
                HistoryRow::Workout(w) => w.session.id,
                HistoryRow::Cardio(c) => -c.id,
            })
            .collect()
    }
}

/// The demo store as the worker makes it, for the tests to read beside the app.
fn demo_store() -> Avex {
    let mut a = Avex::open_in_memory().unwrap();
    crate::seed::demo(&mut a, TUE, &TimeZone::UTC, 48).unwrap();
    a
}

fn q(kind: HistoryKind, text: &str) -> HistoryQuery {
    HistoryQuery { kind, text: text.into(), limit: 1000, ..Default::default() }
}

fn ids_of(rows: &[HistoryRow]) -> Vec<i64> {
    rows.iter()
        .map(|r| match r {
            HistoryRow::Workout(w) => w.session.id,
            HistoryRow::Cardio(c) => -c.id,
        })
        .collect()
}

/// A workout's page with its uids blanked: the demo stores made twice share everything else.
fn no_uids(mut d: relay_gym::avex::SessionDetail) -> relay_gym::avex::SessionDetail {
    d.session.uid.clear();
    if let Some(p) = &mut d.previous {
        p.uid.clear();
    }
    for x in &mut d.exercises {
        x.logged.uid.clear();
        for s in &mut x.logged.sets {
            s.uid.clear();
        }
    }
    d
}

fn scratch(name: &str) -> std::path::PathBuf {
    let dir = std::env::temp_dir().join(format!("avex-rs-h-{name}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    dir
}

#[test]
fn history_counts_its_months_and_each_lens_narrows_it() {
    let store = demo_store();
    let mut t = T::demo();
    t.history();
    let h = t.h();
    let all = q(HistoryKind::All, "");
    assert_eq!(h.counts, store.history_counts(&all).unwrap());
    assert_eq!(h.months, store.history_months(&all, &TimeZone::UTC).unwrap());
    assert_eq!(
        crate::history::count_line(&h.counts, &TimeZone::UTC),
        format!("{} workouts and 0 cardio sessions since Oct 2026", h.counts.workouts)
    );
    assert!(h.months.len() >= 2, "October and November: {:?}", h.months);
    assert_eq!(t.ids(), ids_of(&store.history_rows(&HistoryQuery { limit: 30, ..all.clone() }).unwrap()));

    for (lens, kind) in [("lens:prs", HistoryKind::Records), ("lens:gym", HistoryKind::Gym), ("lens:cardio", HistoryKind::Cardio)] {
        t.press(lens);
        assert_eq!(t.h().kind, kind);
        t.settle();
        let want = q(kind, "");
        assert_eq!(t.ids(), ids_of(&store.history_rows(&want).unwrap()), "{lens}");
        assert_eq!(t.h().counts, store.history_counts(&want).unwrap(), "{lens}");
        assert_eq!(t.h().months, store.history_months(&want, &TimeZone::UTC).unwrap(), "{lens}");
    }
    // Cardio is honest at zero: no rows, the count line at zero, the narrowed empty state.
    assert!(t.h().rows.is_empty());
    assert_eq!(crate::history::count_line(&t.h().counts, &TimeZone::UTC), "0 workouts and 0 cardio sessions");
    assert!(t.h().narrowed());
    assert!(t.h().rows.iter().all(|r| matches!(r, HistoryRow::Workout(w) if w.has_record)));
    t.press("lens:all");
    t.settle();
    assert_eq!(t.h().kind, HistoryKind::All);
    assert_eq!(t.h().counts, store.history_counts(&all).unwrap());
}

#[test]
fn the_strip_is_the_stores_month_and_leaves_with_a_lens() {
    use crate::history::Heat;
    let mut t = T::demo();
    t.history();
    let h = t.h().heat.clone();
    assert_eq!(h.len(), TUE.days_in_month() as usize);
    assert!(t.mark("heat").is_some(), "the strip is on the whole list");
    // Each red cell is a day the store has a finished workout on, and no other is.
    let s = demo_store();
    let tz = jiff::tz::TimeZone::UTC;
    let ms = |d: Date| crate::seed::at(d, jiff::civil::Time::midnight(), &tz);
    for (i, day) in h.iter().enumerate() {
        let d = TUE.first_of_month().checked_add(jiff::Span::new().days(i as i64)).unwrap();
        let lifted = !s.week(ms(d), ms(d.tomorrow().unwrap())).unwrap().sessions.is_empty();
        assert_eq!(day.heat == Heat::Lifted, lifted, "{d}");
    }
    assert_ne!(h[TUE.day() as usize - 1].heat, Heat::Missed, "today, not trained yet, is never a missed day");
    // A lens is about its rows: the strip goes, and comes back with All.
    t.press("lens:gym");
    t.settle();
    assert!(t.mark("heat").is_none());
    t.press("lens:all");
    t.settle();
    assert!(t.mark("heat").is_some());
}

#[test]
fn search_narrows_the_list_and_closing_it_clears_it() {
    let store = demo_store();
    let mut t = T::demo();
    t.history();
    let before = t.ids();
    t.press("search");
    assert!(t.a.focus.is(crate::history::SEARCH), "the field has the keyboard");
    for ch in "lower".chars() {
        t.a.type_text(&ch.to_string());
        t.frame();
    }
    t.settle();
    assert_eq!(t.h().query, "lower");
    let want = ids_of(&store.history_rows(&q(HistoryKind::All, "lower")).unwrap());
    assert!(!want.is_empty() && want.len() < before.len());
    assert_eq!(t.ids(), want);
    assert_eq!(t.h().counts.workouts as usize, want.len());
    // Nothing matches: Kotlin's words for a narrowed list.
    for ch in "zzz".chars() {
        t.a.type_text(&ch.to_string());
        t.frame();
    }
    t.settle();
    assert!(t.h().rows.is_empty() && t.h().narrowed());
    t.press("close-search");
    t.settle();
    assert_eq!((t.h().query.as_str(), t.h().search_open), ("", false));
    assert_eq!(t.ids(), before);
}

/// A store in a folder with `n` finished workouts, one a day before `today`.
fn many(dir: &std::path::Path, n: i64, today: Date) {
    let mut a = Avex::open(&dir.join("avex.db")).unwrap();
    let made = crate::seed::at(today.checked_sub(jiff::Span::new().days(n + 2)).unwrap(), Time::midnight(), &TimeZone::UTC);
    crate::store::build(&mut a, &crate::seed::DAYS, 7, made).unwrap();
    let p = a.program().unwrap().unwrap();
    let day = &p.days[0];
    for k in 0..n {
        let d = today.checked_sub(jiff::Span::new().days(n - k)).unwrap();
        let at = crate::seed::at(d, Time::constant(18, 0, 0, 0), &TimeZone::UTC);
        let s = a.start_workout(&day.day_key, at).unwrap();
        for (j, slot) in day.slots.iter().take(2).enumerate() {
            let def = relay_gym::library::by_id(&slot.exercise_id).unwrap();
            let load = match def.unit {
                relay_gym::library::ExerciseUnit::Plates => {
                    a.set_setting("stack_plates", "16", at).unwrap();
                    Load::Plates(4.0)
                }
                relay_gym::library::ExerciseUnit::Bodyweight => Load::Bodyweight,
                relay_gym::library::ExerciseUnit::Dumbbell => Load::Lb(20.0),
                relay_gym::library::ExerciseUnit::Weight => Load::Lb(50.0),
            };
            a.log_set(&LogSet {
                session: s,
                exercise_id: slot.exercise_id.clone(),
                slot_key: Some(slot.slot_key.clone()),
                uid: None,
                load,
                reps: 8 + (k % 3) as i32,
                rpe: Some(8.0),
                to_failure: false,
                duration_seconds: None,
                assisted: false,
                warmup: false,
                completed_at: at + 60_000 * (j as i64 + 1),
            })
            .unwrap();
        }
        a.finish_workout(s, at + 40 * 60_000).unwrap();
    }
}

#[test]
fn scrolling_pages_in_the_next_rows_and_keeps_those_on_screen() {
    let dir = scratch("paging");
    many(&dir, 45, TUE);
    let store = Avex::open(&dir.join("avex.db")).unwrap();
    let mut t = T::with(Link::spawn(Source::Dir(dir.clone())), TUE);
    t.a.open_history();
    t.settle();
    assert_eq!(t.h().rows.len(), crate::history::PAGE, "one page first");
    assert_eq!(t.h().counts.workouts, 45, "the count line is for the whole history");
    let first = t.ids();
    // Scroll toward the end: the next page is asked for, the rows in stay while it comes.
    t.a.store.send(crate::store::Cmd::Stall(Duration::from_millis(300)), t.a.clock.when(0));
    t.a.wheel(100_000.0);
    t.frame();
    assert!(t.h().loading, "the next page was asked for");
    assert_eq!(t.ids(), first, "the rows on screen stay while it comes");
    t.settle();
    assert_eq!(t.h().rows.len(), 45);
    assert_eq!(t.ids()[..30], first[..]);
    assert_eq!(t.ids(), ids_of(&store.history_rows(&q(HistoryKind::All, "")).unwrap()));
    assert!(t.h().done);
    drop(store);
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn a_row_opens_its_workout_whose_page_is_the_stores() {
    let store = demo_store();
    let mut t = T::demo();
    t.history();
    let id = t.ids()[1];
    t.press(&format!("row:{id}"));
    assert_eq!(t.a.page, Page::Session);
    t.settle();
    assert_eq!((t.s().id, t.s().from), (id, From::History));
    let d = t.s().detail().unwrap().clone();
    assert_eq!(no_uids(d.clone()), no_uids(store.session(id).unwrap()), "the page's figures are the store's");
    let figs = crate::session::figures(&d);
    assert_eq!(figs[1].0, d.session.set_count.to_string());
    assert_eq!(figs[0].0, relay_gym::units::format_volume_compact(d.session.total_volume_lb, false));
    // No watch yet: heart rate says what fills it.
    assert!(d.hr.is_none());
    assert!(t.mark("no-watch").is_some());
    // Back: History again, its rows and place kept.
    let rows = t.ids();
    assert!(t.a.back());
    t.frame();
    assert_eq!(t.a.page, Page::History);
    assert_eq!(t.ids(), rows);
    assert!(t.a.back());
    t.frame();
    assert_eq!((t.a.page, t.a.hist.is_none()), (Page::Tabs, true));
}

#[test]
fn the_lenses_change_the_lift_rows_and_a_lift_opens_and_closes() {
    let mut t = T::demo();
    t.history();
    let id = t.ids()[0];
    t.press(&format!("row:{id}"));
    t.settle();
    let d = t.s().detail().unwrap().clone();
    let plate = t.s().page.as_ref().unwrap().plate_lb;
    let x = &d.exercises[0];
    let mut seen = Vec::new();
    for (tab, m) in [("metric:volume", Metric::Volume), ("metric:reps", Metric::Reps), ("metric:effort", Metric::Effort), ("metric:weight", Metric::Weight)] {
        t.press(tab);
        assert_eq!(t.s().metric, m);
        seen.push(crate::session::lift_value(x, m, plate));
    }
    assert_eq!(seen[3], crate::history::load_words(x.top_weight_lb.unwrap(), &x.logged.unit, plate));
    assert_eq!(seen[1], x.logged.sets.iter().map(|s| s.reps as i64).sum::<i64>().to_string());
    assert_eq!(seen[0], crate::session::grouped(x.volume_lb as i64));
    assert!(seen.iter().collect::<std::collections::HashSet<_>>().len() >= 3, "{seen:?}");
    // Bars / Line per lens.
    t.press("style:line");
    assert!(t.s().line[0]);
    t.press("metric:reps");
    assert!(!t.s().line[2], "each lens keeps its own");
    t.press("metric:weight");
    // The first lift is open; a tap closes it, another opens it; a second lift opens beside it.
    assert!(t.s().is_open(0, &x.logged.name));
    assert!(t.mark("set:0:0").is_some());
    t.press("lift:0");
    assert!(!t.s().is_open(0, &x.logged.name));
    assert!(t.mark("set:0:0").is_none());
    t.press("lift:1");
    assert!(t.s().is_open(1, &d.exercises[1].logged.name));
    assert!(t.mark("set:1:0").is_some());
    t.press("lift:0");
    assert!(t.mark("set:0:0").is_some());
    // ALL-TIME TREND: the lift's own page (stage 7); Back returns to the workout's page.
    t.press("trend:0");
    assert_eq!(t.a.page, Page::Lift);
    assert_eq!(t.a.lift.as_ref().map(|l| l.id.as_str()), Some(x.logged.exercise_id.as_str()));
    t.settle();
    let p = t.a.lift.as_ref().and_then(|l| l.page.clone()).flatten().expect("the lift's page read");
    assert_eq!(p.exercise_id, x.logged.exercise_id);
    assert!(t.a.back());
    assert_eq!(t.a.page, Page::Session);
}

#[test]
fn an_effort_set_from_the_page_lands_in_the_store_and_the_export() {
    let dir = scratch("effort");
    let mut t = T::with(Link::spawn_with_export(Source::Demo(48), Some(dir.clone())), TUE);
    t.history();
    let id = t.ids()[0];
    t.press(&format!("row:{id}"));
    t.settle();
    let x = t.s().detail().unwrap().exercises[0].clone();
    let set = crate::session::effort_set(&x).unwrap().clone();
    t.press("effort-link:0");
    assert!(t.s().effort_open.contains(&set.id));
    t.press("effort:0");
    t.settle();
    let after = t.s().detail().unwrap().exercises[0].logged.sets.iter().find(|s| s.id == set.id).unwrap().rpe;
    assert_eq!(after, Some(10.0), "the page read again");
    let text = std::fs::read_to_string(dir.join(crate::store::EXPORT_FILE)).unwrap();
    let h = relay_gym::export::read(&text, crate::store::EXPORT_FILE, "2026-12-01T12:00:00Z").unwrap();
    let s = h.sessions.iter().max_by_key(|s| s.started_at).unwrap();
    let rated: Vec<Option<f64>> = s.exercises[0].sets.iter().map(|x| x.rpe).collect();
    assert_eq!(rated.last().copied().flatten(), Some(10.0), "{rated:?}");
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn train_opens_a_recent_workout_and_history_and_back_returns() {
    let mut t = T::demo();
    let recent: Vec<String> = t.names().into_iter().filter(|n| n.starts_with("recent:")).collect();
    assert_eq!(recent.len(), 3);
    let id: i64 = recent[0][7..].parse().unwrap();
    t.press(&recent[0]);
    assert_eq!(t.a.page, Page::Session);
    t.settle();
    assert_eq!((t.s().id, t.s().from), (id, From::Train));
    assert!(t.a.back());
    t.frame();
    assert_eq!((t.a.page, t.a.sess.is_none()), (Page::Tabs, true));
    t.history();
    assert_eq!(t.ids()[0], id, "the newest first, as Recent");
    assert!(t.a.back());
    t.frame();
    assert_eq!(t.a.page, Page::Tabs);
}
