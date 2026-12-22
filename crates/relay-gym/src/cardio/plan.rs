//! The conditioning week (RS_SPEC 1.4 and 4): Kotlin `domain/schedule/WeekPlan` (where cardio goes
//! in the week around the lifting days), `domain/engine/ConditioningPlanner` (what each session
//! is, with its reason), `ConditioningProfile` (the zones) and `ConditioningLoad` (what cardio
//! cost, the load that feeds readiness through [`crate::week::readiness::cardio_load`]). Pure.

use crate::library::MuscleGroup;
use crate::progression::BlockPhase;
use crate::week::life::LifeState;
use crate::week::readiness::cardio_load;
use crate::week::{CardioSnap, DAY_MS};

const WEEK_MS: i64 = 7 * DAY_MS;

// ── Zones (Kotlin `ConditioningProfile`, `EffortZones`) ──────────────────────

/// Kotlin `ConditioningProfile`: max heart rate from an override or the age, and the resting rate.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Profile {
    pub max_hr_override: Option<i32>,
    pub age_years: Option<i32>,
    pub resting_hr: Option<i32>,
}

pub const Z1_TOP: f64 = 0.60;
pub const Z2_TOP: f64 = 0.70;
pub const Z3_TOP: f64 = 0.80;
pub const Z4_TOP: f64 = 0.90;
pub const SUSTAIN_SECONDS: i32 = 30;

/// Kotlin `tanaka`: 208 − 0.7 × age.
pub fn tanaka(age: i32) -> i32 { crate::week::round_half_up(208.0 - 0.7 * age as f64) as i32 }

impl Profile {
    pub fn max_hr(&self) -> Option<i32> { self.max_hr_override.or(self.age_years.map(tanaka)) }
    pub fn has_zones(&self) -> bool { self.max_hr().is_some() }

    fn reserve(&self) -> Option<(i32, i32)> {
        let max = self.max_hr()?;
        let rest = self.resting_hr.unwrap_or(0);
        let r = max - rest;
        (r > 0).then_some((rest, r))
    }

    /// Kotlin `zoneFor`.
    pub fn zone_for(&self, bpm: i32) -> Option<i32> {
        let (rest, reserve) = self.reserve()?;
        let f = (bpm - rest) as f64 / reserve as f64;
        Some(if f < Z1_TOP { 1 } else if f < Z2_TOP { 2 } else if f < Z3_TOP { 3 } else if f < Z4_TOP { 4 } else { 5 })
    }

    /// Kotlin `bandFor`: (low, high) bpm.
    pub fn band_for(&self, zone: i32) -> Option<(i32, i32)> {
        let (rest, reserve) = self.reserve()?;
        let bpm = |f: f64| crate::week::round_half_up(rest as f64 + reserve as f64 * f) as i32;
        match zone {
            1 => Some((bpm(0.0), bpm(Z1_TOP))),
            2 => Some((bpm(Z1_TOP), bpm(Z2_TOP))),
            3 => Some((bpm(Z2_TOP), bpm(Z3_TOP))),
            4 => Some((bpm(Z3_TOP), bpm(Z4_TOP))),
            5 => Some((bpm(Z4_TOP), self.max_hr()?)),
            _ => None,
        }
    }

    /// Kotlin `refinedWith`: only a peak held 30 seconds, and a plausible one, moves the max up.
    pub fn refined_with(self, peak: i32, held_seconds: i32) -> Profile {
        if held_seconds < SUSTAIN_SECONDS || !(25..=240).contains(&peak) { return self; }
        match self.max_hr() {
            None => Profile { max_hr_override: Some(peak), ..self },
            Some(m) if peak > m => Profile { max_hr_override: Some(peak), ..self },
            _ => self,
        }
    }
}

/// Kotlin `EffortZones.zoneForEffort`.
pub fn zone_for_effort(effort: Option<&str>) -> Option<i32> {
    match effort { Some("easy") => Some(2), Some("moderate") => Some(3), Some("hard") => Some(4), _ => None }
}

/// Kotlin `EffortZones.talkTestFor`.
pub fn talk_test_for(zone: i32) -> &'static str {
    match zone {
        1 => "You could hold a conversation without noticing you were exercising.",
        2 => "You can speak in full sentences, but you would rather not sing.",
        3 => "Sentences are getting short.",
        4 => "A few words at a time.",
        _ => "Talking is not happening.",
    }
}

// ── The load (Kotlin `ConditioningLoad`) ─────────────────────────────────────

/// Kotlin `ConditioningLoad.zoneOf`.
pub fn zone_of(c: &CardioSnap) -> i32 {
    c.hr_zone.as_deref().and_then(|z| z.parse::<i32>().ok()).filter(|z| (1..=5).contains(z)).or(zone_for_effort(c.effort.as_deref())).unwrap_or(2)
}

