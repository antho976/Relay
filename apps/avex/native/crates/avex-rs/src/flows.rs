//! The app driven as a person would: taps in pixels through [`App::touch`], frames drawn, what
//! happened read back. No GPU: the canvas only fills its lists. The store is a real one, in
//! memory, behind the real worker thread; "today" is pinned, so nothing reads the clock.

use std::sync::Arc;
use std::time::{Duration, Instant};

use jiff::civil::{Date, Time, date};
use jiff::tz::TimeZone;
use relay_gym::avex::{Avex, Load, LogSet};

use crate::app::{App, Clock, Host, Next, Page, Tab};
use crate::kit;
use crate::store::{Cmd, Link, Source};
use crate::today::{self, Key, Mark, State};
use crate::ui::{Phase, Touch};
use crate::workout::Dialog;

struct Quiet;
impl Host for Quiet {
    fn log(&self, _: &str) {}
}

/// Tuesday 1 December 2026: a lifting day in the demo week (Mon, Tue, Thu, Fri).
const TUE: Date = date(2026, 12, 1);
const WED: Date = date(2026, 12, 2);
const LIMIT: Duration = Duration::from_secs(20);

/// A phone at 2x: 390 × 868 units, over `source`, its first answer in.
fn app_on(source: Source, today: Date) -> (App, u64) {
    let mut a = App::new(
        Arc::new(Quiet),
        0,
        Link::spawn(source),
        Clock::pinned(today),
    );
    a.resize(780.0, 1736.0, 0.0, 0.0);
    assert!(a.settle_store(LIMIT), "the store answered");
    let mut now = 16_000_000;
    crate::clock::pin(now);
    a.frame(now);
    now += 16_000_000;
    (a, now)
}

fn demo(today: Date) -> (App, u64) {
    app_on(Source::Demo(48), today)
}

/// A tap at (x, y) units, then a frame.
fn tap(a: &mut App, now: &mut u64, x: f32, y: f32) -> Next {
    let (px, py) = (x * 2.0, y * 2.0);
    crate::clock::pin(*now);
    a.touch(Touch {
        id: 1,
        phase: Phase::Down,
        x: px,
        y: py,
        t_ns: *now,
    });
    // As on a phone: the finger rests for a frame or more before it lifts.
    *now += 16_000_000;
    crate::clock::pin(*now);
    a.frame(*now);
    a.touch(Touch {
        id: 1,
        phase: Phase::Up,
        x: px,
        y: py,
        t_ns: *now + 50_000_000,
    });
    *now += 16_000_000;
    crate::clock::pin(*now);
    let n = a.frame(*now);
    *now += 16_000_000;
    n
}

/// A tap on the control the last frame named `name` ([`crate::ui::Ui::marks`]), then a frame.
pub(crate) fn tap_mark(a: &mut App, now: &mut u64, name: &str) -> Next {
    let r = a
        .ui
        .marks
        .iter()
        .find(|m| m.0 == name)
        .map(|m| m.1)
        .unwrap_or_else(|| panic!("no {name} on screen"));
    tap(a, now, r[0] + r[2] / 2.0, r[1] + r[3] / 2.0)
}

/// Let the worker answer, then draw.
fn settle(a: &mut App, now: &mut u64) {
    assert!(a.settle_store(LIMIT));
    a.frame(*now);
    *now += 16_000_000;
}

fn train(a: &App) -> &today::Train {
    match &a.state {
        Some(State::Ready { train, .. }) => train,
        other => panic!("not on Train: {other:?}"),
    }
}

/// An empty store with the first run's program on Mon, Tue, Thu, Fri, made at `made`.
fn planned(made: i64) -> Avex {
    let mut a = Avex::open_in_memory().unwrap();
    crate::store::build(&mut a, &crate::seed::DAYS, 7, made).unwrap();
    a
}

/// A finished workout of the program day `key` on `d` at 18:00 UTC: two sets of its first lift.
fn trained(a: &mut Avex, key: &str, d: Date, reps: i32) {
    let t = crate::seed::at(d, Time::constant(18, 0, 0, 0), &TimeZone::UTC);
    let p = a.program().unwrap().unwrap();
    let day = p.days.iter().find(|x| x.day_key == key).unwrap();
    let slot = &day.slots[0];
    let def = relay_gym::library::by_id(&slot.exercise_id).unwrap();
    let load = match def.unit {
        relay_gym::library::ExerciseUnit::Dumbbell => Load::Lb(20.0),
        relay_gym::library::ExerciseUnit::Weight => Load::Lb(50.0),
        relay_gym::library::ExerciseUnit::Plates => {
            a.set_setting("stack_plates", "16", t).unwrap();
            Load::Plates(5.0)
        }
        relay_gym::library::ExerciseUnit::Bodyweight => Load::Bodyweight,
    };
    let s = a.start_workout(key, t).unwrap();
    for i in 0..2 {
        a.log_set(&LogSet {
            session: s,
            exercise_id: slot.exercise_id.clone(),
            slot_key: Some(slot.slot_key.clone()),
            uid: None,
            load,
            reps,
            rpe: None,
            to_failure: false,
            duration_seconds: None,
            assisted: false,
            warmup: false,
            completed_at: t + 60_000 * (i + 1),
        })
        .unwrap();
    }
    a.finish_workout(s, t + 45 * 60_000).unwrap();
}

