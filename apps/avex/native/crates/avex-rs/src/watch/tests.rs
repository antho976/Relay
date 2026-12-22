//! The phone's end of the watch through the real worker: the wrist's messages in, the Data Layer
//! writes out (recorded), the screen's replies. The demo store, "today" pinned; no clock is read.

use std::sync::{Arc, Mutex};
use std::time::Duration;

use jiff::civil::{Date, Time, date};
use jiff::tz::TimeZone;
use relay_gym::avex::{Load, LogSet};
use relay_gym::wire::{self, CmdAck, GlanceToday, HapticAck, HrBatch, HrSample, LogSetCommand, SessionLive, SetRpeCommand, TimerAction, TimerCommand, TimerState, UndoSetCommand, Wire};

use super::*;
use crate::store::{Cmd, Link, Out, Reply, Shared, Source};
use crate::today::Key;

/// Tuesday 1 December 2026: a lifting day in the demo week (Mon, Tue, Thu, Fri).
const TUE: Date = date(2026, 12, 1);
const WED: Date = date(2026, 12, 2);
const LIMIT: Duration = Duration::from_secs(30);

fn at(d: Date, ms: i64) -> When {
    When { today: d, now: crate::seed::at(d, Time::constant(12, 0, 0, 0), &TimeZone::UTC) + ms, boot: 5_000_000 + ms, tz: TimeZone::UTC }
}

/// The Data Layer as the Java shell would see it: every write in order, and the shells handed over.
type Writes = Vec<(String, Option<Vec<u8>>)>;

#[derive(Default, Clone)]
struct Rec(Arc<Mutex<(Writes, Vec<crate::shell::Shell>)>>);

impl Out for Rec {
    fn put(&self, path: &str, data: &[u8]) {
        self.0.lock().unwrap().0.push((path.into(), Some(data.to_vec())));
    }
    fn delete(&self, path: &str) {
        self.0.lock().unwrap().0.push((path.into(), None));
    }
    fn shell(&self, shell: &crate::shell::Shell) {
        self.0.lock().unwrap().1.push(shell.clone());
    }
}

impl Rec {
    /// The writes since the last call.
    fn take(&self) -> Vec<(String, Option<Vec<u8>>)> {
        std::mem::take(&mut self.0.lock().unwrap().0)
    }
    fn shells(&self) -> Vec<crate::shell::Shell> {
        std::mem::take(&mut self.0.lock().unwrap().1)
    }
}

fn paths(w: &[(String, Option<Vec<u8>>)]) -> Vec<String> {
    w.iter().map(|(p, d)| format!("{} {p}", if d.is_some() { "put" } else { "delete" })).collect()
}

fn last<T: Wire>(w: &[(String, Option<Vec<u8>>)], path: &str) -> Option<T> {
    w.iter().rev().find(|(p, _)| p == path).and_then(|(_, d)| d.as_ref()).and_then(|d| wire::decode::<T>(d).ok())
}

fn ack_of(w: &[(String, Option<Vec<u8>>)], id: &str) -> CmdAck {
    last::<CmdAck>(w, &wire::ack_path(id)).unwrap_or_else(|| panic!("no ack for {id}: {:?}", paths(w)))
}

fn msg(path: &str, data: Vec<u8>) -> In {
    In::Message { path: path.into(), data }
}

fn state_of(r: Reply) -> State {
    match r {
        Reply::State(s) | Reply::Watched(s, _) | Reply::Finished(_, s) => s,
        r => panic!("{r:?}"),
    }
}

fn answer(link: &mut Link) -> Reply {
    loop {
        match link.wait(LIMIT).expect("an answer") {
            Reply::Watched(..) | Reply::Progress(_) => continue,
            r => return r,
        }
    }
}

/// The demo store on `d` behind a worker, a watch paired and in reach, the first writes taken.
fn phone(d: Date) -> (Shared, Link, Rec, State) {
    let shared = Shared::start(Source::Demo(48), None);
    let rec = Rec::default();
    shared.set_out(Box::new(rec.clone()));
    let mut link = shared.attach();
    link.send(Cmd::Load, at(d, 0));
    let s = state_of(answer(&mut link));
    assert!(shared.watch(In::Nodes { paired: true, reachable: true }, at(d, 1), LIMIT));
    (shared, link, rec, s)
}

