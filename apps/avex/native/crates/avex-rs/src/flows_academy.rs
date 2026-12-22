//! The Academy driven by taps (stage 6): the tab, "For you" from the coach's changes, the course,
//! the reader marking a lesson opened and finished, the links from the Coach and Gear pages and
//! Back from each, "Your numbers", and every drawing put on a canvas. A real store behind the real
//! worker; "today" pinned, no clock read, no network.

use std::sync::Arc;
use std::time::Duration;

use jiff::civil::{Date, date};
use relay_gym::academy as ac;
use relay_gym::avex::AcademyReads;

use crate::academy::{self, Data, From};
use crate::app::{App, Clock, Host, Next, Page, Tab, FONTS};
use crate::today::State;
use crate::draw::Canvas;
use crate::sketch;
use crate::store::{Link, Source};
use crate::ui::{Phase, Touch};

struct Quiet;
impl Host for Quiet {
    fn log(&self, _: &str) {}
}

const MON: Date = date(2026, 11, 30);
const LIMIT: Duration = Duration::from_secs(30);

fn app_on(source: Source) -> (App, u64) {
    app_at(source, MON)
}

fn app_at(source: Source, today: Date) -> (App, u64) {
    let mut a = App::new(Arc::new(Quiet), 0, Link::spawn(source), Clock::pinned(today));
    a.resize(780.0, 1736.0, 0.0, 0.0);
    assert!(a.settle_store(LIMIT), "the store answered");
    let mut now = 16_000_000;
    crate::clock::pin(now);
    a.frame(now);
    now += 16_000_000;
    (a, now)
}

fn frame(a: &mut App, now: &mut u64) -> Next {
    assert!(a.settle_store(LIMIT));
    crate::clock::pin(*now);
    let n = a.frame(*now);
    *now += 16_000_000;
    n
}

fn touch(a: &mut App, now: &mut u64, phase: Phase, x: f32, y: f32) {
    crate::clock::pin(*now);
    a.touch(Touch { id: 1, phase, x: x * 2.0, y: y * 2.0, t_ns: *now });
    *now += 20_000_000;
}

fn tap_mark(a: &mut App, now: &mut u64, name: &str) {
    if !a.ui.marks.iter().any(|m| m.0 == name) {
        frame(a, now);
    }
    let r = a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1).unwrap_or_else(|| {
        panic!("no {name} on screen: {:?}", a.ui.marks.iter().map(|m| &m.0).collect::<Vec<_>>())
    });
    let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
    touch(a, now, Phase::Down, x, y);
    touch(a, now, Phase::Up, x, y);
    crate::clock::pin(*now);
    a.frame(*now);
    *now += 16_000_000;
    frame(a, now);
}

fn marks(a: &App) -> Vec<String> {
    a.ui.marks.iter().map(|m| m.0.clone()).collect()
}

fn reads(a: &App) -> AcademyReads {
    match &a.state {
        Some(State::Ready { train, .. }) => train.academy.as_deref().cloned().expect("the Academy was read"),
        _ => panic!("not ready"),
    }
}

fn on_academy(source: Source) -> (App, u64) {
    let (mut a, mut now) = app_on(source);
    a.script("academy").unwrap();
    frame(&mut a, &mut now);
    (a, now)
}

/// The first lesson row whose middle is on screen above the tab bar.
fn row_on_screen(a: &App) -> String {
    a.ui.marks
        .iter()
        .find(|m| m.0.starts_with("lesson:") && m.1[1] > 0.0 && m.1[1] + m.1[3] / 2.0 < 760.0)
        .map(|m| m.0.clone())
        .unwrap_or_else(|| panic!("a lesson row on screen: {:?}", marks(a)))
}

