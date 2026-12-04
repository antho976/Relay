//! Kotlin `domain/coach/OutcomeWatcher.kt`: each applied change is watched for 14 calendar days and
//! judged by its type; a window spent ill or away is "not followed". Also the parts of Kotlin's
//! `CoachRepository.assembleInputs` and `CoachGenBias.from` that turn the record into the pass's
//! inputs (the volume locks, the ±2 drift, the declined changes), which are pure.
//!
//! Avex RS's own change types are judged by the Kotlin rule they stand in for: `harder_variant` as a
//! swap (skipped twice is avoidance), `band_up` and `tempo` as a rep shift (the lift's e1RM must not
//! slip 3%); `gear_advice` is never watched.

use super::fatigue;
use super::life::{suppresses_verdict, LifeState};
use super::planner::{Decision, VOLUME_DRIFT_CAP};
use super::{calendar_days, Snapshot, DAY_MS};
use crate::library::{self, MuscleGroup};
use crate::progression::{best_working_e1rm, AdaptThresholds, Bout};
use std::collections::{BTreeMap, BTreeSet};

/// Kotlin `WINDOW_DAYS`.
pub const WINDOW_DAYS: i64 = 14;
const SKIP_FAIL_COUNT: usize = 2;

pub const OK: &str = "ok";
pub const FAILED: &str = "failed";
pub const NOT_FOLLOWED: &str = "not_followed";
pub const PENDING: &str = "pending";

/// Kotlin `CoachDecision`, the fields the watcher and the pass inputs read.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Change {
    pub id: i64,
    pub kind: String,
    pub target_key: String,
    pub target_name: String,
    pub summary: String,
    pub day_key: String,
    pub payload: Option<String>,
    /// `applied`, `reverted` (and Kotlin's `proposed`, `skipped`, `shadow`, `folded` in history).
    pub status: String,
    pub applied_at: Option<i64>,
    pub outcome: String,
    pub undo_data: Option<String>,
}

/// Kotlin `WatchVerdict`.
#[derive(Debug, Clone, PartialEq)]
pub struct Verdict { pub change_id: i64, pub outcome: String, pub reason: Option<String> }

fn verdict(id: i64, outcome: &str, reason: Option<String>) -> Option<Verdict> { Some(Verdict { change_id: id, outcome: outcome.into(), reason }) }

fn best(bouts: &[&Bout]) -> Option<f64> {
    best_working_e1rm(&bouts.iter().flat_map(|b| b.sets.iter().cloned()).collect::<Vec<_>>())
}

/// Kotlin `OutcomeWatcher.evaluate` over the applied changes still pending.
pub fn evaluate(applied: &[Change], s: &Snapshot, t: &AdaptThresholds, life: &LifeState) -> Vec<Verdict> {
    let mut fatigue_read: Option<Option<i32>> = None;
    let mut out = Vec::new();
    for d in applied {
        let Some(at) = d.applied_at else { continue };
        let closed = calendar_days(at, s.now_ms, &s.tz) >= WINDOW_DAYS;
        if closed && suppresses_verdict(at, at + WINDOW_DAYS * DAY_MS, life) {
            out.extend(verdict(d.id, NOT_FOLLOWED, Some("you were away or unwell for this window, so it isn't judged".into())));
            continue;
        }
        let v = match d.kind.as_str() {
            "swap" | "harder_variant" => {
                let key = if d.kind == "harder_variant" { d.payload.clone().unwrap_or_default() } else { d.target_key.clone() };
                let since: Vec<&Bout> = s.history.get(&key).map(|h| h.iter()
                    .filter(|b| b.session_started_at >= at && (d.kind == "harder_variant" || b.performed_exercise_id == d.payload)).collect()).unwrap_or_default();
                let skips = since.iter().filter(|b| b.skipped).count();
                if skips >= SKIP_FAIL_COUNT {
                    verdict(d.id, FAILED, Some(format!("{} has been skipped {skips} times since the change, so it isn't landing", d.target_name)))
                } else if closed && !since.iter().any(|b| !b.skipped && !b.sets.is_empty()) {
                    verdict(d.id, NOT_FOLLOWED, Some(format!("{} wasn't trained during the watch window, so the change isn't judged", d.target_name)))
                } else if closed { verdict(d.id, OK, None) } else { None }
            }
            "rep_shift" | "band_up" | "tempo" => {
                let all: Vec<&Bout> = s.history.get(&d.target_key).map(|h| h.iter().collect()).unwrap_or_default();
                let since: Vec<&Bout> = all.iter().copied().filter(|b| b.session_started_at >= at).collect();
                let skips = since.iter().filter(|b| b.skipped).count();
                if skips >= SKIP_FAIL_COUNT {
                    verdict(d.id, FAILED, Some(format!("{} has been skipped {skips} times since the change, so it isn't landing", d.target_name)))
                } else if closed {
                    let lift = since.iter().rev().find(|b| !b.skipped).map(|b| b.performed_exercise_id.clone()).unwrap_or(None);
                    let same: Vec<&Bout> = all.iter().copied().filter(|b| b.performed_exercise_id == lift).collect();
                    let prior = best(&same.iter().copied().filter(|b| b.session_started_at < at && !b.skipped).collect::<Vec<_>>());
                    let after = best(&same.iter().copied().filter(|b| b.session_started_at >= at && !b.skipped).collect::<Vec<_>>());
                    match (after, prior) {
                        (None, _) => verdict(d.id, NOT_FOLLOWED, Some(format!("{} has no logged working sets since the rep-range change, so it isn't judged", d.target_name))),
                        (Some(a), Some(p)) if a < p * t.rep_shift_regress_fraction => verdict(d.id, FAILED,
                            Some(format!("{}'s estimated 1RM slipped after the rep-range change, so it didn't restart progress", d.target_name))),
                        _ => verdict(d.id, OK, None),
                    }
                } else { None }
            }
            "volume_up" => {
                let score = *fatigue_read.get_or_insert_with(|| fatigue::fatigue(s, t).map(|f| f.score));
                if score.is_some_and(|sc| sc >= t.deload_score_threshold) {
                    verdict(d.id, FAILED, Some("fatigue climbed into deload territory after adding volume".into()))
                } else if closed { verdict(d.id, OK, None) } else { None }
            }
            "gear_advice" => None,
            _ => if closed { verdict(d.id, OK, None) } else { None },
        };
        out.extend(v);
    }
    out
}

