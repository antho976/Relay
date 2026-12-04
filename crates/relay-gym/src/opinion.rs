//! The coach's one-line read of a workout just finished: Kotlin `domain/coach/SessionOpinion.kt`,
//! a pure rule over that session's own result (PRs, the duel against last time, the volume change,
//! how much of the plan was logged). No weekly coach pass and no stored state: it runs at the
//! finish, instantly. The words are Kotlin's.

/// What the rule reads.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct SessionFacts {
    pub set_count: u32,
    pub pr_count: u32,
    /// Comparable sets that beat last time's same set, of `ghost_comparable`.
    pub ghost_beats: u32,
    pub ghost_comparable: u32,
    /// This session's volume minus the previous session of the same day; `None` for none.
    pub vs_last_volume_delta: Option<f64>,
    /// More volume than any earlier session of the day (and there was one).
    pub is_best_session: bool,
    /// Logged ÷ planned sets of the lifts not skipped, in percent (0 to 100); `None` with no plan.
    pub honesty_pct: Option<u32>,
    /// The coach eased loads after a break (Kotlin `easingBackNote`). Needs the coach (stage 3);
    /// false until then.
    pub easing_back: bool,
}

/// The line, or `None` for an empty session.
pub fn session_opinion(f: &SessionFacts) -> Option<String> {
    if f.set_count == 0 {
        return None;
    }
    let clean_sweep = f.ghost_comparable > 0 && f.ghost_beats == f.ghost_comparable;
    // Strict majority: an even split is a draw.
    let won_duel = f.ghost_comparable > 0 && f.ghost_beats * 2 > f.ghost_comparable;
    let d = f.vs_last_volume_delta;
    let lead = if f.is_best_session {
        "The most volume you've moved on this day.".to_string()
    } else if f.pr_count > 0 {
        format!("{} new {} today.", f.pr_count, if f.pr_count == 1 { "PR" } else { "PRs" })
    } else if clean_sweep {
        "Clean sweep. You beat last session on every comparable set.".to_string()
    } else if won_duel {
        format!("You edged out last session on {} of {} sets.", f.ghost_beats, f.ghost_comparable)
    } else if d.is_some_and(|v| v > 0.0) {
        "More volume than last time.".to_string()
    } else if f.easing_back && d.is_some_and(|v| v < 0.0) {
        "Lighter than before the break, as planned. The loads climb from here.".to_string()
    } else if d.is_some_and(|v| v < 0.0) {
        "A touch lighter than last time. Fine if it was planned, otherwise watch recovery.".to_string()
    } else if d.is_some() {
        "The same volume as last time.".to_string()
    } else {
        "First time through this day: these numbers are the baseline.".to_string()
    };
    let caveat = match f.honesty_pct {
        Some(p) if p < 60 => format!(" You logged {p}% of the planned sets."),
        _ => String::new(),
    };
    Some(lead + &caveat)
}

/// Kotlin's `honestyPct`: logged ÷ planned, as a whole percent clamped to 0..100; `None` when
/// nothing was planned.
pub fn honesty_pct(logged: u32, planned: u32) -> Option<u32> {
    (planned > 0).then(|| ((logged as f64 / planned as f64 * 100.0) as u32).min(100))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn f() -> SessionFacts {
        SessionFacts { set_count: 10, ..SessionFacts::default() }
    }

    #[test]
    fn an_empty_session_has_no_line() {
        assert_eq!(session_opinion(&SessionFacts::default()), None);
    }

    #[test]
    fn the_strongest_fact_leads_in_kotlins_order() {
        let best = SessionFacts { is_best_session: true, pr_count: 2, ..f() };
        assert_eq!(session_opinion(&best).unwrap(), "The most volume you've moved on this day.");
        assert_eq!(session_opinion(&SessionFacts { pr_count: 1, ..f() }).unwrap(), "1 new PR today.");
        assert_eq!(session_opinion(&SessionFacts { pr_count: 3, ..f() }).unwrap(), "3 new PRs today.");
        let sweep = SessionFacts { ghost_beats: 4, ghost_comparable: 4, ..f() };
        assert_eq!(session_opinion(&sweep).unwrap(), "Clean sweep. You beat last session on every comparable set.");
        let duel = SessionFacts { ghost_beats: 4, ghost_comparable: 6, vs_last_volume_delta: Some(-5.0), ..f() };
        assert_eq!(session_opinion(&duel).unwrap(), "You edged out last session on 4 of 6 sets.");
        let draw = SessionFacts { ghost_beats: 3, ghost_comparable: 6, vs_last_volume_delta: Some(10.0), ..f() };
        assert_eq!(session_opinion(&draw).unwrap(), "More volume than last time.");
        let lighter = SessionFacts { vs_last_volume_delta: Some(-1.0), ..f() };
        assert_eq!(session_opinion(&lighter).unwrap(), "A touch lighter than last time. Fine if it was planned, otherwise watch recovery.");
        let eased = SessionFacts { easing_back: true, ..lighter };
        assert_eq!(session_opinion(&eased).unwrap(), "Lighter than before the break, as planned. The loads climb from here.");
        assert_eq!(session_opinion(&SessionFacts { vs_last_volume_delta: Some(0.0), ..f() }).unwrap(), "The same volume as last time.");
        assert_eq!(session_opinion(&f()).unwrap(), "First time through this day: these numbers are the baseline.");
    }

    #[test]
    fn under_sixty_percent_of_the_plan_adds_one_caveat() {
        let low = SessionFacts { honesty_pct: honesty_pct(5, 10), ..f() };
        assert_eq!(session_opinion(&low).unwrap(), "First time through this day: these numbers are the baseline. You logged 50% of the planned sets.");
        assert_eq!(honesty_pct(6, 10), Some(60));
        assert!(!session_opinion(&SessionFacts { honesty_pct: Some(60), ..f() }).unwrap().contains("logged"));
        assert_eq!((honesty_pct(14, 10), honesty_pct(1, 0)), (Some(100), None));
    }
}
