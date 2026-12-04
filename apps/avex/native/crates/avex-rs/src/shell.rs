//! What Android shows and schedules for a workout, decided here and only carried out by the Java
//! shell (`AvexActivity.applyShell`): the ongoing notification of the foreground service, the exact
//! alarm at the rest's end, and what that alarm does when it fires. [`decide`] is a pure function of
//! the app's state and the two clocks; the app calls it on every change and hands the result over
//! when it differs from the last one handed ([`Shell`] is compared whole).
//!
//! Kotlin's `WorkoutSessionService` is the model: its titles and texts, the "Rest done" alert on
//! its own high-importance channel with the 0-300-100-300 buzz, and `rest_timer_alert_enabled`,
//! which silences that alert. Kotlin kept the process alive with the service and counted in a
//! coroutine; here the alarm (`ELAPSED_REALTIME_WAKEUP`, on the boot clock both sides read) fires
//! with the app killed and the phone in Doze, and its receiver needs no Rust: everything it shows
//! is in the alarm.
//!
//! The watch (stage 4): when a watch with Avex on it is reachable, it owns the buzz at the rest's
//! end (WEAR.md, "timer-done = the one strong buzz, with phone-suppression ack"). The alarm then
//! fires [`HAPTIC_ACK_GRACE_MS`] after the end, and once the wrist has acknowledged its buzz for
//! this very rest ([`Handoff`]) the alarm is set again without the alert: one buzz, on the wrist.
//! No ack (the watch app gone, Bluetooth dropped at the end) leaves the alert in place, so the
//! phone buzzes late rather than nobody buzzing.

use relay_gym::rest::{self, Clocks, RestTimer};
pub use relay_gym::watch::HAPTIC_ACK_GRACE_MS;

/// The watch's part in the rest's end, from the worker (`watch::Side`).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Handoff {
    /// A watch with Avex on it is in reach: the alarm waits the grace for its buzz.
    pub reachable: bool,
    /// The end (wall ms) of the rest last sent to the wrist, which its buzz ack quotes (0: none).
    pub identity: i64,
    /// The wrist acknowledged its buzz for that rest.
    pub acked: bool,
}

/// The workout as far as Android needs it.
#[derive(Clone, Debug, PartialEq)]
pub struct WorkoutFacts {
    /// The day's name ("Upper A").
    pub day: String,
    /// When the workout started (wall ms): the notification counts up from it between rests.
    pub started_at: i64,
    /// The lift the screen shows, and its next set and planned sets ("set 3 of 4"); `None` before
    /// the screen has picked one, or with every set of it done.
    pub lift: Option<(String, u32, u32)>,
    /// The rest, its instants on the boot clock.
    pub rest: Option<RestTimer>,
    /// `rest_timer_alert_enabled`: the buzz and the "Rest done" notification at zero.
    pub alert: bool,
    /// The watch's part (stage 4).
    pub watch: Handoff,
}

/// How the ongoing notification's clock runs (Android's chronometer).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Chrono {
    None,
    /// Counting down to this instant on the boot clock (the shell turns it into the wall time the
    /// chronometer takes: `currentTimeMillis() + (at - elapsedRealtime())`).
    DownTo(i64),
    /// Counting up from this wall-clock instant.
    UpFrom(i64),
}

/// The foreground service's notification.
#[derive(Clone, Debug, PartialEq)]
pub struct Ongoing {
    pub title: String,
    pub text: String,
    pub chrono: Chrono,
}

/// What the alarm does when it fires at the rest's end.
#[derive(Clone, Debug, PartialEq)]
pub struct AtZero {
    /// The "Rest done" notification and its buzz; `None` when the alert is off.
    pub alert: Option<(String, String)>,
    /// The ongoing notification from then on (the countdown would otherwise run on below zero).
    pub then: Ongoing,
}

