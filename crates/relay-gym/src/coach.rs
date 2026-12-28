//! The coach on the owner's gear (Avex RS stage 3, RS_SPEC 1.2, 1.3 and 2). New: the Kotlin coach
//! moved a dumbbell by 2.5 lb and knew one "heaviest dumbbell" number; this layer puts
//! [`crate::progression`] (the Kotlin rules, ported) on the owner's [`Gear`], so no target, cue,
//! reset, deload or advice ever names a load the owner does not have.
//!
//! - **The stack and the dumbbells are both steps**: a plate (15 lb) or the next owned pair.
//!   Between two steps progress is reps in a range that widens (8–12, then 12–15, then 15–20);
//!   the move up happens when last time's sets, reps in hand counted, predict a usable set on the
//!   next load ([`GearThresholds::min_jump_reps`]), and lands on that count, under the range if it
//!   must, to be built back up a rep a workout. A plate is not taken on trust: Kotlin's PLATES
//!   rule added one at the top of the range whatever it weighed, which on a light lift is half
//!   again as much, and took it back at the first hard set.
//! - **A step too big to predict across** (10 lb to 20, two plates to three) is tried, not
//!   waited for: at 15 reps the first set goes to the next load and the rest stay; if it holds,
//!   the next workout gives it one more set, and so on until the lift has moved
//!   ([`GearThresholds::step_up_from_reps`]).
//! - **A hard day keeps the load**: one rep less. A step down is for a load that is too heavy
//!   ([`GearThresholds::too_heavy_reps`]), on the stack as on dumbbells.
//! - **A first time is a guess that says so** ([`starting_load`]): near what a beginner can
//!   use, not the lightest thing owned.
//! - **Easing is reps, not load** (a low-readiness day, an intensity pick of light, a deload week,
//!   the first week back after a break): the load stays and each set's target drops a rep or two,
//!   never under the range.
//! - **A stall at a fixed weight** climbs [`FixedRung`]s: widen the range, a harder variation from
//!   the pool, slower reps, then the gear advice.
//! - **Gear advice** ([`gear_advice`]) names the pair to buy, read from effort, not reps alone.
//!
//! Pure: no store, no clock.

use crate::e1rm::epley;
use crate::gear::{Gear, LOAD_EPS_LB};
use crate::library::{self, ExerciseUnit};
use crate::progression::{self as p, AdaptThresholds, BlockPhase, Bout, Confidence, IntensityIntent, ProgSet, ReadinessScale, RepRange};
use crate::units::trim_decimal;

/// Every number the gear rules use. Those RS_SPEC gives are marked; the rest were chosen here.
#[derive(Debug, Clone, PartialEq)]
pub struct GearThresholds {
    /// The bands a fixed-weight lift's range widens through (RS_SPEC 1.2: 8–12, 12–15, 15–20).
    pub bands: Vec<RepRange>,
    /// Reps predicted at the next load before a lift moves up to it. Chosen, 2026-12-04: 5 (RS_SPEC
    /// 1.2 said 8, the bottom of the first band, which a 15 lb plate or a 10 lb gap between pairs
    /// puts out of reach for months). Also the target of a step-up's first set.
    pub min_jump_reps: i32,
    /// Under this many reps on every set a load is too heavy and the lift steps down; from here
    /// to the range's bottom it is being built into. Chosen: 3.
    pub too_heavy_reps: i32,
    /// The top of a band at which a lift whose next load predicts too few reps tries it on the
    /// first set. Chosen: 15, the first widened band's top.
    pub step_up_from_reps: i32,
    /// Where a lift with no history starts, in pounds, for a compound lift and for an isolation
    /// one ([`starting_load`] takes the nearest owned load). Chosen: 3 plates and 2 on the stack,
    /// 20 lb and 10 lb in the hand.
    pub start_stack_lb: (f64, f64),
    pub start_dumbbell_lb: (f64, f64),
    /// A set's reps-it-could-have-done at which a lift is past its load (RS_SPEC 2: 20).
    pub outgrown_reps: i32,
    /// Workouts running the condition must hold (RS_SPEC 2: two).
    pub outgrown_workouts: usize,
    /// Reps predicted at a size to call it usable (RS_SPEC 2: 8).
    pub usable_reps: i32,
    /// Predicted reps at the next owned pair under which a lift is between sizes (RS_SPEC 2: 6).
    pub between_sizes_reps: i32,
    /// Lifts that must agree before the advice is made (RS_SPEC 2: 3).
    pub advice_min_lifts: usize,
    /// The pair sizes sold, lightest first. Chosen: every 5 lb from 5 to 100.
    pub sizes_lb: Vec<f64>,
    /// Reps taken off each set on an eased day: a small ease (a scale above
    /// [`Self::deep_ease_scale`]) one, a deep one two. Chosen (RS_SPEC 1.2 says "a rep or two").
    pub small_ease_reps: i32,
    pub deep_ease_reps: i32,
    /// A scale at or under this is a deep ease: the 0.9 layoff ramp, a light pick, a deload week.
    /// Chosen.
    pub deep_ease_scale: f64,
    /// The cue the slower-reps rung writes (RS_SPEC 1.3's example).
    pub tempo_cue: String,
    /// Weeks "Not now" keeps the gear advice quiet (RS_SPEC 2: eight).
    pub advice_quiet_weeks: i64,
}