fn start(link: &mut Link, s: &State, d: Date) -> State {
    let State::Ready { train, .. } = s else { panic!() };
    let Key::Start(k) = &train.key else { panic!("{:?}", train.key) };
    link.send(Cmd::Start(k.clone()), at(d, 10));
    state_of(answer(link))
}

fn workout(s: &State) -> &crate::today::Workout {
    match s {
        State::Ready { workout: Some(w), .. } => w,
        _ => panic!("no workout"),
    }
}

fn sets(s: &State) -> usize {
    workout(s).day.slots.iter().filter_map(|x| x.logged.as_ref()).map(|l| l.sets.len()).sum()
}

fn log_cmd(id: &str, session: i64) -> Vec<u8> {
    LogSetCommand { v: 1, command_id: id.into(), session_id: session, exercise_id: None, weight_text: None, reps: None, confirmed_jump: false }.encode()
}

#[test]
fn a_paired_watch_is_sent_everything_once_and_then_only_changes() {
    let (shared, mut link, rec, _) = phone(TUE);
    let w = rec.take();
    assert_eq!(paths(&w), ["delete /session/live", "delete /timer/state", "put /config", "put /glance/today"]);
    let c: wire::Config = last(&w, wire::PATH_CONFIG).unwrap();
    assert_eq!((c.accent_hex.as_str(), c.unit, c.supports_hr_acknowledgements), ("#E23D3D", wire::Unit::Lb, true));
    // A read that changes nothing writes nothing.
    link.send(Cmd::Load, at(TUE, 20));
    answer(&mut link);
    assert!(rec.take().is_empty());
    // Unpaired: nothing is written at all.
    assert!(shared.watch(In::Nodes { paired: false, reachable: false }, at(TUE, 30), LIMIT));
    link.send(Cmd::Load, at(TUE, 40));
    answer(&mut link);
    assert!(rec.take().is_empty());
}

#[test]
fn a_set_from_the_wrist_lands_once_and_the_screen_hears_of_it() {
    let (shared, mut link, rec, s) = phone(TUE);
    let s = start(&mut link, &s, TUE);
    let id = workout(&s).session;
    let w = rec.take();
    let live: SessionLive = last(&w, wire::PATH_SESSION_LIVE).unwrap();
    assert_eq!((live.session_id, live.set_index, live.logged_sets), (id, 1, 0));
    let first = live.exercise_id.clone().unwrap();

    assert!(shared.watch(msg(wire::PATH_CMD_LOG_SET, log_cmd("c-1", id)), at(TUE, 100), LIMIT));
    let w = rec.take();
    let ack = ack_of(&w, "c-1");
    assert!(ack.ok && ack.kind == CmdAck::KIND_LOG_SET && ack.set_id.is_some(), "{ack:?}");
    assert_eq!(paths(&w)[0], "put /cmd/ack/c-1", "the ack first");
    let live: SessionLive = last(&w, wire::PATH_SESSION_LIVE).unwrap();
    assert_eq!((live.exercise_id.as_deref(), live.set_index, live.logged_sets), (Some(first.as_str()), 2, 1));
    let rest: TimerState = last(&w, wire::PATH_TIMER_STATE).unwrap();
    assert!(!rest.paused && rest.total_seconds > 0, "the next rest started, as from the Log key");
    // The open screen is told, with the lift.
    match link.wait(LIMIT).unwrap() {
        Reply::Watched(s, lift) => {
            assert_eq!(lift.as_deref(), Some(first.as_str()));
            assert_eq!(sets(&s), 1);
            assert!(workout(&s).timer.is_some());
        }
        r => panic!("{r:?}"),
    }
    // The same command again (the wrist timed out and resent it): the same ack, nothing logged.
    assert!(shared.watch(msg(wire::PATH_CMD_LOG_SET, log_cmd("c-1", id)), at(TUE, 9_000), LIMIT));
    let w = rec.take();
    assert_eq!(paths(&w), ["put /cmd/ack/c-1"]);
    assert_eq!(ack_of(&w, "c-1"), ack);
    link.send(Cmd::Load, at(TUE, 9_100));
    assert_eq!(sets(&state_of(answer(&mut link))), 1);
}

