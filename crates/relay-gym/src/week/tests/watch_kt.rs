// Ported from the Kotlin tests domain/coach/OutcomeWatcherTest.kt (27 of 28 ported) and the volume
// part of domain/coach/CoachGenBiasTest.kt (8 of 15 ported; two of the eight cover the volume part only).
//
// OutcomeWatcherTest skipped (1):
//   notFollowedNeitherEarnsNorBreaksTrust: reads `TrustLedger.assess`, which Avex RS does not have.
// CoachGenBiasTest skipped (7), the rep, prefer and avoid parts of `CoachGenBias` are not ported:
//   provenSwapsArePreferred_failedOnesAvoided, aLaterSuccessOutranksAnEarlierFailure,
//   repShiftSurvivesViaRepBias_latestNonFailedWins, repShiftStaysOnTheDayItWasReadFrom,
//   legacyRepShiftWithNoDay_appliesEverywhere, foldedSwapIsPreferredForSurvival_whileNotJudgedFailed,
//   foldedSwapJudgedFailed_isAvoidedNotPreferred.
// Where the Kotlin compares the whole `GenBias` (emptyHistory_isExactlyNeutral, fromIsDeterministic)
// the port compares `volume_bias`, its one ported field. appliedVolumeChanges_netPerMuscle swaps
// "incline-db-bench-press" (not in Avex RS's pool of 58) for "mwm-seated-bench-press", also chest.
//
// Rust's `revert_proposals` takes the failed changes (Kotlin's `revertProposals(applied, verdicts)`
// first picks them out of the applied ones by verdict), so that test does the picking itself.

use super::super::*;
use crate::library::MuscleGroup;
use crate::progression::{AdaptThresholds, Bout, EffortRating, ProgSet};
use life::LifeState;
use std::collections::{BTreeMap, BTreeSet};
use std::sync::atomic::{AtomicI64, Ordering};
use watch::{evaluate, revert_proposals, Change, Verdict};

const DAY: i64 = DAY_MS;
const NOW: i64 = 60 * DAY;

fn decision(id: i64, kind: &str, applied_at_day: i64, undo_data: Option<&str>) -> Change {
    Change {
        id, kind: kind.into(), target_key: "ua1".into(), target_name: "Lift ua1".into(), summary: "Rotate Lift ua1 → alt-1".into(),
        day_key: "upper-a".into(), payload: Some("alt-1".into()), status: "applied".into(), applied_at: Some(applied_at_day * DAY),
        outcome: "pending".into(), undo_data: undo_data.map(Into::into),
    }
}

/// Kotlin's default `decision()`: a swap applied on day 50.
fn swap(applied_at_day: i64) -> Change { decision(1, "swap", applied_at_day, Some("∅")) }

fn set(weight: f64) -> ProgSet { ProgSet::new(Some(weight), 8) }

fn bout(start_day: i64, skipped: bool, effort: Option<EffortRating>) -> Bout {
    Bout {
        skipped,
        // The swapped-in lift the decision rotates to: the movement a swap verdict is judged on.
        performed_exercise_id: Some("alt-1".into()),
        ..Bout::new(start_day * DAY, effort, vec![set(45.0)])
    }
}

fn ok_bout(start_day: i64) -> Bout { bout(start_day, false, Some(EffortRating::JustRight)) }

/// A non-skipped bout at a chosen working weight, for the rep_shift e1RM-trend checks.
fn wbout(start_day: i64, weight: f64) -> Bout { Bout::new(start_day * DAY, Some(EffortRating::JustRight), vec![set(weight)]) }

fn sessions() -> Vec<SessionSnap> {
    (0..8).map(|i| SessionSnap {
        started_at: (34 + i * 3) * DAY, finished_at: Some((34 + i * 3) * DAY + 3_600_000), total_volume_lb: Some(1000.0),
        session_type: "normal".into(), ..Default::default()
    }).collect()
}

