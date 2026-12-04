//! The week's shape for a number of days (`program/SplitTemplates.kt`), reshaped around what is
//! skipped, held light or focused (`program/BodyParts.kt`).
//!
//! One difference from Kotlin: the body-part sets are `BTreeSet`s, so two focused muscles are
//! applied in [`MuscleGroup`] order, where Kotlin applies them in the order the set was built.

use crate::library::{MovementPattern, MuscleGroup};
use crate::program::{DayArchetype, MuscleSlot, RepScheme};
use serde::{Deserialize, Serialize};
use std::collections::BTreeSet;

/// Kotlin `BodyPartLevel`: how much of the plan one muscle gets.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum BodyPartLevel { Skip, Light, Normal, Focus }

impl BodyPartLevel {
    pub fn code(self) -> &'static str {
        match self { Self::Skip => "skip", Self::Light => "light", Self::Normal => "normal", Self::Focus => "focus" }
    }
    /// An unknown or absent code is NORMAL.
    pub fn from_code(code: Option<&str>) -> Self {
        [Self::Skip, Self::Light, Self::Normal, Self::Focus].into_iter().find(|l| Some(l.code()) == code).unwrap_or(Self::Normal)
    }
}

/// Which muscles a plan leaves out, holds, or specializes in.
#[derive(Debug, Clone, Default, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct BodyParts {
    pub skip: BTreeSet<MuscleGroup>,
    pub light: BTreeSet<MuscleGroup>,
    pub focus: BTreeSet<MuscleGroup>,
}

pub const LEGS: [MuscleGroup; 4] = [MuscleGroup::Quads, MuscleGroup::Hamstrings, MuscleGroup::Glutes, MuscleGroup::Calves];
pub const UPPER: [MuscleGroup; 6] = [
    MuscleGroup::Chest, MuscleGroup::Back, MuscleGroup::Shoulders, MuscleGroup::RearDelts, MuscleGroup::Biceps, MuscleGroup::Triceps,
];

impl BodyParts {
    /// More than this many specializations at once is no specialization at all.
    pub const MAX_FOCUS: usize = 2;
    /// How long a Focus runs before the plan returns to normal.
    pub const FOCUS_WEEKS: u32 = 6;

    pub fn level_of(&self, m: MuscleGroup) -> BodyPartLevel {
        if self.skip.contains(&m) { BodyPartLevel::Skip }
        else if self.light.contains(&m) { BodyPartLevel::Light }
        else if self.focus.contains(&m) { BodyPartLevel::Focus }
        else { BodyPartLevel::Normal }
    }
    pub fn no_legs(&self) -> bool { LEGS.iter().all(|m| self.skip.contains(m)) }
    pub fn no_upper(&self) -> bool { UPPER.iter().all(|m| self.skip.contains(m)) }
    /// Muscles the coach must not propose more work for.
    pub fn held(&self) -> BTreeSet<MuscleGroup> { self.skip.union(&self.light).copied().collect() }
    pub fn is_default(&self) -> bool { self.skip.is_empty() && self.light.is_empty() && self.focus.is_empty() }

    /// `muscle` set to `level`, every other muscle as it is.
    pub fn with(&self, muscle: MuscleGroup, level: BodyPartLevel) -> BodyParts {
        let mut out = self.clone();
        for (set, l) in [(&mut out.skip, BodyPartLevel::Skip), (&mut out.light, BodyPartLevel::Light), (&mut out.focus, BodyPartLevel::Focus)] {
            if level == l { set.insert(muscle); } else { set.remove(&muscle); }
        }
        out
    }

    /// The region a muscle belongs to, for deciding which days can take an extra slot of it.
    pub fn region_of(muscle: MuscleGroup) -> Vec<MuscleGroup> {
        if LEGS.contains(&muscle) { LEGS.to_vec() } else if UPPER.contains(&muscle) { UPPER.to_vec() } else { vec![muscle] }
    }

    /// Stored codes back to a set, dropping anything unknown.
    pub fn muscles<'a>(codes: impl IntoIterator<Item = &'a str>) -> BTreeSet<MuscleGroup> {
        codes.into_iter().filter_map(MuscleGroup::from_code).collect()
    }
}

