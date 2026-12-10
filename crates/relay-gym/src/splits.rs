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

fn s(muscle: MuscleGroup, scheme: RepScheme) -> MuscleSlot { MuscleSlot { muscle, scheme, pattern: None, lower_back: false } }
fn sp(muscle: MuscleGroup, scheme: RepScheme, p: MovementPattern) -> MuscleSlot { MuscleSlot { muscle, scheme, pattern: Some(p), lower_back: false } }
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
            // A lower-back slot ([`adapt`]) is not one of the back's accessories: it never goes.
            let twice_today = |i: usize| t.iter().filter(|x| x.muscle == t[i].muscle && !x.lower_back).count() > 1;
            let in_week = |i: usize| days.iter().flat_map(|d| &d.targets).filter(|x| x.muscle == t[i].muscle && !x.lower_back).count();
            let spare = |i: &usize| t[*i].scheme != RepScheme::Strength && !t[*i].lower_back && in_week(*i) > 1;
            let pick = (0..t.len()).filter(spare).max_by_key(|&i| (!focus.contains(&t[i].muscle), twice_today(i), in_week(i)));
            let Some(i) = pick else { break };
            days[di].targets.remove(i);
        }
    }
}

/// A day a skip leaves with fewer lifts than this takes slots back ([`adapt`]).
pub const FULL_DAY: usize = 5;
/// The lower-back slots, and the core slots, of a week without the legs ([`adapt`]).
const TRUNK_SLOTS: usize = 2;

/// New in Avex RS (Kotlin has none of it; `GenerationParams::adapt` asks for it): the week
/// [`for_days`] reshaped round a skip, made whole again.
///
/// - **Without the legs the trunk keeps its place.** Kotlin's upper-body week has no core slot
///   and no hinge: both lived on the leg days and went with them. Here two sessions carry a
///   lower-back slot (one in a week of a single day), the pull days first and never two sessions
///   in a row, so never two days in a row: the first is the hinge, the second the extension on
///   the floor. Two other sessions carry a core slot. Each goes last, after everything that
///   leans on a fresh back. On a day already at `max` it takes the place of the day's second arm
///   lift (the pump curl, the pump pushdown): a week of twice as many upper-body days does not
///   need sixteen sets of arm isolation. `lower_back` false (a flagged lower back) leaves the
///   lower-back slots out.
/// - **No thin day.** A day left under [`FULL_DAY`] lifts (the upper days without the arms) takes
///   a second or third lift for a muscle it already trains, the one with the fewest lifts that
///   day, then the one furthest under its weekly ceiling; a day with three of its muscle already
///   takes a core lift. (A pull day with the arms and the core both out stays at four.)
///
/// With nothing skipped this changes nothing.
pub fn adapt(week: &mut [DayArchetype], parts: &BodyParts, max: Option<usize>, lower_back: bool) {
    if parts.no_legs() && !parts.no_upper() { keep_trunk(week, parts, max, lower_back); }
    refill(week, parts, max);
}

fn keep_trunk(week: &mut [DayArchetype], parts: &BodyParts, max: Option<usize>, lower_back: bool) {
    let n = week.len();
    let mut back_days: Vec<usize> = Vec::new();
    if lower_back && !parts.skip.contains(&Back) && !parts.light.contains(&Back) {
        // The days the back leads, then any other day that trains it.
        for leads in [true, false] {
            for (i, day) in week.iter().enumerate() {
                let t = &day.targets;
                let fits = t.iter().any(|x| x.muscle == Back) && (t[0].muscle == Back) == leads;
                if back_days.len() < TRUNK_SLOTS && fits && back_days.iter().all(|j| j.abs_diff(i) > 1) { back_days.push(i); }
            }
        }
        back_days.sort_unstable();
    }
    if !parts.skip.contains(&Core) {
        let want = if parts.light.contains(&Core) { 1 } else { TRUNK_SLOTS }.min(n);
        let mut core_days: Vec<usize> = Vec::new();
        // Days without the lower back and apart from each other, then without it, then any.
        for pass in 0..3 {
            for i in 0..n {
                let free = !back_days.contains(&i);
                let apart = core_days.iter().all(|j| j.abs_diff(i) > 1);
                let fits = match pass { 0 => free && apart, 1 => free, _ => true };
                if core_days.len() < want && fits && !core_days.contains(&i) { core_days.push(i); }
            }
        }
        for i in core_days { put(&mut week[i], s(Core, PUMP), max); }
    }
    // After the core where a day holds both: the lower back is the day's last lift.
    for (k, i) in back_days.iter().enumerate() {
        let pattern = (k == 0).then_some(P::Hinge);
        put(&mut week[*i], MuscleSlot { muscle: Back, scheme: PUMP, pattern, lower_back: true }, max);
    }
}