impl Default for GearThresholds {
    fn default() -> Self {
        GearThresholds {
            bands: vec![RepRange { min: 8, max: 12 }, RepRange { min: 12, max: 15 }, RepRange { min: 15, max: 20 }],
            min_jump_reps: 5, too_heavy_reps: 3, step_up_from_reps: 15, start_stack_lb: (45.0, 30.0), start_dumbbell_lb: (20.0, 10.0),
            outgrown_reps: 20, outgrown_workouts: 2, usable_reps: 8, between_sizes_reps: 6,
            advice_min_lifts: 3, sizes_lb: (1..=20).map(|i| i as f64 * 5.0).collect(),
            small_ease_reps: 1, deep_ease_reps: 2, deep_ease_scale: 0.9, tempo_cue: "3 second lowering".into(),
            advice_quiet_weeks: 8,
        }
    }
}

/// What today asks of every lift: Kotlin's day scale inputs.
#[derive(Debug, Clone, Default)]
pub struct Day {
    pub intensity: IntensityIntent,
    pub readiness: Option<ReadinessScale>,
    pub phase: Option<BlockPhase>,
    /// The layoff or stale-lift ramp ([`p::life_scale`]); 0.0 reads as 1.0.
    pub life_scale: f64,
    pub life_note: Option<String>,
}

/// A load the owner has.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum TargetLoad {
    /// One dumbbell's pounds (an owned pair).
    Lb(f64),
    /// A whole plate count on the stack.
    Plates(u32),
    Bodyweight,
}

/// One planned set.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct SetPlan {
    pub load: Option<TargetLoad>,
    pub reps: Option<i32>,
}

/// A lift's plan for today.
#[derive(Debug, Clone, PartialEq)]
pub struct LiftPlan {
    pub sets: Vec<SetPlan>,
    /// The range today's reps are drawn from ("12-15"); `None` when the rep text is not a range.
    pub range: Option<RepRange>,
    /// Why, in the coach's words.
    pub reason: String,
    /// The card's accent cue: "try 20 lb", "try 11 reps"; `None` when today repeats last time.
    pub cue: Option<String>,
    /// The last set is taken as far as clean reps go: how the coach measures a lift without asking
    /// anything (Fitbod's max-effort sets do the same). Not on an eased day.
    pub all_out: bool,
}

/// One lift as the per-set rule reads it.
#[derive(Debug, Clone)]
pub struct LiftInput<'a> {
    pub unit: ExerciseUnit,
    /// The slot's rep text (`program_slot.reps`): the base range, or a band the ladder widened to.
    pub reps_text: &'a str,
    /// The last finished bout of the lift, if any.
    pub last: Option<&'a Bout>,
    pub sets: usize,
    /// A compound lift ([`library::MovementPattern::is_isolation`] says not): where a first time starts.
    pub compound: bool,
    /// Match `last`, neither up nor down, and say why: it is the bout before an off day
    /// ([`OFF_DAY`]) or before a lighter week ([`AFTER_DELOAD`]).
    pub repeat: Option<&'static str>,
}

/// The last set went well past the others (four reps or more): they were too easy.
pub fn too_easy(reps: &[i32]) -> bool {
    reps.split_last().is_some_and(|(last, others)| others.iter().min().is_some_and(|least| last - 3 > *least))
}

/// What each set at the top load stands for once the last was taken as far as it went. Well past
/// the others (four reps or more), it says they were too easy, and every set is read as three under
/// it, so the next target leaves about two in hand; otherwise it counts no more than the set before.
pub fn read_all_out(mut reps: Vec<i32>) -> Vec<i32> {
    let Some((&last, others)) = reps.split_last() else { return reps };
    if others.is_empty() { return reps; }
    if too_easy(&reps) { return vec![last - 3; reps.len()]; }
    let n = reps.len();
    reps[n - 1] = last.min(reps[n - 2]);
    reps
}

/// Why a lift is planned from the time before last.
pub const OFF_DAY: &str = "last time was an off day, so the same as the time before";
pub const AFTER_DELOAD: &str = "the lighter week is over, so back to where you were";

/// How far a lift's best estimated max may drop from one bout to the next before the last reads as
/// an off day. Chosen: 7%, about two reps on every set. A day like that is not planned from; a
/// second one in a row is (it is no drop from the first), as StrongLifts repeats a missed weight
/// before it takes any off.
pub const OFF_DAY_DROP: f64 = 0.07;
/// Bouts further apart than this are not compared: a break has its own easing.
pub const OFF_DAY_MAX_GAP_DAYS: i64 = 21;

/// Whether `last` was an off day against the bout `before` it: well under its strength, at a load
/// no heavier (a new, heavier load is its own reason for fewer reps).
pub fn off_day(before: &Bout, last: &Bout) -> bool {
    let top = |b: &Bout| b.sets.iter().filter(|s| s.is_working_strength_set()).filter_map(|s| s.weight_lb).fold(0.0, f64::max);
    let near = last.session_started_at - before.session_started_at <= OFF_DAY_MAX_GAP_DAYS * p::DAY_MS;
    let (Some(was), Some(is)) = (p::best_working_e1rm(&before.sets), p::best_working_e1rm(&last.sets)) else { return false };
    near && is < was * (1.0 - OFF_DAY_DROP) && top(last) <= top(before) + LOAD_EPS_LB
}

/// The bands a lift with base range `r0` climbs: `r0`, then every band that reaches past the one
/// before, starting where that one ends (6–10 climbs 10–12, 12–15, 15–20), so no rep count falls
/// between two bands.
pub fn band_seq(r0: RepRange, gt: &GearThresholds) -> Vec<RepRange> {
    let mut seq = vec![r0];
    for b in &gt.bands {
        let top = seq[seq.len() - 1].max;
        if b.max > top { seq.push(RepRange { min: top, max: b.max }); }
    }
    seq
}