#[test]
fn the_tab_opens_on_for_you_then_lists_every_track_with_its_lessons() {
    let (mut a, mut now) = on_academy(Source::CoachDemo(48, 5));
    let r = reads(&a);
    assert_eq!(r.events.iter().filter(|e| e.kind == "completed").count(), 9);
    let d = Data { reads: Some(&r), coach: a.coach_data() };
    let fy = d.for_you();
    assert!(!fy.is_empty(), "the demo coach changed something this fortnight");
    // Every lesson For you names comes from a change on record, through its lesson id.
    let changes: Vec<_> = a.coach_data().unwrap().record.iter().flat_map(|w| w.changes.clone()).collect();
    for f in &fy {
        assert!(changes.iter().any(|c| crate::coach::lesson_of(c).map(|l| l.id) == Some(f.lesson.id)), "{}", f.lesson.id);
    }
    // The opening slot leads with what the coach points to, then what is unopened, four at most.
    let feat = d.featured();
    assert_eq!(feat[0].id, fy[0].lesson.id);
    assert!(feat.len() <= academy::FEATURE_CAP && feat.len() > 1);
    // New: pointed to and never opened. The badge counts them.
    let fresh = d.fresh();
    assert!(!fresh.is_empty());
    for l in &fresh {
        assert!(fy.iter().any(|f| f.lesson.id == l.id) && !ac::state_of(l.id, &r.events).opened, "{}", l.id);
    }
    assert_eq!(academy::badge(d), fresh.len());
    // Every lesson has its row, under its track.
    let m = marks(&a);
    assert!(m.contains(&"featured".to_string()), "{m:?}");
    for l in &ac::LESSONS {
        assert!(m.contains(&format!("lesson:{}", l.id)), "{}", l.id);
    }
    // The opening block opens its lesson, marked opened through the store, and it is new no
    // more; Back returns to the tab.
    let first = feat[0].id;
    let was_fresh = fresh.iter().any(|l| l.id == first);
    tap_mark(&mut a, &mut now, "featured");
    assert_eq!(a.page, Page::Lesson);
    assert_eq!(a.lesson.as_ref().map(|r| r.id), Some(first));
    frame(&mut a, &mut now);
    let r = reads(&a);
    assert!(ac::state_of(first, &r.events).opened);
    let d = Data { reads: Some(&r), coach: a.coach_data() };
    assert_eq!(academy::badge(d), fresh.len() - usize::from(was_fresh));
    assert!(a.back());
    assert_eq!((a.page, a.tab), (Page::Tabs, Tab::Academy));
    // A row opens its own lesson.
    frame(&mut a, &mut now);
    let row = row_on_screen(&a);
    tap_mark(&mut a, &mut now, &row);
    assert_eq!(a.lesson.as_ref().map(|r| format!("lesson:{}", r.id)), Some(row));
}

#[test]
fn a_fresh_academy_opens_on_the_first_lessons_and_has_nothing_new() {
    let (a, _) = on_academy(Source::CoachDemo(48, 6));
    let r = reads(&a);
    assert!(r.events.is_empty());
    let d = Data { reads: Some(&r), coach: a.coach_data() };
    assert!(d.fresh().is_empty());
    assert_eq!(academy::badge(d), 0);
    let ids: Vec<&str> = d.featured().iter().map(|l| l.id).collect();
    let first4: Vec<&str> = ac::LESSONS.iter().take(4).map(|l| l.id).collect();
    assert_eq!(ids, first4, "unopened, in page order");
    let m = marks(&a);
    assert!(m.contains(&"featured".to_string()));
    assert_eq!(m.iter().filter(|k| k.starts_with("lesson:")).count(), ac::LESSONS.len());
}

#[test]
fn the_opening_slot_turns_every_ten_seconds_and_holds_while_scrolled() {
    let mut h = academy::Hub::default();
    let s = 1_000_000_000u64;
    assert_eq!(h.turn(5 * s, 4, false), (0, Some(15 * s)));
    assert_eq!(h.turn(14 * s, 4, false), (0, Some(15 * s)));
    assert_eq!(h.turn(15 * s, 4, false), (1, Some(25 * s)));
    assert_eq!(h.turn(25 * s, 4, false), (2, Some(35 * s)));
    // Held: it stays, asks for no frame, and gives the lesson a whole turn once let go.
    assert_eq!(h.turn(30 * s, 4, true), (2, None));
    assert_eq!(h.turn(36 * s, 4, true), (2, None));
    assert_eq!(h.turn(37 * s, 4, false), (2, Some(46 * s)));
    assert_eq!(h.turn(46 * s, 4, false), (3, Some(56 * s)));
    assert_eq!(h.turn(56 * s, 4, false), (0, Some(66 * s)));
    // Left for longer than a turn: it starts again on the first.
    assert_eq!(h.turn(120 * s, 4, false), (0, Some(130 * s)));
    // One lesson never turns.
    assert_eq!(h.turn(200 * s, 1, false), (0, None));
}

#[test]
fn a_lesson_is_finished_when_its_end_is_on_screen_and_only_once() {
    let (mut a, mut now) = on_academy(Source::CoachDemo(48, 6));
    a.script("lesson:gear.light_dumbbells").unwrap();
    frame(&mut a, &mut now);
    frame(&mut a, &mut now);
    let e = reads(&a).events;
    assert!(ac::state_of(ac::GEAR_LIGHT, &e).opened);
    assert!(!ac::state_of(ac::GEAR_LIGHT, &e).finished, "not read to the end yet");
    a.wheel(100_000.0);
    frame(&mut a, &mut now);
    frame(&mut a, &mut now);
    let e = reads(&a).events;
    assert!(ac::state_of(ac::GEAR_LIGHT, &e).finished);
    let n = e.iter().filter(|x| x.lesson_id == ac::GEAR_LIGHT).count();
    for _ in 0..3 {
        frame(&mut a, &mut now);
    }
    assert_eq!(reads(&a).events.iter().filter(|x| x.lesson_id == ac::GEAR_LIGHT).count(), n, "written once");
    // Next in the track opens the next lesson, and Back from it returns to the tab.
    tap_mark(&mut a, &mut now, "next");
    assert_eq!(a.lesson.as_ref().map(|r| r.id), Some(ac::GEAR_FIXED));
    tap_mark(&mut a, &mut now, "previous");
    assert_eq!(a.lesson.as_ref().map(|r| r.id), Some(ac::GEAR_LIGHT));
    assert!(a.back());
    assert_eq!((a.page, a.tab), (Page::Tabs, Tab::Academy));
}

