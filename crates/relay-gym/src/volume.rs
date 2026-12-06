//! Sets per slot (`program/VolumeModel.kt`): the scheme's base, the focus bonus and the experience
//! factor, the coach's learned bias, then the weekly cap per muscle, the 24-set day and the session
//! length, each trimming accessories before the heavy compound.

use crate::library::MuscleGroup;
use crate::program::{goal_profiles, DayArchetype, MuscleSlot, RepScheme};
use crate::session;
use std::collections::{BTreeMap, BTreeSet};

pub const MIN_SETS: u32 = 2;
pub const MAX_SETS: u32 = 5;
/// What a muscle held at Light is given each week.
pub const LIGHT_SETS: u32 = 2;
const EMPHASIS_BONUS_SETS: u32 = 1;
/// How far an emphasised muscle's weekly total may exceed its cap.
const MAX_EMPHASIS_HEADROOM: u32 = 2;
/// Extra sets the heavy compound carries for a strength goal at full volume.
const STRENGTH_GOAL_BONUS_SETS: u32 = 1;
/// Fewest slots a time-fitted day keeps.
pub const MIN_SLOTS_PER_SESSION: usize = 2;
/// The most sets a day holds at full volume.
const SESSION_SETS: u32 = 24;

fn base_sets(scheme: RepScheme) -> u32 { if scheme == RepScheme::Pump { 2 } else { 3 } }

/// Conservative direct-set ceilings per week, not biological limits.
pub fn weekly_cap(m: MuscleGroup) -> u32 {
    use MuscleGroup::*;
    match m {
        Chest => 18, Back => 20, Shoulders => 10, RearDelts => 8, Biceps => 8, Triceps => 8,
        Quads => 18, Hamstrings => 16, Glutes => 10, Calves => 14, Core => 12,
    }
}

/// The muscles an `emphasis` answer boosts; "balanced" or anything unknown boosts none.
pub fn emphasis_focus(emphasis: &str) -> BTreeSet<MuscleGroup> {
    use MuscleGroup::*;
    match emphasis {
        "arms-shoulders" | "arms_shoulders" => BTreeSet::from([Biceps, Triceps, Shoulders, RearDelts]),
        "upper" => BTreeSet::from([Chest, Back, Shoulders, Biceps, Triceps]),
        "legs" => BTreeSet::from([Quads, Hamstrings, Glutes, Calves]),
        _ => BTreeSet::new(),
    }
}

/// Kotlin `allocate`'s inputs past the days, with its defaults.
#[derive(Debug, Clone, PartialEq)]
pub struct Allocation {
    /// Muscles taking the emphasis bonus.
    pub focus: BTreeSet<MuscleGroup>,
    pub volume_factor: f64,
    /// The per-slot floor: [`MIN_SETS`], or 1 in a deload week.
    pub min_sets: u32,
    /// The coach's net applied ±sets per muscle.
    pub bias: BTreeMap<MuscleGroup, i32>,
    pub goal: String,
    /// Weekly ceilings measured from the athlete, overriding [`weekly_cap`].
    pub personal_caps: BTreeMap<MuscleGroup, i32>,
    /// "About this long per session"; `None` or ≤ 0 is no ceiling.
    pub session_minutes: Option<i32>,
    /// Muscles held at Light.
    pub light: BTreeSet<MuscleGroup>,
    /// Muscles being specialized in.
    pub specialize: BTreeSet<MuscleGroup>,
}

impl Default for Allocation {
    fn default() -> Self {
        Allocation {
            focus: BTreeSet::new(), volume_factor: 1.0, min_sets: MIN_SETS, bias: BTreeMap::new(), goal: "build_muscle".into(),
            personal_caps: BTreeMap::new(), session_minutes: None, light: BTreeSet::new(), specialize: BTreeSet::new(),
        }
    }
}

fn slot_sets(slot: &MuscleSlot, a: &Allocation) -> u32 {
    let with_emphasis = base_sets(slot.scheme) + if a.focus.contains(&slot.muscle) { EMPHASIS_BONUS_SETS } else { 0 };
    let scaled = with_emphasis as f64 * a.volume_factor;
    // The heavy compound rounds up so a beginner's 0.8 keeps 3 sets of the main lift.
    let rounded = if slot.scheme == RepScheme::Strength { scaled.ceil() } else { scaled.round() } as u32;
    let bonus = if slot.scheme == RepScheme::Strength && a.goal == "get_stronger" && a.volume_factor >= 1.0 { STRENGTH_GOAL_BONUS_SETS } else { 0 };
    (rounded + bonus).clamp(a.min_sets, MAX_SETS)
}