/// The band last time's reps put a fixed-weight lift in: the highest whose bottom they passed (so
/// reps at the top of a band stay in it, and the widening is announced when they reach it).
pub fn current_band(seq: &[RepRange], min_top_reps: i32) -> RepRange {
    *seq.iter().rev().find(|b| min_top_reps > b.min).unwrap_or(&seq[0])
}

/// The reps one set could have done: reps plus reps left (10 minus its RPE, rounded down). A set
/// to failure, past failure, or with no RPE logged has none left (RS_SPEC 2).
pub fn capacity(s: &ProgSet) -> i32 {
    let past = s.to_failure || s.set_type.as_deref().is_some_and(|t| matches!(t, "drop" | "myo" | "rest_pause" | "negative"));
    let left = if past { 0 } else { s.rpe.map_or(0, |r| (10.0 - r).max(0.0).floor() as i32) };
    s.reps + left
}

/// The reps an estimated max predicts at `load`, by the inverse of Epley: `30 × (e1rm / load − 1)`,
/// rounded down (a hair forgiven, so 10.0 is not 9).
pub fn predicted_reps(e1rm: f64, load: f64) -> i32 {
    if load <= 0.0 { return 0; }
    (30.0 * (e1rm / load - 1.0) + 1e-9).floor() as i32
}

fn ease_of(scale: f64, gt: &GearThresholds) -> i32 {
    if scale >= 1.0 - p::SCALE_EPSILON { 0 } else if scale <= gt.deep_ease_scale + p::SCALE_EPSILON { gt.deep_ease_reps } else { gt.small_ease_reps }
}

fn load_of(unit: ExerciseUnit, lb: f64, gear: &Gear) -> TargetLoad {
    if unit == ExerciseUnit::Plates { TargetLoad::Plates((lb / gear.plate_lb).round() as u32) } else { TargetLoad::Lb(lb) }
}

fn say_load(unit: ExerciseUnit, lb: f64, gear: &Gear) -> String {
    if unit == ExerciseUnit::Plates {
        let n = (lb / gear.plate_lb).round() as u32;
        if n == 1 { "1 plate".into() } else { format!("{n} plates") }
    } else { format!("{} lb", trim_decimal(lb)) }
}

fn range_text(r: RepRange) -> String { if r.min == r.max { r.min.to_string() } else { format!("{}-{}", r.min, r.max) } }

/// The owned load to plan from when last time's weight is `lb`: itself if owned, else the
/// heaviest owned load under it, else the lightest owned.
pub fn owned_at_or_below(unit: ExerciseUnit, lb: f64, gear: &Gear) -> Option<f64> {
    if gear.is_available(unit, lb) { return Some(lb); }
    gear.next_down(unit, lb).or_else(|| gear.nearest(unit, lb))
}

/// The load a lift with no history starts on: an owned load near what a beginner can use, by
/// the kind of gear and of lift ([`GearThresholds::start_stack_lb`], [`GearThresholds::start_dumbbell_lb`]).
/// The lightest owned load is far under that (one plate on a bench press), and a target that light
/// teaches the owner to ignore targets.
pub fn starting_load(unit: ExerciseUnit, compound: bool, gear: &Gear, gt: &GearThresholds) -> Option<f64> {
    let (big, small) = if unit == ExerciseUnit::Plates { gt.start_stack_lb } else { gt.start_dumbbell_lb };
    gear.nearest(unit, if compound { big } else { small })
}