/// Kotlin `revertProposalsFor`: newest first, one put-back per failed change that can be put back.
pub fn revert_proposals(failed: &[Change], reason_for: &dyn Fn(&Change) -> String) -> Vec<Decision> {
    let mut f: Vec<&Change> = failed.iter().collect();
    f.sort_by_key(|d| std::cmp::Reverse(d.id));
    f.into_iter().filter(|d| d.undo_data.is_some() || d.kind == "swap").map(|d| Decision {
        kind: "revert".into(), target_key: d.target_key.clone(), target_name: d.target_name.clone(),
        summary: format!("Revert: {}", d.summary), reason: reason_for(d), day_key: d.day_key.clone(), payload: Some(d.id.to_string()),
    }).collect()
}

/// Kotlin's default revert reason.
pub fn default_revert_reason(d: &Change) -> String { format!("{} didn't land, so undo the change", d.target_name) }

fn counts_for_bias(d: &Change) -> bool { d.outcome != FAILED && d.outcome != NOT_FOLLOWED }
fn is_active(d: &Change) -> bool { d.status == "applied" || d.status == "folded" }

/// `CoachGenBias.from(..).volumeBias`: net non-failed applied volume per muscle, clamped to ±2.
pub fn volume_bias(changes: &[Change]) -> BTreeMap<MuscleGroup, i32> {
    let mut net: BTreeMap<MuscleGroup, i32> = BTreeMap::new();
    for d in changes.iter().filter(|d| is_active(d) && d.kind.starts_with("volume") && counts_for_bias(d)) {
        if let Some(m) = library::by_id(&d.target_key).map(|x| x.muscle) {
            *net.entry(m).or_default() += if d.kind == "volume_up" { 1 } else { -1 };
        }
    }
    net.into_iter().map(|(m, v)| (m, v.clamp(-VOLUME_DRIFT_CAP, VOLUME_DRIFT_CAP))).filter(|(_, v)| *v != 0).collect()
}

/// `assembleInputs`' volume locks: muscles whose volume change is still in its window, or just failed.
pub fn volume_locked(pending: &[Change], verdicts: &[Verdict], muscle_of: &dyn Fn(&str) -> Option<MuscleGroup>) -> BTreeSet<MuscleGroup> {
    pending.iter().filter(|p| {
        let v = verdicts.iter().find(|v| v.change_id == p.id);
        v.is_none() || v.is_some_and(|v| v.outcome == FAILED)
    }).filter(|p| p.kind.starts_with("volume")).filter_map(|p| muscle_of(&p.target_key)).collect()
}

/// `assembleInputs`' decline memory: a structural change whose latest row was skipped or reverted.
pub fn declined(changes: &[Change]) -> BTreeSet<String> {
    let mut latest: BTreeMap<String, (i64, &str)> = BTreeMap::new();
    for d in changes.iter().filter(|d| matches!(d.kind.as_str(), "swap" | "rep_shift" | "harder_variant" | "band_up" | "tempo")) {
        let Some(p) = &d.payload else { continue };
        let key = format!("{}:{}:{p}", d.kind, d.target_key);
        let e = latest.entry(key).or_insert((d.id, d.status.as_str()));
        if d.id >= e.0 { *e = (d.id, d.status.as_str()); }
    }
    latest.into_iter().filter(|(_, (_, st))| *st == "skipped" || *st == "reverted").map(|(k, _)| k).collect()
}