/// Kotlin `ConditioningLoad.weekly`: the last seven days' load.
pub fn weekly_load(entries: &[CardioSnap], now_ms: i64) -> f64 {
    entries.iter().filter(|e| e.date >= now_ms - WEEK_MS).map(cardio_load).fold(0.0, |a, b| a + b)
}

/// Kotlin `ConditioningLoad.rampRate`: this week's load over the average of the three before.
pub fn ramp_rate(entries: &[CardioSnap], now_ms: i64) -> Option<f64> {
    let this = weekly_load(entries, now_ms);
    let prior: Vec<f64> = (1..=3).map(|w| {
        let end = now_ms - w * WEEK_MS;
        entries.iter().filter(|e| e.date >= end - WEEK_MS && e.date < end).map(cardio_load).fold(0.0, |a, b| a + b)
    }).filter(|x| *x > 0.0).collect();
    if prior.is_empty() { return None; }
    let base = prior.iter().sum::<f64>() / prior.len() as f64;
    (base > 0.0).then(|| this / base)
}

/// Kotlin `ConditioningLoad.describeWeek`: the week's load in one line.
pub fn describe_week(entries: &[CardioSnap], now_ms: i64) -> String {
    let load = weekly_load(entries, now_ms);
    if load <= 0.0 { return "No conditioning logged this week.".into(); }
    let minutes: i32 = entries.iter().filter(|e| e.date >= now_ms - WEEK_MS && e.rest_reason.is_none()).map(|e| e.duration_min).sum();
    format!("{minutes} minutes this week, load {}.", crate::week::round_half_up(load))
}

// ── The prescriptions (Kotlin `ConditioningPlanner`) ─────────────────────────

pub const MAX_RAMP: f64 = 1.1;
/// WHO's 150 minutes a week, the goal unless the owner set one.
pub const HEALTH_FLOOR_MINUTES: i32 = 150;
const PLANNER_TYPICAL: i32 = 35;
const PLANNER_MIN: i32 = 15;
const PLANNER_MAX_SESSIONS: i32 = 4;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Structure { Steady, Intervals }

/// Kotlin `ConditioningPlanner.Prescription`.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Prescription {
    pub minutes: i32,
    pub zone: i32,
    pub zone_band: Option<(i32, i32)>,
    pub effort_word: String,
    pub structure: Structure,
    pub reason: String,
    pub serves: String,
    pub warm_up_minutes: i32,
    pub cool_down_minutes: i32,
    pub intervals: i32,
    pub lesson_id: Option<String>,
}

impl Prescription {
    pub fn total_minutes(&self) -> i32 { self.minutes + self.warm_up_minutes + self.cool_down_minutes }
    /// The effort code a session logged against it starts with.
    pub fn effort_code(&self) -> &str { &self.effort_word }
}

/// Kotlin `steady`: easy zone 2.
pub fn steady(p: &Profile, minutes: i32, phase: Option<BlockPhase>) -> Prescription {
    Prescription {
        minutes, zone: 2, zone_band: p.band_for(2), effort_word: "easy".into(), structure: Structure::Steady,
        reason: if phase == Some(BlockPhase::Deload) { "A deload week, so this stays genuinely easy." } else { "Easy aerobic work, placed so it costs your lifting nothing." }.into(),
        serves: "your aerobic base".into(), warm_up_minutes: 0, cool_down_minutes: 0, intervals: 0, lesson_id: Some("engine.what_zone2_is".into()),
    }
}

/// Kotlin `intervals`: eight one-minute efforts with a warm-up and a cool-down.
pub fn intervals(p: &Profile, weekday_mode: bool) -> Prescription {
    Prescription {
        minutes: 16, zone: 4, zone_band: p.band_for(4), effort_word: "hard".into(), structure: Structure::Intervals,
        reason: if weekday_mode { "Placed clear of your next lower-body day so it doesn't tax the same legs." } else { "Keep at least a day between this and your next heavy lower-body session." }.into(),
        serves: "work capacity".into(), warm_up_minutes: 8, cool_down_minutes: 5, intervals: 8, lesson_id: Some("engine.intervals".into()),
    }
}

/// Kotlin `finisher`: a short easy piece after lifting.
pub fn finisher(p: &Profile, minutes: i32) -> Prescription {
    Prescription {
        minutes, zone: 2, zone_band: p.band_for(2), effort_word: "easy".into(), structure: Structure::Steady,
        reason: "A short easy finisher: it adds to your week without costing the session you just did.".into(),
        serves: "your aerobic base".into(), warm_up_minutes: 0, cool_down_minutes: 0, intervals: 0, lesson_id: Some("engine.what_zone2_is".into()),
    }
}