fn snapshot_with(ua1: Vec<Bout>, cardio: Vec<CardioSnap>, health: HealthSnap) -> Snapshot {
    let mut s = Snapshot::new(NOW, TimeZone::UTC);
    s.sessions = sessions();
    if !ua1.is_empty() { s.history = BTreeMap::from([("ua1".to_string(), ua1)]); }
    s.cardio = cardio;
    s.health = health;
    s
}

/// The history is `ua1`'s bouts (or none).
fn snapshot(ua1: Vec<Bout>) -> Snapshot { snapshot_with(ua1, vec![], HealthSnap::default()) }

/// Six short nights (6h, under the 6.5h ceiling) inside the deload window: the sleep-debt driver (+2).
fn short_nights() -> Vec<(i64, i32)> { (0..6).map(|i| (NOW - (1 + i) * DAY, 360)).collect() }

/// Non-skipped bouts of the target slot on the given days: the exposure an "ok" now requires (M-08).
fn trained_since(days: &[i64]) -> Snapshot { snapshot(days.iter().map(|d| ok_bout(*d)).collect()) }

fn eval(applied: &[Change], s: &Snapshot) -> Vec<Verdict> { evaluate(applied, s, &AdaptThresholds::default(), &LifeState::default()) }

fn eval_life(applied: &[Change], s: &Snapshot, life: &LifeState) -> Vec<Verdict> { evaluate(applied, s, &AdaptThresholds::default(), life) }

fn single(mut v: Vec<Verdict>) -> Verdict {
    assert_eq!(v.len(), 1, "{v:?}");
    v.remove(0)
}

fn reason(v: &Verdict) -> &str { v.reason.as_deref().unwrap() }

#[test]
fn inside_window_no_skips_no_verdict_yet() {
    // Applied day 50, now day 60: 10 of 14 days elapsed, trained twice without skipping.
    let verdicts = eval(&[swap(50)], &snapshot(vec![ok_bout(53), ok_bout(57)]));
    assert!(verdicts.is_empty());
}

#[test]
fn skipped_twice_since_apply_fails_the_swap() {
    let v = single(eval(&[swap(50)], &snapshot(vec![bout(53, true, Some(EffortRating::JustRight)), bout(57, true, Some(EffortRating::JustRight))])));
    assert_eq!(v.outcome, "failed");
    assert!(reason(&v).contains("skipped"));
}

#[test]
fn window_elapsed_quietly_trained_ok() {
    let v = single(eval(&[swap(44)], &snapshot(vec![ok_bout(48), ok_bout(52)])));
    assert_eq!(v.outcome, "ok");
}

#[test]
fn rep_shift_window_closed_strength_climbed_ok() {
    // Applied day 44 (window elapsed), no skips, and the lift's best e1RM climbed after the
    // change: the rep shift restarted progress, so it passes.
    let v = single(eval(&[decision(1, "rep_shift", 44, Some("6-8"))], &snapshot(vec![wbout(40, 45.0), wbout(48, 55.0), wbout(52, 60.0)])));
    assert_eq!(v.outcome, "ok");
}

#[test]
fn rep_shift_window_closed_strength_slipped_fails() {
    // Window elapsed, no skips, but the best e1RM since the change sits below where it was
    // before. The shift backfired (judged on strength, not just attendance): failed.
    let v = single(eval(&[decision(1, "rep_shift", 44, Some("6-8"))], &snapshot(vec![wbout(40, 60.0), wbout(48, 45.0), wbout(52, 45.0)])));
    assert_eq!(v.outcome, "failed");
    assert!(reason(&v).contains("1RM"));
}

#[test]
fn rep_shift_inside_window_quietly_trained_no_verdict_yet() {
    let verdicts = eval(&[decision(1, "rep_shift", 50, Some("6-8"))], &snapshot(vec![wbout(53, 50.0), wbout(57, 55.0)]));
    assert!(verdicts.is_empty());
}