fn state_of(a: &Avex, today: Date) -> State {
    today::state(
        &crate::store::snapshot(a, today, &TimeZone::UTC, relay_gym::rest::Clocks { boot_ms: 0, wall_ms: 0 })
            .unwrap(),
        today,
        &TimeZone::UTC,
    )
}

fn keys(a: &Avex) -> Vec<String> {
    a.program()
        .unwrap()
        .unwrap()
        .days
        .iter()
        .map(|d| d.day_key.clone())
        .collect()
}

// The worker

#[test]
fn the_worker_answers_without_the_ui_thread_waiting() {
    let mut a = App::new(
        Arc::new(Quiet),
        0,
        Link::spawn(Source::Memory),
        Clock::pinned(TUE),
    );
    a.resize(780.0, 1736.0, 0.0, 0.0);
    // Hold the worker: its answer to Load comes only after the stall.
    a.send(Cmd::Stall(Duration::from_millis(400)));
    let t = Instant::now();
    for i in 0..5 {
        a.frame(16_000_000 * (i + 1));
    }
    assert!(
        t.elapsed() < Duration::from_millis(300),
        "five frames waited on the worker: {:?}",
        t.elapsed()
    );
    assert!(a.state.is_none(), "nothing has answered yet");
    // The look's read and the front pass sent at start, then the stall.
    assert_eq!(a.store.pending(), 3);
    assert!(a.settle_store(LIMIT));
    assert!(matches!(a.state, Some(State::Setup(_))), "{:?}", a.state);
    assert_eq!(a.store.pending(), 0);
}

#[test]
fn a_store_that_does_not_open_says_where() {
    // A file where the folder should be.
    let dir = std::env::temp_dir().join(format!("avex-rs-not-a-dir-{}", std::process::id()));
    std::fs::write(&dir, b"x").unwrap();
    let (a, _) = app_on(Source::Dir(dir.join("inner")), TUE);
    let why = a.unopened.clone().expect("the open failed");
    assert!(why.contains(&dir.display().to_string()), "{why}");
    std::fs::remove_file(&dir).unwrap();
}

// First run

#[test]
fn an_empty_store_opens_on_the_first_run_page_without_tabs() {
    let (a, _) = app_on(Source::Memory, TUE);
    let State::Setup(s) = a.state.as_ref().unwrap() else {
        panic!()
    };
    assert_eq!(s.gear[0], ("Dumbbells".into(), "10 and 20 lb pairs".into()));
    assert_eq!(s.gear[1].0, "The stack");
}

#[test]
fn the_first_run_builds_a_program_and_lands_on_train() {
    let (mut a, mut now) = app_on(Source::Memory, TUE);
    // The history question first: start empty.
    assert!(!a.setup.week);
    tap_mark(&mut a, &mut now, "empty");
    tap_mark(&mut a, &mut now, "continue");
    assert!(a.setup.week);
    a.frame(now);
    now += 16_000_000;
    // Saturday on, Friday off: Mon, Tue, Thu, Sat.
    tap_mark(&mut a, &mut now, "day:5");
    tap_mark(&mut a, &mut now, "day:4");
    assert_eq!(a.setup.days, [true, true, false, true, false, true, false]);
    // Build my plan.
    tap_mark(&mut a, &mut now, "build");
    assert!(a.setup.building);
    settle(&mut a, &mut now);
    let t = train(&a);
    assert_eq!(a.tab, Tab::Train);
    assert_eq!(t.key_words, "Start workout");
    let marks: Vec<Mark> = t.week.iter().map(|w| w.1).collect();
    assert_eq!(
        marks,
        [
            Mark::Missed,
            Mark::Today,
            Mark::CardioPlanned,
            Mark::Planned,
            Mark::Rest,
            Mark::Planned,
            Mark::CardioPlanned
        ]
    );
    assert_eq!(t.week_count, "0 of 4");
}

#[test]
fn the_weekdays_are_kept_as_the_kotlin_schedule() {
    let a = planned(0);
    let k = keys(&a);
    assert_eq!(k.len(), 4);
    let want = format!("{},{},,{},{},,", k[0], k[1], k[2], k[3]);
    assert_eq!(a.setting(today::SCHEDULE_KEY).unwrap().unwrap(), want);
    assert_eq!(
        a.setting(today::MODE_KEY).unwrap().as_deref(),
        Some("weekday")
    );
    assert_eq!(today::parse_schedule(&want)[3], k[2]);
}

