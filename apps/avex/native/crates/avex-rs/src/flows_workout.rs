//! The workout screen driven as a person would: taps (and holds and swipes) in pixels on the
//! controls the page names ([`crate::ui::Ui::marks`]), a real store in memory (or in a folder)
//! behind the real worker. Time is the frames' clock on a pinned day; nothing reads the real clock.

use std::sync::Arc;
use std::time::Duration;

use jiff::civil::{Date, date};
use relay_gym::avex::LoggedSet;

use crate::app::{App, Clock, Host, Next, Page};
use crate::store::{Link, Source};
use crate::today::{State, Workout};
use crate::ui::{Phase, Touch};
use crate::workout::Dialog;

/// The tests' host: says nothing, and records each link it is handed instead of opening it, and
/// each buzz instead of playing it.
#[derive(Default)]
struct Quiet {
    links: std::sync::Mutex<Vec<String>>,
    buzzes: std::sync::Mutex<Vec<crate::haptic::Haptic>>,
}
impl Host for Quiet {
    fn log(&self, _: &str) {}
    fn open_link(&self, url: &str) {
        self.links.lock().unwrap().push(url.to_string());
    }
    fn haptic(&self, kind: crate::haptic::Haptic) {
        self.buzzes.lock().unwrap().push(kind);
    }
}

/// Monday 30 November 2026: Upper A in the demo week.
const MON: Date = date(2026, 11, 30);
const LIMIT: Duration = Duration::from_secs(20);
const FRAME: u64 = 16_000_000;

struct T {
    a: App,
    now: u64,
    host: Arc<Quiet>,
}

impl T {
    fn on(source: Source, now: u64) -> T {
        T::with(Link::spawn(source), now)
    }

    fn with(link: Link, now: u64) -> T {
        let host = Arc::new(Quiet::default());
        let mut a = App::new(host.clone(), now, link, Clock::pinned(MON));
        a.resize(780.0, 1736.0, 0.0, 0.0);
        assert!(a.settle_store(LIMIT));
        let mut t = T { a, now, host };
        t.frame();
        t
    }

    /// The demo store, Upper A started and past its warm-up.
    fn lifting() -> T {
        let mut t = T::on(Source::Demo(48), FRAME);
        let k = t.a.train_key().unwrap();
        t.a.key(k);
        t.settle();
        assert_eq!(t.a.page, Page::Workout);
        t.press("lift");
        t.settle();
        assert!(!t.w().warmup_open);
        t
    }

    fn frame(&mut self) -> Next {
        self.now += FRAME;
        crate::clock::pin(self.now);
        self.a.frame(self.now)
    }

    fn settle(&mut self) {
        assert!(self.a.settle_store(LIMIT), "the store answered");
        self.frame();
    }

    /// Move the clock on by `secs` seconds and draw.
    fn wait(&mut self, secs: u64) -> Next {
        self.now += secs * 1_000_000_000;
        self.frame()
    }

    fn w(&self) -> &Workout {
        match &self.a.state {
            Some(State::Ready {
                workout: Some(w), ..
            }) => w,
            other => panic!("no workout: {other:?}"),
        }
    }

    fn sets(&self, slot: usize) -> Vec<LoggedSet> {
        crate::day::sets(&self.w().day.slots[slot])
    }

    fn mark(&self, name: &str) -> Option<[f32; 4]> {
        self.a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1)
    }

    fn has(&self, name: &str) -> bool {
        self.mark(name).is_some()
    }

    /// Where a named control is, scrolled into view first.
    fn find(&mut self, name: &str) -> (f32, f32) {
        for _ in 0..4 {
            let r = self
                .mark(name)
                .unwrap_or_else(|| panic!("no control {name}: {:?}", self.names()));
            let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
            if (0.0..868.0).contains(&y) {
                return (x, y);
            }
            self.a.wheel((y - 400.0) * 2.0);
            self.frame();
        }
        panic!("{name} would not scroll into view");
    }

    fn names(&self) -> Vec<String> {
        self.a.ui.marks.iter().map(|m| m.0.clone()).collect()
    }

    fn touch(&mut self, phase: Phase, x: f32, y: f32) {
        crate::clock::pin(self.now);
        self.a.touch(Touch {
            id: 1,
            phase,
            x: x * 2.0,
            y: y * 2.0,
            t_ns: self.now,
        });
    }

    fn press(&mut self, name: &str) {
        let (x, y) = self.find(name);
        self.touch(Phase::Down, x, y);
        self.now += 50_000_000;
        self.touch(Phase::Up, x, y);
        self.frame();
        self.frame();
    }

    /// Hold a control `ms` long, drawing frames as the app asks.
    fn hold(&mut self, name: &str, ms: u64) {
        let (x, y) = self.find(name);
        self.touch(Phase::Down, x, y);
        let end = self.now + ms * 1_000_000;
        while self.now < end {
            self.frame();
        }
        self.touch(Phase::Up, x, y);
        self.frame();
    }

    /// Swipe a control to the left, most of the screen's width.
    fn swipe_left(&mut self, name: &str) {
        let (x, y) = self.find(name);
        self.touch(Phase::Down, x + 100.0, y);
        for k in 1..=10 {
            self.now += FRAME;
            self.touch(Phase::Move, x + 100.0 - 25.0 * k as f32, y);
            self.frame();
        }
        self.now += 10_000_000;
        self.touch(Phase::Up, x + 100.0 - 250.0, y);
        self.frame();
    }

    /// Log the shown lift's next set with the box as it is.
    fn log(&mut self) {
        let n = self
            .names()
            .into_iter()
            .find(|m| m.starts_with("LOG SET "))
            .expect("LOG SET is showing");
        self.press(&n);
        self.settle();
    }
}

#[test]
fn logging_draws_the_row_at_once_and_fills_the_store() {
    let mut t = T::lifting();
    assert!(t.has("LOG SET 1"));
    let (x, y) = t.find("LOG SET 1");
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Up, x, y);
    t.frame();
    t.frame();
    assert_eq!(t.a.wk.pending.len(), 1, "drawn before the worker answers");
    assert!(t.has("row:0"));
    t.settle();
    assert!(t.a.wk.pending.is_empty());
    let s = t.sets(0);
    assert_eq!(s.len(), 1);
    // The box opened on last time's set: 4 plates × 8.
    assert_eq!((s[0].plates, s[0].reps), (Some(4.0), 8));
    assert!(t.has("LOG SET 2"));
}

#[test]
fn the_weight_stepper_never_leaves_the_weights_owned() {
    let mut t = T::lifting();
    for _ in 0..20 {
        t.press("PL+");
    }
    let load = t.a.wk.input.as_ref().unwrap().load;
    assert_eq!(
        load,
        Some(relay_gym::avex::Load::Plates(16.0)),
        "the stack holds 16"
    );
    for _ in 0..20 {
        t.press("PL-");
    }
    assert_eq!(
        t.a.wk.input.as_ref().unwrap().load,
        Some(relay_gym::avex::Load::Plates(1.0))
    );
    t.log();
    assert_eq!(t.sets(0)[0].plates, Some(1.0));
    // A dumbbell lift: only 10 and 20.
    let db = t
        .w()
        .day
        .slots
        .iter()
        .position(|s| s.exercise_id == "db-bench-press")
        .expect("DB Bench Press is on Upper A");
    t.a.wk.snack = None;
    t.frame();
    t.press("upnext");
    t.press(&format!("upnext:{db}"));
    for (key, want) in [("LB+", 20.0), ("LB+", 20.0), ("LB-", 10.0), ("LB-", 10.0)] {
        t.press(key);
        assert_eq!(
            t.a.wk.input.as_ref().unwrap().load,
            Some(relay_gym::avex::Load::Lb(want))
        );
    }
}