/// Kotlin `maxWithOrNull`: the first of the greatest.
pub(crate) fn first_max_by_key<T: Copy, K: PartialOrd>(items: impl IntoIterator<Item = T>, key: impl Fn(T) -> K) -> Option<T> {
    let mut best: Option<(T, K)> = None;
    for it in items {
        let k = key(it);
        if best.as_ref().is_none_or(|(_, bk)| k > *bk) { best = Some((it, k)); }
    }
    best.map(|(t, _)| t)
}

/// Lowest priority first: PUMP, then HYPERTROPHY, the heavy STRENGTH slot last.
fn trim_rank(scheme: RepScheme) -> u8 {
    match scheme { RepScheme::Pump => 2, RepScheme::Hypertrophy => 1, RepScheme::Strength => 0 }
}

/// Sets for every slot of every day.
pub fn allocate(days: &[DayArchetype], a: &Allocation) -> Vec<Vec<u32>> {
    let min_sets = a.min_sets;
    let mut result: Vec<Vec<u32>> = days.iter().map(|day| day.targets.iter().map(|slot| {
        let sets = slot_sets(slot, a);
        if a.light.contains(&slot.muscle) { sets.min(LIGHT_SETS) }
        else if !a.specialize.is_empty() && !a.specialize.contains(&slot.muscle) && !a.focus.contains(&slot.muscle)
            && slot.scheme == RepScheme::Hypertrophy { sets.saturating_sub(1).max(min_sets) }
        else { sets }
    }).collect()).collect();
    let mut positions: BTreeMap<MuscleGroup, Vec<(usize, usize)>> = BTreeMap::new();
    for (di, day) in days.iter().enumerate() {
        for (si, slot) in day.targets.iter().enumerate() { positions.entry(slot.muscle).or_default().push((di, si)); }
    }
    // The coach's learned bias: each +1 on the muscle's smallest slot, each −1 off its largest.
    for (muscle, &delta) in &a.bias {
        let Some(slots) = positions.get(muscle) else { continue };
        for _ in 0..delta.unsigned_abs() {
            if delta > 0 {
                // minByOrNull: the first of the smallest.
                let mut best: Option<(usize, usize)> = None;
                for &(di, si) in slots.iter().filter(|(di, si)| result[*di][*si] < MAX_SETS) {
                    if best.is_none_or(|(bd, bs)| result[di][si] < result[bd][bs]) { best = Some((di, si)); }
                }
                if let Some((di, si)) = best { result[di][si] += 1; }
            } else {
                let cands: Vec<_> = slots.iter().copied().filter(|&(di, si)| result[di][si] > min_sets).collect();
                if let Some((di, si)) = first_max_by_key(cands, |(di, si)| result[di][si]) { result[di][si] -= 1; }
            }
        }
    }
    // The weekly cap per muscle: accessories first, the heavy compound last.
    for (muscle, slots) in &positions {
        let personal = a.personal_caps.get(muscle).copied();
        let headroom = if a.focus.contains(muscle) && personal.is_none() { (slots.len() as u32 * EMPHASIS_BONUS_SETS).min(MAX_EMPHASIS_HEADROOM) } else { 0 };
        let cap = personal.unwrap_or(weekly_cap(*muscle) as i32) + headroom as i32;
        let floor = if personal.is_some() { 0 } else { min_sets };
        let effective_cap = if personal.is_some() { cap.max(0) as u32 } else { (cap.max(0) as u32).max(slots.len() as u32 * min_sets) };
        let mut total: u32 = slots.iter().map(|&(di, si)| result[di][si]).sum();
        while total > effective_cap {
            let cands: Vec<_> = slots.iter().copied().filter(|&(di, si)| result[di][si] > floor).collect();
            let Some((di, si)) = first_max_by_key(cands, |(di, si)| (trim_rank(days[di].targets[si].scheme), result[di][si])) else { break };
            result[di][si] -= 1;
            total -= 1;
        }
    }
    // The day's ceiling: 24 sets at full volume, scaled with it, never below each slot's floor.
    for (di, sets) in result.iter_mut().enumerate() {
        let session_cap = (sets.len() as u32 * min_sets).max(SESSION_SETS.min((SESSION_SETS as f64 * a.volume_factor).round() as u32));
        while sets.iter().sum::<u32>() > session_cap {
            let cands: Vec<usize> = (0..sets.len()).filter(|&i| sets[i] > min_sets).collect();
            let Some(i) = first_max_by_key(cands, |i| (trim_rank(days[di].targets[i].scheme), sets[i])) else { break };
            sets[i] -= 1;
        }
    }
    if let Some(minutes) = a.session_minutes.filter(|m| *m > 0) {
        for di in 0..result.len() { fit_session_to_time(days, di, &mut result, minutes as u32, min_sets, &a.goal); }
    }
    result
}

