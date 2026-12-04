//! Personal records, from `domain/pr/PrDetector.kt` and the day screen's `computePrFlags`
//! (`ui/gym/train/DayViewModelBuilders.kt`; `WorkoutRepository.flagPrForLoggedExercise` applies
//! the same rule to freestyle logs).
//!
//! A set is a record when its weight beats, by more than [`HEAVIER_MARGIN_LB`], every earlier
//! working set of the same lift at the same or more reps. A weightless (bodyweight) or zero-weight
//! set, a timed hold and an assisted set never count, and assisted sets and holds in history do not
//! raise the bar. [`is_pr`] on its own calls any weighted set on an empty history a record; the
//! session rule [`pr_flags`] does not, because the first time on a lift has nothing to beat.

use crate::e1rm::LiftSet;

/// How much heavier, in pounds, a set must be to count as heavier at all: clears the screens'
/// rounding so re-entering a rounded load is not a record, and stays under a 0.25 lb plate.
pub const HEAVIER_MARGIN_LB: f64 = 0.15;

/// Kotlin `PrDetector.isPr`. `history` is every earlier set of the lift, not the one checked.
pub fn is_pr(history: &[LiftSet], new_weight_lb: Option<f64>, new_reps: i32, new_duration_seconds: Option<i32>) -> bool {
    if new_duration_seconds.is_some() { return false; }
    let Some(w) = new_weight_lb else { return false };
    if w <= 0.0 || new_reps <= 0 { return false; }
    let competing = history.iter()
        .filter(|s| s.is_working_strength_set() && s.reps >= new_reps)
        .map(|s| s.weight_lb.unwrap_or_default())
        .reduce(f64::max);
    match competing {
        None => true,
        Some(max) => w > max + HEAVIER_MARGIN_LB,
    }
}

/// Kotlin `computePrFlags`: which of this session's sets of one lift are records, and whether any
/// is. `current` is in performed order (Kotlin sorts by set index). `prior` is the lift's earlier
/// sets (Kotlin passes the per-rep frontier, which decides the same), and `has_prior_history` says
/// whether the lift was ever logged before at all, even bodyweight or assisted only: without it
/// nothing flags. Each set is judged against the prior sets and this session's earlier sets, so a
/// lighter set after a record is not one too.
pub fn pr_flags(prior: &[LiftSet], has_prior_history: bool, current: &[LiftSet]) -> (Vec<bool>, bool) {
    let mut flags = vec![false; current.len()];
    if current.is_empty() || !has_prior_history { return (flags, false); }
    let mut running = prior.to_vec();
    for (i, set) in current.iter().enumerate() {
        if !set.assisted && is_pr(&running, set.weight_lb, set.reps, set.duration_seconds) { flags[i] = true; }
        running.push(*set);
    }
    let any = flags.iter().any(|f| *f);
    (flags, any)
}

/// Beyond this many reps the hint stops being a nudge (Kotlin `MAX_PR_HINT_REPS`); it also bounds
/// the search for a weight that never wins.
pub const MAX_PR_HINT_REPS: i32 = 50;

/// A lift's history as [`is_pr`] reads it, folded: the heaviest working strength set at each rep
/// count, ascending by reps. [`reps_for_pr`] over it answers as [`is_pr`] does over the sets.
pub fn frontier(history: &[LiftSet]) -> Vec<(i32, f64)> {
    let mut by: std::collections::BTreeMap<i32, f64> = std::collections::BTreeMap::new();
    for s in history.iter().filter(|s| s.is_working_strength_set()) {
        let w = s.weight_lb.unwrap_or_default();
        by.entry(s.reps).and_modify(|x| *x = x.max(w)).or_insert(w);
    }
    by.into_iter().collect()
}

/// Kotlin `repsNeededForPr`: the fewest reps at which `weight_lb` would be a record against
/// `frontier` (the lift's earlier sets, [`frontier`]), up to [`MAX_PR_HINT_REPS`]; `None` when it
/// never is, or is not a weight a record can be set with.
pub fn reps_for_pr(frontier: &[(i32, f64)], weight_lb: f64) -> Option<i32> {
    if weight_lb <= 0.0 {
        return None;
    }
    (1..=MAX_PR_HINT_REPS).find(|n| {
        let competing = frontier.iter().filter(|(reps, _)| reps >= n).map(|(_, w)| *w).reduce(f64::max);
        competing.is_none_or(|max| weight_lb > max + HEAVIER_MARGIN_LB)
    })
}

// Ported from domain/pr/PrDetectorTest.kt; the pr_flags tests at the end are new (Kotlin has no
// unit test of computePrFlags) and follow its comments.
#[cfg(test)]
mod tests {
    use super::*;

    fn set(w: Option<f64>, reps: i32) -> LiftSet { LiftSet::new(w, reps) }
    fn assisted(w: f64, reps: i32) -> LiftSet { LiftSet { assisted: true, ..set(Some(w), reps) } }
    fn hold(w: Option<f64>, seconds: i32) -> LiftSet { LiftSet { duration_seconds: Some(seconds), ..set(w, seconds) } }
    fn pr(history: &[LiftSet], w: Option<f64>, reps: i32) -> bool { is_pr(history, w, reps, None) }

    #[test]
    fn assisted_history_does_not_block_a_real_pr() {
        assert!(pr(&[assisted(200.0, 5)], Some(150.0), 5));
    }

    #[test]
    fn an_assisted_set_is_not_the_thing_being_beaten() {
        let history = [set(Some(140.0), 5), assisted(200.0, 5)];
        assert!(pr(&history, Some(145.0), 5));
        assert!(!pr(&history, Some(139.0), 5));
    }