#[test]
fn holding_log_set_repeats_the_last_set() {
    let mut t = T::lifting();
    t.press("REPS+");
    t.log();
    // Change the box, then hold: the repeat is the last set, not the box.
    t.press("PL+");
    t.hold("LOG SET 2", 600);
    t.settle();
    let s = t.sets(0);
    assert_eq!(s.len(), 2);
    assert_eq!((s[1].plates, s[1].reps), (s[0].plates, s[0].reps));
    assert_eq!(s[1].reps, 9);
}

#[test]
fn a_row_is_edited_in_place_and_swiped_away_with_undo() {
    let mut t = T::lifting();
    t.log();
    t.press("row:0");
    assert!(t.a.wk.editing.is_some());
    t.press("edit:REPS+");
    t.press("edit:WEIGHT+");
    t.press("edit:ok");
    t.settle();
    let s = t.sets(0);
    assert_eq!((s[0].plates, s[0].reps), (Some(5.0), 9));
    t.a.wk.snack = None;
    t.swipe_left("row:0");
    assert_eq!(
        t.a.wk.snack.as_ref().map(|s| s.text.as_str()),
        Some("Set deleted")
    );
    assert!(t.a.wk.dialog.is_none(), "a snackbar, never a confirm");
    t.settle();
    assert!(t.sets(0).is_empty());
    t.press("undo");
    t.settle();
    assert_eq!(t.a.notice, None);
    let s = t.sets(0);
    assert_eq!((s.len(), s[0].reps), (1, 9));
}

#[test]
fn the_reps_left_row_asks_after_the_last_set_and_lands_as_rpe() {
    let mut t = T::lifting();
    t.log();
    t.log();
    assert!(!t.has("effort:0"), "not before the lift's last set");
    t.log();
    assert!(t.has("effort:2"));
    t.press("effort:2");
    t.settle();
    assert_eq!(t.sets(0)[2].rpe, Some(8.0));
    assert!(!t.has("effort:2"), "gone once answered");
}

#[test]
fn the_rpe_picker_sets_a_rows_chip() {
    let mut t = T::lifting();
    t.log();
    t.press("rpe:0");
    assert!(t.has("rpe=7.5"));
    t.press("rpe=7.5");
    t.settle();
    assert_eq!(t.sets(0)[0].rpe, Some(7.5));
}

#[test]
fn the_rest_starts_runs_to_zero_and_answers_its_controls() {
    let mut t = T::lifting();
    let next = t.w().next_rest[0];
    t.log();
    let tm = t.a.wk.timer.expect("a rest started");
    assert_eq!(tm.total_seconds, next);
    assert_eq!(t.w().timer, Some(tm), "saved in the draft");
    let start = t.a.rest_ms();
    // The rest reaches zero by the frames' clock.
    t.wait(next as u64 + 1);
    assert!(t.a.wk.timer.unwrap().is_finished(t.a.rest_ms()));
    assert_eq!(
        t.frame(),
        Next::OnInput,
        "a finished rest asks for no frame"
    );
    // A fresh rest: +30s, a preset, the saved rest.
    t.log();
    t.press("rest:line");
    assert_eq!(t.a.wk.dialog, Some(Dialog::Rest));
    let now = t.a.rest_ms();
    let before = t.a.wk.timer.unwrap().remaining_seconds(now);
    t.press("+30s");
    let now = t.a.rest_ms();
    assert_eq!(t.a.wk.timer.unwrap().remaining_seconds(now), before + 30);
    t.press("−30s");
    t.press("1:00");
    let tm = t.a.wk.timer.unwrap();
    assert_eq!(
        (tm.total_seconds, tm.remaining_seconds(t.a.rest_ms())),
        (60, 60),
        "a preset restarts it"
    );
    t.press("always");
    t.settle();
    assert_eq!(t.w().day.slots[0].pref.rest_seconds, Some(60));
    assert_eq!(t.w().timer.map(|x| x.total_seconds), Some(60));
    assert!(start > 0);
}

/// A rest that ended with the app in the background (the alarm said it) does not buzz again when
/// the app comes back to the front.
#[test]
fn a_rest_that_ended_in_the_background_does_not_buzz_on_return() {
    let mut t = T::lifting();
    let took = |t: &T| std::mem::take(&mut *t.host.buzzes.lock().unwrap());
    t.log();
    took(&t);
    let left = t.a.wk.timer.unwrap().remaining_seconds(t.a.rest_ms()) as u64;
    assert!(left > 20, "a rest runs");
    t.wait(1);
    // Away (no frames) through the rest's end, then back to the front.
    t.now += (left + 30) * 1_000_000_000;
    t.a.front();
    t.settle();
    t.frame();
    assert!(took(&t).is_empty(), "nothing replays what happened away");
}

#[test]
fn a_logged_set_a_repeat_and_the_rests_last_seconds_buzz_once_each() {
    use crate::haptic::Haptic;
    let mut t = T::lifting();
    let took = |t: &T| std::mem::take(&mut *t.host.buzzes.lock().unwrap());
    assert!(took(&t).is_empty(), "opening the workout buzzes nothing");
    t.log();
    let first = if t.sets(0)[0].is_pr { Haptic::Record } else { Haptic::SetLogged };
    assert_eq!(took(&t), vec![first]);
    t.hold("LOG SET 2", 600);
    t.settle();
    assert_eq!(t.sets(0).len(), 2);
    let second = if t.sets(0)[1].is_pr { Haptic::Record } else { Haptic::SetLogged };
    assert_eq!(took(&t), vec![second], "the hold to repeat buzzes as a logged set");
    // The rest: a frame is asked for at ten seconds left, which ticks; its end pulses.
    let left = t.a.wk.timer.unwrap().remaining_seconds(t.a.rest_ms()) as u64;
    t.wait(left - 11);
    assert!(took(&t).is_empty());
    t.wait(2);
    assert_eq!(took(&t), vec![Haptic::Countdown]);
    t.wait(1);
    assert!(took(&t).is_empty(), "once per crossing");
    t.wait(10);
    assert_eq!(took(&t), vec![Haptic::RestDone]);
    t.frame();
    assert!(took(&t).is_empty());
}

#[test]
fn skip_and_un_skip() {
    let mut t = T::lifting();
    let first = t.w().day.slots[0].exercise_id.clone();
    t.press("skip");
    t.settle();
    assert!(t.w().day.slots[0].skipped);
    assert_ne!(t.a.wk.shown.as_deref(), Some(first.as_str()), "moved on");
    t.press("done:0");
    assert_eq!(t.a.wk.shown.as_deref(), Some(first.as_str()));
    t.press("skip");
    t.settle();
    assert!(!t.w().day.slots[0].skipped);
}