/// Shrink day `di` until its estimate fits `minutes`: shave accessory sets to the floor, then drop
/// whole accessory slots (a muscle trained elsewhere in the week first). Heavy slots are never
/// dropped and the day keeps [`MIN_SLOTS_PER_SESSION`]; if that still runs long, it runs long.
fn fit_session_to_time(days: &[DayArchetype], di: usize, week: &mut [Vec<u32>], minutes: u32, min_sets: u32, goal: &str) {
    let slots = &days[di].targets;
    let budget = (minutes * 60) as i64 - session::WARMUP_ALLOWANCE_SECONDS as i64;
    let cost = |sets: &[u32]| -> i64 { (0..sets.len()).map(|i| session::exercise_seconds(sets[i], rest_for(slots[i].scheme, goal)) as i64).sum() };
    while cost(&week[di]) > budget {
        let sets = &week[di];
        let cands: Vec<usize> = (0..sets.len()).filter(|&i| sets[i] > min_sets).collect();
        let Some(i) = first_max_by_key(cands, |i| (trim_rank(slots[i].scheme), sets[i])) else { break };
        week[di][i] -= 1;
    }
    while cost(&week[di]) > budget && week[di].iter().filter(|s| **s > 0).count() > MIN_SLOTS_PER_SESSION {
        let trained_elsewhere = |muscle: MuscleGroup| (0..week.len()).any(|d| d != di
            && days[d].targets.iter().enumerate().any(|(si, t)| t.muscle == muscle && week[d][si] > 0));
        let sets = &week[di];
        // New in Avex RS: a lower-back slot is not an accessory to drop (`splits::adapt`; no Kotlin template has one).
        let cands: Vec<usize> = (0..sets.len()).filter(|&i| sets[i] > 0 && slots[i].scheme != RepScheme::Strength && !slots[i].lower_back).collect();
        let Some(i) = first_max_by_key(cands, |i| (trim_rank(slots[i].scheme), trained_elsewhere(slots[i].muscle), i)) else { break };
        week[di][i] = 0;
    }
}

/// The rest a slot is priced at before its movement is picked: a heavy slot as a compound (plus the
/// heavy bonus when the goal's reps are heavy), a pump slot as an isolation, a hypertrophy slot
/// between the two.
fn rest_for(scheme: RepScheme, goal: &str) -> u32 {
    match scheme {
        RepScheme::Strength => session::COMPOUND_REST
            + if session::is_heavy(goal_profiles::reps(goal, scheme)) { session::HEAVY_REST_BONUS } else { 0 },
        RepScheme::Hypertrophy => (session::COMPOUND_REST + session::ISOLATION_REST) / 2,
        RepScheme::Pump => session::ISOLATION_REST,
    }
}

// Ported from program/VolumeModelTest.kt (all of it), program/SessionLengthTest.kt (its allocation
// tests; the generated ones are in `generator::tests`), the volume tests of
// program/BodyPartsSplitTest.kt and ProgramGeneratorQualityTest.volumeTrimsAccessoriesBeforeTheHeavyCompound.
#[cfg(test)]
mod tests {
    use super::*;
    use crate::splits::{base, for_days, BodyParts};
    use MuscleGroup::*;