const RED: &str = "#E85D4A";
const GOLD: &str = "#D4A017";
const GREEN: &str = "#5B9279";
const PURPLE: &str = "#7B6CB5";
const BLUE: &str = "#4A78E8";

use MuscleGroup::*;
use RepScheme::{Hypertrophy as HYP, Pump as PUMP, Strength as STR};

fn s(muscle: MuscleGroup, scheme: RepScheme) -> MuscleSlot { MuscleSlot { muscle, scheme, pattern: None } }
fn sp(muscle: MuscleGroup, scheme: RepScheme, p: MovementPattern) -> MuscleSlot { MuscleSlot { muscle, scheme, pattern: Some(p) } }
fn day(key: &str, name: &str, word: &str, accent: &str, targets: Vec<MuscleSlot>) -> DayArchetype {
    DayArchetype { key: key.into(), name: name.into(), word: word.into(), accent_hex: accent.into(), targets }
}

use MovementPattern as P;

/// Push A, press-led.
fn push(key: &str, name: &str) -> DayArchetype {
    day(key, name, "PUSH", RED, vec![
        sp(Chest, STR, P::HorizontalPush), sp(Shoulders, HYP, P::VerticalPush), s(Chest, HYP),
        s(Triceps, PUMP), s(Shoulders, PUMP), s(Triceps, PUMP),
    ])
}
/// Push B, overhead-led.
fn push_b(key: &str) -> DayArchetype {
    day(key, "Push B", "PUSH", RED, vec![
        sp(Shoulders, STR, P::VerticalPush), sp(Chest, STR, P::HorizontalPush), s(Triceps, PUMP),
        s(Chest, HYP), s(Shoulders, PUMP), s(Triceps, PUMP),
    ])
}
/// Pull A, pulldown-led.
fn pull(key: &str, name: &str) -> DayArchetype {
    day(key, name, "PULL", GREEN, vec![
        sp(Back, STR, P::VerticalPull), s(RearDelts, PUMP), s(Back, HYP), s(Biceps, HYP), s(Back, HYP), s(Biceps, PUMP),
    ])
}
/// Pull B, row-led.
fn pull_b(key: &str) -> DayArchetype {
    day(key, "Pull B", "PULL", GREEN, vec![
        sp(Back, STR, P::HorizontalPull), s(RearDelts, PUMP), s(Back, HYP), s(Biceps, HYP), s(Back, HYP), s(Biceps, PUMP),
    ])
}
/// Legs A, squat-led.
fn legs(key: &str, name: &str) -> DayArchetype {
    day(key, name, "LEGS", GOLD, vec![
        sp(Quads, STR, P::Squat), sp(Hamstrings, STR, P::Hinge), s(Quads, HYP), s(Hamstrings, HYP),
        s(Glutes, HYP), s(Calves, PUMP), s(Core, PUMP),
    ])
}
/// Legs B, hinge-led.
fn legs_b(key: &str) -> DayArchetype {
    day(key, "Legs B", "LEGS", PURPLE, vec![
        sp(Hamstrings, STR, P::Hinge), sp(Quads, STR, P::Squat), s(Hamstrings, HYP), s(Quads, HYP),
        s(Glutes, HYP), s(Calves, PUMP), s(Core, PUMP),
    ])
}
/// Balanced upper day (5-day split).
fn upper(key: &str, name: &str, word: &str, accent: &str) -> DayArchetype {
    day(key, name, word, accent, vec![
        sp(Chest, STR, P::HorizontalPush), s(Back, STR), s(Shoulders, HYP), s(RearDelts, PUMP), s(Biceps, PUMP), s(Triceps, PUMP),
    ])
}
/// 4-day Upper A, push-leaning.
fn upper_a(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, RED, vec![
        sp(Chest, STR, P::HorizontalPush), sp(Back, STR, P::VerticalPull), s(Chest, HYP), s(Shoulders, HYP),
        s(Triceps, PUMP), s(Biceps, PUMP),
    ])
}
/// 4-day Upper B, pull-leaning.
fn upper_b(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, GREEN, vec![
        sp(Back, STR, P::HorizontalPull), sp(Chest, STR, P::HorizontalPush), s(Back, HYP), s(Shoulders, PUMP),
        s(RearDelts, PUMP), s(Biceps, HYP), s(Triceps, PUMP),
    ])
}
/// 5-day balanced lower day.
fn lower(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, GOLD, vec![
        sp(Quads, STR, P::Squat), sp(Hamstrings, STR, P::Hinge), s(Glutes, HYP), s(Calves, PUMP), s(Core, PUMP),
    ])
}
/// 4-day Lower A, quad-leaning.
fn lower_a(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, GOLD, vec![
        sp(Quads, STR, P::Squat), s(Hamstrings, HYP), s(Quads, HYP), s(Glutes, HYP), s(Calves, PUMP), s(Core, PUMP),
    ])
}
/// 4-day Lower B, hamstring/glute-leaning.
fn lower_b(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, PURPLE, vec![
        sp(Hamstrings, STR, P::Hinge), s(Quads, HYP), s(Hamstrings, HYP), s(Glutes, HYP), s(Calves, PUMP), s(Core, PUMP),
    ])
}
/// Full body A, squat-led, with direct arm work.
fn full_body_a(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, BLUE, vec![
        sp(Quads, STR, P::Squat), sp(Chest, STR, P::HorizontalPush), s(Back, STR), s(Hamstrings, HYP),
        s(Shoulders, PUMP), s(Biceps, PUMP), s(Triceps, PUMP), s(Core, PUMP),
    ])
}
/// Full body B, hinge-led: glutes, rear delts and calves live here.
fn full_body_b(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, BLUE, vec![
        sp(Hamstrings, STR, P::Hinge), sp(Chest, STR, P::HorizontalPush), s(Back, STR), s(Quads, HYP),
        s(Glutes, HYP), s(RearDelts, PUMP), s(Calves, PUMP), s(Core, PUMP),
    ])
}
/// Full body C, the 3-day split's third day: pull-first, squat-led.
fn full_body_c(key: &str, name: &str, word: &str) -> DayArchetype {
    day(key, name, word, BLUE, vec![
        sp(Quads, STR, P::Squat), sp(Back, STR, P::HorizontalPull), sp(Chest, STR, P::HorizontalPush),
        s(Hamstrings, HYP), s(Glutes, HYP), s(Shoulders, PUMP), s(Biceps, PUMP), s(Triceps, PUMP), s(Calves, PUMP),
    ])
}