/// Today's plan for one lift: Kotlin's double progression, effort reading and day scale, on the
/// gear's steps (the module's rules above).
/// Dumbbell and stack lifts get an owned load on every set; bodyweight gets Kotlin's rep
/// progression; a free-load lift ([`ExerciseUnit::Weight`], none in the pool) gets Kotlin's chip as is.
pub fn plan_lift(lift: &LiftInput, day: &Day, gear: &Gear, t: &AdaptThresholds, gt: &GearThresholds) -> LiftPlan {
    let range = RepRange::parse(lift.reps_text);
    let life = if day.life_scale > 0.0 { day.life_scale } else { 1.0 };
    let (scale, note) = p::day_scale(day.intensity, day.readiness.as_ref(), day.phase, life, day.life_note.as_deref(), t);
    let ease = ease_of(scale, gt);
    let n = lift.sets.max(1);
    let last_sets: Vec<ProgSet> = lift.last.map(|b| b.sets.iter().filter(|s| s.set_type.as_deref() != Some(p::SET_TYPE_WARMUP)).cloned().collect()).unwrap_or_default();
    let effort = lift.last.map(|b| p::read_effort(&b.sets, b.effort, t));
    let low = range.map(|r| r.min);
    let all_out = ease == 0 && n >= 2 && range.is_some();
    let fresh = |load: Option<TargetLoad>, why: &str| LiftPlan {
        all_out,
        sets: vec![SetPlan { load, reps: low.map(|l| (l - ease).max(range.map_or(l, |r| r.min))) }; n], range, reason: why.into(), cue: None,
    };
    match lift.unit {
        ExerciseUnit::Bodyweight => {
            let reps = lift.last.filter(|_| lift.repeat.is_none()).and_then(|b| p::suggest_next_reps("", "", &b.sets, b.effort, lift.reps_text, t));
            // Under the top of the range a set gains a rep like any other lift's (new: Kotlin's
            // waited for every set to reach the top, and named no target that got it there).
            let grows = lift.repeat.is_none() && effort.as_ref().is_some_and(|e| e.room_to_progress);
            let did = read_all_out(last_sets.iter().map(|s| s.reps).collect());
            if last_sets.is_empty() { return fresh(Some(TargetLoad::Bodyweight), "first time: set your baseline"); }
            let sets = (0..n).map(|i| {
                let last = did.get(i).or(did.last()).map(|d| match range { Some(r) if grows && *d < r.max => d + 1, _ => *d });
                let r = reps.as_ref().map(|r| r.target_reps).or(last).map(|r| (r - ease).max(1));
                SetPlan { load: Some(TargetLoad::Bodyweight), reps: r }
            }).collect::<Vec<_>>();
            let up = sets[0].reps.filter(|r| did.first().is_some_and(|d| r > d));
            let reason = reps.as_ref().map(|r| r.reason.clone()).unwrap_or_else(|| match (lift.repeat, up, range) {
                (Some(why), ..) => why.into(),
                (_, Some(_), Some(r)) => format!("a rep more on every set, up to {}", r.max),
                _ => "match last time".into(),
            });
            return LiftPlan { cue: up.map(|r| format!("try {r} reps")), sets, range, reason, all_out };
        }
        ExerciseUnit::Weight => {
            let a = p::SuggestArgs { intensity: day.intensity, readiness: day.readiness.clone(), phase: day.phase, life_scale: life,
                life_note: day.life_note.clone(), ..p::SuggestArgs::new("", "", &last_sets, lift.last.and_then(|b| b.effort), lift.reps_text, lift.unit, gear.plate_lb) };
            let s = p::suggest_next_load(&a, t);
            let sets = (0..n).map(|i| SetPlan {
                load: s.as_ref().map(|w| TargetLoad::Lb(w.target_weight_lb)),
                reps: last_sets.get(i).or(last_sets.last()).map(|x| x.reps).or(low),
            }).collect();
            return LiftPlan { cue: s.as_ref().filter(|w| w.delta_lb != 0.0).map(|w| format!("try {} lb", w.input_text)),
                reason: s.map_or_else(String::new, |w| w.reason), sets, range, all_out: false };
        }
        _ => {}
    }
    let unit = lift.unit;
    let working: Vec<&ProgSet> = last_sets.iter().filter(|s| s.is_working_strength_set()).collect();
    let Some(prev_max) = working.iter().filter_map(|s| s.weight_lb).reduce(f64::max) else {
        // No history says what the owner can lift, so the load is a guess and says so.
        let why = match range {
            Some(r) => format!("first time: a starting guess. Go heavier or lighter until {} reps leave about two in hand", range_text(r)),
            None => "first time: a starting guess. Go heavier or lighter until it is hard but clean".into(),
        };
        return fresh(starting_load(unit, lift.compound, gear, gt).map(|lb| load_of(unit, lb, gear)), &why);
    };
    let Some(load0) = owned_at_or_below(unit, prev_max, gear) else {
        return fresh(None, "nothing in your gear fits this lift");
    };
    let with_note = |s: String| match (&note, ease) {
        (Some(n), 0) => format!("{s} · {n}"),
        (Some(n), e) => format!("{s} · {e} rep{} easier: {n}", if e == 1 { "" } else { "s" }),
        (None, _) => s,
    };
    let same = |a: f64, b: f64| (a - b).abs() < LOAD_EPS_LB;
    let at = |lb: f64| -> Vec<&ProgSet> { working.iter().copied().filter(|s| s.weight_lb.is_some_and(|w| same(w, lb))).collect() };
    let say = |lb: f64| say_load(unit, lb, gear);
    let top = at(prev_max);
    let did = read_all_out(top.iter().map(|s| s.reps).collect());
    let min_top = did.iter().copied().min().unwrap_or(0);
    let best = working.iter().map(|s| epley(s.weight_lb.unwrap_or_default(), s.reps)).fold(0.0, f64::max);
    // The next load is judged on what the sets had in them: a set at RPE 8 had two more reps.
    let best_cap = working.iter().map(|s| epley(s.weight_lb.unwrap_or_default(), capacity(s))).fold(0.0, f64::max);
    let last_reps = |i: usize| did.get(i).or(did.last()).copied().unwrap_or(min_top);
    let Some(r0) = range else {
        // AMRAP or a timed text: the load holds, the reps are last time's.
        let sets = (0..n).map(|i| SetPlan { load: Some(load_of(unit, load0, gear)), reps: Some(last_reps(i)) }).collect();
        return LiftPlan { sets, range, reason: "match last time".into(), cue: None, all_out };
    };
    let (up, down) = (gear.next_up(unit, load0), gear.next_down(unit, load0));
    let seq = band_seq(r0, gt);
    // One set's reps: inside the band, except that a load still being built into (a new plate, a
    // new pair) keeps its own count under the band's bottom, and that count is never eased.
    let fit = |want: i32, band: RepRange| -> i32 {
        let t = want.clamp(band.min.min(want.max(gt.too_heavy_reps)), band.max);
        (t - ease).max(band.min.min(t))
    };
    let set = |load: f64, reps: i32| SetPlan { load: Some(load_of(unit, load, gear)), reps: Some(reps) };
    let plan = |load: f64, band: RepRange, reps: &dyn Fn(usize) -> i32, reason: String| -> LiftPlan {
        let sets: Vec<SetPlan> = (0..n).map(|i| set(load, fit(reps(i), band))).collect();
        let cue = if !same(load, prev_max) { Some(format!("try {}", say(load))) }
            else { sets[0].reps.filter(|r| *r > last_reps(0)).map(|r| format!("try {r} reps")) };
        LiftPlan { sets, range: Some(band), reason: with_note(reason), cue, all_out }
    };
    if !same(load0, prev_max) {
        // Last time's weight is not one the owner has (old history, a pair since gone): plan from
        // the owned load under it at the reps its estimated max predicts there.
        let pred = predicted_reps(best, load0);
        return plan(load0, current_band(&seq, pred), &|_| pred, format!("{} is not in your gear, so {} at the reps it predicts", say(prev_max), say(load0)));
    }
    // Last time was split over two neighbouring loads: a first set tried on the next one (the
    // step-up below), or the owner's own pyramid. Held, the heavier load takes one more set; not
    // held, the lighter one takes them all back and builds more reps before the next try.
    if let Some(d) = down {
        let under = at(d);
        if let Some(light) = under.iter().map(|s| s.reps).min() {
            if min_top < gt.too_heavy_reps.min(r0.min) {
                return plan(d, current_band(&seq, light + 1), &|_| light + 1,
                    format!("{} × {min_top} is not there yet, so back to {} for more reps", say(load0), say(d)));
            }
            let heavy = (top.len() + 1).min(n);
            let band = current_band(&seq, if heavy == n { min_top } else { light });
            let sets = (0..n).map(|i| if i < heavy { set(load0, fit(min_top, band)) } else { set(d, fit(light, band)) }).collect();
            let (reason, cue) = if heavy == n {
                (format!("{} × {min_top} held, so every set is at {} today", say(load0), say(load0)), format!("try {} on every set", say(load0)))
            } else {
                (format!("{} × {min_top} held, so {heavy} sets at {} today and the rest at {}", say(load0), say(load0), say(d)), format!("try {} on {heavy} sets", say(load0)))
            };
            return LiftPlan { sets, range: Some(band), reason: with_note(reason), cue: Some(cue), all_out };
        }
        if min_top < gt.too_heavy_reps.min(r0.min) {
            let pred = predicted_reps(best, d);
            return plan(d, current_band(&seq, pred), &|_| pred, format!("{} × {min_top} is too heavy for now, so {} at the reps it predicts", say(load0), say(d)));
        }
    }
    let effort = effort.unwrap_or(p::EffortReading { back_off: false, back_off_reason: String::new(), room_to_progress: true, high_effort: false });
    let band = current_band(&seq, min_top);
    if let Some(why) = lift.repeat { return plan(load0, band, &last_reps, why.into()); }
    if effort.back_off {
        // The load stays (a step down is for a load that is too heavy, above). A set inside the
        // range gives a rep back; one at its bottom or still under it, where an all-out set is
        // what a new plate looks like, is matched.
        let keep = |i: usize| (last_reps(i) - 1).max(band.min.min(last_reps(i)));
        let why = if (0..n).any(|i| keep(i) < last_reps(i)) { format!("{}, so one rep less at the same weight", effort.back_off_reason) }
            else { format!("{}: match these reps until they come easier", effort.back_off_reason) };
        return plan(load0, band, &keep, why);
    }
    if ease == 0 && too_easy(&top.iter().map(|s| s.reps).collect::<Vec<_>>()) {
        // Too light, and the last set says by how much: straight to the heaviest load that leaves
        // the range's bottom, no waiting for the top of the range. How a starting guess is put right.
        let fits = |lb: f64| predicted_reps(best, lb) >= r0.min;
        let mut to = load0;
        while let Some(u) = gear.next_up(unit, to).filter(|u| fits(*u)) { to = u; }
        if !same(to, load0) {
            let pred = predicted_reps(best, to);
            return plan(to, r0, &|_| pred, format!("{} was too light: the last set says {pred} reps at {}", say(load0), say(to)));
        }
    }
    let hit_top = min_top >= band.max;
    if hit_top && effort.room_to_progress && ease > 0 {
        // An eased day (a deload week, low readiness, the first week back) is no day to step up.
        return plan(load0, band, &last_reps, "top of the range reached; the step up waits for a full day".into());
    }
    if hit_top && effort.room_to_progress {
        let pred = up.map(|u| predicted_reps(best_cap, u));
        let next = seq.iter().find(|b| b.min >= band.max && b.max > band.max).copied();
        if let (Some(u), Some(pred)) = (up, pred) {
            if pred >= gt.min_jump_reps {
                // The next load goes back to the first band, or the slot's own range if it is lower.
                let base = if gt.bands.get(1).is_some_and(|b| r0.min >= b.min) { gt.bands[0] } else { r0 };
                let in_hand = if best_cap > best + 1e-9 { " with reps in hand" } else { "" };
                return plan(u, base, &|_| pred, format!("hit top of range, and {} × {min_top}{in_hand} predicts {pred} reps at {}", say(load0), say(u)));
            }
            if band.max >= gt.step_up_from_reps {
                // A step too big to predict across (10 lb to 20, two plates to three): the first
                // set tries it, and the rest go on as they would have (a rep more, in the next
                // band), so a try that is not logged costs nothing. What it holds decides next
                // time (above).
                let rest = next.unwrap_or(band);
                let sets = (0..n).map(|i| if i == 0 { set(u, gt.min_jump_reps) } else { set(load0, fit(last_reps(i) + 1, rest)) }).collect();
                let reason = format!("{} × {min_top}, and {} is a big step: try it on set 1 for as many clean reps as you can, then {}", say(load0), say(u), say(load0));
                return LiftPlan { sets, range: Some(rest), reason: with_note(reason), cue: Some(format!("try {} on set 1", say(u))), all_out };
            }
        }
        let why = match (up, pred) {
            (Some(u), Some(r)) if r < 1 => format!("{} × {min_top} predicts not one rep at {}", say(load0), say(u)),
            (Some(u), Some(r)) => format!("{} × {min_top} predicts {r} at {}", say(load0), say(u)),
            _ if unit == ExerciseUnit::Plates => "at the last plate".into(),
            _ => "at your heaviest dumbbell".into(),
        };
        return match next {
            Some(b) => plan(load0, b, &|i| last_reps(i) + 1, format!("hit top of range; {why}, so the range moves up to {}", range_text(b))),
            None => plan(load0, band, &|_| band.max, format!("top of {} reached; {why}: see the gear advice", range_text(band))),
        };
    }
    if effort.room_to_progress {
        plan(load0, band, &|i| last_reps(i) + 1, format!("keep this weight, and reach {} reps on every set", band.max))
    } else {
        plan(load0, band, &last_reps, "last time was hard, so match it before adding reps".into())
    }
}