    fn weekly(days: &[DayArchetype], sets: &[Vec<u32>], m: MuscleGroup) -> u32 {
        days.iter().enumerate().map(|(di, d)| d.targets.iter().enumerate().filter(|(_, t)| t.muscle == m).map(|(si, _)| sets[di][si]).sum::<u32>()).sum()
    }
    fn weekly_sets(days: &[DayArchetype], m: MuscleGroup, a: &Allocation) -> u32 { weekly(days, &allocate(days, a), m) }
    fn focus(ms: &[MuscleGroup]) -> Allocation { Allocation { focus: ms.iter().copied().collect(), ..Default::default() } }
    fn bias(m: MuscleGroup, d: i32) -> Allocation { Allocation { bias: BTreeMap::from([(m, d)]), ..Default::default() } }
    fn d() -> Allocation { Allocation::default() }

    // VolumeModelTest
    #[test]
    fn volume_scales_with_frequency() {
        let three = base(5).into_iter().take(3).collect::<Vec<_>>();
        assert!(weekly_sets(&base(6), Chest, &d()) > weekly_sets(&three, Chest, &d()));
    }

    #[test]
    fn every_slot_is_within_set_bounds() {
        for n in 1..=7 { for s in allocate(&base(n), &d()).concat() { assert!((MIN_SETS..=MAX_SETS).contains(&s)); } }
    }

    #[test]
    fn emphasis_raises_focus_muscles_and_leaves_others_alone() {
        let days = base(3);
        let arms = Allocation { focus: emphasis_focus("arms-shoulders"), ..Default::default() };
        assert!(weekly_sets(&days, Biceps, &arms) > weekly_sets(&days, Biceps, &d()));
        assert_eq!(weekly_sets(&days, Quads, &d()), weekly_sets(&days, Quads, &arms));
    }

    #[test]
    fn balanced_emphasis_focus_is_empty() { assert!(emphasis_focus("balanced").is_empty()); }

    #[test]
    fn emphasis_stays_bounded_by_the_weekly_cap() {
        let six = base(6);
        for m in MuscleGroup::ALL { assert!(weekly_sets(&six, m, &focus(&[m])) <= weekly_cap(m) + 2, "{m:?}"); }
    }

    #[test]
    fn positive_bias_adds_exactly_that_many_sets() {
        let days = base(4);
        assert_eq!(weekly_sets(&days, Chest, &d()) + 2, weekly_sets(&days, Chest, &bias(Chest, 2)));
    }

    #[test]
    fn negative_bias_removes_sets_and_leaves_other_muscles_alone() {
        let days = base(4);
        assert_eq!(weekly_sets(&days, Chest, &d()) - 1, weekly_sets(&days, Chest, &bias(Chest, -1)));
        assert_eq!(weekly_sets(&days, Back, &d()), weekly_sets(&days, Back, &bias(Chest, -1)));
    }

    #[test]
    fn bias_never_breaches_the_weekly_cap() {
        assert!(weekly_sets(&base(6), Back, &bias(Back, 2)) <= weekly_cap(Back));
    }

    #[test]
    fn strength_goal_adds_a_set_to_the_heavy_compound_only() {
        let days = base(5);
        let muscle = allocate(&days, &d());
        let strength = allocate(&days, &Allocation { goal: "get_stronger".into(), ..Default::default() });
        for (di, day) in days.iter().enumerate() {
            for (si, slot) in day.targets.iter().enumerate() {
                let extra = if slot.scheme == RepScheme::Strength { 1 } else { 0 };
                assert_eq!(muscle[di][si] + extra, strength[di][si], "{}[{si}]", day.key);
            }
        }
        let beginner = allocate(&days, &Allocation { volume_factor: 0.8, goal: "get_stronger".into(), ..Default::default() });
        assert_eq!(allocate(&days, &Allocation { volume_factor: 0.8, ..Default::default() }), beginner);
    }

    #[test]
    fn beginners_keep_three_sets_of_the_heavy_compound() {
        let days = base(5);
        let sets = allocate(&days, &Allocation { volume_factor: goal_profiles::volume_factor("beginner"), ..Default::default() });
        for (di, day) in days.iter().enumerate() {
            for (si, slot) in day.targets.iter().enumerate() {
                assert_eq!(sets[di][si], if slot.scheme == RepScheme::Strength { 3 } else { 2 }, "{}[{si}]", day.key);
            }
        }
    }

    #[test]
    fn per_session_volume_stays_reasonable() {
        for day in allocate(&base(3), &d()) { assert!((12..=24).contains(&day.iter().sum::<u32>())); }
    }