/// Fewest slots a day may be left with after skips before it stops being a session.
const MIN_SLOTS: usize = 2;
/// How often a focused muscle is trained, when the week has that many days that can take it.
const FOCUS_EXPOSURES: usize = 3;

/// Kotlin `SplitTemplates.forDays(daysPerWeek, parts)`: the week reshaped around `parts`. With
/// nothing set this is exactly [`base`].
pub fn for_days(days_per_week: i32, parts: &BodyParts) -> Vec<DayArchetype> {
    if parts.is_default() { return base(days_per_week); }
    let days = days_per_week.clamp(1, 7);
    let split = if parts.no_legs() && parts.no_upper() { vec![core_day()] }
        else if parts.no_legs() { upper_only(days) }
        else if parts.no_upper() { lower_only(days) }
        else { base(days) };
    // Skipped slots, then days too thin to be a session (the fullest day always survives).
    let trimmed: Vec<DayArchetype> = split.into_iter()
        .map(|mut d| { d.targets.retain(|t| !parts.skip.contains(&t.muscle)); d }).collect();
    let mut kept: Vec<DayArchetype> = trimmed.iter().filter(|d| d.targets.len() >= MIN_SLOTS).cloned().collect();
    if kept.is_empty() {
        // maxByOrNull: the first of the fullest.
        let mut best: Option<&DayArchetype> = None;
        for d in &trimmed { if best.is_none_or(|b| d.targets.len() > b.targets.len()) { best = Some(d); } }
        kept = best.filter(|d| !d.targets.is_empty()).cloned().into_iter().collect();
    }
    // Light: the first slot of the week stays, the rest go.
    let mut seen = BTreeSet::new();
    let lightened: Vec<DayArchetype> = kept.into_iter().map(|mut d| {
        d.targets.retain(|t| !parts.light.contains(&t.muscle) || seen.insert(t.muscle));
        d
    }).collect();
    parts.focus.iter().filter(|m| !parts.skip.contains(m)).fold(lightened, |week, m| focused(week, *m))
}