// ── The stall ladder at a fixed weight (RS_SPEC 1.3) ──────────────────────────

/// A rung of the fixed-weight ladder. Each says what the weekly pass writes, and where.
#[derive(Debug, Clone, PartialEq)]
pub enum FixedRung {
    /// `program_slot.reps` becomes `to`.
    Widen { from: String, to: String },
    /// `program_slot.exercise_id` becomes `to_id`, `original_exercise_id` keeps the lift it was.
    Harder { to_id: String, to_name: String },
    /// `program_slot.cue` becomes the cue.
    Tempo { cue: String },
    /// Nothing left at this weight: the lift counts toward [`gear_advice`].
    Gear,
}

/// What the ladder says for one stalled lift.
#[derive(Debug, Clone, PartialEq)]
pub enum LadderCall {
    /// A stack lift with a plate left: Kotlin's ladder (one plate up or down, a rep-range shift, a swap).
    Kotlin(p::Recommendation),
    Fixed { rung: FixedRung, stall: usize, reason: String, confidence: Confidence },
}

/// A slot as the ladder reads it.
#[derive(Debug, Clone)]
pub struct LadderSlot<'a> {
    pub day_key: &'a str,
    pub exercise_id: &'a str,
    pub name: &'a str,
    pub unit: ExerciseUnit,
    pub reps_text: &'a str,
    pub cue: &'a str,
    /// `program_slot.original_exercise_id`: set when the slot already holds a swap.
    pub original_exercise_id: Option<&'a str>,
    pub swap_candidate_ids: &'a [String],
}

