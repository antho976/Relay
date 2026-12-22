//! The workout screen's rules, pure: what each line prints and which loads a stepper may reach,
//! ported from the Kotlin screen (`ui/gym/train`: `DayUiState`, `SetRow`, `SetInputRow`,
//! `ExerciseCardComponents`, `EffortPrompt`). The page (`workout.rs`) only draws what these say.

use relay_gym::avex::{Load, LoggedSet, SlotView};
use relay_gym::gear::Gear;
use relay_gym::library::ExerciseUnit;
use relay_gym::units::{format_plate_count, trim_decimal};

use crate::today::Prompt;

/// Kotlin `clockText`: "4:05", "1:02:03".
pub fn clock_text(seconds: i64) -> String {
    let s = seconds.max(0);
    if s >= 3600 {
        format!("{}:{:02}:{:02}", s / 3600, s % 3600 / 60, s % 60)
    } else {
        format!("{}:{:02}", s / 60, s % 60)
    }
}

/// The inline rest's figures: "1:24" from a minute up, "07" under it (`toTimerLabel`).
pub fn timer_label(seconds: u32) -> String {
    if seconds >= 60 {
        clock_text(seconds as i64)
    } else {
        format!("{seconds:02}")
    }
}

/// VIDEO (Kotlin `youTubeSearchIntent`): a YouTube search for how to do the lift, toward cable and
/// machine demos for a stack lift (the MWM-989's stations), the query escaped as Android's
/// `Uri.encode` does (a space is `%20`).
pub fn video_link(name: &str, unit: ExerciseUnit) -> String {
    let query = if unit == ExerciseUnit::Plates {
        format!("{name} cable machine exercise how to")
    } else {
        format!("{name} exercise how to")
    };
    let mut q = String::new();
    for b in query.bytes() {
        if b.is_ascii_alphanumeric() || b"_-!.~'()*".contains(&b) {
            q.push(b as char);
        } else {
            q.push_str(&format!("%{b:02X}"));
        }
    }
    format!("https://www.youtube.com/results?search_query={q}")
}

/// Today's working sets of a slot (warm-ups left out), in order.
pub fn sets(slot: &SlotView) -> Vec<LoggedSet> {
    slot.logged
        .as_ref()
        .map(|l| l.sets.iter().filter(|s| !s.is_warmup()).cloned().collect())
        .unwrap_or_default()
}

/// Last session's working sets of the lift (Kotlin `priorSets`).
pub fn prior(slot: &SlotView) -> Vec<LoggedSet> {
    slot.last
        .as_ref()
        .map(|l| l.sets.iter().filter(|s| !s.is_warmup()).cloned().collect())
        .unwrap_or_default()
}

/// Kotlin `ExerciseUiState.isComplete`: skipped, its sets done (with "+ Set"s), or done early.
pub fn is_complete(slot: &SlotView, logged: usize, target: usize) -> bool {
    slot.skipped || logged >= target || slot.finished_early
}

/// Kotlin `beatsPriorSet`: heavier, or as heavy for more reps, or (lighter or bodyweight) more
/// volume.
pub fn beats(cur: &LoggedSet, prior: Option<&LoggedSet>) -> bool {
    let Some(p) = prior else { return false };
    let (Some(cw), Some(pw)) = (cur.weight_lb, p.weight_lb) else {
        return cur.reps > p.reps;
    };
    let m = relay_gym::records::HEAVIER_MARGIN_LB;
    if cw > pw + m {
        true
    } else if cw >= pw - m {
        cur.reps > p.reps
    } else {
        cw * cur.reps as f64 > pw * p.reps as f64
    }
}

/// Kotlin `ghostScoreLine`: shown when at least one logged set has a set last time to meet.
/// `(beats, comparable)` summed over every lift (the interim target never asks for less than last
/// time, so every lift takes part, Kotlin's `chasesLastSession`).
pub fn ghost(slots: &[(Vec<LoggedSet>, Vec<LoggedSet>)]) -> (usize, usize) {
    let mut b = 0;
    let mut n = 0;
    for (cur, pri) in slots {
        for (i, s) in cur.iter().enumerate() {
            if pri.get(i).is_some() {
                n += 1;
            }
            if beats(s, pri.get(i)) {
                b += 1;
            }
        }
    }
    (b, n)
}