#[test]
fn every_command_and_refusal_is_answered_as_the_wrist_expects() {
    let (shared, mut link, rec, s) = phone(TUE);
    let s = start(&mut link, &s, TUE);
    let id = workout(&s).session;
    rec.take();
    let send = |path: &str, data: Vec<u8>, ms: i64| {
        assert!(shared.watch(msg(path, data), at(TUE, ms), LIMIT));
        rec.take()
    };
    // A stale session.
    let w = send(wire::PATH_CMD_LOG_SET, log_cmd("c-stale", id + 1), 100);
    assert_eq!((ack_of(&w, "c-stale").ok, ack_of(&w, "c-stale").reason.as_deref()), (false, Some("session changed")));
    // Another lift than the one shown.
    let other = LogSetCommand { exercise_id: Some("no-such-lift".into()), ..wire::decode::<LogSetCommand>(&log_cmd("c-moved", id)).ok().unwrap() };
    assert_eq!(ack_of(&send(wire::PATH_CMD_LOG_SET, other.encode(), 110), "c-moved").reason.as_deref(), Some("exercise moved on"));
    // A dumbbell the owner does not have (the bezel past 20).
    let live: SessionLive = {
        link.send(Cmd::Load, at(TUE, 115));
        let st = state_of(answer(&mut link));
        let w = desired(&st, &at(TUE, 115));
        w.session.unwrap()
    };
    let heavy = LogSetCommand { weight_text: Some(if live.is_plates { "99".into() } else { "30".into() }), reps: Some(8), ..wire::decode::<LogSetCommand>(&log_cmd("c-heavy", id)).ok().unwrap() };
    let a = ack_of(&send(wire::PATH_CMD_LOG_SET, heavy.encode(), 120), "c-heavy");
    assert!(!a.ok && a.reason.as_deref().unwrap().starts_with(if live.is_plates { "The stack has no load" } else { "You have no 30 lb dumbbells" }), "{a:?}");
    // Reps far outside anything logged: a confirm, then the confirmed resend (a new id) logs it.
    let wild = LogSetCommand { reps: Some(60), ..wire::decode::<LogSetCommand>(&log_cmd("c-wild", id)).ok().unwrap() };
    let a = ack_of(&send(wire::PATH_CMD_LOG_SET, wild.encode(), 130), "c-wild");
    assert!(!a.ok && a.needs_confirm && a.reason.as_deref() == Some("big jump"));
    let sure = LogSetCommand { command_id: "c-sure".into(), confirmed_jump: true, ..wild };
    let a = ack_of(&send(wire::PATH_CMD_LOG_SET, sure.encode(), 140), "c-sure");
    assert!(a.ok, "{a:?}");
    let set = a.set_id.unwrap();
    // RPE on it.
    let rpe = SetRpeCommand { v: 1, command_id: "r-1".into(), set_id: set, rpe: 9.5 };
    let a = ack_of(&send(wire::PATH_CMD_SET_RPE, rpe.encode(), 150), "r-1");
    assert_eq!((a.ok, a.set_id, a.kind.as_str()), (true, Some(set), CmdAck::KIND_SET_RPE));
    // Undo it.
    let undo = UndoSetCommand { v: 1, command_id: "u-1".into(), session_id: id, set_id: Some(set) };
    let w = send(wire::PATH_CMD_UNDO_SET, undo.encode(), 160);
    assert!(ack_of(&w, "u-1").ok);
    let live: SessionLive = last(&w, wire::PATH_SESSION_LIVE).unwrap();
    assert_eq!(live.logged_sets, 0);
    let undo2 = UndoSetCommand { command_id: "u-2".into(), ..undo };
    assert_eq!(ack_of(&send(wire::PATH_CMD_UNDO_SET, undo2.encode(), 170), "u-2").reason.as_deref(), Some("already undone"));
    // The rest: start, +30, skip.
    send(wire::PATH_CMD_LOG_SET, log_cmd("c-2", id), 180);
    let t = |c: &str, action| TimerCommand { v: 1, command_id: c.into(), action }.encode();
    let before: TimerState = {
        link.send(Cmd::Load, at(TUE, 185));
        let st = state_of(answer(&mut link));
        desired(&st, &at(TUE, 185)).timer.unwrap()
    };
    let w = send(wire::PATH_CMD_TIMER, t("t-1", TimerAction::Add30), 190);
    assert_eq!(ack_of(&w, "t-1").kind, CmdAck::KIND_TIMER);
    let plus: TimerState = last(&w, wire::PATH_TIMER_STATE).unwrap();
    assert_eq!(plus.end_at_ms - before.end_at_ms, 30_000);
    // +30 resent: the same ack, no second thirty seconds.
    let w = send(wire::PATH_CMD_TIMER, t("t-1", TimerAction::Add30), 200);
    assert_eq!(paths(&w), ["put /cmd/ack/t-1"]);
    let w = send(wire::PATH_CMD_TIMER, t("t-2", TimerAction::Skip), 210);
    assert!(ack_of(&w, "t-2").ok);
    assert!(paths(&w).contains(&"delete /timer/state".to_string()));
    let w = send(wire::PATH_CMD_TIMER, t("t-3", TimerAction::Start), 220);
    assert!(last::<TimerState>(&w, wire::PATH_TIMER_STATE).is_some_and(|x| !x.paused));
    // A newer protocol's command: refused by its id alone, nothing kept.
    let newer = br#"{"v":2,"commandId":"c-new","sessionId":1,"somethingNew":true}"#.to_vec();
    let w = send(wire::PATH_CMD_LOG_SET, newer, 230);
    assert_eq!(ack_of(&w, "c-new").reason.as_deref(), Some(UPDATE_PHONE));
    // Corrupt bytes: nothing.
    assert!(send(wire::PATH_CMD_UNDO_SET, b"not json".to_vec(), 240).is_empty());
    // Heart rate: stored and acked; the same batch again adds nothing and is acked again.
    let b = HrBatch { v: 1, session_id: id, samples: vec![HrSample { at_ms: at(TUE, 250).now, bpm: 120 }], total_kcal: None, sent_at_ms: 0, batch_id: Some("b-1".into()) };
    let w = send(wire::PATH_HR_BATCH, b.encode(), 250);
    assert_eq!(paths(&w), ["put /hr/ack"]);
    assert_eq!(paths(&send(wire::PATH_HR_BATCH, b.encode(), 260)), ["put /hr/ack"]);
    // Eleven acks on: the oldest kept ack's item is deleted as each new one comes.
    assert!(w.iter().all(|(p, _)| !p.starts_with("/cmd/ack")));
    let mut deleted = Vec::new();
    for i in 0..4 {
        let w = send(wire::PATH_CMD_TIMER, t(&format!("t-x{i}"), TimerAction::Add30), 300 + i);
        deleted.extend(w.into_iter().filter(|(p, d)| d.is_none() && p.starts_with("/cmd/ack/")).map(|(p, _)| p));
    }
    // Twelve kept before these (c-stale … t-3): each new one pushes the oldest still on out.
    assert_eq!(deleted, ["/cmd/ack/c-heavy", "/cmd/ack/c-wild", "/cmd/ack/c-sure", "/cmd/ack/r-1"]);
}