fn unilateral(d: &library::ExerciseDef) -> bool {
    d.default_reps.contains('/') || d.name.contains("Single") || d.name.contains("1-arm") || d.id.contains("single-leg")
}

/// The harder variation of a dumbbell lift in the pool: one arm or one leg at a time, the same
/// muscle, the same movement pattern first. `None` when the lift is already one-sided or the pool
/// has none (bench press, lateral raise).
pub fn harder_variation(exercise_id: &str) -> Option<&'static library::ExerciseDef> {
    let d = library::by_id(exercise_id)?;
    if unilateral(d) { return None; }
    let mut c: Vec<&library::ExerciseDef> = library::POOL.iter()
        .filter(|c| c.id != d.id && c.muscle == d.muscle && c.unit == ExerciseUnit::Dumbbell && unilateral(c) && !c.timed).collect();
    c.sort_by_key(|c| c.pattern() != d.pattern());
    c.first().copied()
}

/// The fixed-weight ladder (RS_SPEC 1.3), on Kotlin's stall count and gates: at 4 workouts without
/// a gain the first rung still open, at 6 the second, at 8 the third; a rung already taken
/// (the range at its last band, the slot on its harder variation or holding a cue) is skipped,
/// and with none open the lift waits on the gear advice. A stack lift with a plate left keeps
/// Kotlin's ladder. `None` when there is no stall (Kotlin's gates).
pub fn ladder(slot: &LadderSlot, history: &[Bout], restart_ms: Option<i64>, cutting: bool, gear: &Gear,
              t: &AdaptThresholds, gt: &GearThresholds) -> Option<LadderCall> {
    let read = p::stall_read(slot.unit, Some(history), restart_ms, t)?;
    if cutting && read.is_hold(t) { return None; }
    let confidence = if read.stall >= t.high_confidence_stall { Confidence::High } else { Confidence::Medium };
    let prev_max = read.bouts.last()?.sets.iter().filter(|s| s.is_working_strength_set()).filter_map(|s| s.weight_lb).reduce(f64::max)?;
    let load = owned_at_or_below(slot.unit, prev_max, gear).unwrap_or(prev_max);
    if slot.unit == ExerciseUnit::Weight || (slot.unit == ExerciseUnit::Plates && gear.next_up(slot.unit, load).is_some()) {
        let s = p::SlotSnap { exercise_id: slot.exercise_id.into(), name: slot.name.into(), unit: slot.unit, reps_text: slot.reps_text.into(), swap_candidate_ids: slot.swap_candidate_ids.to_vec() };
        let mut r = p::plateau_suggestion(slot.day_key, &s, &read.bouts, read.stall, confidence, gear.plate_lb, None, t.load_step_lb(p::WeightUnit::Lb), t);
        if let p::Recommendation::WeightChange(w) = &mut r {
            if slot.unit == ExerciseUnit::Plates {
                // Kotlin's plate rule on an owned load: whole plates, inside the stack.
                let to = gear.nearest(ExerciseUnit::Plates, w.target_weight_lb).unwrap_or(load);
                w.target_weight_lb = to;
                w.delta_lb = to - w.previous_max_lb;
                w.input_text = p::input_text_for(to, ExerciseUnit::Plates, gear.plate_lb);
            }
        }
        return Some(LadderCall::Kotlin(r));
    }
    let r0 = RepRange::parse(slot.reps_text);
    let suffix = p::per_side_suffix(slot.reps_text);
    let mut open = Vec::new();
    if let Some(r0) = r0 {
        if let Some(next) = band_seq(r0, gt).get(1) {
            open.push(FixedRung::Widen { from: slot.reps_text.into(), to: format!("{}{suffix}", range_text(*next)) });
        }
    }
    if slot.unit == ExerciseUnit::Dumbbell && slot.original_exercise_id.is_none() {
        if let Some(h) = harder_variation(slot.exercise_id) { open.push(FixedRung::Harder { to_id: h.id.into(), to_name: h.name.into() }); }
    }
    if slot.cue.trim().is_empty() { open.push(FixedRung::Tempo { cue: gt.tempo_cue.clone() }); }
    let level = if read.stall >= t.swap_after_stalled_bouts { 2 } else if read.stall >= t.rep_shift_after_stalled_bouts { 1 } else { 0 };
    let rung = if open.is_empty() { FixedRung::Gear } else { open[level.min(open.len() - 1)].clone() };
    let at = say_load(slot.unit, load, gear);
    let stall = read.stall;
    let reason = match &rung {
        FixedRung::Widen { to, .. } => format!("{} hasn't gained in {stall} sessions at {at}, the most it can use, so the range moves up to {to}", slot.name),
        FixedRung::Harder { to_name, .. } => format!("{} hasn't gained in {stall} sessions at {at}: {to_name}, one side at a time, is harder at the same weight", slot.name),
        FixedRung::Tempo { cue } => format!("{} hasn't gained in {stall} sessions at {at}: slower reps ({cue}) make the same weight harder", slot.name),
        FixedRung::Gear => format!("{} hasn't gained in {stall} sessions at {at}, and every way to make it harder is used", slot.name),
    };
    Some(LadderCall::Fixed { rung, stall, reason, confidence })
}