/// Kotlin `weekTarget`: a deload week asks for half.
pub fn week_target(target: i32, phase: Option<BlockPhase>) -> i32 { if phase == Some(BlockPhase::Deload) { target / 2 } else { target } }

/// Kotlin `planWeek` (written and tested in Kotlin, called by nothing there: the week is
/// [`layout`]; kept for its tests and parity).
#[allow(clippy::too_many_arguments)]
pub fn plan_week(p: &Profile, weekly_target: i32, logged: &[CardioSnap], now_ms: i64, lifting_days_ahead: i32, weekday_mode: bool,
    phase: Option<BlockPhase>, life: &LifeState) -> Vec<Prescription> {
    if life.sick || life.layoff.as_ref().is_some_and(|l| l.away) { return Vec::new(); }
    let done: i32 = logged.iter().filter(|e| e.rest_reason.is_none()).map(|e| e.duration_min).sum();
    let target = week_target(weekly_target, phase);
    let remaining = (target - done).max(0);
    if remaining < PLANNER_MIN { return Vec::new(); }
    let ramp = ramp_rate(logged, now_ms);
    let capped = ramp.is_some_and(|r| r > MAX_RAMP);
    let sessions = (remaining / PLANNER_TYPICAL).clamp(1, PLANNER_MAX_SESSIONS);
    let per = (remaining / sessions).max(PLANNER_MIN);
    (1..=sessions).map(|i| {
        let interval = i == 1 && done >= HEALTH_FLOOR_MINUTES / 2 && phase != Some(BlockPhase::Deload) && !capped && lifting_days_ahead <= 3;
        if interval { intervals(p, weekday_mode) } else { steady(p, per, phase) }
    }).collect()
}

/// Kotlin `healthFloorMinutes`: logged minutes and step minutes are never both counted.
pub fn health_floor_minutes(logged: &[CardioSnap], ambient_step_minutes: i32, now_ms: i64) -> i32 {
    let m: i32 = logged.iter().filter(|e| e.rest_reason.is_none() && e.date >= now_ms - WEEK_MS).map(|e| e.duration_min).sum();
    m.max(ambient_step_minutes)
}

// ── The week laid out (Kotlin `WeekPlan`) ────────────────────────────────────

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DayKind { Lift, Cardio, Rest }

/// Kotlin `WeekPlan.Day`: weekday 0 is Monday.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PlanDay {
    pub weekday: usize,
    pub kind: DayKind,
    pub day_key: Option<String>,
    pub cardio_minutes: i32,
    pub hard: bool,
}

/// Kotlin `WeekPlan.Inputs`.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct PlanInputs {
    /// Seven day keys, Monday first; "" is no lifting.
    pub schedule: Vec<String>,
    pub valid_keys: Vec<String>,
    pub lower_body_keys: Vec<String>,
    pub target_minutes: i32,
    pub allow_hard: bool,
}

pub const TYPICAL_SESSION: i32 = 35;
pub const MIN_SESSION: i32 = 15;
pub const MAX_SESSION: i32 = 60;
pub const MAX_CARDIO_DAYS: i32 = 4;
pub const HARD_SESSION: i32 = 29;
pub const MIN_FINISHER: i32 = 10;
pub const MAX_FINISHER: i32 = 15;
const DAYS: usize = 7;

