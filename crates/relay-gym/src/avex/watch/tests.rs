// The store's side of the watch: the mirror, every refusal of the set, undo and RPE commands,
// the ledger (`WearCommandLedgerTest`'s replay and retention), heart rate in (`WearHrBatchTest`).

use super::*;
use crate::avex::workout::tests::{set, with_program, DB, FLY, RAISE, STACK};
use crate::wire::{HrSample, SetRpeCommand, UndoSetCommand};

const T0: i64 = 1_790_000_000_000;

fn cmd(id: &str, s: i64, ex: Option<&str>, weight: Option<&str>, reps: Option<i32>) -> LogSetCommand {
    LogSetCommand { v: 1, command_id: id.into(), session_id: s, exercise_id: ex.map(String::from), weight_text: weight.map(String::from), reps, confirmed_jump: false }
}

fn store() -> (Avex, i64) {
    let mut a = Avex::open_in_memory().unwrap();
    with_program(&mut a);
    let s = a.start_workout("push", T0).unwrap();
    (a, s)
}

fn live(a: &Avex) -> SessionLive {
    let w = a.active_workout().unwrap().unwrap();
    let day = a.day_with_targets(&w.session.day_key).unwrap().unwrap();
    session_live(&w.session, &day, &a.gear().unwrap())
}

fn log(a: &mut Avex, c: &LogSetCommand, now: i64) -> crate::avex::Logged {
    match a.plan_watch_log(c, now).unwrap() {
        WatchLog::Log(l) => a.log_set(&l).unwrap(),
        other => panic!("not logged: {other:?}"),
    }
}

#[test]
fn the_mirror_shows_the_first_lift_and_its_target_in_owned_weights() {
    let (a, s) = store();
    let l = live(&a);
    assert_eq!((l.session_id, l.day_title.as_str(), l.started_at_ms), (s, "Push", T0));
    assert_eq!((l.exercise_id.as_deref(), l.exercise_index, l.exercise_count), (Some(DB), 1, 4));
    assert_eq!((l.set_index, l.set_total, l.logged_sets), (1, 3, 0));
    assert_eq!((l.unit, l.weight_step, l.is_plates, l.is_bodyweight), (Unit::Lb, 10.0, false, false), "10s and 20s: one pair to the next");
    let w: f64 = l.target_weight_text.as_deref().unwrap().parse().unwrap();
    assert!(w == 10.0 || w == 20.0, "an owned dumbbell: {w}");
    assert!(l.target_reps_text.as_deref().unwrap().parse::<i32>().is_ok(), "a count the wrist starts from");
}

#[test]
fn the_wrist_follows_the_phone_screen_and_then_the_lifter() {
    let (mut a, s) = store();
    // The phone's screen opens the stack bench: the wrist goes there, as plates.
    a.set_open_lift(s, Some(STACK), T0 + 1).unwrap();
    let l = live(&a);
    assert_eq!((l.exercise_id.as_deref(), l.exercise_index, l.is_plates, l.weight_step), (Some(STACK), 2, true, 1.0));
    assert!(l.target_weight_text.as_deref().unwrap().parse::<f64>().unwrap().fract() == 0.0, "a whole plate count");
    // Both of its sets done: the screen's lift is full, so the next lift with sets to go after it.
    a.log_set(&set(s, STACK, Load::Plates(3.0), 10, T0 + 2)).unwrap();
    a.log_set(&set(s, STACK, Load::Plates(3.0), 10, T0 + 3)).unwrap();
    assert_eq!(live(&a).exercise_id.as_deref(), Some(FLY));
    // The fly declared done on the phone: passed over.
    a.finish_exercise_early(s, FLY, true, T0 + 4).unwrap();
    assert_eq!(live(&a).exercise_id.as_deref(), Some(RAISE));
    // The raise skipped too: the scan wraps to the bench.
    a.skip_exercise(s, RAISE, Some("push-3"), true, T0 + 5).unwrap();
    assert_eq!(live(&a).exercise_id.as_deref(), Some(DB));
    // A set on the bench, mid-lift: it stays there, its count moves.
    a.set_open_lift(s, None, T0 + 6).unwrap();
    a.log_set(&set(s, DB, Load::Lb(20.0), 10, T0 + 7)).unwrap();
    let l = live(&a);
    assert_eq!((l.exercise_id.as_deref(), l.set_index, l.logged_sets), (Some(DB), 2, 1));
}