pub fn ghost_line(beats: usize, total: usize) -> Option<(String, bool)> {
    if total == 0 {
        return None;
    }
    let sets = if total == 1 { "SET" } else { "SETS" };
    let winning = beats * 2 >= total;
    Some(if winning {
        (
            format!("BEATING LAST SESSION · {beats} OF {total} {sets}"),
            true,
        )
    } else {
        (
            format!("VS LAST SESSION · BEAT {beats} OF {total} {sets}"),
            false,
        )
    })
}

/// Kotlin `priorWeightLabel`: the plate count bare on the stack ("5"), the bare pounds otherwise,
/// the typed text when weightless.
pub fn prior_weight(s: &LoggedSet, unit: ExerciseUnit, plate_lb: f64) -> String {
    match (unit, s.weight_lb) {
        (ExerciseUnit::Plates, Some(lb)) => format_plate_count(lb / plate_lb),
        (_, Some(lb)) => trim_decimal(lb),
        _ => s.weight_text.clone(),
    }
}

/// The plan line: "4 × 8-12 · last 5 × 10", or "· first time", in the range the coach is working
/// in (`target_range`). The coach's accent cue ("try 11 reps") is drawn after it by the card.
pub fn plan_line(slot: &SlotView, plate_lb: f64) -> String {
    let p = prior(slot);
    let last = match p.last() {
        Some(s) => format!(
            " · last {} × {}",
            prior_weight(s, slot.unit, plate_lb),
            s.reps
        ),
        None => " · first time".into(),
    };
    // The range the coach is working in, when it is not the slot's (widened at a fixed weight).
    let reps = slot.target_range.as_deref().filter(|r| *r != slot.reps).unwrap_or(&slot.reps);
    format!("{} × {reps}{last}", slot.sets)
}

/// The collapsed row's line: "3 × 6-10 · chest · last 4 × 8" (Kotlin pads the dots with two
/// spaces; the design draws one).
pub fn collapsed_line(slot: &SlotView, plate_lb: f64) -> String {
    let muscle = slot
        .muscle
        .map(|m| m.display_name().to_lowercase())
        .unwrap_or_default();
    let last = match prior(slot).last() {
        Some(s) => format!(
            " · last {} × {}",
            prior_weight(s, slot.unit, plate_lb),
            s.reps
        ),
        None => " · never done".into(),
    };
    format!("{} × {} · {muscle}{last}", slot.sets, slot.reps)
}

/// The hero's size by the name's length (Kotlin: display 52, headline-L 36, headline-M 28).
pub fn hero_size(name: &str) -> (f32, f32) {
    match name.chars().count() {
        0..=13 => (52.0, 58.0),
        14..=20 => (36.0, 42.0),
        _ => (28.0, 34.0),
    }
}

/// The REPS column's word and the weight column's header.
pub fn weight_header(unit: ExerciseUnit) -> &'static str {
    match unit {
        ExerciseUnit::Bodyweight => "BODYWEIGHT",
        ExerciseUnit::Plates => "PLATES",
        _ => "WEIGHT · LB",
    }
}

/// A load's pounds (`None` for bodyweight).
pub fn load_lb(load: Load, plate_lb: f64) -> Option<f64> {
    match load {
        Load::Lb(lb) => Some(lb),
        Load::Plates(n) => Some(n * plate_lb),
        Load::Bodyweight => None,
    }
}

/// The input box's big figure: the plate count, the bare pounds, "BW".
pub fn load_figure(load: Option<Load>) -> String {
    match load {
        Some(Load::Plates(n)) => format_plate_count(n),
        Some(Load::Lb(lb)) => trim_decimal(lb),
        Some(Load::Bodyweight) => "BW".into(),
        None => "0".into(),
    }
}

/// A stored set's load, as `log_set` takes it again.
pub fn load_of(s: &LoggedSet, unit: ExerciseUnit, plate_lb: f64) -> Load {
    match (unit, s.weight_lb) {
        (_, None) => Load::Bodyweight,
        (ExerciseUnit::Plates, Some(lb)) => Load::Plates(s.plates.unwrap_or(lb / plate_lb).round()),
        (_, Some(lb)) => Load::Lb(lb),
    }
}