#[test]
fn the_wrists_buzz_ack_reaches_the_shell_and_a_closed_screen_gets_its_shell_here() {
    let (shared, mut link, rec, s) = phone(TUE);
    let s = start(&mut link, &s, TUE);
    let id = workout(&s).session;
    assert!(shared.watch(msg(wire::PATH_CMD_LOG_SET, log_cmd("c-1", id)), at(TUE, 100), LIMIT));
    let w = rec.take();
    let rest: TimerState = last(&w, wire::PATH_TIMER_STATE).unwrap();
    let Reply::Watched(s, _) = link.wait(LIMIT).unwrap() else { panic!() };
    let h = workout(&s).handoff;
    assert_eq!((h.reachable, h.identity, h.acked), (true, rest.end_at_ms, false));
    // The wrist buzzed for this rest.
    let ack = HapticAck { v: 1, timer_end_at_ms: rest.end_at_ms, at_ms: 0 };
    assert!(shared.watch(msg(wire::PATH_HAPTIC_ACK, ack.encode()), at(TUE, rest.end_at_ms - at(TUE, 0).now + 300), LIMIT));
    let Reply::Watched(s, lift) = link.wait(LIMIT).unwrap() else { panic!() };
    assert_eq!(lift, None);
    assert!(workout(&s).handoff.acked);
    assert!(rec.shells().is_empty(), "the screen decides its own shell");
    // The screen closed: a wrist set now has its shell decided and handed over here.
    drop(link);
    assert!(shared.watch(msg(wire::PATH_CMD_LOG_SET, log_cmd("c-2", id)), at(TUE, 200_000), LIMIT));
    let shells = rec.shells();
    assert_eq!(shells.len(), 1);
    match &shells[0].alarm {
        crate::shell::Alarm::At { boot_ms, zero } => {
            assert!(zero.alert.is_some(), "a new rest, not acked");
            assert!(*boot_ms > at(TUE, 200_000).boot, "armed past now, the grace after its end");
        }
        a => panic!("{a:?}"),
    }
    assert!(ack_of(&rec.take(), "c-2").ok);
}