#[test]
fn the_last_set_flags_a_record_only_while_it_is_the_last() {
    let (mut a, s) = store();
    a.log_set(&set(s, DB, Load::Lb(10.0), 10, T0 + 1)).unwrap();
    assert!(!live(&a).last_set_was_pr, "a first workout on a lift never counts");
    a.finish_workout(s, T0 + 2).unwrap();
    let s = a.start_workout("push", T0 + 86_400_000).unwrap();
    a.log_set(&set(s, DB, Load::Lb(20.0), 10, T0 + 86_400_001)).unwrap();
    assert!(live(&a).last_set_was_pr, "heavier than every earlier set at its reps");
    a.log_set(&set(s, DB, Load::Lb(10.0), 8, T0 + 86_400_002)).unwrap();
    assert!(!live(&a).last_set_was_pr, "a lighter back-off set is not");
}

#[test]
fn a_wrist_set_is_logged_by_the_phone_path_once_per_command_id() {
    let (mut a, s) = store();
    let c = cmd("c-1", s, Some(DB), Some("20"), Some(9));
    let first = log(&mut a, &c, T0 + 10);
    let again = log(&mut a, &c, T0 + 20);
    assert_eq!(first, again, "the same id: the same set, nothing new");
    let sets = &a.active_workout().unwrap().unwrap().exercises[0].sets;
    assert_eq!((sets.len(), sets[0].weight_lb, sets[0].reps, sets[0].uid.as_str()), (1, Some(20.0), 9, "c-1"));
    // As prescribed: no weight and no reps sent, the coach's target is logged.
    let target = live(&a);
    log(&mut a, &cmd("c-2", s, Some(DB), None, None), T0 + 30);
    let sets = &a.active_workout().unwrap().unwrap().exercises[0].sets;
    assert_eq!(sets[1].weight_text, target.target_weight_text.unwrap());
    assert_eq!(sets[1].reps.to_string(), target.target_reps_text.unwrap());
}

#[test]
fn every_refusal_of_a_wrist_set() {
    let mut a = Avex::open_in_memory().unwrap();
    with_program(&mut a);
    let r = |a: &Avex, c: &LogSetCommand| a.plan_watch_log(c, T0 + 50).unwrap();
    assert_eq!(r(&a, &cmd("c", 1, None, None, None)), WatchLog::Refuse("no active session".into()));
    let s = a.start_workout("push", T0).unwrap();
    assert_eq!(r(&a, &cmd("c", s + 1, None, None, None)), WatchLog::Refuse("session changed".into()));
    assert_eq!(r(&a, &cmd("c", s, Some(FLY), Some("20"), Some(10))), WatchLog::Refuse("exercise moved on".into()));
    assert_eq!(r(&a, &cmd("c", s, Some(DB), Some("20"), Some(0))), WatchLog::Refuse("reps must be at least 1".into()));
    assert_eq!(r(&a, &cmd("c", s, Some(DB), Some("heavy"), Some(10))), WatchLog::Refuse("no target yet, pick a weight".into()));
    // A dumbbell the owner does not have: the store refuses it in its own words.
    let WatchLog::Log(l) = r(&a, &cmd("c", s, Some(DB), Some("30"), Some(10))) else { panic!() };
    assert!(matches!(a.log_set(&l), Err(crate::avex::AvexError::NotOwned(m)) if m == "You have no 30 lb dumbbells"));
    // Every slot skipped: the wrist falls back onto a skipped one, which is refused.
    for (ex, slot) in [(DB, "push-0"), (STACK, "push-1"), (FLY, "push-2"), (RAISE, "push-3")] {
        a.skip_exercise(s, ex, Some(slot), true, T0 + 1).unwrap();
    }
    assert_eq!(r(&a, &cmd("c", s, None, Some("20"), Some(10))), WatchLog::Refuse("exercise skipped on the phone".into()));
    // A timed hold cannot be logged from the wrist (the wire has no duration).
    let mut b = Avex::open_in_memory().unwrap();
    with_program(&mut b);
    let s = b.start_workout("push", T0).unwrap();
    b.add_exercise(s, "plank", T0 + 1).unwrap();
    b.set_open_lift(s, Some("plank"), T0 + 2).unwrap();
    assert_eq!(r(&b, &cmd("c", s, Some("plank"), None, Some(30))), WatchLog::Refuse("log timed holds on the phone".into()));
}