#[test]
fn volume_up_fails_when_fatigue_spikes() {
    // Effort inflation (+2) + sleep debt (+2) + sore cardio (+1) = deload territory.
    let brutal: Vec<Bout> = (0..=8).map(|i| bout(48 + i, false, Some(EffortRating::Brutal))).collect();
    let cardio = vec![CardioSnap { date: NOW - 2 * DAY, kind: "rest".into(), duration_min: 0, rest_reason: Some("sore".into()), ..Default::default() }];
    let health = HealthSnap { sleep_nights: short_nights(), ..Default::default() };
    let v = single(eval(&[decision(1, "volume_up", 50, Some("0"))], &snapshot_with(brutal, cardio, health)));
    assert_eq!(v.outcome, "failed");
}

#[test]
fn conservative_types_pass_once_window_closes() {
    let v = single(eval(&[decision(1, "volume_down", 44, Some("3"))], &snapshot(vec![])));
    assert_eq!(v.outcome, "ok");
}

#[test]
fn revert_proposals_built_from_failed_verdicts_only() {
    let failed_swap = decision(1, "swap", 50, Some("∅"));
    let ok_shift = decision(2, "rep_shift", 44, Some("∅"));
    let applied = [failed_swap, ok_shift];
    let verdicts = [
        Verdict { change_id: 1, outcome: "failed".into(), reason: Some("being skipped".into()) },
        Verdict { change_id: 2, outcome: "ok".into(), reason: None },
    ];
    // Kotlin's revertProposals picks the failed ones by verdict; revert_proposals takes them picked.
    let failed: Vec<Change> = applied.iter().filter(|d| verdicts.iter().any(|v| v.change_id == d.id && v.outcome == watch::FAILED)).cloned().collect();
    let proposals = revert_proposals(&failed, &watch::default_revert_reason);
    assert_eq!(proposals.len(), 1);
    assert_eq!(proposals[0].kind, "revert");
    assert_eq!(proposals[0].payload.as_deref(), Some("1"));
    assert!(proposals[0].summary.starts_with("Revert:"));
}

#[test]
fn revert_proposals_for_self_heals_from_already_failed_rows() {
    // The durable path: no verdicts in hand, just rows the outcome column already marked failed
    // (e.g. a prior pass's proposal was dropped by deload-supersession). A revert reappears.
    let failed = vec![
        decision(7, "volume_up", 50, Some("3")),
        decision(8, "swap", 50, None), // swap is revertable even with null undo
    ];
    let proposals = revert_proposals(&failed, &watch::default_revert_reason);
    let payloads: BTreeSet<Option<&str>> = proposals.iter().map(|p| p.payload.as_deref()).collect();
    assert_eq!(payloads, BTreeSet::from([Some("7"), Some("8")]));
    assert!(proposals.iter().all(|p| p.kind == "revert"));
}

#[test]
fn revert_proposals_for_skips_changes_with_no_mechanical_undo() {
    // A deload has no undo_data and isn't a swap: it can't be reverted mechanically, so no
    // revert proposal is ever fabricated for it.
    let proposals = revert_proposals(&[decision(9, "deload", 50, None)], &watch::default_revert_reason);
    assert!(proposals.is_empty());
}

#[test]
fn revert_proposals_for_emits_newest_first() {
    // Two decisions chained on one slot both failed; Apply All applies reverts in order, so the
    // NEWER (higher id) must revert first to let the per-slot LIFO guard unwind it (finding 9).
    let older = decision(3, "rep_shift", 50, Some("6-8"));
    let newer = decision(9, "rep_shift", 50, Some("5-7"));
    let proposals = revert_proposals(&[older, newer], &watch::default_revert_reason);
    let payloads: Vec<Option<&str>> = proposals.iter().map(|p| p.payload.as_deref()).collect();
    assert_eq!(payloads, vec![Some("9"), Some("3")]);
}

// ── Three-valued verdicts (B1) ──