/// The exact alarm.
#[derive(Clone, Debug, PartialEq)]
pub enum Alarm {
    /// None scheduled: cancel any.
    None,
    /// Leave whatever is scheduled. The rest has just reached zero: its alarm has fired, or fires
    /// any moment, and cancelling it could swallow the buzz.
    Keep,
    /// At this instant on the boot clock.
    At { boot_ms: i64, zero: AtZero },
}

/// Everything the shell applies.
#[derive(Clone, Debug, PartialEq)]
pub struct Shell {
    /// The foreground service runs with this notification; `None` stops it.
    pub ongoing: Option<Ongoing>,
    pub alarm: Alarm,
    /// A workout is open: the shell asks for the notification permission if it has never asked
    /// (Android 13 and later), in plain words first. It never holds the workout up.
    pub ask_permission: bool,
}

impl Shell {
    /// No workout: nothing shown, nothing scheduled.
    pub const IDLE: Shell = Shell {
        ongoing: None,
        alarm: Alarm::None,
        ask_permission: false,
    };
}

/// Kotlin's `Next set · <day>`.
fn done_text(day: &str) -> String {
    if day.is_empty() {
        "Next set".into()
    } else {
        format!("Next set · {day}")
    }
}

/// The lift line: "Goblet Squat · set 3 of 4".
fn lift_line(lift: &Option<(String, u32, u32)>) -> Option<String> {
    lift.as_ref()
        .map(|(name, n, of)| format!("{name} · set {n} of {of}"))
}

/// Between rests: the day, the lift (Kotlin: "In progress"), the workout's clock counting up.
fn working(w: &WorkoutFacts) -> Ongoing {
    Ongoing {
        title: w.day.clone(),
        text: lift_line(&w.lift).unwrap_or_else(|| "In progress".into()),
        chrono: Chrono::UpFrom(w.started_at),
    }
}

/// What Android should show and schedule for `workout` at `now`.
pub fn decide(workout: Option<&WorkoutFacts>, now: Clocks) -> Shell {
    let Some(w) = workout else {
        return Shell::IDLE;
    };
    let (ongoing, alarm) = match w.rest {
        None => (working(w), Alarm::None),
        Some(t) if t.is_paused() => (
            Ongoing {
                title: format!("Rest paused · {}", w.day),
                text: format!("{} left", rest::mm_ss(t.remaining_seconds(now.boot_ms) as i64)),
                chrono: Chrono::None,
            },
            Alarm::None,
        ),
        Some(t) if t.is_finished(now.boot_ms) => {
            // Inside the grace, and the wrist has buzzed for this rest: the alarm still to come is
            // set again with no alert. Past the grace, or no ack: leave it.
            let alarm = if w.watch.reachable && wrist_buzzed(w, &t, now) && now.boot_ms < t.end_at_ms + HAPTIC_ACK_GRACE_MS {
                Alarm::At { boot_ms: t.end_at_ms + HAPTIC_ACK_GRACE_MS, zero: AtZero { alert: None, then: working(w) } }
            } else {
                Alarm::Keep
            };
            (working(w), alarm)
        }
        Some(t) => {
            let total = rest::mm_ss(t.total_seconds as i64);
            let text = match lift_line(&w.lift) {
                Some(l) => format!("{total} rest · next {l}"),
                None => format!("{total} rest"),
            };
            (
                Ongoing {
                    title: format!("Rest · {}", w.day),
                    text,
                    chrono: Chrono::DownTo(t.end_at_ms),
                },
                Alarm::At {
                    boot_ms: t.end_at_ms + if w.watch.reachable { HAPTIC_ACK_GRACE_MS } else { 0 },
                    zero: AtZero {
                        alert: (w.alert && !(w.watch.reachable && wrist_buzzed(w, &t, now)))
                            .then(|| ("Rest done".into(), done_text(&w.day))),
                        then: working(w),
                    },
                },
            )
        }
    };
    Shell {
        ongoing: Some(ongoing),
        alarm,
        ask_permission: true,
    }
}