#[test]
fn the_big_jump_asks_on_the_stack_and_on_reps_never_from_10_to_20() {
    let (mut a, s) = store();
    a.log_set(&set(s, DB, Load::Lb(10.0), 10, T0 + 1)).unwrap();
    assert!(matches!(a.plan_watch_log(&cmd("c", s, Some(DB), Some("20"), Some(10)), T0 + 2).unwrap(), WatchLog::Log(_)), "10 to 20 lb is no jump");
    assert_eq!(a.plan_watch_log(&cmd("c", s, Some(DB), Some("20"), Some(25)), T0 + 2).unwrap(), WatchLog::Confirm, "25 reps against 10");
    let confirmed = LogSetCommand { confirmed_jump: true, ..cmd("c", s, Some(DB), Some("20"), Some(25)) };
    assert!(matches!(a.plan_watch_log(&confirmed, T0 + 2).unwrap(), WatchLog::Log(_)), "the confirm tap logs it");
    a.set_open_lift(s, Some(STACK), T0 + 3).unwrap();
    a.log_set(&set(s, STACK, Load::Plates(3.0), 10, T0 + 4)).unwrap();
    assert!(matches!(a.plan_watch_log(&cmd("c", s, Some(STACK), Some("4"), Some(10)), T0 + 5).unwrap(), WatchLog::Log(_)), "one plate up");
    assert_eq!(a.plan_watch_log(&cmd("c", s, Some(STACK), Some("5"), Some(10)), T0 + 5).unwrap(), WatchLog::Confirm, "two plates up");
    // The rule itself.
    let h = |lb, reps| LiftSet { weight_lb: Some(lb), reps, assisted: false, duration_seconds: None };
    assert!(!big_jump(Load::Lb(20.0), 12, &[h(10.0, 10)], 15.0));
    assert!(!big_jump(Load::Lb(20.0), 20, &[h(10.0, 10)], 15.0), "20 is double, not more");
    assert!(big_jump(Load::Lb(20.0), 21, &[h(10.0, 10)], 15.0));
    assert!(!big_jump(Load::Lb(20.0), 13, &[h(10.0, 3)], 15.0), "ten more than 3 is fine");
    assert!(!big_jump(Load::Lb(20.0), 30, &[], 15.0) && big_jump(Load::Lb(20.0), 31, &[], 15.0));
    assert!(!big_jump(Load::Plates(5.0), 10, &[], 15.0), "no stack history, no weight jump");
    assert!(big_jump(Load::Plates(5.0), 10, &[h(45.0, 10)], 15.0) && !big_jump(Load::Plates(4.0), 10, &[h(45.0, 10)], 15.0));
}

#[test]
fn the_wrist_weight_text() {
    assert_eq!(wrist_load("20", ExerciseUnit::Dumbbell), Some(Load::Lb(20.0)));
    assert_eq!(wrist_load(" 3 ", ExerciseUnit::Plates), Some(Load::Plates(3.0)));
    assert_eq!(wrist_load("187.5 lb", ExerciseUnit::Weight), Some(Load::Lb(187.5)));
    assert_eq!(wrist_load("BW", ExerciseUnit::Dumbbell), None);
}

#[test]
fn undo_from_the_wrist() {
    let (mut a, s) = store();
    let u = |id: &str, set: Option<i64>| UndoSetCommand { v: 1, command_id: id.into(), session_id: s, set_id: set };
    assert_eq!(a.watch_undo(&u("u0", None), T0).unwrap().reason.as_deref(), Some("nothing to undo"));
    let one = log(&mut a, &cmd("c-1", s, Some(DB), Some("20"), Some(10)), T0 + 1_000).set_id;
    let two = log(&mut a, &cmd("c-2", s, Some(DB), Some("20"), Some(9)), T0 + 2_000).set_id;
    // The named set, not the latest.
    let ack = a.watch_undo(&u("u1", Some(one)), T0 + 3_000).unwrap();
    assert_eq!((ack.ok, ack.kind.as_str(), ack.command_id.as_str()), (true, CmdAck::KIND_UNDO_SET, "u1"));
    let left: Vec<i64> = a.active_workout().unwrap().unwrap().exercises[0].sets.iter().map(|x| x.id).collect();
    assert_eq!(left, [two]);
    assert_eq!(a.watch_undo(&u("u2", Some(one)), T0 + 3_100).unwrap().reason.as_deref(), Some("already undone"));
    assert_eq!(a.watch_undo(&u("u3", Some(two)), T0 + 2_000 + rules::UNDO_WINDOW_MS + 1).unwrap().reason.as_deref(), Some("too late to undo here, use the phone"));
    assert_eq!(a.watch_undo(&UndoSetCommand { session_id: s + 9, ..u("u4", Some(two)) }, T0 + 2_100).unwrap().reason.as_deref(), Some("session changed"));
    // An older wrist names no set: the latest.
    assert!(a.watch_undo(&u("u5", None), T0 + 2_500).unwrap().ok);
    assert!(a.active_workout().unwrap().unwrap().exercises[0].sets.is_empty());
}