/// The weight stepper (RS_SPEC 3.2, "What changes"): to the next weight the owner has, up or down
/// (10 and 20 lb on a dumbbell lift, one plate on the stack). A lift on the free "weight" unit
/// steps 5 lb, as Kotlin. `None` at either end: the key does nothing.
pub fn step(unit: ExerciseUnit, gear: &Gear, load: Option<Load>, up: bool) -> Option<Load> {
    let lb = load.and_then(|l| load_lb(l, gear.plate_lb)).unwrap_or(0.0);
    match unit {
        ExerciseUnit::Bodyweight => None,
        ExerciseUnit::Weight => {
            let n = if up { lb + 5.0 } else { lb - 5.0 };
            (n > 0.0).then_some(Load::Lb(n))
        }
        ExerciseUnit::Dumbbell => {
            let n = if up {
                gear.next_up(unit, lb)
            } else {
                gear.next_down(unit, lb)
            };
            n.map(Load::Lb)
        }
        ExerciseUnit::Plates => {
            let n = if up {
                gear.next_up(unit, lb)
            } else {
                gear.next_down(unit, lb)
            };
            n.map(|lb| Load::Plates((lb / gear.plate_lb).round()))
        }
    }
}

/// What the next set's box opens on, field by field: the coach's target for this set (load and
/// reps), until the owner logs a set of this lift today that departs from its own target in that
/// field; then his value from his last working set, for that field only. Nothing carries to the
/// next workout (only today's sets are read). With no target for a field: today's last load (Kotlin
/// `nextSetSeedLb`), and last time's reps at this set, else 10.
pub fn seed(slot: &SlotView, today: &[LoggedSet], plate_lb: f64) -> (Option<Load>, i32) {
    let n = today.len();
    let target_at = |k: usize| slot.targets.get(k).or(slot.targets.last());
    let target = target_at(n);
    // The owner's last working set today, and the target it was logged against.
    let mine = today.iter().enumerate().rev().find(|(_, s)| !s.is_warmup());
    let same_load = |a: Load, b: Load| match (load_lb(a, plate_lb), load_lb(b, plate_lb)) {
        (Some(x), Some(y)) => (x - y).abs() < 0.01,
        (None, None) => true,
        _ => false,
    };
    let load = match (mine, target.and_then(|t| t.load)) {
        (Some((k, s)), Some(t)) => {
            let his = load_of(s, slot.unit, plate_lb);
            match target_at(k).and_then(|t| t.load) {
                Some(was) if !s.assisted && !same_load(his, was) => Some(his),
                _ => Some(t),
            }
        }
        (_, Some(t)) => Some(t),
        _ => match today.last() {
            Some(s) if !s.assisted => Some(load_of(s, slot.unit, plate_lb)),
            _ => None,
        },
    };
    let reps = match (mine, target.and_then(|t| t.reps)) {
        (Some((k, s)), Some(t)) => match target_at(k).and_then(|t| t.reps) {
            Some(was) if s.reps != was => s.reps,
            _ => t,
        },
        (_, Some(t)) => t,
        _ => prior(slot).get(n).map(|p| p.reps).unwrap_or(10),
    };
    let load = if slot.unit == ExerciseUnit::Bodyweight {
        Some(Load::Bodyweight)
    } else {
        load
    };
    (load, reps)
}

/// A timed hold's seconds to open on: last time's at this set, else the target's.
pub fn seed_hold(slot: &SlotView, n: usize) -> i32 {
    prior(slot)
        .get(n)
        .and_then(|p| p.duration_seconds)
        .or_else(|| slot.targets.get(n).and_then(|t| t.duration_seconds))
        .unwrap_or(30)
}

/// Kotlin `restBetweenSeconds`: the gap between two sets less the second's work (its hold, or 45
/// seconds), when no other lift's set fell between them and it is 1 to 600 seconds.
pub fn rested(prev: &LoggedSet, next: &LoggedSet, others: &[i64]) -> Option<i64> {
    if prev.completed_at <= 0 || next.completed_at <= prev.completed_at {
        return None;
    }
    if others
        .iter()
        .any(|t| *t > prev.completed_at && *t < next.completed_at)
    {
        return None;
    }
    let gap = (next.completed_at - prev.completed_at) / 1000;
    let work = next
        .duration_seconds
        .filter(|d| *d > 0)
        .map_or(relay_gym::session::WORK_SECONDS_PER_SET as i64, |d| {
            d as i64
        });
    let rest = gap - work;
    (1..=600).contains(&rest).then_some(rest)
}