    // ProgramGeneratorQualityTest
    #[test]
    fn volume_trims_accessories_before_the_heavy_compound() {
        let days = base(5);
        let sets = allocate(&days, &Allocation { volume_factor: goal_profiles::volume_factor("advanced"), ..Default::default() });
        for (di, day) in days.iter().enumerate() {
            let (mut strength, mut rest) = (vec![], vec![]);
            for (si, slot) in day.targets.iter().enumerate() {
                if slot.scheme == RepScheme::Strength { strength.push(sets[di][si]) } else { rest.push(sets[di][si]) }
            }
            if !strength.is_empty() && !rest.is_empty() {
                assert!(strength.iter().min() >= rest.iter().max(), "{}: {strength:?} vs {rest:?}", day.key);
            }
        }
    }

    // SessionLengthTest
    #[test]
    fn no_answer_changes_nothing() {
        for n in 1..=7 {
            let days = base(n);
            assert_eq!(allocate(&days, &d()), allocate(&days, &Allocation { session_minutes: None, ..Default::default() }));
            assert_eq!(allocate(&days, &d()), allocate(&days, &Allocation { session_minutes: Some(0), ..Default::default() }));
        }
    }

    #[test]
    fn shorter_answers_never_add_volume() {
        for n in 1..=7 {
            let days = base(n);
            let at = |m: Option<i32>| allocate(&days, &Allocation { volume_factor: 1.2, session_minutes: m, ..Default::default() })
                .iter().map(|d| d.iter().sum::<u32>()).collect::<Vec<_>>();
            let (none, hour, half) = (at(None), at(Some(60)), at(Some(30)));
            for i in 0..none.len() { assert!(hour[i] <= none[i] && half[i] <= hour[i], "{n}-day day {i}"); }
        }
    }

    #[test]
    fn the_main_lift_and_a_session_survive_even_a_very_short_answer() {
        for n in 1..=7 {
            let days = base(n);
            let sets = allocate(&days, &Allocation { session_minutes: Some(15), ..Default::default() });
            for (di, day) in days.iter().enumerate() {
                for (si, slot) in day.targets.iter().enumerate() {
                    if slot.scheme == RepScheme::Strength { assert!(sets[di][si] > 0, "{n}-day {}: heavy slot {si}", day.key); }
                }
                assert!(sets[di].iter().filter(|s| **s > 0).count() >= MIN_SLOTS_PER_SESSION.min(day.targets.len()));
            }
        }
    }

    // BodyPartsSplitTest (volume)
    #[test]
    fn a_light_muscle_runs_two_sets_a_week() {
        let parts = BodyParts { light: BTreeSet::from([Quads]), ..Default::default() };
        let days = for_days(4, &parts);
        let sets = allocate(&days, &Allocation { light: parts.light.clone(), ..Default::default() });
        assert_eq!(weekly(&days, &sets, Quads), LIGHT_SETS);
    }

    #[test]
    fn a_focus_gains_weekly_sets_and_the_rest_of_the_week_gives_some_back() {
        let parts = BodyParts { focus: BTreeSet::from([Back]), ..Default::default() };
        let normal_days = base(4);
        let normal = allocate(&normal_days, &d());
        let days = for_days(4, &parts);
        let sets = allocate(&days, &Allocation { focus: parts.focus.clone(), specialize: parts.focus.clone(), ..Default::default() });
        assert!(weekly(&days, &sets, Back) > weekly(&normal_days, &normal, Back));
        assert!(weekly(&days, &sets, Chest) < weekly(&normal_days, &normal, Chest));
        for (di, day) in days.iter().enumerate() {
            for (si, slot) in day.targets.iter().enumerate() {
                if slot.muscle == Chest && slot.scheme == RepScheme::Strength { assert_eq!(sets[di][si], 3); }
            }
        }
    }

    #[test]
    fn a_personal_cap_can_trim_below_the_floor() {
        // A measured cap of 0 empties the muscle; the population floor does not apply to it.
        let days = base(4);
        let sets = allocate(&days, &Allocation { personal_caps: BTreeMap::from([(Calves, 0)]), ..Default::default() });
        assert_eq!(weekly(&days, &sets, Calves), 0);
    }
}