/// The screen and the wrist logging at once, the wrist resending some of its commands: every set
/// lands exactly once, because one thread owns the store and the ledger answers a resend.
#[test]
fn a_watch_command_and_a_screen_command_interleaved_never_lose_or_double_a_set() {
    let (shared, mut link, rec, s) = phone(TUE);
    let s = start(&mut link, &s, TUE);
    let w = workout(&s);
    let (id, base) = (w.session, at(TUE, 0));
    let slot = w.day.slots.iter().find(|x| x.unit == relay_gym::library::ExerciseUnit::Dumbbell).unwrap();
    let lift = slot.exercise_id.clone();
    let n = 12;
    let wrist = {
        let shared = shared.clone();
        std::thread::spawn(move || {
            for i in 0..n {
                // As prescribed, so whatever lift the wrist is on takes it; sent, then sent again as a
                // timed-out wrist would.
                for k in 0..2 {
                    assert!(shared.watch(msg(wire::PATH_CMD_LOG_SET, log_cmd(&format!("w-{i}"), id)), at(TUE, 1_000 + i * 100 + k), LIMIT));
                }
            }
        })
    };
    for i in 0..n {
        let set = LogSet {
            session: id, exercise_id: lift.clone(), slot_key: slot.slot_key.clone(), uid: None, load: Load::Lb(20.0), reps: 10, rpe: None,
            to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: base.now + 1_050 + i * 100,
        };
        link.send(Cmd::Log(Box::new(set)), at(TUE, 1_050 + i * 100));
    }
    wrist.join().unwrap();
    let mut got = Vec::new();
    while link.pending() > 0 {
        got.push(answer(&mut link));
    }
    assert!(got.iter().all(|r| matches!(r, Reply::State(_))), "every screen log answered: {:?}", got.iter().filter(|r| !matches!(r, Reply::State(_))).collect::<Vec<_>>());
    // Each wrist command was answered twice with the same ack.
    let w = rec.take();
    let mut ok = 0;
    for i in 0..n {
        let acks: Vec<&Vec<u8>> = w.iter().filter(|(p, _)| *p == wire::ack_path(&format!("w-{i}"))).filter_map(|(_, d)| d.as_ref()).collect();
        assert_eq!(acks.len(), 2, "w-{i}");
        assert_eq!(acks[0], acks[1], "the resend is answered with the first ack");
        ok += wire::decode::<CmdAck>(acks[0]).ok().unwrap().ok as usize;
    }
    assert!(ok >= n as usize / 2, "most wrist sets logged: {ok}");
    link.send(Cmd::Load, at(TUE, 9_999));
    let s = state_of(answer(&mut link));
    assert_eq!(sets(&s), n as usize + ok, "every screen set and every wrist set acked ok, none twice");
    let uids: Vec<String> = workout(&s).day.slots.iter().filter_map(|x| x.logged.as_ref()).flat_map(|l| l.sets.iter()).map(|x| x.uid.clone()).filter(|u| u.starts_with("w-")).collect();
    let mut unique = uids.clone();
    unique.sort();
    unique.dedup();
    assert_eq!((uids.len(), unique.len()), (ok, ok));
}