fn focused(week: Vec<DayArchetype>, muscle: MuscleGroup) -> Vec<DayArchetype> {
    let region = BodyParts::region_of(muscle);
    let mut exposures = week.iter().filter(|d| d.targets.iter().any(|t| t.muscle == muscle)).count();
    week.into_iter().map(|mut d| {
        match d.targets.iter().position(|t| t.muscle == muscle) {
            // Its own day: the first slot of it leads.
            Some(own) if own > 0 => { let t = d.targets.remove(own); d.targets.insert(0, t); }
            Some(_) => {}
            // A day that trains its region but not it: one slot, right after the day's lead.
            None if exposures < FOCUS_EXPOSURES && d.targets.iter().any(|t| region.contains(&t.muscle)) => {
                exposures += 1;
                let at = d.targets.len().min(1);
                d.targets.insert(at, s(muscle, HYP));
            }
            None => {}
        }
        d
    }).collect()
}

/// New in Avex RS (Kotlin has no such cap): no day holds more than `max` lifts, where that costs
/// no muscle its place in the week. From a longer day the lift that goes is an accessory whose
/// muscle keeps another slot: one trained twice that day first (the pull day's second back
/// lift), then the muscle with the most slots in the week, the later slot on a tie. A heavy slot
/// never goes, a focused muscle only when nothing else can, and a day with nothing to spare (one
/// or two full-body days a week) stays as long as it is.
pub fn cap_lifts(days: &mut [DayArchetype], max: usize, focus: &BTreeSet<MuscleGroup>) {
    for di in 0..days.len() {
        while days[di].targets.len() > max {
            let t = &days[di].targets;
            let twice_today = |i: usize| t.iter().filter(|x| x.muscle == t[i].muscle).count() > 1;
            let in_week = |i: usize| days.iter().flat_map(|d| &d.targets).filter(|x| x.muscle == t[i].muscle).count();
            let spare = |i: &usize| t[*i].scheme != RepScheme::Strength && in_week(*i) > 1;
            let pick = (0..t.len()).filter(spare).max_by_key(|&i| (!focus.contains(&t[i].muscle), twice_today(i), in_week(i)));
            let Some(i) = pick else { break };
            days[di].targets.remove(i);
        }
    }
}

/// No legs: push and pull take the days the lower-body sessions held.
fn upper_only(days: i32) -> Vec<DayArchetype> {
    match days {
        1 => vec![upper("upper", "Upper", "UPPER", BLUE)],
        2 => vec![upper_a("upper-a", "Upper A", "PUSH"), upper_b("upper-b", "Upper B", "PULL")],
        3 => vec![push("push", "Push"), pull("pull", "Pull"), upper("upper", "Upper", "UPPER", BLUE)],
        4 => vec![push("push-a", "Push A"), pull("pull-a", "Pull A"), push_b("push-b"), pull_b("pull-b")],
        5 => vec![push("push-a", "Push A"), pull("pull-a", "Pull A"), upper("upper", "Upper", "UPPER", BLUE), push_b("push-b"), pull_b("pull-b")],
        _ => vec![
            push("push-a", "Push A"), pull("pull-a", "Pull A"), upper_a("upper-a", "Upper A", "UPPER"),
            push_b("push-b"), pull_b("pull-b"), upper_b("upper-b", "Upper B", "UPPER"),
        ],
    }
}

