// Ports of `CurrentSlotResolverTest`, `WearHapticIdentityTest` and `WearConnectionTest`, and the
// publisher's "only when changed".

use super::*;
use crate::wire::{decode, Decoded, VERSION};

#[test]
fn the_slot_resolver_follows_the_lifter() {
    assert_eq!(resolve_slot(&[3, 3, 3], &[0, 0, 0], None, &[]), 0, "nothing logged: the first incomplete");
    assert_eq!(resolve_slot(&[3, 3, 3], &[3, 2, 0], Some(1), &[]), 1, "the last logged wins while incomplete");
    assert_eq!(resolve_slot(&[3, 3, 3], &[3, 3, 0], Some(1), &[]), 2, "a completed slot advances");
    assert_eq!(resolve_slot(&[3, 3, 3], &[0, 3, 3], Some(2), &[]), 0, "the advance wraps");
    assert_eq!(resolve_slot(&[3, 3, 3], &[3, 1, 0], Some(0), &[1]), 2, "an early-done slot is passed");
    assert_eq!(resolve_slot(&[3, 3, 3], &[3, 2, 0], Some(1), &[1]), 1, "fresh logging beats early-done");
    assert_eq!(resolve_slot(&[3, 3], &[3, 3], Some(1), &[]), 1, "a done day stays on the last logged");
    assert_eq!(resolve_slot(&[3, 3], &[3, 0], Some(0), &[1]), 0, "all done or abandoned: the last logged");
    assert_eq!(resolve_slot(&[], &[], None, &[]), -1, "no slots");
    assert_eq!(resolve_slot(&[3, 3, 3], &[3, 3, 0], Some(1), &[2]), 1, "a skipped slot never becomes current");
    assert_eq!(resolve_slot(&[3, 3, 3], &[3, 0, 0], Some(0), &[0]), 1, "a started then skipped slot does not pin");
}

fn running(end: i64) -> TimerState {
    TimerState { v: VERSION, end_at_ms: end, total_seconds: 90, paused: false, paused_remaining_seconds: 0, published_at_ms: end - 90_000 }
}

fn paused(left: i32) -> TimerState {
    TimerState { v: VERSION, end_at_ms: 0, total_seconds: 90, paused: true, paused_remaining_seconds: left, published_at_ms: 1 }
}

#[test]
fn the_haptic_identity() {
    assert_eq!(haptic_identity_after(0, Some(&running(1_000_090_000))), 1_000_090_000);
    assert_eq!(haptic_identity_after(1_000_090_000, Some(&paused(0))), 1_000_090_000, "the expiry keeps it");
    assert_eq!(haptic_identity_after(1_000_090_000, None), 0, "a stop clears it");
    assert_eq!(haptic_identity_after(1_000_090_000, Some(&paused(40))), 0, "a manual pause clears it");
    assert_eq!(haptic_identity_after(1_000_090_000, Some(&running(1_000_300_000))), 1_000_300_000, "the next rest replaces it");
}

#[test]
fn the_haptic_ack_matches_its_timer_only() {
    let mut a = HapticAcks::default();
    assert!(!a.acked_for(5_000, HAPTIC_ACK_WINDOW_MS, 6_000), "no ack: the phone buzzes");
    a.record(5_000, 5_100);
    assert!(a.acked_for(5_000, HAPTIC_ACK_WINDOW_MS, 6_000), "an ack for this timer silences the phone");
    assert!(!a.acked_for(9_000, HAPTIC_ACK_WINDOW_MS, 9_500), "not the next timer");
    assert!(!a.acked_for(5_000, HAPTIC_ACK_WINDOW_MS, 5_100 + HAPTIC_ACK_WINDOW_MS + 1), "too old");
    assert!(!a.acked_for(0, HAPTIC_ACK_WINDOW_MS, 5_200), "an unidentified timer never matches");
    a.record(9_000, 9_100);
    assert!(a.acked_for(9_000, HAPTIC_ACK_WINDOW_MS, 9_200) && !a.acked_for(5_000, HAPTIC_ACK_WINDOW_MS, 9_200), "a later ack replaces it");
    a.record(5_000, 8_000);
    assert!(a.acked_for(9_000, HAPTIC_ACK_WINDOW_MS, 9_200), "an out-of-order ack does not overwrite a newer one");
    let mut z = HapticAcks::default();
    z.record(0, 10);
    assert!(!z.acked_for(0, HAPTIC_ACK_WINDOW_MS, 11));
}

fn session(logged: i32) -> SessionLive {
    SessionLive { exercise_id: Some("db-curl".into()), logged_sets: logged, ..SessionLive::new(7, "Upper A", 1_000) }
}