// Today's answer

#[test]
fn a_training_day_names_the_day_and_its_size() {
    let a = planned(0);
    let State::Ready {
        train: t,
        workout: None,
    } = state_of(&a, TUE)
    else {
        panic!()
    };
    let p = a.program().unwrap().unwrap();
    assert_eq!(t.title, p.days[1].name);
    assert_eq!(t.key, Key::Start(p.days[1].day_key.clone()));
    assert_eq!(t.date, "Today · Tue 1 Dec");
    assert_eq!(t.reason, "Your first workout on this plan.");
    let sets: u32 = p.days[1].slots.iter().map(|s| s.sets).sum();
    assert!(
        t.plan.starts_with(&format!(
            "{} exercises · {sets} sets · about ",
            p.days[1].slots.len()
        )),
        "{}",
        t.plan
    );
    assert!(t.plan.ends_with(" min"));
}

#[test]
fn a_rest_day_says_what_is_next() {
    let mut a = planned(0);
    let k = keys(&a);
    trained(&mut a, &k[1], TUE, 10);
    let State::Ready { train: t, .. } = state_of(&a, WED) else {
        panic!()
    };
    let p = a.program().unwrap().unwrap();
    assert_eq!(t.title, "Rest today");
    assert_eq!(t.key, Key::Anyway(k[2].clone()));
    assert_eq!(t.key_words, "Train anyway");
    assert_eq!(t.reason, format!("{} is tomorrow.", p.days[2].name));
    assert!(
        t.plan
            .starts_with(&format!("Next: {} · Thu · about ", p.days[2].name)),
        "{}",
        t.plan
    );
    assert_eq!(t.week[2].1, Mark::RestToday);
    // A training day already trained reads as rest, with what was done.
    let State::Ready { train: t, .. } = state_of(&a, TUE) else {
        panic!()
    };
    assert_eq!(t.title, "Rest today");
    assert!(
        t.reason
            .starts_with(&format!("You trained {} today. ", p.days[1].name)),
        "{}",
        t.reason
    );
}

#[test]
fn an_open_workout_is_resumed() {
    let mut a = planned(0);
    let k = keys(&a);
    a.start_workout(
        &k[0],
        crate::seed::at(TUE, Time::constant(7, 5, 0, 0), &TimeZone::UTC),
    )
    .unwrap();
    let State::Ready {
        train: t,
        workout: Some(w),
    } = state_of(&a, TUE)
    else {
        panic!()
    };
    assert_eq!(t.key, Key::Resume);
    assert_eq!(t.reason, "You started it at 07:05.");
    let p = a.program().unwrap().unwrap();
    assert_eq!(t.title, p.days[0].name);
    assert_eq!(w.name, p.days[0].name);
    assert_eq!(w.day.slots.len(), p.days[0].slots.len());
    assert_eq!(w.day.slots[0].reps, p.days[0].slots[0].reps);
}

// The week and the readings

#[test]
fn the_week_marks_trained_missed_today_planned_and_rest() {
    let mut a = planned(0);
    let k = keys(&a);
    // Monday trained, Tuesday missed, today Thursday.
    trained(&mut a, &k[0], date(2026, 11, 30), 10);
    let State::Ready { train: t, .. } = state_of(&a, date(2026, 12, 3)) else {
        panic!()
    };
    let marks: Vec<Mark> = t.week.iter().map(|w| w.1).collect();
    assert_eq!(
        marks,
        [
            Mark::Trained,
            Mark::Missed,
            Mark::Rest,
            Mark::Today,
            Mark::Planned,
            Mark::Rest,
            Mark::Rest
        ]
    );
    assert_eq!(t.week_count, "1 of 4");
    assert_eq!(t.today, 3);
    // Last week's workouts are not this week's.
    let State::Ready { train: t, .. } = state_of(&a, date(2026, 12, 7)) else {
        panic!()
    };
    assert_eq!(t.week_count, "0 of 4");
}

#[test]
fn the_readings_at_zero_say_so_in_their_own_shape() {
    let a = planned(0);
    let State::Ready { train: t, .. } = state_of(&a, TUE) else {
        panic!()
    };
    let [lw, bw] = &t.readings;
    assert_eq!(
        (lw.value.as_deref(), lw.note.as_str()),
        (None, "No workout finished yet")
    );
    assert!(lw.trend.is_empty());
    assert_eq!(
        (bw.value.as_deref(), bw.note.as_str()),
        (None, "No weigh-ins yet")
    );
    assert!(t.recent.is_empty());
    assert!(t.coach.is_none(), "the narrow reads take no coach");
}