#[test]
fn rpe_from_the_wrist() {
    let (mut a, s) = store();
    let id = log(&mut a, &cmd("c-1", s, Some(DB), Some("20"), Some(10)), T0 + 1_000).set_id;
    let r = |c: &str, set, rpe| SetRpeCommand { v: 1, command_id: c.into(), set_id: set, rpe };
    let ack = a.watch_rpe(&r("r1", id, 8.5), T0 + 2_000).unwrap();
    assert_eq!((ack.ok, ack.set_id, ack.kind.as_str()), (true, Some(id), CmdAck::KIND_SET_RPE));
    assert_eq!(a.active_workout().unwrap().unwrap().exercises[0].sets[0].rpe, Some(8.5));
    assert_eq!(a.watch_rpe(&r("r2", id, 5.5), T0).unwrap().reason.as_deref(), Some("rpe out of range"));
    assert_eq!(a.watch_rpe(&r("r3", id, 8.25), T0).unwrap().reason.as_deref(), Some("rpe out of range"));
    assert_eq!(a.watch_rpe(&r("r4", id + 99, 8.0), T0).unwrap().reason.as_deref(), Some("set gone"));
    assert_eq!(a.watch_rpe(&r("r5", id, 8.0), T0 + 1_000 + rules::RPE_WINDOW_MS + 1).unwrap().reason.as_deref(), Some("too late to rate here, use the phone"));
    // After the finish, still within the window: it lands.
    a.finish_workout(s, T0 + 5_000).unwrap();
    assert!(a.watch_rpe(&r("r6", id, 9.0), T0 + 6_000).unwrap().ok);
}

#[test]
fn the_ledger_replays_its_ack_and_keeps_seven_days() {
    let mut a = Avex::open_in_memory().unwrap();
    let ack = CmdAck { pr: true, set_id: Some(4), kind: CmdAck::KIND_LOG_SET.into(), ..CmdAck::new("c-1", true, T0) };
    assert_eq!(a.watch_ack("c-1").unwrap(), None);
    assert!(a.record_watch_ack(&ack, T0).unwrap());
    let other = CmdAck { ok: false, ..ack.clone() };
    assert!(!a.record_watch_ack(&other, T0 + 1).unwrap(), "the first outcome stays");
    assert_eq!(a.watch_ack("c-1").unwrap(), Some(ack.clone()));
    assert_eq!(a.watch_ack_beyond(0).unwrap().as_deref(), Some("c-1"));
    assert_eq!(a.watch_ack_beyond(1).unwrap(), None, "one kept: nothing falls out of one");
    a.record_watch_ack(&CmdAck::new("c-2", true, T0 + rules::LEDGER_RETENTION_MS), T0 + rules::LEDGER_RETENTION_MS).unwrap();
    assert_eq!(a.prune_watch_acks(T0 + rules::LEDGER_RETENTION_MS + 1).unwrap(), 1, "only past the cutoff");
    assert_eq!(a.watch_ack("c-1").unwrap(), None);
    assert!(a.watch_ack("c-2").unwrap().is_some());
}

fn batch(s: i64, id: Option<&str>, samples: &[(i64, i32)]) -> HrBatch {
    HrBatch {
        v: 1, session_id: s, samples: samples.iter().map(|&(at_ms, bpm)| HrSample { at_ms, bpm }).collect(),
        total_kcal: Some(42.5), sent_at_ms: 0, batch_id: id.map(String::from),
    }
}