/// The wrist acknowledged its buzz for this rest: the ack's identity is this rest's end as sent
/// (within the publisher's slop, since the end on the wall clock is recomputed from the boot clock).
fn wrist_buzzed(w: &WorkoutFacts, t: &RestTimer, now: Clocks) -> bool {
    w.watch.acked && w.watch.identity != 0 && (t.ends_wall(now) - w.watch.identity).abs() <= relay_gym::watch::TIMER_REPUBLISH_SLOP_MS
}

/// The app's facts: the open workout from the store's answer, the lift the page shows, and the
/// rest as the page runs it (ahead of the store's while a change is in flight).
pub fn facts(
    w: &crate::today::Workout,
    shown: Option<&str>,
    timer: Option<RestTimer>,
) -> WorkoutFacts {
    let slot = shown
        .and_then(|id| w.day.slots.iter().find(|s| s.exercise_id == id))
        .or_else(|| w.day.slots.iter().find(|s| !s.skipped && !s.finished_early));
    let lift = slot.and_then(|s| {
        let done = s.logged.as_ref().map_or(0, |l| l.sets.len() as u32);
        (done < s.sets).then(|| (s.name.clone(), done + 1, s.sets))
    });
    WorkoutFacts {
        day: w.name.clone(),
        started_at: w.started_at,
        lift,
        rest: timer,
        alert: w.rest_alert,
        watch: w.handoff,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const BOOTED: i64 = 1_790_000_000_000;

    fn at(boot: i64) -> Clocks {
        Clocks {
            boot_ms: boot,
            wall_ms: BOOTED + boot,
        }
    }

    fn workout(rest: Option<RestTimer>) -> WorkoutFacts {
        WorkoutFacts {
            day: "Upper A".into(),
            started_at: BOOTED + 1_000_000,
            lift: Some(("Goblet Squat".into(), 3, 4)),
            rest,
            alert: true,
            watch: Handoff::default(),
        }
    }

    fn alarm_at(s: &Shell) -> Option<i64> {
        match s.alarm {
            Alarm::At { boot_ms, .. } => Some(boot_ms),
            _ => None,
        }
    }

    #[test]
    fn no_workout_shows_and_schedules_nothing() {
        assert_eq!(decide(None, at(5_000)), Shell::IDLE);
    }

    #[test]
    fn a_workout_between_rests_counts_up_with_the_lift_and_no_alarm() {
        let s = decide(Some(&workout(None)), at(2_000_000));
        let o = s.ongoing.unwrap();
        assert_eq!((o.title.as_str(), o.text.as_str()), ("Upper A", "Goblet Squat · set 3 of 4"));
        assert_eq!(o.chrono, Chrono::UpFrom(BOOTED + 1_000_000));
        assert_eq!(s.alarm, Alarm::None);
        assert!(s.ask_permission, "the first workout asks, once, in the shell");
        let mut w = workout(None);
        w.lift = None;
        assert_eq!(decide(Some(&w), at(0)).ongoing.unwrap().text, "In progress");
    }

    #[test]
    fn a_running_rest_counts_down_to_its_end_and_arms_the_alarm_there() {
        let t = RestTimer::start(2_000_000, 120);
        let s = decide(Some(&workout(Some(t))), at(2_010_000));
        let o = s.ongoing.clone().unwrap();
        assert_eq!(o.title, "Rest · Upper A");
        assert_eq!(o.text, "2:00 rest · next Goblet Squat · set 3 of 4");
        assert_eq!(o.chrono, Chrono::DownTo(2_120_000));
        match s.alarm {
            Alarm::At { boot_ms, zero } => {
                assert_eq!(boot_ms, 2_120_000);
                assert_eq!(zero.alert, Some(("Rest done".into(), "Next set · Upper A".into())));
                assert_eq!(zero.then, working(&workout(None)));
            }
            a => panic!("{a:?}"),
        }
    }

    #[test]
    fn the_alert_setting_silences_the_buzz_but_still_ends_the_countdown() {
        let mut w = workout(Some(RestTimer::start(0, 90)));
        w.alert = false;
        match decide(Some(&w), at(1_000)).alarm {
            Alarm::At { boot_ms, zero } => {
                assert_eq!((boot_ms, zero.alert), (90_000, None));
                assert_eq!(zero.then.chrono, Chrono::UpFrom(w.started_at));
            }
            a => panic!("{a:?}"),
        }
    }

    #[test]
    fn plus_and_minus_thirty_seconds_and_a_preset_move_the_alarm() {
        let t = RestTimer::start(0, 120);
        let now = 40_000;
        let base = alarm_at(&decide(Some(&workout(Some(t))), at(now)));
        let plus = t.add_seconds(now, 30);
        assert_eq!(alarm_at(&decide(Some(&workout(Some(plus))), at(now))), base.map(|b| b + 30_000));
        let minus = t.add_seconds(now, -30);
        assert_eq!(alarm_at(&decide(Some(&workout(Some(minus))), at(now))), base.map(|b| b - 30_000));
        // −30 s with under 30 s left ends the rest now: no alarm to set, the one there is kept.
        let ended = t.add_seconds(100_000, -30);
        assert_eq!(decide(Some(&workout(Some(ended))), at(100_000)).alarm, Alarm::Keep);
        let preset = RestTimer::start(now, 60);
        let s = decide(Some(&workout(Some(preset))), at(now));
        assert_eq!(alarm_at(&s), Some(100_000));
        assert_eq!(s.ongoing.unwrap().text, "1:00 rest · next Goblet Squat · set 3 of 4");
    }

    #[test]
    fn pause_cancels_the_alarm_and_resume_arms_it_again() {
        let t = RestTimer::start(0, 120);
        let paused = t.pause(30_000);
        let s = decide(Some(&workout(Some(paused))), at(50_000));
        assert_eq!(s.alarm, Alarm::None);
        let o = s.ongoing.unwrap();
        assert_eq!((o.title.as_str(), o.text.as_str(), o.chrono), ("Rest paused · Upper A", "1:30 left", Chrono::None));
        let resumed = paused.resume(200_000).unwrap();
        assert_eq!(alarm_at(&decide(Some(&workout(Some(resumed))), at(200_000))), Some(290_000));
    }

    #[test]
    fn a_rest_reaching_zero_keeps_its_alarm_and_shows_the_workout_again() {
        let t = RestTimer::start(0, 60);
        let before = decide(Some(&workout(Some(t))), at(59_999));
        assert_eq!(alarm_at(&before), Some(60_000));
        let after = decide(Some(&workout(Some(t))), at(60_000));
        assert_eq!(after.alarm, Alarm::Keep, "never a cancel racing the alarm");
        assert_eq!(after.ongoing, Some(working(&workout(None))));
    }

    #[test]
    fn a_set_logged_while_resting_replaces_the_rest_and_its_alarm() {
        let first = RestTimer::start(0, 120);
        let mut w = workout(Some(first));
        let s1 = decide(Some(&w), at(50_000));
        // Logged at 50 s: the next rest is 90 s from then, the lift's next set moves on.
        w.rest = Some(RestTimer::start(50_000, 90));
        w.lift = Some(("Goblet Squat".into(), 4, 4));
        let s2 = decide(Some(&w), at(50_000));
        assert_ne!(s1, s2);
        assert_eq!(alarm_at(&s2), Some(140_000));
        assert_eq!(s2.ongoing.unwrap().text, "1:30 rest · next Goblet Squat · set 4 of 4");
    }

    #[test]
    fn end_rest_finish_and_discard_take_the_alarm_away() {
        let w = workout(None);
        assert_eq!(decide(Some(&w), at(10_000)).alarm, Alarm::None, "end rest");
        assert_eq!(decide(None, at(10_000)), Shell::IDLE, "finished or thrown away");
    }

    #[test]
    fn the_same_state_decides_the_same_shell_so_reapplying_changes_nothing() {
        // The app killed mid-rest and reopened: the rest read back from the draft is the same, so
        // the shell is the same, and the shell's apply finds nothing new to do.
        let t = RestTimer::start(1_000_000, 150);
        let w = workout(Some(t));
        let a = decide(Some(&w), at(1_030_000));
        let b = decide(Some(&w), at(1_090_000));
        assert_eq!(a, b, "a running rest's shell does not change with the second hand");
        // Reopened after the end: the alarm has fired; nothing is cancelled or re-armed.
        assert_eq!(decide(Some(&w), at(1_200_000)).alarm, Alarm::Keep);
    }

    #[test]
    fn the_shell_follows_a_rest_through_a_sleep_and_a_reboot() {
        // Saved at boot 3_600 s with 90 s to go, read back after a reboot 30 s later (5 s into the
        // new boot): the alarm is armed on the new boot's clock for the 60 s left.
        let t = RestTimer::start(3_600_000 - 30_000, 120);
        let wall_end = t.ends_wall(at(3_600_000));
        let after = Clocks { boot_ms: 5_000, wall_ms: BOOTED + 3_630_000 };
        let back = t.reclock(Some(wall_end), after);
        assert_eq!(alarm_at(&decide(Some(&workout(Some(back))), after)), Some(65_000));
    }

    /// The watch reachable, the rest ending at boot 120 s, sent to the wrist as ending at that
    /// instant on the wall clock.
    fn on_wrist(acked: bool) -> WorkoutFacts {
        let t = RestTimer::start(0, 120);
        let mut w = workout(Some(t));
        w.watch = Handoff { reachable: true, identity: t.ends_wall(at(0)), acked };
        w
    }

    #[test]
    fn with_a_watch_in_reach_the_alarm_waits_the_grace_for_the_wrist() {
        let s = decide(Some(&on_wrist(false)), at(10_000));
        match s.alarm {
            Alarm::At { boot_ms, zero } => assert_eq!((boot_ms, zero.alert.is_some()), (120_000 + HAPTIC_ACK_GRACE_MS, true)),
            a => panic!("{a:?}"),
        }
        assert_eq!(s.ongoing.unwrap().chrono, Chrono::DownTo(120_000), "the countdown is still the rest's");
        // At zero with no ack yet: the late alarm stays as it is.
        assert_eq!(decide(Some(&on_wrist(false)), at(120_500)).alarm, Alarm::Keep);
        // No watch: on time, as before.
        let mut w = on_wrist(false);
        w.watch.reachable = false;
        assert_eq!(alarm_at(&decide(Some(&w), at(10_000))), Some(120_000));
    }

    #[test]
    fn the_wrists_ack_for_this_rest_keeps_the_phone_quiet() {
        // The ack lands just after zero: the alarm still to come is set again with no alert.
        match decide(Some(&on_wrist(true)), at(120_300)).alarm {
            Alarm::At { boot_ms, zero } => {
                assert_eq!((boot_ms, zero.alert), (120_000 + HAPTIC_ACK_GRACE_MS, None));
                assert_eq!(zero.then.chrono, Chrono::UpFrom(BOOTED + 1_000_000));
            }
            a => panic!("{a:?}"),
        }
        // Past the grace the alarm has fired: nothing more is done.
        assert_eq!(decide(Some(&on_wrist(true)), at(120_000 + HAPTIC_ACK_GRACE_MS)).alarm, Alarm::Keep);
        // An ack for another rest (the one before) does not silence this one.
        let mut w = on_wrist(true);
        w.watch.identity -= 60_000;
        match decide(Some(&w), at(120_300)).alarm {
            Alarm::Keep => {}
            a => panic!("{a:?}"),
        }
        match decide(Some(&w), at(10_000)).alarm {
            Alarm::At { zero, .. } => assert!(zero.alert.is_some()),
            a => panic!("{a:?}"),
        }
        // The watch went out of reach after acking: the phone buzzes on time.
        let mut w = on_wrist(true);
        w.watch.reachable = false;
        assert_eq!(decide(Some(&w), at(120_300)).alarm, Alarm::Keep);
    }
}
