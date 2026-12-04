//! The estimated one-rep max and the working-strength contract, from `domain/adapt/E1rm.kt`.
//!
//! Epley: `w × (1 + reps / 30)`, and reps ≤ 1 is the weight itself. Only ever compared against
//! itself, so ordering matters and absolute accuracy does not.

/// The fields of Kotlin's `LoggedSet` these rules read.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct LiftSet {
    /// Parsed pounds; `None` for bodyweight or text that is not a number.
    pub weight_lb: Option<f64>,
    /// A rep count, or for a timed hold its duration (see [`Self::duration_seconds`]).
    pub reps: i32,
    /// Bands or a spotter took part of the load.
    pub assisted: bool,
    /// Set for a timed hold: `reps` is then not a count.
    pub duration_seconds: Option<i32>,
}

impl LiftSet {
    pub fn new(weight_lb: Option<f64>, reps: i32) -> Self { LiftSet { weight_lb, reps, ..Default::default() } }

    /// Kotlin `isWorkingStrengthSet`: a numeric weight, not assisted, not a timed hold.
    pub fn is_working_strength_set(&self) -> bool {
        self.weight_lb.is_some() && !self.assisted && self.duration_seconds.is_none()
    }

    /// Kotlin `isRepSet`: `reps` is a rep count. Keeps bodyweight work, drops assisted sets and holds.
    pub fn is_rep_set(&self) -> bool { !self.assisted && self.duration_seconds.is_none() }
}

/// Kotlin `E1rm.epley`.
pub fn epley(weight_lb: f64, reps: i32) -> f64 {
    if reps <= 1 { weight_lb } else { weight_lb * (1.0 + reps as f64 / 30.0) }
}

/// Kotlin `E1rm.epleyInverse`: the weight liftable for `reps` given an estimated max.
pub fn epley_inverse(e1rm_lb: f64, reps: i32) -> f64 {
    if reps <= 1 { e1rm_lb } else { e1rm_lb / (1.0 + reps as f64 / 30.0) }
}

/// Kotlin `workingStrengthSets`: the working sets, in order.
pub fn working_strength_sets(sets: &[LiftSet]) -> Vec<LiftSet> {
    sets.iter().copied().filter(LiftSet::is_working_strength_set).collect()
}

/// Kotlin `bestWorkingE1rm`: the heaviest estimated max over the working sets, `None` without one.
pub fn best_working_e1rm(sets: &[LiftSet]) -> Option<f64> {
    sets.iter().filter(|s| s.is_working_strength_set())
        .map(|s| epley(s.weight_lb.unwrap_or_default(), s.reps))
        .reduce(f64::max)
}

// Ported from domain/adapt/E1rmTest.kt and domain/adapt/WorkingStrengthSetTest.kt.
#[cfg(test)]
mod tests {
    use super::*;

    fn close(a: f64, b: f64) { assert!((a - b).abs() < 1e-4, "{a} != {b}"); }

    // ── E1rmTest ──

    #[test]
    fn single_rep_is_the_weight_itself() { close(epley(100.0, 1), 100.0); }

    #[test]
    fn zero_or_negative_reps_fall_back_to_the_weight() {
        close(epley(100.0, 0), 100.0);
        close(epley(100.0, -3), 100.0);
    }

    #[test]
    fn epley_ten_reps_is_one_third_more() { close(epley(100.0, 10), 100.0 * (1.0 + 10.0 / 30.0)); }

    #[test]
    fn monotonic_in_both_inputs() {
        assert!(epley(50.0, 8) > epley(45.0, 8));
        assert!(epley(45.0, 10) > epley(45.0, 8));
    }

    #[test]
    fn inverse_undoes_epley() {
        close(epley_inverse(epley(20.0, 12), 12), 20.0);
        close(epley_inverse(150.0, 1), 150.0);
    }

    // ── WorkingStrengthSetTest ──

    fn set(weight_lb: Option<f64>, reps: i32, assisted: bool, duration_seconds: Option<i32>) -> LiftSet {
        LiftSet { weight_lb, reps, assisted, duration_seconds }
    }

    #[test]
    fn a_plain_weighted_set_is_a_working_set() {
        assert!(set(Some(100.0), 5, false, None).is_working_strength_set());
    }

    #[test]
    fn bodyweight_and_assisted_sets_are_not() {
        assert!(!set(None, 5, false, None).is_working_strength_set());
        assert!(!set(Some(100.0), 5, true, None).is_working_strength_set());
    }

    #[test]
    fn a_timed_hold_is_not_however_it_is_weighted() {
        assert!(!set(Some(45.0), 90, false, Some(90)).is_working_strength_set());
    }

    #[test]
    fn a_weighted_plank_does_not_become_the_best_e1rm() {
        let real = set(Some(135.0), 5, false, None);
        let plank = set(Some(45.0), 90, false, Some(90));
        close(best_working_e1rm(&[real, plank]).unwrap(), epley(135.0, 5));
    }

    #[test]
    fn a_session_of_nothing_but_holds_has_no_working_e1rm_at_all() {
        let holds = [set(Some(45.0), 60, false, Some(60)), set(Some(45.0), 90, false, Some(90))];
        assert_eq!(best_working_e1rm(&holds), None);
    }

    #[test]
    fn working_strength_sets_keeps_order_and_drops_only_what_it_must() {
        let a = set(Some(100.0), 5, false, None);
        let hold = set(Some(45.0), 90, false, Some(90));
        let b = set(Some(105.0), 5, false, None);
        assert_eq!(working_strength_sets(&[a, hold, b]), vec![a, b]);
    }

    #[test]
    fn is_rep_set_is_the_weaker_claim_and_keeps_bodyweight_work() {
        assert!(set(None, 10, false, None).is_rep_set());
        assert!(!set(Some(100.0), 5, true, None).is_rep_set());
        assert!(!set(Some(45.0), 90, false, Some(90)).is_rep_set());
    }
}