// ── Gear advice (RS_SPEC 2) ──────────────────────────────────────────────────

/// One lift as the advice reads it.
#[derive(Debug, Clone)]
pub struct AdviceLift<'a> {
    pub exercise_id: &'a str,
    pub name: &'a str,
    pub unit: ExerciseUnit,
    /// The lift's bouts, oldest first.
    pub bouts: &'a [Bout],
}

/// Where a lift stands against the gear.
#[derive(Debug, Clone, PartialEq)]
pub enum Standing {
    /// At the heaviest pair (or the last plate), every working set past [`GearThresholds::outgrown_reps`]
    /// reps-it-could-have-done, on the last two workouts. `reps` is the lowest such count.
    Outgrown { at_lb: f64, reps: i32, e1rm: f64 },
    /// Past it at a lighter pair, yet the next owned pair predicts too few reps.
    BetweenSizes { at_lb: f64, next_lb: f64, reps: i32, e1rm: f64 },
    Fits,
}

/// Where a lift stands (RS_SPEC 2). A dumbbell lift with a harder variation still open is not
/// outgrown: the ladder has that rung first.
pub fn standing(lift: &AdviceLift, gear: &Gear, gt: &GearThresholds) -> Standing {
    let recent: Vec<&Bout> = lift.bouts.iter().filter(|b| !b.skipped && b.counts_for_progression() && b.sets.iter().any(ProgSet::is_working_strength_set)).collect();
    if recent.len() < gt.outgrown_workouts || !matches!(lift.unit, ExerciseUnit::Dumbbell | ExerciseUnit::Plates) { return Standing::Fits; }
    let last = &recent[recent.len() - gt.outgrown_workouts..];
    let top = |b: &Bout| b.sets.iter().filter(|s| s.is_working_strength_set()).filter_map(|s| s.weight_lb).reduce(f64::max);
    let Some(at) = top(last[0]) else { return Standing::Fits };
    if !last.iter().all(|b| top(b).is_some_and(|w| (w - at).abs() < LOAD_EPS_LB)) || !gear.is_available(lift.unit, at) { return Standing::Fits; }
    let caps: Vec<i32> = last.iter().flat_map(|b| b.sets.iter().filter(|s| s.is_working_strength_set() && s.set_type.as_deref() != Some(p::SET_TYPE_WARMUP)).map(capacity)).collect();
    let reps = caps.iter().copied().min().unwrap_or(0);
    if reps < gt.outgrown_reps { return Standing::Fits; }
    let e1rm = epley(at, reps);
    match gear.next_up(lift.unit, at) {
        None => {
            if lift.unit == ExerciseUnit::Dumbbell && harder_variation(lift.exercise_id).is_some() { Standing::Fits }
            else { Standing::Outgrown { at_lb: at, reps, e1rm } }
        }
        Some(next) if lift.unit == ExerciseUnit::Dumbbell && predicted_reps(e1rm, next) < gt.between_sizes_reps =>
            Standing::BetweenSizes { at_lb: at, next_lb: next, reps, e1rm },
        Some(_) => Standing::Fits,
    }
}