#[test]
fn done_with_this_exercise_moves_on() {
    let mut t = T::lifting();
    t.log();
    t.press("DONE WITH THIS EXERCISE");
    t.settle();
    assert!(t.w().day.slots[0].finished_early);
    assert_eq!(
        t.a.wk.shown.as_deref(),
        Some(t.w().day.slots[1].exercise_id.as_str())
    );
}

#[test]
fn the_last_lift_offers_finish_and_lands_on_train() {
    let mut t = T::lifting();
    for _ in 0..40 {
        if t.has("FINISH WORKOUT →") {
            break;
        }
        if t.has("MOVE TO NEXT →") {
            t.press("MOVE TO NEXT →");
            continue;
        }
        t.log();
        t.wait(150);
    }
    assert!(t.has("FINISH WORKOUT →"));
    assert!(
        t.w()
            .day
            .slots
            .iter()
            .all(|s| !crate::day::sets(s).is_empty())
    );
    t.press("FINISH WORKOUT →");
    t.settle();
    assert_eq!(t.a.page, Page::Summary);
    t.press("complete");
    assert_eq!(t.a.page, Page::Tabs);
    match &t.a.state {
        Some(State::Ready { workout, train }) => {
            assert!(workout.is_none());
            assert_eq!(train.recent[0].weekday, "MON");
        }
        other => panic!("{other:?}"),
    }
}

#[test]
fn finish_with_lifts_not_started_asks() {
    let mut t = T::lifting();
    t.log();
    t.press("finish");
    let Some(Dialog::Untouched(names)) = t.a.wk.dialog.clone() else {
        panic!("{:?}", t.a.wk.dialog)
    };
    assert_eq!(names.len(), t.w().day.slots.len() - 1);
    t.press("Keep going");
    assert_eq!(t.a.wk.dialog, None);
    t.press("finish");
    t.press("Finish anyway");
    t.settle();
    assert_eq!(t.a.page, Page::Summary);
    t.press("complete");
    assert_eq!(t.a.page, Page::Tabs);
    assert!(matches!(
        &t.a.state,
        Some(State::Ready { workout: None, .. })
    ));
}

/// The screen stays on only while a workout is open (`Shell::ongoing`, which `applyShell` turns
/// into FLAG_KEEP_SCREEN_ON): it goes with a discard, and with a finish once the summary is up.
#[test]
fn the_screen_is_let_go_after_a_discard_and_after_a_finish() {
    let ongoing = |t: &T| t.a.last_shell.as_ref().is_some_and(|s| s.ongoing.is_some());
    let mut t = T::lifting();
    t.log();
    assert!(ongoing(&t), "a workout open keeps it on");
    assert!(t.a.back());
    t.frame();
    t.press("Discard");
    t.settle();
    assert!(!ongoing(&t), "a discard lets it go");
    let mut t = T::lifting();
    t.log_all(true);
    t.press("FINISH WORKOUT →");
    t.settle();
    assert_eq!(t.a.page, Page::Summary);
    assert!(!ongoing(&t), "the summary is not a workout");
}

#[test]
fn back_offers_resume_later() {
    let mut t = T::lifting();
    t.log();
    assert!(t.a.back());
    t.frame();
    assert_eq!(t.a.wk.dialog, Some(Dialog::Leave { nothing: false }));
    t.press("Resume later");
    t.settle();
    assert_eq!(t.a.page, Page::Tabs);
    assert!(matches!(
        &t.a.state,
        Some(State::Ready {
            workout: Some(_),
            ..
        })
    ));
}