#[test]
fn a_window_spent_away_closes_as_not_followed() {
    // Applied, then a three-week break. The change was never actually run, so it neither
    // worked nor failed: judging it either way would teach the coach from an absence.
    let life = LifeState {
        layoff: Some(crate::progression::Layoff { days: 21, away: false, returning: true, returned_at_ms: Some(NOW - DAY), gap_start_ms: NOW - 22 * DAY }),
        ..LifeState::default()
    };
    let v = single(eval_life(&[swap(30)], &trained_since(&[32, 35]), &life));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
    assert!(reason(&v).contains("away or unwell"));
}

#[test]
fn illness_inside_the_window_makes_it_unjudgeable() {
    // Applied on day 40, so the window is days 40-54. A sick day at 45 sits inside it: those
    // sessions were lived unwell, and judging the change on them would teach the coach from the
    // illness rather than from the change.
    let life = LifeState { sick: true, sick_at_ms: vec![45 * DAY], ..LifeState::default() };
    let v = single(eval_life(&[swap(40)], &trained_since(&[44, 48]), &life));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
}

#[test]
fn illness_after_the_window_closed_still_gets_a_real_verdict() {
    // The regression this scoping exists for: `sick` is a CURRENT flag (a sick check-in in the
    // last three days), and reading it as though it covered a fortnight already lived meant a
    // user who trained the whole window and then caught a cold had every decision in it written
    // to the durable outcome column as "not_followed". TrustLedger reads that column, so being
    // ill on the wrong day cost the coach every unit of trust the fortnight had earned.
    let life = LifeState { sick: true, sick_at_ms: vec![59 * DAY], ..LifeState::default() };
    let v = single(eval_life(&[swap(40)], &trained_since(&[44, 48]), &life));
    assert_eq!(v.outcome, "ok");
}

#[test]
fn the_sick_window_reaches_exactly_three_days_and_no_further() {
    // The BOUNDARY, not a value near it. Mutation testing showed that widening
    // SICK_WINDOW_DAYS from 3 to 4, and flipping the overlap comparison from >= to >, both left
    // the suite green: the existing cases sat two days inside and five days outside the edge,
    // so nothing pinned where the edge actually is. A window that silently grows suppresses
    // verdicts that should have counted, and TrustLedger reads those verdicts.
    let verdict_with_sick_day = |day_index: i64| {
        let life = LifeState { sick: true, sick_at_ms: vec![day_index * DAY], ..LifeState::default() };
        single(eval_life(&[swap(40)], &trained_since(&[44, 48]), &life)).outcome
    };
    // Applied day 40. A sick day carries LifeEvents.SICK_WINDOW_DAYS forward, so day 37 is the
    // last one that still reaches the window's first moment.
    assert_eq!(verdict_with_sick_day(37), watch::NOT_FOLLOWED, "3 days before the window start is the last day that still reaches it");
    assert_eq!(verdict_with_sick_day(36), "ok", "4 days before must NOT reach it");
    // ...and at the far end, the window closes on day 54 (40 + WINDOW_DAYS).
    assert_eq!(verdict_with_sick_day(54), watch::NOT_FOLLOWED, "a sick day on the window's last day still suppresses");
    assert_eq!(verdict_with_sick_day(55), "ok", "the day after the window closes does not");
}

#[test]
fn illness_just_before_the_window_still_reaches_into_it() {
    // A sick day carries SICK_WINDOW_DAYS forward, so falling ill two days before applying a
    // change still covers the start of its window: you don't recover the moment you tap Apply.
    let life = LifeState { sick: true, sick_at_ms: vec![38 * DAY], ..LifeState::default() };
    let v = single(eval_life(&[swap(40)], &trained_since(&[44, 48]), &life));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
}

#[test]
fn an_ordinary_life_still_gets_a_real_verdict() {
    let v = single(eval(&[swap(40)], &trained_since(&[44, 48])));
    assert_eq!(v.outcome, "ok");
}

// ── No exposure is not a success (audit M-08) ──

#[test]
fn swap_window_closed_never_trained_is_not_followed_not_ok() {
    // Applied day 44, window closed, and the slot was never performed. This used to fall through
    // to "ok", and TrustLedger reads that column, so a swap nobody ever did counted toward
    // auto-apply. An empty window is evidence of nothing: it closes neutral.
    let v = single(eval(&[swap(44)], &snapshot(vec![])));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
    assert!(reason(&v).contains("wasn't trained"));
}