/// Kotlin `WeekPlan.layout`: lifting days stay, one free day stays off, cardio spread on the rest,
/// one hard session at most (never the day before legs), and a finisher for what does not fit.
pub fn layout(i: &PlanInputs) -> Vec<PlanDay> {
    let lift_key: Vec<Option<String>> = (0..DAYS).map(|d| i.schedule.get(d).filter(|k| i.valid_keys.contains(k)).cloned()).collect();
    let lift: Vec<usize> = (0..DAYS).filter(|d| lift_key[*d].is_some()).collect();
    let free: Vec<usize> = (0..DAYS).filter(|d| lift_key[*d].is_none()).collect();
    let lower: Vec<usize> = lift.iter().copied().filter(|d| lift_key[*d].as_ref().is_some_and(|k| i.lower_body_keys.contains(k))).collect();
    let target = i.target_minutes;
    let wanted = if target < MIN_SESSION { 0 } else { ((target + TYPICAL_SESSION - 1) / TYPICAL_SESSION).clamp(1, MAX_CARDIO_DAYS) };
    let count = (wanted as usize).min(free.len().saturating_sub(1));
    let cardio = spread(&free, count, &lower);
    let hard = if !i.allow_hard { None } else {
        cardio.iter().copied().filter(|d| !lower.contains(&((d + 1) % DAYS)))
            .min_by_key(|d| (usize::from(lower.contains(&((d + DAYS - 1) % DAYS))), *d))
    };
    let per = if wanted == 0 { 0 } else { (target / wanted).clamp(MIN_SESSION, MAX_SESSION) };
    let minutes: Vec<(usize, i32)> = cardio.iter().map(|d| (*d, if Some(*d) == hard { HARD_SESSION } else { per })).collect();
    let mut left = target - minutes.iter().map(|m| m.1).sum::<i32>();
    let mut finishers: Vec<(usize, i32)> = Vec::new();
    for d in lift.iter().copied().filter(|d| !lower.contains(d)) {
        if left < MIN_FINISHER { break; }
        let m = left.min(MAX_FINISHER);
        finishers.push((d, m));
        left -= m;
    }
    (0..DAYS).map(|d| {
        if let Some(k) = &lift_key[d] {
            PlanDay { weekday: d, kind: DayKind::Lift, day_key: Some(k.clone()), cardio_minutes: finishers.iter().find(|f| f.0 == d).map_or(0, |f| f.1), hard: false }
        } else if let Some(m) = minutes.iter().find(|m| m.0 == d) {
            PlanDay { weekday: d, kind: DayKind::Cardio, day_key: None, cardio_minutes: m.1, hard: Some(d) == hard }
        } else {
            PlanDay { weekday: d, kind: DayKind::Rest, day_key: None, cardio_minutes: 0, hard: false }
        }
    }).collect()
}

/// Kotlin `spread`: the most spread-apart choice; then a rest day right after legs; then the earliest.
fn spread(free: &[usize], count: usize, lower: &[usize]) -> Vec<usize> {
    if count == 0 || free.is_empty() { return Vec::new(); }
    let key = |c: &Vec<usize>| -> (usize, usize, i64) {
        (min_gap(c), free.iter().filter(|d| !c.contains(d) && lower.contains(&((**d + DAYS - 1) % DAYS))).count(), -(c.iter().sum::<usize>() as i64))
    };
    // Kotlin maxWithOrNull keeps the first of equals.
    let mut best: Option<(Vec<usize>, (usize, usize, i64))> = None;
    for c in combinations(free, count) {
        let k = key(&c);
        if best.as_ref().is_none_or(|b| k > b.1) { best = Some((c, k)); }
    }
    best.map(|b| b.0).unwrap_or_default()
}

fn min_gap(days: &[usize]) -> usize {
    if days.len() < 2 { return DAYS; }
    let mut s = days.to_vec();
    s.sort_unstable();
    (0..s.len()).map(|i| (s[(i + 1) % s.len()] + DAYS - s[i]) % DAYS).min().unwrap_or(DAYS)
}

fn combinations(items: &[usize], k: usize) -> Vec<Vec<usize>> {
    if k == 0 { return vec![Vec::new()]; }
    if items.len() < k { return Vec::new(); }
    let (head, rest) = (items[0], &items[1..]);
    let mut out: Vec<Vec<usize>> = combinations(rest, k - 1).into_iter().map(|mut c| { c.insert(0, head); c }).collect();
    out.extend(combinations(rest, k));
    out
}

/// Kotlin `WeekPlan.minutesToday`: today's cardio once the week so far is counted; a missed day
/// rolls into the days left, never past the target.
pub fn minutes_today(week: &[PlanDay], today: usize, target: i32, done: i32, done_today: bool) -> i32 {
    let Some(t) = week.get(today) else { return 0 };
    if done_today || t.cardio_minutes <= 0 { return 0; }
    let owed = target - done;
    match t.kind {
        DayKind::Lift => if owed >= MIN_FINISHER { t.cardio_minutes.min(owed) } else { 0 },
        DayKind::Cardio => {
            if owed < MIN_SESSION { return 0; }
            if t.hard { return HARD_SESSION; }
            let before: i32 = week.iter().filter(|d| d.weekday < today).map(|d| d.cardio_minutes).sum();
            let missed = (before - done).max(0);
            let left = (week.iter().filter(|d| d.weekday >= today && d.kind == DayKind::Cardio).count() as i32).max(1);
            (t.cardio_minutes + missed / left).min(owed).clamp(MIN_SESSION, MAX_SESSION)
        }
        DayKind::Rest => 0,
    }
}

/// Kotlin `WeekPlan.isLowerBody`: two or more movements whose prime mover is the quads, hamstrings
/// or glutes.
pub fn is_lower_body(muscles: &[MuscleGroup]) -> bool {
    muscles.iter().filter(|m| matches!(m, MuscleGroup::Quads | MuscleGroup::Hamstrings | MuscleGroup::Glutes)).count() >= 2
}