/// `slot` at the end of `day`; over `max`, the day's last arm lift that is its muscle's second
/// that day goes. A day with none is left to [`cap_lifts`].
fn put(day: &mut DayArchetype, slot: MuscleSlot, max: Option<usize>) {
    day.targets.push(slot);
    if max.is_none_or(|m| day.targets.len() <= m) { return; }
    let t = &day.targets;
    let second_arm = |i: &usize| [Biceps, Triceps].contains(&t[*i].muscle) && t[*i].scheme != STR && t[..*i].iter().any(|x| x.muscle == t[*i].muscle);
    if let Some(i) = (0..t.len()).rev().find(second_arm) { day.targets.remove(i); }
}

fn refill(week: &mut [DayArchetype], parts: &BodyParts, max: Option<usize>) {
    /// The muscles a day is built round: an added slot is a press, a pull, a squat or a hinge's kin.
    const BIG: [MuscleGroup; 6] = [Chest, Back, Shoulders, Quads, Hamstrings, Glutes];
    /// `no_single_muscle_dominates_a_day`.
    const MOST_OF_ONE: usize = 3;
    let full = max.map_or(FULL_DAY, |m| m.min(FULL_DAY));
    for di in 0..week.len() {
        while week[di].targets.len() < full {
            let t = &week[di].targets;
            let today = |m: MuscleGroup| t.iter().filter(|x| x.muscle == m && !x.lower_back).count();
            let in_week = |m: MuscleGroup| week.iter().flat_map(|d| &d.targets).filter(|x| x.muscle == m && !x.lower_back).count();
            // Fewest today, then the smallest share of its weekly ceiling (compared without division), then Kotlin's order.
            let mut pick: Option<MuscleGroup> = None;
            for m in BIG.into_iter().filter(|m| !parts.light.contains(m) && (1..MOST_OF_ONE).contains(&today(*m))) {
                let share = |m: MuscleGroup, other: MuscleGroup| in_week(m) * crate::volume::weekly_cap(other) as usize;
                if pick.is_none_or(|b| (today(m), share(m, b)) < (today(b), share(b, m))) { pick = Some(m); }
            }
            let Some(m) = pick else {
                // Three lifts of its muscle already (a pull day without the arms): the core, once.
                if parts.skip.contains(&Core) || parts.light.contains(&Core) || today(Core) > 0 { break; }
                let at = t.len() - t.last().is_some_and(|x| x.lower_back) as usize;
                week[di].targets.insert(at, s(Core, PUMP));
                continue;
            };
            // Before the trunk's slots, and not next to another lift of the same muscle.
            let mut end = t.len();
            while end > 1 && (t[end - 1].lower_back || t[end - 1].muscle == Core) { end -= 1; }
            let clear = |at: &usize| t[*at - 1].muscle != m && t.get(*at).is_none_or(|x| x.muscle != m || x.lower_back);
            let at = (1..=end).rev().find(clear).unwrap_or(end);
            week[di].targets.insert(at, s(m, HYP));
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

    // ── New in Avex RS: the week made whole round a skip (`adapt`) ──

    fn adapted(days: i32, p: &BodyParts, max: Option<usize>) -> Vec<DayArchetype> {
        let mut week = for_days(days, p);
        adapt(&mut week, p, max, true);
        if let Some(max) = max { cap_lifts(&mut week, max, &p.focus); }
        week
    }
    fn lower_back(d: &DayArchetype) -> usize { d.targets.iter().filter(|t| t.lower_back).count() }

    #[test]
    fn with_nothing_skipped_adapt_changes_nothing() {
        for d in 1..=7 {
            for max in [None, Some(6)] {
                let mut plain = base(d);
                if let Some(max) = max { cap_lifts(&mut plain, max, &BTreeSet::new()); }
                assert_eq!(adapted(d, &BodyParts::default(), max), plain, "{d} days");
            }
        }
        // One small muscle out leaves no day thin: nothing to give back.
        let calves = parts(&[Calves], &[], &[]);
        assert_eq!(adapted(4, &calves, None), for_days(4, &calves));
    }

    #[test]
    fn without_the_legs_the_week_keeps_the_lower_back_and_the_core_on_every_day_count() {
        for d in 1..=7 {
            for max in [None, Some(6)] {
                let (kotlin, week) = (for_days(d, &no_legs()), adapted(d, &no_legs(), max));
                assert_eq!(keys(&week), keys(&kotlin), "{d} days: the days are Kotlin's");
                assert!(muscles(&week).iter().all(|m| !LEGS.contains(m)));
                // Twice a week from four days up; a shorter week has no two sessions apart that train the back.
                let with: Vec<usize> = (0..week.len()).filter(|i| lower_back(&week[*i]) > 0).collect();
                assert_eq!(with.len(), if d >= 4 { 2 } else { 1 }, "{d} days: {with:?}");
                assert!(with.windows(2).all(|w| w[1] - w[0] > 1), "{d} days: never two sessions in a row");
                for i in &with {
                    let t = &week[*i].targets;
                    assert_eq!((lower_back(&week[*i]), t.last().unwrap().lower_back), (1, true), "{d} days: one, and last");
                    assert!(t.iter().any(|x| x.muscle == Back && !x.lower_back), "{d} days: on a day that trains the back");
                }
                // The first is the hinge, the second the extension.
                let patterns: Vec<_> = week.iter().flat_map(|x| &x.targets).filter(|t| t.lower_back).map(|t| t.pattern).collect();
                assert_eq!(patterns, [Some(P::Hinge), None][..with.len()]);
                // (Two days of seven muscles each have one core lift to spare under the cap.)
                assert_eq!(slots_of(&week, Core), if d == 1 || (d == 2 && max.is_some()) { 1 } else { 2 }, "{d} days");
                for (k, a) in kotlin.iter().zip(&week) {
                    assert!(a.targets.len() >= FULL_DAY, "{d} days: {}", a.key);
                    // A day's heavy lifts are Kotlin's, in its order.
                    let heavy = |x: &DayArchetype| x.targets.iter().filter(|t| t.scheme == STR).copied().collect::<Vec<_>>();
                    assert_eq!(heavy(a), heavy(k), "{d} days: {}", a.key);
                    if let Some(max) = max { if d > 1 { assert!(a.targets.len() <= max, "{d} days: {}", a.key); } }
                }
            }
        }
    }

    /// The owner's week without the legs: push and pull twice, the second arm lift of each day
    /// given to the core (push) or the lower back (pull).
    #[test]
    fn four_days_without_the_legs_are_push_and_pull_with_the_trunk_in_the_second_arm_lifts_place() {
        let week = adapted(4, &no_legs(), Some(6));
        let of = |d: &DayArchetype| d.targets.iter().map(|t| if t.lower_back { "LowerBack".to_string() } else { format!("{:?}", t.muscle) }).collect::<Vec<_>>();
        assert_eq!(of(&week[0]), ["Chest", "Shoulders", "Chest", "Triceps", "Shoulders", "Core"]);
        assert_eq!(of(&week[1]), ["Back", "RearDelts", "Back", "Biceps", "Back", "LowerBack"]);
        assert_eq!(of(&week[2]), ["Shoulders", "Chest", "Triceps", "Chest", "Shoulders", "Core"]);
        assert_eq!(of(&week[3]), ["Back", "RearDelts", "Back", "Biceps", "Back", "LowerBack"]);
        // Without a cap the days are Kotlin's with the trunk added.
        let long = adapted(4, &no_legs(), None);
        for (k, a) in for_days(4, &no_legs()).iter().zip(&long) { assert_eq!(a.targets[..k.targets.len()], k.targets[..]); }
        assert!(long.iter().all(|d| d.targets.len() == 7));
        // A flagged lower back: the core still, no lower-back slot.
        let mut flagged = for_days(4, &no_legs());
        adapt(&mut flagged, &no_legs(), Some(6), false);
        assert_eq!((flagged.iter().map(lower_back).sum::<usize>(), slots_of(&flagged, Core)), (0, 2));
        // The core out as well: no core slot comes in.
        let mut both = no_legs();
        both.skip.insert(Core);
        assert_eq!(slots_of(&adapted(4, &both, Some(6)), Core), 0);
    }

    #[test]
    fn a_day_left_thin_takes_a_lift_for_a_muscle_it_already_trains() {
        let arms = parts(&[Biceps, Triceps], &[], &[]);
        let (kotlin, week) = (for_days(4, &arms), adapted(4, &arms, Some(6)));
        assert_eq!(kotlin[0].targets.len(), 4, "Upper A without the arms is four lifts");
        // A second back lift (one today, and the back is furthest under its ceiling), at the end.
        assert_eq!(week[0].targets[..4], kotlin[0].targets[..]);
        assert_eq!(week[0].targets[4], s(Back, HYP));
        for i in 1..4 { assert_eq!(week[i], kotlin[i], "{} has five or more and stays", kotlin[i].key); }
        for d in 1..=7 {
            for p in [arms.clone(), parts(&[Core], &[], &[]), parts(&[Biceps, Triceps, Core], &[], &[]), parts(&LEGS, &[], &[]), parts(&[Quads, Hamstrings, Glutes, Calves, Biceps, Triceps, Core], &[], &[])] {
                let next_to = |day: &DayArchetype| day.targets.windows(2).filter(|w| w[0].muscle == w[1].muscle && !w[0].lower_back && !w[1].lower_back).count();
                for (day, kotlin) in adapted(d, &p, Some(6)).iter().zip(for_days(d, &p)) {
                    // (Seven days hold a two-lift core and calves day, which is no lifting day.)
                    // (And a pull day without the arms or the core is three back lifts and the rear delts.)
                    let no_more = day.key == "core-calves" || (day.word == "PULL" && p.skip.contains(&Biceps) && p.skip.contains(&Core) && !p.no_legs());
                    if !no_more { assert!(day.targets.len() >= FULL_DAY, "{d} days {:?}: {} has {}", p.skip, day.key, day.targets.len()); }
                    for m in MuscleGroup::ALL { assert!(day.targets.iter().filter(|t| t.muscle == m && !t.lower_back).count() <= 3, "{d} days: {m:?} on {}", day.key); }
                    // No lift comes in next to one of its own muscle (Kotlin's pull day without the arms already has two back lifts in a row).
                    assert!(next_to(day) <= next_to(&kotlin), "{d} days {:?}: {}", p.skip, day.key);
                }
            }
        }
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