/// No upper body: quad-led and hinge-led days alternate, never more than four a week.
fn lower_only(days: i32) -> Vec<DayArchetype> {
    match days {
        1 => vec![legs("legs", "Legs")],
        2 => vec![legs("legs-a", "Legs A"), legs_b("legs-b")],
        3 => vec![legs("legs-a", "Legs A"), legs_b("legs-b"), lower("lower", "Lower", "LOWER")],
        _ => vec![lower_a("lower-a", "Lower A", "QUADS"), lower_b("lower-b", "Lower B", "HAMS"), legs("legs-a", "Legs A"), legs_b("legs-b")],
    }
}

/// Everything but the core is out.
fn core_day() -> DayArchetype { day("core", "Core", "CORE", BLUE, vec![s(Core, HYP), s(Core, PUMP)]) }

/// Kotlin `SplitTemplates.forDays(daysPerWeek)`: every muscle at its normal level. Day counts
/// outside 1..7 are clamped.
pub fn base(days_per_week: i32) -> Vec<DayArchetype> {
    match days_per_week.clamp(1, 7) {
        1 => {
            let mut d = full_body_a("fb", "Full Body", "FULL");
            d.targets.push(s(Calves, PUMP));
            vec![d]
        }
        2 => vec![full_body_a("fb-a", "Full Body A", "FULL"), full_body_b("fb-b", "Full Body B", "BODY")],
        3 => vec![full_body_a("fb-a", "Full Body A", "FULL"), full_body_b("fb-b", "Full Body B", "BODY"), full_body_c("fb-c", "Full Body C", "FULL")],
        4 => vec![
            upper_a("upper-a", "Upper A", "PUSH"), lower_a("lower-a", "Lower A", "QUADS"),
            upper_b("upper-b", "Upper B", "PULL"), lower_b("lower-b", "Lower B", "HAMS"),
        ],
        5 => vec![push("push", "Push"), pull("pull", "Pull"), legs("legs", "Legs"), upper("upper", "Upper", "UPPER", BLUE), lower("lower", "Lower", "LOWER")],
        6 => vec![push("push-a", "Push"), pull("pull-a", "Pull"), legs("legs-a", "Legs"), push_b("push-b"), pull_b("pull-b"), legs_b("legs-b")],
        _ => vec![
            push("push-a", "Push"), legs("legs-a", "Legs"), pull("pull-a", "Pull"),
            push_b("push-b"), legs_b("legs-b"), pull_b("pull-b"),
            day("core-calves", "Core & Calves", "CORE", BLUE, vec![s(Core, PUMP), s(Calves, PUMP)]),
        ],
    }
}

// Ported from program/BodyPartsSplitTest.kt (its split tests; the volume ones are in
// `volume::tests`, the generator one in `generator::tests`) and the template checks of
// program/ProgramGeneratorQualityTest.kt.
#[cfg(test)]
mod tests {
    use super::*;

    fn muscles(days: &[DayArchetype]) -> BTreeSet<MuscleGroup> { days.iter().flat_map(|d| &d.targets).map(|t| t.muscle).collect() }
    fn slots_of(days: &[DayArchetype], m: MuscleGroup) -> usize { days.iter().map(|d| d.targets.iter().filter(|t| t.muscle == m).count()).sum() }
    fn keys(days: &[DayArchetype]) -> Vec<&str> { days.iter().map(|d| d.key.as_str()).collect() }
    fn parts(skip: &[MuscleGroup], light: &[MuscleGroup], focus: &[MuscleGroup]) -> BodyParts {
        BodyParts { skip: skip.iter().copied().collect(), light: light.iter().copied().collect(), focus: focus.iter().copied().collect() }
    }
    fn no_legs() -> BodyParts { parts(&LEGS, &[], &[]) }
    fn no_upper() -> BodyParts { parts(&UPPER, &[], &[]) }

    #[test]
    fn nothing_set_is_exactly_the_ordinary_split() {
        for d in 1..=7 { assert_eq!(base(d), for_days(d, &BodyParts::default())); }
    }

    #[test]
    fn no_legs_leaves_no_leg_slot_on_any_day_count() {
        for d in 1..=7 {
            let week = for_days(d, &no_legs());
            assert!(muscles(&week).iter().all(|m| !LEGS.contains(m)), "days={d}");
            assert!(!week.is_empty());
        }
    }