#[test]
fn swap_window_closed_only_a_different_lift_trained_is_not_followed() {
    // History is filed by slot: the athlete kept training the ORIGINAL lift (or a third one) in
    // the slot. Those bouts have sets and aren't skipped, but the rotation was never performed.
    let original = Bout { performed_exercise_id: Some("ua1".into()), ..ok_bout(48) };
    let third = Bout { performed_exercise_id: Some("other".into()), ..ok_bout(52) };
    let v = single(eval(&[swap(44)], &snapshot(vec![original, third])));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
}

#[test]
fn rep_shift_window_closed_judged_on_the_lift_performed_not_an_earlier_swapped_out_one() {
    // Barbell row (e1RM ~160) was swapped to a dumbbell row (~62) before the rep shift. The lighter
    // lift holding steady is not a slip against the barbell's best.
    let lift = |day: i64, weight: f64, id: &str| Bout { performed_exercise_id: Some(id.into()), ..wbout(day, weight) };
    let history = vec![lift(30, 135.0, "barbell-row"), lift(40, 50.0, "db-row"), lift(48, 50.0, "db-row"), lift(52, 52.0, "db-row")];
    let v = single(eval(&[decision(1, "rep_shift", 44, Some("6-8"))], &snapshot(history)));
    assert_eq!(v.outcome, "ok");
}

#[test]
fn swap_window_closed_only_skipped_once_is_not_followed() {
    // One skip is below the avoidance threshold (two fails it), but it is still zero performed bouts.
    let v = single(eval(&[swap(44)], &snapshot(vec![bout(50, true, Some(EffortRating::JustRight))])));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
}

#[test]
fn swap_window_closed_only_setless_bouts_is_not_followed() {
    // A row carrying a rating or a note and no logged set is not the swapped movement trained.
    let empty = Bout { sets: vec![], ..ok_bout(48) };
    let v = single(eval(&[swap(44)], &snapshot(vec![empty, Bout { sets: vec![], ..ok_bout(52) }])));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
}

#[test]
fn swap_inside_window_never_trained_is_still_pending() {
    // The neutral close only lands once the window shuts: a live window stays undecided.
    assert!(eval(&[swap(50)], &snapshot(vec![])).is_empty());
}

#[test]
fn rep_shift_window_closed_no_working_sets_since_the_change_is_not_followed() {
    // Plenty of history BEFORE the change, none after: there is no post-change e1RM to judge the
    // shift on, so it closes neutral rather than as a win.
    let v = single(eval(&[decision(1, "rep_shift", 44, Some("6-8"))], &snapshot(vec![wbout(36, 50.0), wbout(40, 52.0)])));
    assert_eq!(v.outcome, watch::NOT_FOLLOWED);
    assert!(reason(&v).contains("no logged working sets"));
}

#[test]
fn rep_shift_window_closed_trained_with_no_prior_baseline_ok() {
    // Performed under the new range with nothing to compare against: the change was followed and
    // there is no regression evidence, so it passes on the strength of having been done.
    let v = single(eval(&[decision(1, "rep_shift", 44, Some("6-8"))], &snapshot(vec![wbout(48, 50.0), wbout(52, 52.0)])));
    assert_eq!(v.outcome, "ok");
}

#[test]
fn a_live_window_is_never_prejudged() {
    // Suppression only applies once the window closes: an in-flight change stays pending.
    let life = LifeState { sick: true, sick_at_ms: vec![59 * DAY], ..LifeState::default() };
    assert!(eval_life(&[swap(58)], &snapshot(vec![]), &life).is_empty());
}

// ── CoachGenBiasTest: the volume part (watch::volume_bias) ──

static NEXT_ID: AtomicI64 = AtomicI64::new(1);