#[test]
fn the_coach_pages_change_rows_link_their_lessons_and_back_returns_there() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 5));
    a.open_coach();
    frame(&mut a, &mut now);
    let rows = crate::coach::week_rows(a.coach_data().unwrap()).into_iter().cloned().collect::<Vec<_>>();
    let c = rows.first().expect("the demo's week has a change");
    let want = crate::coach::lesson_of(c).expect("its lesson").id;
    tap_mark(&mut a, &mut now, &format!("lesson:{}", c.id));
    assert_eq!(a.page, Page::Lesson);
    assert_eq!(a.lesson.as_ref().map(|r| (r.id, r.from)), Some((want, From::Coach)));
    assert!(a.back());
    assert_eq!(a.page, Page::Coach);
}

#[test]
fn the_gear_pages_advice_links_when_to_buy_heavier() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1));
    a.open_gear();
    frame(&mut a, &mut now);
    tap_mark(&mut a, &mut now, "lesson:buy-heavier");
    assert_eq!(a.lesson.as_ref().map(|r| (r.id, r.from)), Some((ac::GEAR_BUY, From::Gear)));
    // Its numbers are the standing advice's lifts.
    let r = reads(&a);
    let d = Data { reads: Some(&r), coach: a.coach_data() };
    let n = academy::numbers(ac::GEAR_BUY, d, &d.rules()).unwrap();
    assert!(!n.rows.is_empty(), "{n:?}");
    assert!(a.back());
    assert_eq!(a.page, Page::Gear);
}

#[test]
fn your_numbers_at_zero_say_so_and_with_history_show_the_owners_sets() {
    let rules = ac::Rules::default();
    let zero = Data { reads: None, coach: None };
    for id in academy::WITH_NUMBERS {
        if let Some(n) = academy::numbers(id, zero, &rules) {
            assert!(n.rows.is_empty(), "{id}: {n:?}");
            assert!(!n.line.is_empty(), "{id}");
        } else {
            assert_eq!(id, "coach.blocks", "only the block's needs the coach's read");
        }
    }
    assert!(academy::numbers("training.recovery", zero, &rules).is_none(), "a lesson without numbers has none");
    // A Thursday, so this week has workouts in it.
    let (a, _) = app_at(Source::CoachDemo(48, 5), date(2026, 12, 3));
    let r = reads(&a);
    assert!(!r.week_sets.is_empty(), "the demo trained this week");
    let d = Data { reads: Some(&r), coach: a.coach_data() };
    let rules = d.rules();
    let light = academy::numbers(ac::GEAR_LIGHT, d, &rules).unwrap();
    assert_eq!(light.rows.len(), 1, "{light:?}");
    assert!(light.rows[0].1.contains(" lb × "), "{light:?}");
    assert!(!academy::numbers("training.effort", d, &rules).unwrap().rows.is_empty());
    assert!(!academy::numbers("training.volume", d, &rules).unwrap().rows.is_empty());
    assert!(!academy::numbers("coach.blocks", d, &rules).unwrap().rows.is_empty());
    let fixed = academy::numbers(ac::GEAR_FIXED, d, &rules).unwrap();
    assert!(!fixed.rows.is_empty(), "the demo widened a range: {fixed:?}");
}