fn samples(a: &Avex, s: i64) -> Vec<(i64, i64)> {
    a.conn.prepare("SELECT at_ms, bpm FROM hr_sample WHERE session_id = ?1 ORDER BY at_ms").unwrap()
        .query_map([s], |r| Ok((r.get(0)?, r.get(1)?))).unwrap().map(|x| x.unwrap()).collect()
}

#[test]
fn heart_rate_in_is_deduplicated_bounded_and_acked() {
    let (mut a, s) = store();
    let b = batch(s, Some("b1"), &[(T0 + 1_000, 120), (T0 + 2_000, 125), (T0 + 2_000, 126), (T0 + 3_000, 300), (T0 + 4_000, 20)]);
    let got = a.ingest_hr(&b, T0 + 5_000).unwrap();
    assert_eq!((got.added, got.kcal, got.ack.map(|x| x.batch_id)), (2, Some(42.5), Some("b1".to_string())));
    assert_eq!(samples(&a, s), [(T0 + 1_000, 120), (T0 + 2_000, 125)], "one per instant, 25 to 240 bpm");
    // The same batch resent: nothing new, acked again.
    let again = a.ingest_hr(&b, T0 + 6_000).unwrap();
    assert_eq!((again.added, again.ack.is_some()), (0, true));
    // Before the start (a minute's slack with no watch clock): dropped.
    a.ingest_hr(&batch(s, None, &[(T0 - 61_000, 100), (T0 - 59_000, 101)]), T0 + 7_000).unwrap();
    assert_eq!(samples(&a, s).len(), 3);
    // A watch whose clock runs 30 s behind: its first seconds are kept.
    let behind = HrBatch { sent_at_ms: T0 + 8_000 - 30_000, ..batch(s, None, &[(T0 - 85_000, 90), (T0 - 95_000, 91)]) };
    a.ingest_hr(&behind, T0 + 8_000).unwrap();
    assert_eq!(samples(&a, s)[0], (T0 - 85_000, 90));
    // Another session's batch: acked, stored nowhere.
    let stale = a.ingest_hr(&batch(s + 1, Some("b2"), &[(T0 + 9_000, 110)]), T0 + 9_000).unwrap();
    assert_eq!((stale.added, stale.ack.is_some()), (0, true));
    // Too big to take: no ack, so the wrist keeps it.
    let big: Vec<(i64, i32)> = (0..=wire::HR_MAX_RECEIVE_BATCH_SIZE as i64).map(|i| (T0 + 10_000 + i, 100)).collect();
    let refused = a.ingest_hr(&batch(s, Some("b3"), &big), T0 + 11_000).unwrap();
    assert_eq!((refused.added, refused.ack), (0, None));
    // The cap: room for one more.
    a.conn.execute(&format!(
        "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < {}) INSERT INTO hr_sample (uid, session_id, at_ms, bpm, updated_at) SELECT 'f' || i, ?1, ?2 + i, 100, 1 FROM n",
        rules::HR_MAX_SAMPLES_PER_SESSION - 5), params![s, T0 + 1_000_000]).unwrap();
    let full = a.ingest_hr(&batch(s, None, &[(T0 + 2_000_000, 100), (T0 + 2_000_001, 101)]), T0 + 2_000_002).unwrap();
    assert_eq!(full.added, 1);
    // After the finish nothing lands.
    a.finish_workout(s, T0 + 3_000_000).unwrap();
    assert_eq!(a.ingest_hr(&batch(s, Some("b4"), &[(T0 + 3_000_001, 100)]), T0 + 3_000_002).unwrap().added, 0);
}

#[test]
fn the_rest_as_the_wrist_is_sent_it() {
    let at = Clocks { boot_ms: 50_000, wall_ms: T0 };
    let t = RestTimer::start(40_000, 90);
    let s = timer_state(&t, at);
    assert_eq!((s.end_at_ms, s.total_seconds, s.paused, s.published_at_ms), (T0 + 80_000, 90, false, T0));
    let p = timer_state(&t.pause(50_000), at);
    assert_eq!((p.end_at_ms, p.paused, p.paused_remaining_seconds), (0, true, 80));
    let over = timer_state(&t, Clocks { boot_ms: 131_000, wall_ms: T0 + 81_000 });
    assert_eq!((over.paused, over.paused_remaining_seconds), (true, 0), "run out: paused at zero");
}
