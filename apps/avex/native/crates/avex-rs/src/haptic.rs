//! Which workout moments buzz the phone, as a pure tracker the app feeds a reading after every
//! frame drawn in front: Kotlin's `SetLogHapticCues` (a rise in the workout's PR sets is a record,
//! else a rise in its sets is a logged set, the hold to repeat the last set included) and
//! `RestTimerHapticCues` (a tick as the rest drops into its last [`WARNING_SECONDS`], a pulse on
//! the edge to finished). Each fires once per crossing; the first reading after a workout opens is
//! the baseline, so a reopened workout or a rest already over replays nothing already felt.
//!
//! Only frames feed it: the app in the background buzzes nothing here (the rest's alarm and the
//! watch say the end there). Kotlin's Feedback strength setting is not in Avex RS: the host plays
//! its Strong mapping.

/// What the host plays (Kotlin `ForgeHapticType`, the rest's end split from a record so a test can
/// tell them apart; both play Kotlin's `PR_OR_FINISH`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Haptic {
    SetLogged,
    Record,
    Countdown,
    RestDone,
}

impl Haptic {
    /// The value `AvexActivity.haptic` takes: 0 a short key press, 1 a long press.
    pub fn strong(self) -> i32 {
        match self {
            Haptic::SetLogged | Haptic::Countdown => 0,
            Haptic::Record | Haptic::RestDone => 1,
        }
    }
}

/// The rest's warning threshold, in seconds (Kotlin `WARNING_SECONDS`).
pub const WARNING_SECONDS: u32 = 10;

/// One reading of the open workout.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Reading {
    /// Working and warm-up sets logged today.
    pub sets: usize,
    /// Of them, the ones that set a record.
    pub prs: usize,
    /// The rest: its seconds left and whether it is over; `None` when no rest runs.
    pub rest: Option<(u32, bool)>,
}

/// The tracker: the last reading, `None` until a workout's first.
#[derive(Clone, Debug, Default)]
pub struct Cues {
    last: Option<Reading>,
}

impl Cues {
    /// Record `now` (`None`: no workout open, which unarms it) and return what this step earns, in
    /// the order to play it. Usually nothing.
    pub fn advance(&mut self, now: Option<Reading>) -> Vec<Haptic> {
        let mut out = Vec::new();
        let (Some(prev), Some(r)) = (self.last, now) else {
            self.last = now;
            return out;
        };
        if r.prs > prev.prs {
            out.push(Haptic::Record);
        } else if r.sets > prev.sets {
            out.push(Haptic::SetLogged);
        }
        let over = |x: Option<(u32, bool)>| x.is_some_and(|(_, f)| f);
        // Into the warning window from above it, never on a rest that starts inside it; a skipped
        // second (12 to 9 after a doze) still counts once.
        if let (Some((p, false)), Some((s, false))) = (prev.rest, r.rest)
            && p > WARNING_SECONDS
            && (1..=WARNING_SECONDS).contains(&s)
        {
            out.push(Haptic::Countdown);
        }
        if over(r.rest) && !over(prev.rest) && prev.rest.is_some() {
            out.push(Haptic::RestDone);
        }
        self.last = now;
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn r(sets: usize, prs: usize, rest: Option<(u32, bool)>) -> Option<Reading> {
        Some(Reading { sets, prs, rest })
    }

    #[test]
    fn the_first_reading_is_the_baseline() {
        let mut c = Cues::default();
        assert!(c.advance(r(6, 2, Some((0, true)))).is_empty(), "a reopened workout replays nothing");
        assert_eq!(c.advance(r(7, 2, None)), vec![Haptic::SetLogged]);
        assert_eq!(c.advance(r(8, 3, None)), vec![Haptic::Record], "a record is one cue, not two");
        assert!(c.advance(r(7, 3, None)).is_empty(), "an undo buzzes nothing");
        assert!(c.advance(None).is_empty());
        assert!(c.advance(r(9, 4, None)).is_empty(), "closed and opened again: the baseline again");
    }

    #[test]
    fn the_rest_ticks_once_into_its_last_ten_seconds_and_pulses_at_zero() {
        let mut c = Cues::default();
        c.advance(r(1, 0, Some((90, false))));
        assert!(c.advance(r(1, 0, Some((11, false)))).is_empty());
        assert_eq!(c.advance(r(1, 0, Some((9, false)))), vec![Haptic::Countdown]);
        assert!(c.advance(r(1, 0, Some((8, false)))).is_empty());
        assert_eq!(c.advance(r(1, 0, Some((0, true)))), vec![Haptic::RestDone]);
        assert!(c.advance(r(1, 0, Some((0, true)))).is_empty());
        // A rest that starts inside the window, and one skipped before its end.
        assert!(c.advance(r(1, 0, Some((8, false)))).is_empty());
        assert!(c.advance(r(1, 0, None)).is_empty());
        // Paused at 15: no crossing while it holds.
        c.advance(r(1, 0, Some((15, false))));
        assert!(c.advance(r(1, 0, Some((15, false)))).is_empty());
    }
}