/// The rest under set `k` of a lift: what the store logged when that rest ended (Done, or the
/// next set, on this lift or another; `LoggedSet::rested_seconds`), else Kotlin's gap to the
/// lift's next set ([`rested`]). The last set of a lift shows its rest too once it has ended.
pub fn rested_after(sets: &[LoggedSet], k: usize, others: &[i64]) -> Option<i64> {
    let s = sets.get(k)?;
    s.rested_seconds
        .filter(|r| *r > 0)
        .or_else(|| sets.get(k + 1).and_then(|nx| rested(s, nx, others)))
}

/// Kotlin `EffortPrompt.setToAsk`: the set the reps-left row asks about, if any.
pub fn set_to_ask(sets: &[LoggedSet], target: usize, prompt: Prompt) -> Option<&LoggedSet> {
    if prompt == Prompt::Off {
        return None;
    }
    let last = sets.last()?;
    if last.is_warmup() || last.rpe.is_some() || last.to_failure {
        return None;
    }
    if prompt == Prompt::LastSet && sets.len() < target {
        return None;
    }
    Some(last)
}

/// Kotlin `upcomingExercises`: what remains after `current`, then what remains before it.
pub fn upcoming(done: &[bool], current: usize) -> Vec<usize> {
    let after = (current + 1..done.len()).filter(|i| !done[*i]);
    let before = (0..current).filter(|i| !done[*i]);
    after.chain(before).collect()
}

/// A set row's LAST cell: its words, and whether it went up (green), down, or neither.
pub fn delta(
    cur: &LoggedSet,
    base: Option<&LoggedSet>,
    unit: ExerciseUnit,
    plate_lb: f64,
) -> Option<(String, i8)> {
    let b = base?;
    let label = relay_gym::units::set_delta_label(
        (cur.weight_lb, cur.reps),
        Some((b.weight_lb, b.reps)),
        unit,
        plate_lb,
    )?;
    let eps = relay_gym::units::WEIGHT_DELTA_EPS_LB;
    let w = match (cur.weight_lb, b.weight_lb) {
        (Some(c), Some(p)) => Some(c - p),
        _ => None,
    };
    let r = cur.reps - b.reps;
    let matched = w.is_none_or(|w| w.abs() <= eps);
    let dir = if w.is_some_and(|w| w > eps) || (matched && r > 0) {
        1
    } else if w.is_some_and(|w| w < -eps) || (matched && r < 0) {
        -1
    } else {
        0
    };
    Some((label, dir))
}

/// The RPE chip's words: "8", "8.5".
pub fn rpe_label(r: f64) -> String {
    trim_decimal(r)
}

/// Reps in reserve for an RPE: "2", "1.5".
pub fn rir_label(r: f64) -> String {
    trim_decimal(10.0 - r)
}

/// "Fit this workout": the summary line once a fit is in force (`timeFitSummary`).
pub fn fit_summary(minutes: i64, skipped: &[String]) -> String {
    match skipped {
        [] => format!("All of it fits in {minutes} minutes."),
        [one] => format!("Skipping {one} to fit {minutes} minutes. Your main lifts stay."),
        [rest @ .., last] => format!(
            "Skipping {} and {last} to fit {minutes} minutes. Your main lifts stay.",
            rest.join(", ")
        ),
    }
}