fn row(kind: &str, target_key: &str, status: &str, outcome: &str) -> Change {
    Change {
        id: NEXT_ID.fetch_add(1, Ordering::Relaxed), kind: kind.into(), target_key: target_key.into(), target_name: target_key.into(),
        summary: "s".into(), day_key: "upper-a".into(), payload: None, status: status.into(), outcome: outcome.into(), ..Default::default()
    }
}

fn applied(kind: &str, target_key: &str) -> Change { row(kind, target_key, "applied", "pending") }

#[test]
fn empty_history_is_exactly_neutral() {
    // Kotlin: GenBias.NEUTRAL == from(empty). Here the volume part.
    assert!(watch::volume_bias(&[]).is_empty());
}

#[test]
fn applied_volume_changes_net_per_muscle() {
    // CHEST: +1 +1 −1 = +1; QUADS: +1. (Kotlin's second chest lift is "incline-db-bench-press", which is
    // outside Avex RS's 58-movement pool and so reads as no muscle here; the seated bench press stands in.)
    let bias = watch::volume_bias(&[
        applied("volume_up", "db-bench-press"),
        applied("volume_up", "mwm-seated-bench-press"),
        applied("volume_down", "db-fly"),
        applied("volume_up", "goblet-squat"),
    ]);
    assert_eq!(bias, BTreeMap::from([(MuscleGroup::Chest, 1), (MuscleGroup::Quads, 1)]));
}

#[test]
fn reverted_and_skipped_volume_changes_drop_out() {
    let bias = watch::volume_bias(&[
        row("volume_up", "db-bench-press", "reverted", "failed"),
        row("volume_up", "goblet-squat", "skipped", "pending"),
    ]);
    assert!(bias.is_empty());
}

#[test]
fn volume_bias_is_clamped_to_the_drift_cap() {
    let bias = watch::volume_bias(&(1..=4).map(|_| applied("volume_up", "db-bench-press")).collect::<Vec<_>>());
    assert_eq!(bias.get(&MuscleGroup::Chest), Some(&planner::VOLUME_DRIFT_CAP));
}

#[test]
fn from_is_deterministic() {
    // The Kotlin rows include a swap, which `volume_bias` ignores; compared on the volume part.
    let mut swap_row = applied("swap", "db-row");
    swap_row.outcome = "ok".into();
    swap_row.payload = Some("mwm-standing-bicep-curl".into());
    let rows = vec![applied("volume_up", "db-bench-press"), swap_row];
    assert_eq!(watch::volume_bias(&rows), watch::volume_bias(&rows));
    assert_eq!(watch::volume_bias(&rows), BTreeMap::from([(MuscleGroup::Chest, 1)]));
}

// ── Seam fix: folded = baked into the baseline, still feeds the bias ──

#[test]
fn folded_volume_still_counts_toward_bias() {
    // A regenerate baked this +1 into the baseline (status=folded); the bias must keep carrying
    // it, otherwise the next regenerate would silently forget it (finding 0/1).
    let bias = watch::volume_bias(&[row("volume_up", "db-bench-press", "folded", "pending")]);
    assert_eq!(bias, BTreeMap::from([(MuscleGroup::Chest, 1)]));
}

#[test]
fn bias_is_a_fixed_point_when_an_applied_row_becomes_folded() {
    // Folding an applied delta must NOT change what the bias produces: the property that makes
    // repeated regeneration idempotent rather than compounding (finding 2/16).
    let applied_bias = watch::volume_bias(&[row("volume_up", "db-bench-press", "applied", "pending")]);
    let folded_bias = watch::volume_bias(&[row("volume_up", "db-bench-press", "folded", "pending")]);
    assert_eq!(applied_bias, folded_bias);
}

#[test]
fn failed_volume_is_excluded_even_while_still_applied() {
    // A fatigue-failed +1 must drop out of the bias immediately (it's owed a revert), not keep
    // re-folding into every future baseline including the deload (finding 4).
    let bias = watch::volume_bias(&[row("volume_up", "db-bench-press", "applied", "failed")]);
    assert!(bias.is_empty());
}