    #[test]
    fn no_legs_on_four_days_is_push_and_pull_twice_not_two_half_empty_lower_days() {
        let week = for_days(4, &no_legs());
        assert_eq!(keys(&week), ["push-a", "pull-a", "push-b", "pull-b"]);
        assert!(week.iter().all(|d| d.targets.len() >= 5));
    }

    #[test]
    fn no_legs_on_three_days_is_push_pull_and_upper() {
        assert_eq!(keys(&for_days(3, &no_legs())), ["push", "pull", "upper"]);
    }

    #[test]
    fn no_upper_body_is_leg_days_only_four_a_week_at_most() {
        for d in 1..=7 {
            let week = for_days(d, &no_upper());
            assert!(muscles(&week).iter().all(|m| !UPPER.contains(m)), "days={d}");
            assert_eq!(week.len(), d.min(4) as usize, "days={d}");
        }
    }

    #[test]
    fn day_keys_stay_unique_in_every_reshaped_week() {
        for p in [no_legs(), no_upper()] {
            for d in 1..=7 {
                let week = for_days(d, &p);
                let k = keys(&week);
                assert_eq!(k.len(), k.iter().collect::<BTreeSet<_>>().len());
            }
        }
    }

    #[test]
    fn one_small_muscle_skipped_drops_its_slots_and_moves_nothing_else() {
        let normal = base(4);
        let week = for_days(4, &parts(&[Calves], &[], &[]));
        assert_eq!(keys(&normal), keys(&week));
        assert_eq!(slots_of(&week, Calves), 0);
        for (a, b) in normal.iter().zip(&week) {
            assert_eq!(a.targets.iter().filter(|t| t.muscle != Calves).copied().collect::<Vec<_>>(), b.targets);
        }
    }

    /// New in Avex RS: the cap on a day's lifts. It costs no muscle its place in the week and no
    /// day its heavy lifts, and a shorter day is left alone.
    #[test]
    fn the_cap_drops_an_accessory_and_no_muscle_from_the_week() {
        let of = |w: &[DayArchetype]| -> BTreeSet<MuscleGroup> { w.iter().flat_map(|d| d.targets.iter().map(|t| t.muscle)).collect() };
        let heavy = |w: &[DayArchetype]| -> Vec<usize> { w.iter().map(|d| d.targets.iter().filter(|t| t.scheme == STR).count()).collect() };
        for n in 1..=7 {
            let full = base(n);
            let mut capped = full.clone();
            cap_lifts(&mut capped, 6, &BTreeSet::new());
            // One or two full-body days cannot hold eleven muscles in six lifts each: they stay longer.
            if n > 2 { assert!(capped.iter().all(|d| d.targets.len() <= 6), "{n} days: {:?}", capped.iter().map(|d| d.targets.len()).collect::<Vec<_>>()); }
            assert_eq!((of(&capped), heavy(&capped)), (of(&full), heavy(&full)), "{n} days");
            for (c, f) in capped.iter().zip(&full) { if f.targets.len() <= 6 { assert_eq!(c.targets, f.targets); } }
        }
        // The owner's week: Upper B loses its second back lift and nothing else moves.
        let mut week = base(4);
        cap_lifts(&mut week, 6, &BTreeSet::new());
        let muscles = |d: &DayArchetype| d.targets.iter().map(|t| t.muscle).collect::<Vec<_>>();
        assert_eq!(muscles(&week[2]), [Back, Chest, Shoulders, RearDelts, Biceps, Triceps]);
        assert_eq!([week[0].targets.len(), week[1].targets.len(), week[3].targets.len()], [6, 6, 6]);
        // A focused muscle keeps its extra slot: something else goes.
        let focus = BTreeSet::from([Back]);
        let mut week = base(4);
        cap_lifts(&mut week, 6, &focus);
        assert_eq!(week[2].targets.iter().filter(|t| t.muscle == Back).count(), 2);
        assert_eq!(week[2].targets.len(), 6);
    }