fn glance_of(s: &State, d: Date, ms: i64) -> GlanceToday {
    desired(s, &at(d, ms)).glance.unwrap()
}

#[test]
fn the_glance_on_a_training_day_a_rest_day_with_a_workout_open_and_after_it() {
    // A training day, nothing done yet today.
    let (_shared, mut link, rec, s) = phone(TUE);
    let State::Ready { train, .. } = &s else { panic!() };
    let g = glance_of(&s, TUE, 0);
    assert_eq!(g.directive_headline.as_deref(), Some(train.title.as_str()));
    assert_eq!(g.next_day_title.as_deref(), Some(train.title.as_str()), "today's day is the next");
    assert_eq!((g.week_sessions_done, g.week_sessions_planned), (1, Some(4)), "Monday done, four days a week");
    assert!(g.week_volume_text.as_deref().is_some_and(|v| v.ends_with(" lb")));
    let sent: GlanceToday = last(&rec.take(), wire::PATH_GLANCE_TODAY).unwrap();
    assert_eq!(GlanceToday { computed_at_ms: 0, ..sent }, GlanceToday { computed_at_ms: 0, ..g.clone() });
    // A workout open: the answer is that day, and the glance follows the screen's Train.
    let open = start(&mut link, &s, TUE);
    let o = glance_of(&open, TUE, 10);
    assert_eq!(o.directive_headline.as_deref(), Some(workout(&open).name.as_str()));
    assert!(o.directive_reason.as_deref().unwrap().starts_with("You started it at"));
    assert!(desired(&open, &at(TUE, 10)).session.is_some());
    // Finished: the week counts it, the wrist's workout goes, the glance is sent again.
    link.send(Cmd::Log(Box::new(LogSet {
        session: workout(&open).session, exercise_id: workout(&open).day.slots[0].exercise_id.clone(), slot_key: workout(&open).day.slots[0].slot_key.clone(),
        uid: None, load: workout(&open).day.slots[0].targets[0].load.unwrap(), reps: 8, rpe: None, to_failure: false, duration_seconds: None,
        assisted: false, warmup: false, completed_at: at(TUE, 20).now,
    })), at(TUE, 20));
    answer(&mut link);
    rec.take();
    link.send(Cmd::Finish(workout(&open).session), at(TUE, 3_600_000));
    let done = state_of(answer(&mut link));
    let d = glance_of(&done, TUE, 3_600_000);
    assert_eq!(d.week_sessions_done, 2);
    let State::Ready { train: after, .. } = &done else { panic!() };
    assert_eq!(d.directive_headline.as_deref(), Some(after.title.as_str()));
    assert_ne!(d.directive_headline, g.directive_headline, "trained today: the answer moved on");
    let w = rec.take();
    assert_eq!(paths(&w), ["delete /session/live", "delete /timer/state", "put /glance/today"]);
    // A rest day.
    let (_s2, _l2, _r2, rest) = phone(WED);
    let g = glance_of(&rest, WED, 0);
    let State::Ready { train, .. } = &rest else { panic!() };
    assert_eq!(g.directive_headline.as_deref(), Some(train.title.as_str()));
    // Off the bar, the coach's planned cardio is today's answer (stage 5): no lifting day to name.
    assert_eq!(train.key, Key::Cardio);
    assert!(train.title.ends_with("min easy"), "{}", train.title);
    assert_eq!(g.next_day_title, None);
    assert_eq!(g.week_sessions_planned, Some(4));
}