    #[test]
    fn empty_history_is_a_pr_for_any_weighted_set() { assert!(pr(&[], Some(100.0), 5)); }

    #[test]
    fn bodyweight_set_is_never_a_pr() { assert!(!pr(&[set(Some(50.0), 5)], None, 10)); }

    #[test]
    fn zero_weight_is_never_a_pr() {
        assert!(!pr(&[], Some(0.0), 5));
        assert!(!pr(&[set(Some(100.0), 5)], Some(0.0), 20));
    }

    #[test]
    fn non_positive_reps_is_never_a_pr() { assert!(!pr(&[], Some(100.0), 0)); }

    #[test]
    fn heavier_than_best_at_same_or_higher_reps_is_a_pr() { assert!(pr(&[set(Some(100.0), 10)], Some(105.0), 8)); }

    #[test]
    fn lighter_than_best_at_same_or_higher_reps_is_not_a_pr() { assert!(!pr(&[set(Some(100.0), 10)], Some(95.0), 8)); }

    #[test]
    fn equal_to_best_is_not_a_pr_strictly_greater_required() { assert!(!pr(&[set(Some(100.0), 8)], Some(100.0), 8)); }

    #[test]
    fn only_sets_at_same_or_higher_reps_compete() { assert!(pr(&[set(Some(200.0), 3)], Some(150.0), 5)); }

    #[test]
    fn prior_sets_without_numeric_weight_are_ignored() {
        assert!(pr(&[set(None, 10), set(Some(80.0), 10)], Some(85.0), 10));
    }

    #[test]
    fn a_timed_hold_is_never_itself_a_pr() { assert!(!is_pr(&[], Some(45.0), 90, Some(90))); }

    #[test]
    fn timed_history_does_not_block_a_real_pr() { assert!(pr(&[hold(Some(45.0), 90)], Some(40.0), 20)); }

    #[test]
    fn a_rep_set_on_a_timed_exercise_still_competes_normally() {
        let history = [set(Some(50.0), 10)];
        assert!(!pr(&history, Some(45.0), 10));
        assert!(pr(&history, Some(55.0), 10));
    }

    #[test]
    #[allow(clippy::excessive_precision)] // the Kotlin test's literal, as written
    fn re_entering_the_rounded_load_on_screen_is_not_a_pr() {
        assert!(!pr(&[set(Some(28.587833424881211), 8)], Some(28.6), 8));
        assert!(!pr(&[set(Some(13.0 * 2.20462), 5)], Some(28.7), 5));
    }

    #[test]
    fn the_smallest_real_plate_still_counts_as_heavier() { assert!(pr(&[set(Some(100.0), 5)], Some(100.25), 5)); }

    // ── computePrFlags ──

    #[test]
    fn first_ever_session_on_a_lift_flags_nothing() {
        let (flags, any) = pr_flags(&[], false, &[set(Some(20.0), 10), set(Some(20.0), 12)]);
        assert_eq!((flags, any), (vec![false, false], false));
    }

    #[test]
    fn bodyweight_only_history_still_counts_as_history() {
        let (flags, any) = pr_flags(&[], true, &[set(Some(20.0), 10)]);
        assert_eq!((flags, any), (vec![true], true));
    }

    #[test]
    fn a_lighter_set_after_the_record_is_not_one_too() {
        let prior = [set(Some(10.0), 12)];
        let (flags, any) = pr_flags(&prior, true, &[set(Some(20.0), 10), set(Some(15.0), 10), set(Some(20.0), 10)]);
        assert_eq!((flags, any), (vec![true, false, false], true));
    }

    #[test]
    fn assisted_sets_and_holds_never_flag() {
        let prior = [set(Some(10.0), 5)];
        let (flags, _) = pr_flags(&prior, true, &[assisted(50.0, 5), hold(Some(45.0), 60)]);
        assert_eq!(flags, vec![false, false]);
    }

    // The hint's rule (Kotlin `repsNeededForPr`) over the folded history.
    #[test]
    fn the_reps_a_weight_needs_for_a_record_match_is_pr_over_the_sets() {
        let history = [set(Some(20.0), 15), set(Some(20.0), 12), set(Some(25.0), 8), set(Some(10.0), 22), assisted(100.0, 30), hold(Some(50.0), 40), set(None, 30)];
        let f = frontier(&history);
        assert_eq!(f, [(8, 25.0), (12, 20.0), (15, 20.0), (22, 10.0)], "holds, assisted and bodyweight sets raise no bar");
        for w in [5.0, 10.0, 10.1, 10.2, 15.0, 20.0, 20.1, 20.2, 25.0, 25.2, 30.0] {
            let by_sets = (1..=MAX_PR_HINT_REPS).find(|n| pr(&history, Some(w), *n));
            assert_eq!(reps_for_pr(&f, w), by_sets, "{w} lb");
        }
        assert_eq!(reps_for_pr(&f, 20.0), Some(16), "as heavy as 20 x 15 needs one more rep");
        assert_eq!(reps_for_pr(&f, 30.0), Some(1), "heavier than anything is a record at one");
        assert_eq!(reps_for_pr(&f, 10.0), Some(23));
        assert_eq!(reps_for_pr(&f, 5.0), Some(23), "lighter than everything: past the most reps done");
        // Never, inside the hint's reach.
        let far = frontier(&[set(Some(50.0), 60)]);
        assert_eq!(reps_for_pr(&far, 40.0), None);
        assert_eq!(reps_for_pr(&f, 0.0), None);
        assert_eq!(reps_for_pr(&[], 20.0), Some(1), "an empty frontier is a record at once, as is_pr says");
    }
}