    #[test]
    fn a_day_left_with_one_slot_is_dropped() {
        let week = for_days(7, &parts(&[Calves], &[], &[]));
        assert!(!week.iter().any(|d| d.key == "core-calves"));
        assert_eq!(week.len(), 6);
    }

    #[test]
    fn everything_but_the_core_out_is_one_short_core_day() {
        let all: Vec<MuscleGroup> = LEGS.iter().chain(UPPER.iter()).copied().collect();
        let week = for_days(5, &parts(&all, &[], &[]));
        assert_eq!(week.len(), 1);
        assert_eq!(muscles(&week), BTreeSet::from([Core]));
    }

    #[test]
    fn a_light_muscle_keeps_one_slot_a_week() {
        let week = for_days(6, &parts(&[], &[Quads], &[]));
        assert_eq!(slots_of(&week, Quads), 1);
        assert_eq!(slots_of(&base(6), Chest), slots_of(&week, Chest));
    }

    #[test]
    fn a_focused_muscle_leads_the_days_that_train_it() {
        let week = for_days(4, &parts(&[], &[], &[Biceps]));
        for d in week.iter().filter(|d| d.targets.iter().any(|t| t.muscle == Biceps)) {
            assert_eq!(d.targets[0].muscle, Biceps, "{}", d.key);
        }
    }

    #[test]
    fn a_focused_muscle_is_trained_more_often_up_to_three_times_only_on_days_of_its_region() {
        let days_with = |w: &[DayArchetype], m| w.iter().filter(|d| d.targets.iter().any(|t| t.muscle == m)).map(|d| d.key.clone()).collect::<Vec<_>>();
        assert_eq!(days_with(&base(5), Calves), days_with(&for_days(5, &parts(&[], &[], &[Calves])), Calves));
        assert_eq!(days_with(&for_days(4, &parts(&[], &[], &[Biceps])), Biceps), ["upper-a", "upper-b"]);
        let rear = for_days(6, &parts(&[], &[], &[RearDelts]));
        assert_eq!(days_with(&rear, RearDelts).len(), 3);
    }

    #[test]
    fn a_muscle_that_is_skipped_is_not_also_focused() {
        assert_eq!(slots_of(&for_days(4, &parts(&[Calves], &[], &[Calves])), Calves), 0);
    }

    // ProgramGeneratorQualityTest.noMuscleIsTrainedBackToBackWithinADay (its template half).
    #[test]
    fn no_muscle_is_trained_back_to_back_within_a_day() {
        for d in 1..=7 {
            for day in base(d) {
                let adjacent = day.targets.windows(2).filter(|w| w[0].muscle == w[1].muscle).count();
                assert_eq!(adjacent, 0, "{} ({d}-day)", day.key);
            }
        }
    }

    // ProgramGeneratorQualityTest.repeatedDaySplitsUseComplementaryTemplates (its template half).
    #[test]
    fn repeated_day_splits_use_complementary_templates() {
        let six = base(6);
        let by = |k: &str| six.iter().find(|d| d.key == k).unwrap().targets[0];
        assert_eq!(by("push-b").muscle, Shoulders);
        assert_eq!(by("legs-b").pattern, Some(P::Hinge));
        assert_eq!(by("pull-b").pattern, Some(P::HorizontalPull));
        assert_eq!(by("pull-a").pattern, Some(P::VerticalPull));
        let three = base(3);
        assert_eq!(three.iter().map(|d| &d.targets).collect::<std::collections::HashSet<_>>().len(), 3);
    }

    #[test]
    fn levels_round_trip_and_with_moves_a_muscle_between_sets() {
        assert_eq!(BodyPartLevel::from_code(Some("focus")), BodyPartLevel::Focus);
        assert_eq!(BodyPartLevel::from_code(None), BodyPartLevel::Normal);
        let p = BodyParts::default().with(Calves, BodyPartLevel::Skip).with(Calves, BodyPartLevel::Light);
        assert_eq!(p.level_of(Calves), BodyPartLevel::Light);
        assert!(p.skip.is_empty());
    }
}