#[test]
fn the_last_workout_reads_against_the_one_before() {
    let mut a = planned(0);
    let k = keys(&a);
    trained(&mut a, &k[0], date(2026, 11, 23), 10);
    let State::Ready { train: t, .. } = state_of(&a, TUE) else {
        panic!()
    };
    assert_eq!(t.readings[0].note, "Your first on record");
    trained(&mut a, &k[0], date(2026, 11, 30), 11);
    let State::Ready { train: t, .. } = state_of(&a, TUE) else {
        panic!()
    };
    let r = &t.readings[0];
    assert_eq!(r.note, "10% over the one before");
    assert_eq!(r.trend.len(), 2);
    assert!(r.trend[1] > r.trend[0]);
    assert_eq!(t.recent.len(), 2);
    assert_eq!(
        (t.recent[0].weekday.as_str(), t.recent[0].day.as_str()),
        ("MON", "30")
    );
    assert!(
        t.recent[0].note.starts_with("45 min · 1 lift · 2 sets"),
        "{}",
        t.recent[0].note
    );
    assert_eq!(today::thousands(8240.4), "8,240");
}

// Start, Back, Resume, Discard

#[test]
fn start_then_back_then_resume() {
    let (mut a, mut now) = demo(TUE);
    assert!(matches!(train(&a).key, Key::Start(_)));
    // Start workout: the key's middle, wherever the answer's lines put it.
    let key = a.ui.marks.iter().find(|m| m.0 == "train-key").expect("Train's key is named").1;
    tap(&mut a, &mut now, key[0] + key[2] / 2.0, key[1] + key[3] / 2.0);
    assert_eq!(a.page, Page::Tabs, "the page waits for the worker");
    settle(&mut a, &mut now);
    assert_eq!(a.page, Page::Workout);
    // Back with nothing logged asks: "Nothing logged yet", Discard workout / Keep going.
    assert!(a.back());
    a.frame(now);
    assert_eq!(a.wk.dialog, Some(Dialog::Leave { nothing: true }));
    assert!(a.back(), "Back closes the dialog");
    assert_eq!(a.wk.dialog, None);
    assert_eq!(a.page, Page::Workout);
}

// The shell

#[test]
fn the_bar_is_76_units_at_the_bottom_with_four_tabs() {
    let (a, _) = demo(TUE);
    assert_eq!(a.canvas.h, 868.0);
    let [_, y, _, h] = kit::tabs_area(&a.canvas);
    assert_eq!((y, h), (792.0, 76.0));
    assert_eq!(
        kit::TABS.map(|t| t.0),
        ["Train", "Cardio", "Academy", "Profile"]
    );
}

#[test]
fn tabs_are_hit_by_quarters_of_the_width() {
    let (a, _) = demo(TUE);
    let c = &a.canvas;
    assert_eq!(kit::tab_at(c, 10.0, 800.0), Some(0));
    assert_eq!(kit::tab_at(c, 97.0, 860.0), Some(0));
    assert_eq!(kit::tab_at(c, 98.0, 830.0), Some(1));
    assert_eq!(kit::tab_at(c, 200.0, 830.0), Some(2));
    assert_eq!(kit::tab_at(c, 389.0, 830.0), Some(3));
    assert_eq!(kit::tab_at(c, 200.0, 791.0), None, "above the bar");
}

#[test]
fn tapping_a_tab_switches_page_and_back_returns_to_train() {
    let (mut a, mut now) = demo(TUE);
    for (x, tab) in [
        (150.0, Tab::Cardio),
        (240.0, Tab::Academy),
        (333.0, Tab::Profile),
        (56.0, Tab::Train),
    ] {
        tap(&mut a, &mut now, x, 830.0);
        assert_eq!(a.tab, tab);
    }
    tap(&mut a, &mut now, 333.0, 830.0);
    assert!(a.back());
    assert_eq!(a.tab, Tab::Train);
    assert!(!a.back(), "nowhere further back from Train");
}

#[test]
fn an_idle_app_asks_for_no_frame() {
    let (mut a, mut now) = demo(TUE);
    assert_eq!(a.frame(now), Next::OnInput);
    now += 16_000_000;
    assert_eq!(a.frame(now), Next::OnInput);
}

#[test]
fn a_tap_on_the_bar_reaches_nothing_under_it() {
    // Recent runs under the bar: a tap there is the bar's.
    let (mut a, mut now) = demo(TUE);
    tap(&mut a, &mut now, 340.0, 800.0);
    assert_eq!(a.tab, Tab::Profile);
    assert_eq!(a.last_act, None);
}

#[test]
fn tabs_parse_by_name() {
    assert_eq!(Tab::parse("academy"), Some(Tab::Academy));
    assert_eq!(Tab::parse("Train"), Some(Tab::Train));
    assert_eq!(Tab::parse("gym"), None);
}