#[test]
fn killed_and_reopened_mid_rest_the_rest_is_at_the_same_second() {
    let dir = std::env::temp_dir().join(format!("avex-rs-rest-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let mut t = T::on(Source::Dir(dir.clone()), FRAME);
    // An empty store: make the plan with the first run's key, then start.
    t.press_first_run();
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    t.press("lift");
    t.settle();
    t.log();
    t.wait(37);
    let left = t.a.wk.timer.unwrap().remaining_seconds(t.a.rest_ms());
    let at = t.now;
    drop(t);
    let mut u = T::on(Source::Dir(dir.clone()), at);
    let k = u.a.train_key().unwrap();
    assert_eq!(k, crate::today::Key::Resume);
    u.a.key(k);
    u.frame();
    let tm = u.a.wk.timer.expect("the rest came back");
    assert_eq!(
        tm.remaining_seconds(u.a.rest_ms() - FRAME as i64 / 1_000_000),
        left
    );
    std::fs::remove_dir_all(&dir).unwrap();
}

impl T {
    fn press_first_run(&mut self) {
        // "Start empty", Continue, then "Build my plan" (setup.rs).
        self.press("empty");
        self.press("continue");
        self.press("build");
        self.settle();
    }
}

#[test]
fn no_frame_is_asked_for_while_nothing_moves() {
    let mut t = T::lifting();
    assert_eq!(t.frame(), Next::OnInput);
    t.log();
    t.a.wk.snack = None;
    assert!(matches!(t.frame(), Next::At(_)), "a running rest ticks");
    t.press("rest:line");
    t.press("pause");
    // Paused: nothing moves.
    t.a.wk.dialog = None;
    t.frame();
    assert_eq!(t.frame(), Next::OnInput);
}

// Stage 2c: typing, notes, swap, the hold menu, warm-up sets, adding a lift, the warm-up's
// drills, Undo, and the overlay rule.

impl T {
    /// Type as a person types: one frame a character.
    fn type_in(&mut self, s: &str) {
        for ch in s.chars() {
            self.a.type_text(&ch.to_string());
            self.frame();
        }
    }

    /// Tap a field and empty it (Backspace over what it held).
    fn field(&mut self, name: &str) {
        self.press(name);
        for _ in 0..12 {
            self.a.backspace();
        }
        self.frame();
    }

    fn enter(&mut self) {
        self.a.enter();
        self.frame();
        self.frame();
    }

    /// Show the lift with this library id (through Up next).
    fn go_to(&mut self, ex: &str) -> usize {
        let j = self
            .w()
            .day
            .slots
            .iter()
            .position(|s| s.exercise_id == ex)
            .unwrap_or_else(|| panic!("{ex} is not on the day"));
        if self.a.wk.shown.as_deref() != Some(ex) {
            self.press("upnext");
            self.press(&format!("upnext:{j}"));
        }
        self.a.wk.snack = None;
        self.frame();
        j
    }
}

const DB: &str = "db-bench-press";

#[test]
fn a_typed_weight_and_reps_are_logged() {
    let mut t = T::lifting();
    t.field("field:w");
    assert!(t.a.focus.is("w"), "the weight has the keyboard");
    t.type_in("5");
    t.field("field:r");
    t.type_in("12");
    assert_eq!(
        t.a.wk.input.as_ref().map(|i| (i.load, i.reps)),
        Some((Some(relay_gym::avex::Load::Plates(5.0)), 12))
    );
    t.log();
    let s = t.sets(0);
    assert_eq!((s[0].plates, s[0].reps), (Some(5.0), 12));
    assert!(t.a.focus.id.is_none(), "logging puts the keyboard away");
}

#[test]
fn twenty_x_twelve_fills_both_fields_typed_or_pasted() {
    let mut t = T::lifting();
    t.go_to(DB);
    t.field("field:w");
    t.type_in("20x");
    assert!(t.a.focus.is("r"), "the x moves on to the reps");
    t.type_in("12");
    let i = t.a.wk.input.clone().unwrap();
    assert_eq!(
        (i.load, i.reps, i.wtext.as_str()),
        (Some(relay_gym::avex::Load::Lb(20.0)), 12, "20")
    );
    // The whole shorthand at once (a paste, or the keyboard's whole text on Android).
    t.field("field:w");
    t.a.set_text_sel("10x9", None);
    t.frame();
    let i = t.a.wk.input.clone().unwrap();
    assert_eq!((i.load, i.reps), (Some(relay_gym::avex::Load::Lb(10.0)), 9));
    t.enter();
    assert!(t.a.focus.is("r"), "Enter in the weight moves to the reps");
    t.enter();
    t.settle();
    let j = t.go_to(DB);
    assert_eq!(t.sets(j).len(), 1, "Enter in the reps logs the set");
}

#[test]
fn a_typed_load_the_owner_does_not_have_is_refused_in_words() {
    let mut t = T::lifting();
    let j = t.go_to(DB);
    t.field("field:w");
    t.type_in("15");
    t.enter();
    t.type_in("10");
    t.enter();
    t.settle();
    assert!(t.sets(j).is_empty(), "nothing logged");
    let n = t.a.notice.clone().unwrap_or_default();
    assert!(
        n.contains("You have no 15 lb dumbbells") && n.contains("not logged"),
        "{n}"
    );
    assert!(t.a.wk.pending.is_empty());
}

#[test]
fn the_note_is_saved_and_pinned_as_the_cue() {
    let mut t = T::lifting();
    t.press("note");
    t.press("note-well");
    t.type_in("Elbows in");
    t.a.done_typing();
    t.frame();
    t.settle();
    let slot = &t.w().day.slots[0];
    assert_eq!(
        slot.logged.as_ref().map(|l| l.note.as_str()),
        Some("Elbows in")
    );
    assert!(t.has("pin"));
    t.press("pin");
    t.settle();
    assert_eq!(t.w().day.slots[0].pref.pinned_note, "Elbows in");
    t.press("pin");
    t.settle();
    assert_eq!(t.w().day.slots[0].pref.pinned_note, "", "Unpin cue");
}

#[test]
fn the_session_note_is_saved_from_its_dialog() {
    let mut t = T::lifting();
    t.press("session-note");
    assert_eq!(t.a.wk.dialog, Some(Dialog::SessionNote));
    t.press("session-note-well");
    t.type_in("Slept badly");
    t.press("Save");
    t.settle();
    assert_eq!(t.w().journal, "Slept badly");
    assert_eq!(t.a.wk.dialog, None);
}

#[test]
fn swap_for_today_then_every_week_and_the_refusal_after_a_set() {
    let mut t = T::lifting();
    let planned = t.w().day.slots[0].exercise_id.clone();
    t.press("swap");
    let Some(crate::workout::Sheet::Swap {
        picked: Some(pick),
        every: false,
        ..
    }) = t.a.wk.sheet.clone()
    else {
        panic!("{:?}", t.a.wk.sheet)
    };
    assert_eq!(
        pick,
        t.w().swap_options[t.w().day.slots[0].slot_key.as_ref().unwrap()][0].id,
        "the lead candidate is picked"
    );
    t.press("swap-go");
    t.settle();
    let s = &t.w().day.slots[0];
    assert_eq!(
        (
            s.exercise_id.as_str(),
            s.planned_exercise_id.as_str(),
            s.swapped_today
        ),
        (pick.as_str(), planned.as_str(), true)
    );
    // Every week: the name opens the picker too.
    t.press("name");
    assert!(t.a.wk.sheet.is_some());
    let other = t.w().swap_options[t.w().day.slots[0].slot_key.as_ref().unwrap()][0].id;
    t.press("Every week");
    t.press("swap-go");
    t.settle();
    let s = &t.w().day.slots[0];
    assert_eq!(
        (
            s.exercise_id.as_str(),
            s.planned_exercise_id.as_str(),
            s.swapped_today
        ),
        (other, other, false),
        "the program changed"
    );
    // Kotlin's prompt after a swap for every week; Keep it changes nothing.
    assert!(matches!(t.a.wk.dialog, Some(Dialog::Dislike { .. })));
    t.press("Keep it");
    assert_eq!(t.a.wk.dialog, None);
    // Once the lift has a set, Kotlin's words and no sheet.
    t.log();
    t.a.wk.snack = None;
    t.frame();
    t.press("swap");
    assert!(t.a.wk.sheet.is_none());
    assert_eq!(
        t.a.wk.snack.as_ref().map(|s| s.text.as_str()),
        Some(crate::workout::SWAP_AFTER_SETS)
    );
}

#[test]
fn the_hold_menu_skips_swaps_and_ramps() {
    let mut t = T::lifting();
    t.hold("name", 600);
    let first = t.w().day.slots[0].exercise_id.clone();
    assert_eq!(t.a.wk.dialog, Some(Dialog::Hold(first.clone())));
    t.press("Swap exercise");
    assert!(
        t.a.wk.dialog.is_none() && matches!(t.a.wk.sheet, Some(crate::workout::Sheet::Swap { .. }))
    );
    t.a.back();
    t.frame();
    assert!(t.a.wk.sheet.is_none(), "Back closes the sheet");
    // Warm-up sets: a row fills the box.
    t.hold("name", 600);
    t.press("Warm-up sets");
    assert!(matches!(t.a.wk.dialog, Some(Dialog::Ramp(_))));
    assert!(t.has("ramp:0"), "{:?}", t.names());
    t.press("ramp:0");
    let i = t.a.wk.input.clone().unwrap();
    assert_eq!(
        (i.load, i.reps),
        (Some(relay_gym::avex::Load::Plates(2.0)), 8),
        "4 plates' ramp opens on 2 × 8"
    );
    assert!(t.a.wk.dialog.is_none());
    // Skip.
    t.hold("name", 600);
    t.press("Skip exercise");
    t.settle();
    assert!(t.w().day.slots[0].skipped);
    assert_ne!(t.a.wk.shown.as_deref(), Some(first.as_str()));
}

#[test]
fn a_lift_is_added_for_today_from_the_pool() {
    let mut t = T::lifting();
    let n = t.w().day.slots.len();
    t.press("upnext");
    t.press("add");
    assert_eq!(t.a.wk.sheet, Some(crate::workout::Sheet::Add));
    t.press("search");
    t.type_in("goblet");
    assert!(
        t.has("add:goblet-squat") && !t.has("add:db-row"),
        "{:?}",
        t.names()
    );
    t.press("add:goblet-squat");
    t.settle();
    let w = t.w();
    assert_eq!(w.day.slots.len(), n + 1);
    assert_eq!(w.day.slots[n].exercise_id, "goblet-squat");
    assert_eq!(t.a.wk.shown.as_deref(), Some("goblet-squat"));
}

#[test]
fn the_warm_ups_drills_tick_and_the_open_lift_survive_a_reopen() {
    let dir = std::env::temp_dir().join(format!("avex-rs-warm-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let mut t = T::on(Source::Dir(dir.clone()), FRAME);
    t.press_first_run();
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    assert!(t.w().warmup_open);
    assert!(t.w().day.warmup.len() >= 2, "the day's drills by rule");
    t.press("tick:1");
    t.settle();
    let ticked = t.w().day.warmup[1].uid.clone();
    assert_eq!(t.w().day.warmup_done, std::slice::from_ref(&ticked));
    t.press("lift");
    t.settle();
    let second = t.w().day.slots[1].exercise_id.clone();
    t.press("upnext");
    t.press("upnext:1");
    t.settle();
    let at = t.now;
    drop(t);
    let mut u = T::on(Source::Dir(dir.clone()), at);
    let k = u.a.train_key().unwrap();
    u.a.key(k);
    u.frame();
    assert_eq!(u.w().day.warmup_done, [ticked]);
    assert!(!u.w().warmup_open, "Start lifting is kept");
    assert_eq!(
        u.a.wk.shown.as_deref(),
        Some(second.as_str()),
        "back on the lift it showed"
    );
    std::fs::remove_dir_all(&dir).unwrap();
}

#[test]
fn undo_puts_a_deleted_set_back_at_its_place() {
    let mut t = T::lifting();
    for r in 0..3 {
        t.press("REPS+");
        t.log();
        t.wait(120);
        assert_eq!(t.sets(0).len(), r + 1);
    }
    t.a.wk.snack = None;
    t.frame();
    let before: Vec<(i64, i32)> = t.sets(0).iter().map(|s| (s.id, s.reps)).collect();
    t.swipe_left("row:1");
    t.settle();
    assert_eq!(t.sets(0).len(), 2);
    t.press("undo");
    t.settle();
    let after: Vec<(i64, i32)> = t.sets(0).iter().map(|s| (s.id, s.reps)).collect();
    assert_eq!(after, before, "the same set, at its place");
}

#[test]
fn a_tap_outside_a_sheet_closes_it_and_reaches_nothing_under_it() {
    let mut t = T::lifting();
    t.press("swap");
    assert!(t.a.wk.sheet.is_some());
    // Back's arrow is at the top left, under the scrim.
    let (x, y) = t.find("back");
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Up, x, y);
    t.frame();
    t.frame();
    assert!(t.a.wk.sheet.is_none(), "closed");
    assert_eq!(t.a.wk.dialog, None, "Back under it was not pressed");
    // A dialog too.
    t.press("session-note");
    let (x, y) = t.find("back");
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Up, x, y);
    t.frame();
    assert_eq!(t.a.wk.dialog, None);
}

// Stage 2d: the chart sheet, the finish summary, VIDEO, "Different day", "Back to", the export and
// the keyboard over a field.

impl T {
    /// Log every set of every lift (the effort row answered "2" on every lift but the first), and
    /// stop at FINISH WORKOUT.
    fn log_all(&mut self, rate: bool) {
        for _ in 0..60 {
            if self.has("FINISH WORKOUT →") {
                break;
            }
            if rate && self.has("effort:2") && self.a.wk.shown != self.w().day.slots.first().map(|s| s.exercise_id.clone()) {
                self.press("effort:2");
                self.settle();
            }
            if self.has("MOVE TO NEXT →") {
                self.press("MOVE TO NEXT →");
                continue;
            }
            self.log();
            self.wait(150);
        }
        assert!(self.has("FINISH WORKOUT →"));
        if rate && self.has("effort:2") {
            self.press("effort:2");
            self.settle();
        }
    }

    fn summary(&self) -> &crate::summary::Summary {
        &self.a.summary.as_ref().expect("the summary is open").s
    }
}

fn scratch(name: &str) -> std::path::PathBuf {
    let dir = std::env::temp_dir().join(format!("avex-rs-{name}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    dir
}

#[test]
fn the_strip_opens_the_lifts_chart_with_its_points_and_bests() {
    let mut t = T::lifting();
    let ex = t.w().day.slots[0].exercise_id.clone();
    t.press("strip");
    assert_eq!(t.a.wk.sheet, Some(crate::workout::Sheet::Chart(ex.clone())));
    let h: Vec<relay_gym::avex::LiftPoint> = t.w().history[&ex].iter().map(|x| x.0.clone()).collect();
    // The demo's four weeks of this lift, newest first, the workout in progress left out.
    assert!(h.len() >= 4, "{h:?}");
    assert!(h.windows(2).all(|w| w[0].started_at > w[1].started_at));
    assert!(h.iter().all(|p| p.started_at < t.w().started_at));
    let best = h.iter().map(|p| p.volume_lb).fold(0.0, f64::max);
    let top = h.iter().filter_map(|p| p.top_weight_lb).fold(0.0, f64::max);
    assert_eq!(
        crate::chart::bests(&h).unwrap(),
        format!(
            "best {}  ·  heaviest {}  ·  {} sessions",
            relay_gym::units::format_volume(best),
            relay_gym::units::format_weight(top),
            h.len()
        )
    );
    assert!(t.has("bests") && t.has("chart"));
    for i in 0..h.len().min(5) {
        assert!(t.has(&format!("session:{i}")));
    }
    assert!(!t.has("session:5"), "five rows at most");
    // A tap outside closes it.
    let (x, y) = t.find("back");
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Up, x, y);
    t.frame();
    assert_eq!(t.a.wk.sheet, None);
}

#[test]
fn a_lift_never_done_charts_nothing_in_kotlins_words() {
    let mut t = T::on(Source::Memory, FRAME);
    t.press_first_run();
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    t.press("lift");
    t.settle();
    t.press("strip");
    let ex = t.w().day.slots[0].exercise_id.clone();
    assert!(t.w().history[&ex].is_empty());
    assert!(!t.has("bests") && !t.has("chart") && !t.has("session:0"));
}

#[test]
fn finishing_opens_the_summary_with_the_stores_totals_and_complete_lands_on_train() {
    let mut t = T::lifting();
    t.log_all(true);
    // What the day holds before the finish: the sets, their volume, and each muscle's sets.
    let slots = t.w().day.slots.clone();
    let all: Vec<LoggedSet> = slots.iter().flat_map(|s| s.logged.iter().flat_map(|l| l.sets.clone())).collect();
    let volume: f64 = all.iter().map(|s| relay_gym::units::set_volume_lb(s.weight_lb, s.reps, s.duration_seconds)).sum();
    let mut muscles: Vec<(relay_gym::library::MuscleGroup, u32)> = Vec::new();
    for s in &slots {
        let n = s.logged.as_ref().map_or(0, |l| l.sets.len()) as u32;
        if let (Some(m), true) = (s.muscle, n > 0) {
            match muscles.iter_mut().find(|x| x.0 == m) {
                Some(x) => x.1 += n,
                None => muscles.push((m, n)),
            }
        }
    }
    t.press("FINISH WORKOUT →");
    t.settle();
    assert_eq!(t.a.page, Page::Summary);
    let s = t.summary().clone();
    assert_eq!(s.name, "Upper A");
    assert_eq!(s.sets as usize, all.len());
    assert!((s.volume_lb - volume).abs() < 0.01, "{} {volume}", s.volume_lb);
    assert_eq!(s.exercises as usize, slots.len());
    assert_eq!(s.skipped, 0);
    assert_eq!(s.highlights.len(), slots.len());
    assert!(s.coach.is_some(), "the coach's line");
    // The map: the muscles the sets trained, the busiest at the accent, fewer sets dimmer.
    assert_eq!(s.muscles, muscles);
    let max = muscles.iter().map(|x| x.1).max().unwrap();
    for (m, n) in &muscles {
        let c = crate::body::heat(Some(*m), &s.muscles);
        if *n == max {
            assert_eq!(c, crate::theme::accent());
        } else {
            assert!(c.0[3] < 255 && c.0[3] > crate::body::heat(None, &s.muscles).0[3]);
        }
    }
    assert!(t.has("figure:FRONT") && t.has("figure:BACK") && t.has("fig:Volume"));
    // Volume first unless there is a PR; the PR figure only with one.
    assert_eq!(t.has("fig:New PR") || t.has("fig:New PRs"), s.prs > 0);
    t.press("complete");
    assert_eq!(t.a.page, Page::Tabs);
    assert!(t.a.summary.is_none());
    match &t.a.state {
        Some(State::Ready { workout, train }) => {
            assert!(workout.is_none());
            assert_eq!((train.recent[0].weekday.as_str(), train.recent[0].name.as_str()), ("MON", "Upper A"));
        }
        other => panic!("{other:?}"),
    }
}

#[test]
fn the_effort_question_asks_only_for_the_unrated_lift_and_lands_as_rpe() {
    let dir = scratch("effort");
    let mut t = T::with(Link::spawn_with_export(Source::Demo(48), Some(dir.clone())), FRAME);
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    t.press("lift");
    t.settle();
    t.log_all(true);
    let first = t.w().day.slots[0].name.clone();
    t.press("FINISH WORKOUT →");
    t.settle();
    let s = t.summary().clone();
    assert_eq!(s.unrated.iter().map(|u| u.0.clone()).collect::<Vec<_>>(), vec![first]);
    // The question is one row until it is opened: its keys took the sheet's whole height.
    assert!(t.has("sum-effort") && !t.has("sum-effort:1"));
    t.press("sum-effort");
    assert!(t.has("sum-effort:1"));
    t.press("sum-effort:1");
    t.settle();
    assert_eq!(t.a.summary.as_ref().unwrap().picks.get(&s.unrated[0].1), Some(&1));
    // The export was written again after the answer: the set carries RPE 9.
    let text = std::fs::read_to_string(dir.join(crate::store::EXPORT_FILE)).unwrap();
    let h = relay_gym::export::read(&text, crate::store::EXPORT_FILE, "2026-11-30T12:00:00Z").unwrap();
    let last = h.sessions.last().unwrap();
    let rated: Vec<Option<f64>> = last.exercises[0].sets.iter().map(|x| x.rpe).collect();
    assert_eq!(rated.last().copied().flatten(), Some(9.0), "{rated:?}");
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn the_summary_does_not_close_on_a_swipe_a_tap_outside_or_back() {
    let mut t = T::lifting();
    t.log_all(false);
    t.press("FINISH WORKOUT →");
    t.settle();
    assert_eq!(t.a.page, Page::Summary);
    // A tap on the scrim above the sheet.
    t.touch(Phase::Down, 195.0, 8.0);
    t.touch(Phase::Up, 195.0, 8.0);
    t.frame();
    assert_eq!(t.a.page, Page::Summary);
    // A swipe down the sheet.
    t.touch(Phase::Down, 195.0, 200.0);
    for k in 1..=10 {
        t.now += FRAME;
        t.touch(Phase::Move, 195.0, 200.0 + 50.0 * k as f32);
        t.frame();
    }
    t.touch(Phase::Up, 195.0, 700.0);
    for _ in 0..30 {
        t.frame();
    }
    assert_eq!(t.a.page, Page::Summary);
    assert!(t.a.back(), "Back is taken");
    t.frame();
    assert_eq!(t.a.page, Page::Summary);
    assert!(t.a.summary.is_some());
}

#[test]
fn video_hands_over_kotlins_search_for_a_stack_and_a_dumbbell_lift() {
    let mut t = T::lifting();
    let s0 = t.w().day.slots[0].clone();
    assert_eq!(s0.unit, relay_gym::library::ExerciseUnit::Plates);
    t.press("video");
    t.go_to(DB);
    t.press("video");
    let links = t.host.links.lock().unwrap().clone();
    assert_eq!(
        links,
        vec![
            format!(
                "https://www.youtube.com/results?search_query={}%20cable%20machine%20exercise%20how%20to",
                s0.name.replace(' ', "%20")
            ),
            "https://www.youtube.com/results?search_query=DB%20Bench%20Press%20exercise%20how%20to".to_string(),
        ]
    );
    // A folded row's key too.
    t.press("upnext");
    let j = t.names().into_iter().find(|n| n.starts_with("fold-video:")).expect("a folded row's VIDEO");
    t.press(&j);
    assert_eq!(t.host.links.lock().unwrap().len(), 3);
}

#[test]
fn back_to_restores_a_slot_swapped_for_every_week() {
    let mut t = T::lifting();
    let planned = t.w().day.slots[0].exercise_id.clone();
    t.press("swap");
    assert!(!t.has("swap-back"), "nothing to go back to yet");
    t.press("Every week");
    t.press("swap-go");
    t.settle();
    assert!(matches!(t.a.wk.dialog, Some(Dialog::Dislike { .. })));
    t.press("Keep it");
    assert_eq!(t.w().day.slots[0].original.as_deref(), Some(planned.as_str()));
    t.press("swap");
    assert!(t.has("swap-back"));
    t.press("swap-back");
    t.settle();
    let s = &t.w().day.slots[0];
    assert_eq!((s.exercise_id.as_str(), s.original.as_deref(), s.locked), (planned.as_str(), None, false));
}

#[test]
fn hide_on_the_dislike_prompt_dislikes_the_lift_swapped_out() {
    let mut t = T::lifting();
    let planned = t.w().day.slots[0].exercise_id.clone();
    let slot = t.w().day.slots[0].slot_key.clone().unwrap();
    t.press("swap");
    t.press("Every week");
    t.press("swap-go");
    t.settle();
    t.press("Hide");
    t.settle();
    assert_eq!(t.a.wk.dialog, None);
    assert!(!t.w().swap_options[&slot].iter().any(|d| d.id == planned), "a disliked lift is no swap");
}

#[test]
fn the_export_is_written_after_finishing_and_reads_back() {
    let dir = scratch("export");
    let mut t = T::with(Link::spawn_with_export(Source::Demo(48), Some(dir.clone())), FRAME);
    let before = match &t.a.state {
        Some(State::Ready { train, .. }) => train.recent.len(),
        _ => 0,
    };
    let _ = before;
    assert!(!dir.join(crate::store::EXPORT_FILE).exists(), "nothing written before a finish");
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    t.press("lift");
    t.settle();
    t.log_all(false);
    t.press("FINISH WORKOUT →");
    t.settle();
    let path = dir.join(crate::store::EXPORT_FILE);
    let text = std::fs::read_to_string(&path).unwrap();
    assert!(!dir.join(format!("{}.part", crate::store::EXPORT_FILE)).exists());
    let h = relay_gym::export::read(&text, crate::store::EXPORT_FILE, "2026-11-30T12:00:00Z").unwrap();
    let last = h.sessions.last().unwrap();
    assert_eq!(last.set_count as u32, t.summary().sets);
    assert!(last.finished_at.is_some());
    assert!(h.sessions.len() > 1, "the demo's history too");
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn a_field_taking_the_keyboard_is_scrolled_above_it_with_its_key() {
    let mut t = T::lifting();
    t.press("field:w");
    assert!(t.a.focus.is("w"));
    // The keyboard comes up: 350 units of the 868 (a pretended height, in pixels at 2 a unit).
    t.a.resize(780.0, 1736.0, 0.0, 700.0);
    for _ in 0..4 {
        t.frame();
    }
    let foot = 868.0 - 350.0;
    let w = t.mark("field:w").unwrap();
    let key = t
        .a
        .ui
        .marks
        .iter()
        .find(|m| m.0.starts_with("LOG SET "))
        .map(|m| m.1)
        .unwrap();
    assert!(w[1] >= 0.0 && w[1] + w[3] <= foot, "the field above the keyboard: {w:?}");
    assert!(key[1] + key[3] <= foot, "LOG SET above it too: {key:?}");
    assert!(t.a.focus.is("w"), "still typing");
}

#[test]
fn the_strip_counts_a_bodyweight_lift_in_reps() {
    use relay_gym::library::ExerciseUnit;
    assert_eq!(crate::workout::strip_moved(600.0, 30, ExerciseUnit::Dumbbell), "600 lb");
    assert_eq!(crate::workout::strip_moved(0.0, 0, ExerciseUnit::Dumbbell), "0 lb", "nothing logged yet on a loaded lift");
    assert_eq!(crate::workout::strip_moved(0.0, 27, ExerciseUnit::Bodyweight), "27 reps");
    assert_eq!(crate::workout::strip_moved(0.0, 1, ExerciseUnit::Bodyweight), "1 rep");
    assert_eq!(crate::workout::strip_moved(0.0, 0, ExerciseUnit::Bodyweight), "0 reps", "its unit before the first set too");
}

#[test]
fn done_finish_workout_asks_before_it_ends_the_workout() {
    let mut t = T::lifting();
    // Every lift done but the last, which has one set of its two.
    for _ in 0..60 {
        if t.has("DONE, FINISH WORKOUT") {
            break;
        }
        if t.has("MOVE TO NEXT →") {
            t.press("MOVE TO NEXT →");
            continue;
        }
        t.log();
        t.wait(150);
    }
    assert!(t.has("DONE, FINISH WORKOUT"), "the last lift, short of its sets: {:?}", t.names());
    assert!(!t.has("FINISH WORKOUT →"));
    // One tap asks; it does not finish.
    t.press("DONE, FINISH WORKOUT");
    assert!(matches!(t.a.wk.dialog, Some(crate::workout::Dialog::FinishEarly(_))));
    assert_eq!(t.a.page, Page::Workout);
    t.press("Keep going");
    assert!(t.a.wk.dialog.is_none());
    assert!(t.a.workout().is_some(), "still open");
    // Asked again and confirmed, it finishes: the summary.
    t.press("DONE, FINISH WORKOUT");
    t.press("Finish workout");
    t.settle();
    assert_eq!(t.a.page, Page::Summary);
    // The words name the act and what is logged.
    let (title, body) = crate::workout::finish_early_words(5, 6, 1, 2);
    assert_eq!(title, "Finish the workout?");
    assert_eq!(body, "5 of 6 lifts have sets, this one 1 of 2. A finished workout can't be reopened.");
    assert!(crate::workout::finish_early_words(6, 6, 1, 2).1.starts_with("All 6 lifts have sets"));
}

#[test]
fn the_weight_box_says_the_reps_that_make_it_a_record() {
    use relay_gym::avex::Load;
    // The words, and what has none.
    let bests = vec![(12, 20.0), (15, 20.0), (22, 10.0)];
    assert_eq!(crate::workout::pr_hint(Some(&bests), Some(Load::Lb(20.0)), 15.0).as_deref(), Some("PR at 16 reps"));
    assert_eq!(crate::workout::pr_hint(Some(&bests), Some(Load::Lb(25.0)), 15.0).as_deref(), Some("PR at 1 rep"));
    assert_eq!(crate::workout::pr_hint(Some(&bests), Some(Load::Plates(2.0)), 15.0).as_deref(), Some("PR at 1 rep"), "two plates are 30 lb");
    assert_eq!(crate::workout::pr_hint(None, Some(Load::Lb(20.0)), 15.0), None, "a lift never logged before has nothing to beat");
    assert_eq!(crate::workout::pr_hint(Some(&bests), Some(Load::Bodyweight), 15.0), None);
    assert_eq!(crate::workout::pr_hint(Some(&bests), None, 15.0), None);
    // On the card: the hint is the store's frontier for the lift on screen, read with the snapshot,
    // and it follows a set logged today.
    let mut t = T::lifting();
    let ex = t.a.wk.shown.clone().expect("a lift is on the card");
    let bests = t.w().pr_bests.get(&ex).cloned().expect("the demo has lifted it before");
    let inp = t.a.wk.input.clone().expect("the box is filled");
    let plate = t.w().gear.plate_lb;
    let want = crate::workout::pr_hint(Some(&bests), inp.load, plate).expect("the demo's seeded load can make a record");
    assert!(t.has("pr-hint"), "the hint is under the weight: {:?}", t.names());
    assert!(want.starts_with("PR at "));
    // Logging the set raises the bar by that set: the frontier holds it at once.
    let (lb, reps) = match inp.load {
        Some(Load::Lb(w)) => (w, inp.reps),
        Some(Load::Plates(n)) => (n * plate, inp.reps),
        _ => panic!("a loaded lift"),
    };
    t.log();
    let after = t.w().pr_bests.get(&ex).cloned().unwrap();
    assert!(after.iter().any(|(r, w)| *r == reps && *w >= lb - 1e-6), "{after:?} holds {lb} x {reps}");
    assert!(relay_gym::records::reps_for_pr(&after, lb).is_none_or(|n| n > reps), "the same set again is no record");
}

#[test]
fn a_note_being_typed_shows_every_line_however_many_the_chips_start() {
    use crate::workout::NOTE_TEMPLATES;
    let mut t = T::lifting();
    t.press("note");
    for tpl in NOTE_TEMPLATES {
        t.press(&format!("note-tpl:{tpl}"));
        t.a.type_text("ok");
        t.frame();
    }
    let four = t.mark("note-well").unwrap()[3];
    // A fifth line (the chips make four easy to reach): the well grows to hold it while typing.
    t.a.type_text(" and the last set ground slowly through the sticking point near lockout again");
    t.frame();
    let more = t.mark("note-well").unwrap()[3];
    assert!(more > four + 10.0, "the well holds what is typed: {four} then {more}");
}

#[test]
fn a_note_template_starts_the_note_and_then_its_next_line() {
    use crate::workout::{NOTE_TEMPLATES, note_with};
    assert_eq!(NOTE_TEMPLATES, ["form felt:", "energy:", "pain/discomfort:", "focus cue:"], "Kotlin's default set, in its order");
    assert_eq!(note_with("", "energy:"), "energy: ");
    assert_eq!(note_with("  ", "energy:"), "energy: ");
    assert_eq!(note_with("form felt: tight \n", "energy:"), "form felt: tight\nenergy: ");
    // On the card: the chips sit over the note well; a tap fills the note, takes the keyboard with
    // the caret after the words, and what is typed after it is saved with the template.
    let mut t = T::lifting();
    t.press("note");
    assert!(t.has("note-well"));
    for tpl in NOTE_TEMPLATES {
        assert!(t.has(&format!("note-tpl:{tpl}")), "{tpl}: {:?}", t.names());
    }
    // Each chip is 48 units to the finger, and no two share a point.
    let rects: Vec<[f32; 4]> = t.a.ui.marks.iter().filter(|m| m.0.starts_with("note-tpl:")).map(|m| m.1).collect();
    assert!(rects.iter().all(|r| r[3] >= 48.0), "{rects:?}");
    for (i, a) in rects.iter().enumerate() {
        for b in &rects[i + 1..] {
            let apart = a[0] + a[2] <= b[0] + 0.01 || b[0] + b[2] <= a[0] + 0.01 || a[1] + a[3] <= b[1] + 0.01 || b[1] + b[3] <= a[1] + 0.01;
            assert!(apart, "{a:?} and {b:?} overlap");
        }
    }
    t.press("note-tpl:form felt:");
    let ex = t.a.wk.shown.clone().unwrap();
    assert!(t.a.focus.is(&format!("note:{ex}")), "the note has the keyboard");
    assert_eq!(t.a.focus.text, "form felt: ");
    t.a.type_text("solid");
    t.frame();
    t.press("note-tpl:energy:");
    assert_eq!(t.a.focus.text, "form felt: solid\nenergy: ");
    t.a.type_text("low");
    t.frame();
    t.a.back();
    t.frame();
    t.settle();
    let slot = t.w().day.slots.iter().find(|s| s.exercise_id == ex).unwrap().clone();
    assert_eq!(slot.logged.as_ref().map(|e| e.note.as_str()), Some("form felt: solid\nenergy: low"));
}

/// The rest under a row is the time from that set to Done (not the gap to the next set less 45
/// seconds), and it shows under a lift's last set too, with no row after it.
#[test]
fn done_stamps_the_rest_and_every_row_shows_its_rest() {
    let mut t = T::lifting();
    t.log();
    t.wait(60);
    t.press("rest:done");
    t.settle();
    assert_eq!(t.sets(0)[0].rested_seconds, Some(60));
    assert!(t.has("rested 1:00"), "under the only row: {:?}", t.names());
    // The next set much later: the rest stays what Done said.
    t.wait(130);
    t.log();
    assert_eq!(t.sets(0)[0].rested_seconds, Some(60));
    assert!(t.has("rested 1:00") && !t.has("rested 2:25"), "{:?}", t.names());
    // A rest left to run ends at the next set, and is that whole time.
    t.wait(95);
    t.log();
    assert_eq!(t.sets(0)[1].rested_seconds, Some(95));
    assert!(t.has("rested 1:35"));
}

/// The next set's box: the coach's load and reps until the owner changes one; then his value for
/// that field only, and the next workout starts from the coach again.
#[test]
fn the_box_follows_the_coach_until_the_owner_changes_a_field() {
    use relay_gym::avex::Load;
    let mut t = T::lifting();
    let coach = |t: &T, n: usize| {
        let sl = &t.w().day.slots[0];
        let tg = sl.targets.get(n).or(sl.targets.last()).unwrap();
        (tg.load, tg.reps.unwrap())
    };
    let boxed = |t: &T| {
        let i = t.a.wk.input.as_ref().unwrap();
        (i.load, i.reps)
    };
    assert_eq!(boxed(&t), (coach(&t, 0).0, coach(&t, 0).1), "set 1 opens on the coach's target");
    let Some(Load::Plates(p)) = coach(&t, 0).0 else { panic!("Upper A opens on the stack") };
    // The coach's own values logged: set 2 is the coach's again.
    t.log();
    assert_eq!(boxed(&t), (coach(&t, 1).0, coach(&t, 1).1));
    // Only the plates changed: his plates stay, the reps are the coach's.
    t.press("PL+");
    t.log();
    assert_eq!(t.sets(0)[1].plates, Some(p + 1.0));
    assert_eq!(boxed(&t), (Some(Load::Plates(p + 1.0)), coach(&t, 2).1));
    // Then only the reps: both are his now.
    t.press("REPS-");
    let reps = boxed(&t).1;
    t.log();
    assert_eq!(boxed(&t), (Some(Load::Plates(p + 1.0)), reps));
    // Finished, the next workout of the day opens on the coach's target, not on his.
    let sl = t.w().day.slots[0].clone();
    let fresh = crate::day::seed(&sl, &[], t.w().gear.plate_lb);
    assert_eq!(fresh, coach(&t, 0));
}

/// Reps changed alone keep the coach's load.
#[test]
fn reps_changed_alone_keep_the_coachs_load() {
    let mut t = T::lifting();
    t.press("REPS+");
    let reps = t.a.wk.input.as_ref().unwrap().reps;
    t.log();
    let sl = t.w().day.slots[0].clone();
    let tg = sl.targets.get(1).or(sl.targets.last()).unwrap();
    let i = t.a.wk.input.as_ref().unwrap();
    assert_eq!((i.load, i.reps), (tg.load, reps));
}

/// The warm-up page lists plain movement and the first lift's light sets in plates, no Kotlin
/// drill, and fits without scrolling.
#[test]
fn the_warm_up_is_plain_and_in_the_owners_units() {
    let mut t = T::on(Source::Demo(48), FRAME);
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    let items = t.w().day.warmup.clone();
    let labels: Vec<&str> = items.iter().map(|i| i.label.as_str()).collect();
    assert_eq!(labels[..3], ["March in place", "Arm circles", "Wall push-ups"]);
    assert!(items.iter().all(|i| i.uid.starts_with("home-")));
    let ramp: Vec<&str> = items.iter().filter(|i| i.uid.starts_with("home-ramp")).map(|i| i.duration_hint.as_str()).collect();
    assert!(!ramp.is_empty() && ramp.iter().all(|h| h.contains("plate")), "{ramp:?}");
    let (_, y) = t.find("lift");
    assert!(y < 868.0 - 56.0, "Start lifting is on the first screen");
}