/// The heaviest size sold above `above` (and under `below`) at which `e1rm` predicts a usable set.
pub fn heaviest_usable(e1rm: f64, above: f64, below: Option<f64>, gt: &GearThresholds) -> Option<f64> {
    gt.sizes_lb.iter().copied().filter(|s| *s > above + LOAD_EPS_LB && below.is_none_or(|b| *s < b - LOAD_EPS_LB))
        .filter(|s| predicted_reps(e1rm, *s) >= gt.usable_reps).reduce(f64::max)
}

/// The advice to buy more.
#[derive(Debug, Clone, PartialEq)]
pub struct GearAdvice {
    /// The pair to buy; `None` for the stack (it is a plate count, not a size to buy).
    pub size_lb: Option<f64>,
    /// Each lift behind it: name, the load it is at, its reps-it-could-have-done, and the reps
    /// predicted at the size.
    pub lifts: Vec<(String, f64, i32, Option<i32>)>,
    /// Dumbbell lifts that would not change.
    pub unchanged: Vec<String>,
    pub text: String,
}

/// RS_SPEC 2's advice: 3 or more lifts outgrown at the heaviest pair, else 3 or more between
/// sizes, else 3 or more stack lifts past 20 at the last plate. The size named is the heaviest sold
/// that every one of those lifts predicts 8 reps at.
pub fn gear_advice(lifts: &[AdviceLift], gear: &Gear, gt: &GearThresholds) -> Option<GearAdvice> {
    let st: Vec<(&AdviceLift, Standing)> = lifts.iter().map(|l| (l, standing(l, gear, gt))).collect();
    let pick = |f: &dyn Fn(&AdviceLift, &Standing) -> bool| -> Vec<(&AdviceLift, f64, i32, f64, Option<f64>)> {
        st.iter().filter(|(l, s)| f(l, s)).filter_map(|(l, s)| match s {
            Standing::Outgrown { at_lb, reps, e1rm } => Some((*l, *at_lb, *reps, *e1rm, None)),
            Standing::BetweenSizes { at_lb, next_lb, reps, e1rm } => Some((*l, *at_lb, *reps, *e1rm, Some(*next_lb))),
            Standing::Fits => None,
        }).collect()
    };
    let unchanged = |behind: &[(&AdviceLift, f64, i32, f64, Option<f64>)]| -> Vec<String> {
        lifts.iter().filter(|l| l.unit == ExerciseUnit::Dumbbell && !behind.iter().any(|b| b.0.exercise_id == l.exercise_id)).map(|l| l.name.to_string()).collect()
    };
    let n_words = |n: usize| match n { 3 => "Three".to_string(), 4 => "Four".into(), 5 => "Five".into(), n => n.to_string() };
    let list = |behind: &[(&AdviceLift, f64, i32, f64, Option<f64>)], plates: bool| behind.iter()
        .map(|(l, at, r, _, _)| format!("{} ({}, {r} reps)", l.name, if plates { say_load(ExerciseUnit::Plates, *at, gear) } else { format!("{} lb", trim_decimal(*at)) }))
        .collect::<Vec<_>>().join(", ");
    for between in [false, true] {
        let behind = pick(&|l, s| l.unit == ExerciseUnit::Dumbbell && matches!(s, Standing::BetweenSizes { .. }) == between);
        if behind.len() < gt.advice_min_lifts { continue; }
        let at = behind.iter().map(|b| b.1).fold(f64::INFINITY, f64::min);
        let size = behind.iter().map(|b| heaviest_usable(b.3, at, b.4, gt)).collect::<Option<Vec<f64>>>()
            .and_then(|v| v.into_iter().reduce(f64::min));
        let Some(size) = size else { continue };
        let out: Vec<(String, f64, i32, Option<i32>)> = behind.iter().map(|b| (b.0.name.to_string(), b.1, b.2, Some(predicted_reps(b.3, size)))).collect();
        let still = unchanged(&behind);
        let sz = trim_decimal(size);
        let mut text = format!("Buy {sz} lb dumbbells. {} lifts are past {} reps {}: {}. With {sz}s: {}.",
            n_words(behind.len()), gt.outgrown_reps,
            if between { "at a pair your next one is too heavy for".to_string() } else { format!("at {} lb", trim_decimal(at)) },
            list(&behind, false),
            out.iter().map(|(n, _, _, r)| format!("{n} about {} reps", r.unwrap_or(0))).collect::<Vec<_>>().join(", "));
        if !still.is_empty() { text.push_str(&format!(" {} would not change.", still.join(", "))); }
        return Some(GearAdvice { size_lb: Some(size), lifts: out, unchanged: still, text });
    }
    let stack = pick(&|l, s| l.unit == ExerciseUnit::Plates && matches!(s, Standing::Outgrown { .. }));
    if stack.len() >= gt.advice_min_lifts {
        let out = stack.iter().map(|b| (b.0.name.to_string(), b.1, b.2, None)).collect();
        let text = format!("The stack is outgrown. {} lifts are past {} reps at the last plate: {}.", n_words(stack.len()), gt.outgrown_reps, list(&stack, true));
        return Some(GearAdvice { size_lb: None, lifts: out, unchanged: Vec::new(), text });
    }
    None
}

#[cfg(test)]
mod tests;