#[test]
fn every_figure_and_drawing_draws_with_ink() {
    let mut c = Canvas::new(FONTS);
    c.begin(780.0, 1736.0, 0.0, 0.0);
    let mut keys = 0;
    for l in &ac::LESSONS {
        let hero = crate::sketches::for_lesson(l.id).unwrap_or_else(|| panic!("{} has a drawing", l.id));
        let thumb = crate::sketches::thumb(l.id).unwrap_or_else(|| panic!("{} has a miniature", l.id));
        // A miniature has no words: it is drawn for its tile, not stripped from the hero.
        assert!(thumb.marks.iter().all(|m| !matches!(m, sketch::Mark::Label { .. })), "{}", l.id);
        assert_ne!(thumb, hero, "{}", l.id);
        for (k, s, place, w, h) in [("hero", &hero, sketch::FULL, 342.0, 200.0), ("thumb", &thumb, sketch::THUMB, 72.0, academy::THUMB_H - 16.0)] {
            let before = c.insts.len();
            sketch::draw(&mut c, &format!("{k}:{}", l.id), s, 24.0, 0.0, w, h, place);
            assert!(c.insts.len() >= before + 3, "{k} {} drew too little", l.id);
        }
        for key in l.figures() {
            keys += 1;
            let sketches: Vec<sketch::Sketch> = match key {
                crate::figures::RIR => (0..=5).map(crate::figures::rir).collect(),
                crate::figures::VOLUME => (0..=30).step_by(5).map(crate::figures::volume).collect(),
                crate::figures::WARMUP => (2..=16).map(|p| crate::figures::warmup(p, 15.0)).collect(),
                crate::figures::PROTEIN => (100..=310).step_by(30).map(crate::figures::protein).collect(),
                k => vec![crate::figures::drawing(k).unwrap_or_else(|| panic!("{k} is drawn"))],
            };
            for (i, s) in sketches.iter().enumerate() {
                assert!(academy::ink(s) >= 3, "{key} has ink");
                let before = c.insts.len();
                sketch::draw(&mut c, &format!("t:{key}:{i}"), s, 24.0, 0.0, 342.0, academy::FIG_H, sketch::FULL);
                assert!(c.insts.len() > before, "{key} drew nothing");
            }
            c.begin(780.0, 1736.0, 0.0, 0.0);
        }
    }
    assert_eq!(keys, 23);
    assert_eq!(crate::figures::DRAWN.len() + 4, 23);
}

#[test]
fn the_instruments_follow_kotlins_arithmetic() {
    // ProteinCalculator at 175 lb: 79.4 kg × 1.6 = 127 → 125 g, × 2.2 → 175 g, 31 g a meal.
    assert_eq!(crate::figures::protein_numbers(175), (125, 175, 31));
    // The warm-up on the stack: whole plates, never under one.
    assert_eq!(crate::figures::warmup_loads(10), [1, 5, 7, 9, 10]);
    assert_eq!(crate::figures::warmup_loads(2), [1, 1, 1, 2, 2]);
    assert_eq!(crate::figures::rir_verdict(2), "The usual target for a working set.");
    assert_eq!(crate::figures::volume_verdict(12), "The sweet spot: most of the growth, at a cost you recover from.");
}

#[test]
fn a_figure_slider_moves_by_touch_and_stops_on_whole_values() {
    let (mut a, mut now) = on_academy(Source::CoachDemo(48, 6));
    a.script("lesson:training.effort").unwrap();
    frame(&mut a, &mut now);
    // Scroll the explorer onto the screen, then drag its slider to the far right.
    let name = marks(&a).into_iter().find(|m| m.starts_with("figure-slider:"));
    let name = match name {
        Some(n) => n,
        None => {
            a.wheel(900.0);
            frame(&mut a, &mut now);
            marks(&a).into_iter().find(|m| m.starts_with("figure-slider:")).expect("the explorer's slider")
        }
    };
    let r = a.ui.marks.iter().find(|m| m.0 == name).unwrap().1;
    let y = r[1] + r[3] / 2.0;
    touch(&mut a, &mut now, Phase::Down, r[0] + 20.0, y);
    for k in 1..=10 {
        touch(&mut a, &mut now, Phase::Move, r[0] + 20.0 + k as f32 * 40.0, y);
        crate::clock::pin(now);
        a.frame(now);
    }
    touch(&mut a, &mut now, Phase::Up, r[0] + r[2], y);
    frame(&mut a, &mut now);
    assert_eq!(a.lesson.as_ref().map(|l| l.rir), Some(5), "dragged to five left");
}

#[test]
fn an_open_lesson_asks_for_no_frame_while_nothing_moves() {
    let (mut a, mut now) = on_academy(Source::CoachDemo(48, 5));
    // The tab asks for one frame, when its opening slot turns.
    assert!(matches!(frame(&mut a, &mut now), Next::At(at) if at > now + 9_000_000_000), "the slot's next turn");
    a.script("lesson:training.volume").unwrap();
    frame(&mut a, &mut now);
    frame(&mut a, &mut now);
    assert_eq!(frame(&mut a, &mut now), Next::OnInput);
    assert_eq!(frame(&mut a, &mut now), Next::OnInput);
}

#[test]
fn a_retired_id_opens_the_lesson_that_absorbed_it() {
    let (mut a, mut now) = on_academy(Source::CoachDemo(48, 6));
    a.script("lesson:coach.readiness_built_from").unwrap();
    frame(&mut a, &mut now);
    assert_eq!(a.lesson.as_ref().map(|r| r.id), Some("coach.readiness"));
    assert!(a.script("lesson:no.such").is_err());
}