fn glance_at(now: i64, done: u32) -> GlanceToday {
    glance(&GlanceInputs { headline: Some("Upper A".into()), done, planned: Some(4), ..Default::default() }, now)
}

fn paths(ops: &[Op]) -> Vec<String> {
    ops.iter().map(|o| match o {
        Op::Put(p, _) => format!("put {p}"),
        Op::Delete(p) => format!("delete {p}"),
    }).collect()
}

#[test]
fn the_publisher_writes_only_what_changed() {
    let mut p = Publisher::default();
    let mut d = Desired { config: Config::default(), glance: Some(glance_at(1, 1)), ..Default::default() };
    // The first round clears what a dead process left and says everything.
    assert_eq!(paths(&p.diff(&d)), ["delete /session/live", "delete /timer/state", "put /config", "put /glance/today"]);
    // Nothing changed but the glance's stamp: nothing written.
    d.glance = Some(glance_at(99, 1));
    assert!(p.diff(&d).is_empty());
    // A workout opens.
    d.session = Some(session(0));
    assert_eq!(paths(&p.diff(&d)), ["put /session/live"]);
    assert!(p.diff(&d).is_empty());
    // A rest starts; the same rest computed again a few ms later is not a change.
    d.timer = Some(running(200_000));
    d.session = Some(session(1));
    assert_eq!(paths(&p.diff(&d)), ["put /session/live", "put /timer/state"]);
    assert_eq!(p.identity, 200_000);
    d.timer = Some(TimerState { published_at_ms: 110_100, ..running(200_900) });
    assert!(p.diff(&d).is_empty(), "inside the slop");
    // +30: the end moves.
    d.timer = Some(running(230_000));
    assert_eq!(paths(&p.diff(&d)), ["put /timer/state"]);
    // The rest runs out (paused at zero): published, identity kept for the ack.
    d.timer = Some(paused(0));
    assert_eq!(paths(&p.diff(&d)), ["put /timer/state"]);
    assert_eq!(p.identity, 230_000);
    // The unit changes: config again.
    d.config.unit = crate::wire::Unit::Kg;
    assert_eq!(paths(&p.diff(&d)), ["put /config"]);
    // The workout finishes: the session and rest go, and the glance is said again.
    d.session = None;
    d.timer = None;
    let ops = p.diff(&d);
    assert_eq!(paths(&ops), ["delete /session/live", "delete /timer/state", "put /glance/today"]);
    assert_eq!(p.identity, 0);
    // A new count: the glance changes.
    d.glance = Some(glance_at(200, 2));
    let ops = p.diff(&d);
    assert_eq!(paths(&ops), ["put /glance/today"]);
    let Op::Put(_, bytes) = &ops[0] else { unreachable!() };
    assert!(matches!(decode::<GlanceToday>(bytes), Decoded::Ok(g) if g.week_sessions_done == 2 && g.computed_at_ms == 200));
    // Forgotten (the watch came back): all said again.
    p.forget();
    assert_eq!(p.diff(&d).len(), 4);
}

#[test]
fn the_timer_structural_test() {
    assert!(!timer_changed(None, None));
    assert!(timer_changed(None, Some(&running(5))));
    assert!(timer_changed(Some(&paused(30)), Some(&paused(29))));
    assert!(!timer_changed(Some(&paused(30)), Some(&TimerState { published_at_ms: 77, ..paused(30) })));
    assert!(timer_changed(Some(&running(100_000)), Some(&running(101_501))));
    assert!(!timer_changed(Some(&running(100_000)), Some(&running(101_500))));
}

#[test]
fn the_glance_words() {
    let g = glance(&GlanceInputs {
        headline: Some("Rest today".into()), reason: Some("".into()), next_day: Some("Lower A".into()), adjustment: Some(-3),
        done: 2, planned: Some(4), volume_lb: 12_400.0,
    }, 5);
    assert_eq!(
        crate::wire::Wire::to_json(&g),
        r#"{"v":1,"readinessPercent":null,"loadAdjustmentPercent":-3,"nextDayTitle":"Lower A","directiveHeadline":"Rest today","directiveReason":null,"weekSessionsDone":2,"weekSessionsPlanned":4,"weekVolumeText":"12.4k lb","computedAtMs":5}"#
    );
    let none = glance(&GlanceInputs { adjustment: Some(40), planned: Some(0), ..Default::default() }, 5);
    assert_eq!((none.load_adjustment_percent, none.week_sessions_planned, none.week_volume_text), (None, None, None));
    assert_eq!(volume_compact(980.4), "980 lb");
    assert_eq!(volume_compact(12_000.0), "12k lb");
    assert_eq!(volume_compact(1_050.0), "1.1k lb");
}