/// `FinishUntouchedDialog`'s title and words.
pub fn untouched_words(names: &[String]) -> (String, String) {
    let n = names.len();
    let list = match names {
        [one] => one.clone(),
        [a, b] => format!("{a} and {b}"),
        [a, b, ..] => format!("{a}, {b} and {} more", n - 2),
        [] => String::new(),
    };
    let title = if n == 1 {
        "1 exercise not started".to_string()
    } else {
        format!("{n} exercises not started")
    };
    let body = format!(
        "{list} {} no sets. Finishing closes the workout with {} unlogged.",
        if n == 1 { "has" } else { "have" },
        if n == 1 { "it" } else { "them" }
    );
    (title, body)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn set(w: Option<f64>, reps: i32) -> LoggedSet {
        LoggedSet {
            id: 1,
            uid: String::new(),
            set_index: 0,
            weight_text: String::new(),
            weight_lb: w,
            plates: None,
            reps,
            rpe: None,
            to_failure: false,
            duration_seconds: None,
            assisted: false,
            set_type: None,
            completed_at: 0,
            is_pr: false,
            rested_seconds: None,
        }
    }

    #[test]
    fn the_ghost_line_reads_as_kotlin_prints_it() {
        assert_eq!(ghost_line(0, 0), None);
        assert_eq!(
            ghost_line(2, 4),
            Some(("BEATING LAST SESSION · 2 OF 4 SETS".into(), true))
        );
        assert_eq!(
            ghost_line(6, 17),
            Some(("VS LAST SESSION · BEAT 6 OF 17 SETS".into(), false))
        );
        assert_eq!(
            ghost_line(1, 1).unwrap().0,
            "BEATING LAST SESSION · 1 OF 1 SET"
        );
    }

    #[test]
    fn a_set_beats_last_time_by_weight_reps_or_volume() {
        assert!(beats(&set(Some(75.0), 11), Some(&set(Some(75.0), 10))));
        assert!(!beats(&set(Some(75.0), 10), Some(&set(Some(75.0), 10))));
        assert!(beats(&set(Some(90.0), 5), Some(&set(Some(75.0), 10))));
        assert!(beats(&set(Some(60.0), 14), Some(&set(Some(75.0), 10))));
        assert!(!beats(&set(None, 10), Some(&set(None, 10))));
    }

    #[test]
    fn the_stepper_moves_only_between_owned_weights() {
        let g = Gear {
            dumbbells_lb: vec![10.0, 20.0],
            plate_lb: 15.0,
            stack_plates: Some(16),
        };
        let d = ExerciseUnit::Dumbbell;
        assert_eq!(
            step(d, &g, Some(Load::Lb(10.0)), true),
            Some(Load::Lb(20.0))
        );
        assert_eq!(step(d, &g, Some(Load::Lb(20.0)), true), None);
        assert_eq!(step(d, &g, Some(Load::Lb(10.0)), false), None);
        let p = ExerciseUnit::Plates;
        assert_eq!(
            step(p, &g, Some(Load::Plates(5.0)), true),
            Some(Load::Plates(6.0))
        );
        assert_eq!(step(p, &g, Some(Load::Plates(1.0)), false), None);
        assert_eq!(step(p, &g, Some(Load::Plates(16.0)), true), None);
        assert_eq!(step(ExerciseUnit::Bodyweight, &g, None, true), None);
    }

    #[test]
    fn clocks_and_rests_read_as_kotlin() {
        assert_eq!(clock_text(2400), "40:00");
        assert_eq!(clock_text(3723), "1:02:03");
        assert_eq!(timer_label(84), "1:24");
        assert_eq!(timer_label(7), "07");
        let mut a = set(None, 1);
        a.completed_at = 1_000;
        let mut b = set(None, 1);
        b.completed_at = 1_000 + 150_000;
        assert_eq!(rested(&a, &b, &[]), Some(105));
        assert_eq!(rested(&a, &b, &[50_000]), None);
    }

    #[test]
    fn upcoming_wraps_round_the_current_lift() {
        assert_eq!(upcoming(&[true, false, false, true, false], 2), vec![4, 1]);
    }

    #[test]
    fn the_video_link_is_kotlins_search() {
        assert_eq!(
            video_link("Seated Bench Press", ExerciseUnit::Plates),
            "https://www.youtube.com/results?search_query=Seated%20Bench%20Press%20cable%20machine%20exercise%20how%20to"
        );
        assert_eq!(
            video_link("DB Row (one-arm)", ExerciseUnit::Dumbbell),
            "https://www.youtube.com/results?search_query=DB%20Row%20(one-arm)%20exercise%20how%20to"
        );
    }

    #[test]
    fn the_untouched_dialog_names_them() {
        let n = |v: &[&str]| v.iter().map(|s| s.to_string()).collect::<Vec<_>>();
        assert_eq!(untouched_words(&n(&["A"])).0, "1 exercise not started");
        assert_eq!(
            untouched_words(&n(&["A", "B", "C", "D"])).1,
            "A, B and 2 more have no sets. Finishing closes the workout with them unlogged."
        );
    }
}
