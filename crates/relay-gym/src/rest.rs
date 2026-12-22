//! The rest between sets: how long, why, and the timer's arithmetic.
//!
//! The length and its reason line are `domain/adapt/RestAdvisor.kt` (with the rest fields of
//! `AdaptThresholds.kt`), on the bases and heavy bonus already in [`crate::session`]. The timer is
//! `shared/.../domain/timer/RestTimerController.kt`, the watch's `wear/.../ui/RestCountdown.kt`
//! and the screen's `RestTimerHapticCues.kt` and `RestTimerBubble.kt` presets, as plain values and
//! functions of an instant the caller passes, so the phone's service, the watch and the screen read
//! one implementation. No clock, thread or tick lives here.

use crate::program::ExercisePlan;
use crate::session::{is_compound, rest_seconds as base_rest_seconds, COMPOUND_REST, ISOLATION_REST};
use serde::{Deserialize, Serialize};

/// Kotlin `EffortRating`, stored as its constant name.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum Effort { Easy, JustRight, Hard, Brutal }

impl Effort {
    pub fn code(self) -> &'static str {
        match self { Self::Easy => "easy", Self::JustRight => "just-right", Self::Hard => "hard", Self::Brutal => "brutal" }
    }
}

/// Kotlin `RestAdvisor.effortForSet`: the set's RPE (6 to 10), else its easy/hard tag, else the
/// exercise's rating.
pub fn effort_for_set(rpe: Option<f64>, tag: Option<&str>, exercise: Option<Effort>) -> Option<Effort> {
    match rpe {
        Some(r) if r.is_finite() && (6.0..=10.0).contains(&r) => Some(if r >= 10.0 { Effort::Brutal }
            else if r >= 9.0 { Effort::Hard } else if r <= 7.0 { Effort::Easy } else { Effort::JustRight }),
        _ => match tag { Some("hard") => Some(Effort::Hard), Some("easy") => Some(Effort::Easy), _ => exercise },
    }
}

/// The rest rules' numbers: the owner's Session-settings bases and `AdaptThresholds`' rest fields.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct RestSettings {
    pub compound_base: u32,
    pub isolation_base: u32,
    /// Rests a role needs before the learned pace applies.
    pub min_rest_samples: u32,
    /// The furthest the pace may bend the base (±).
    pub max_rest_adjust: f64,
    pub rest_round_seconds: u32,
    /// Realized rests outside these are mistaps or a walk away.
    pub min_sane_rest_seconds: u32,
    pub max_sane_rest_seconds: u32,
    pub brutal_rest_bonus_seconds: u32,
    /// A set at or under this share of the working weight is a feeler set.
    pub light_set_fraction: f64,
    pub light_set_rest_seconds: u32,
}

impl Default for RestSettings {
    fn default() -> Self {
        RestSettings {
            compound_base: COMPOUND_REST, isolation_base: ISOLATION_REST, min_rest_samples: 8, max_rest_adjust: 0.40,
            rest_round_seconds: 15, min_sane_rest_seconds: 15, max_sane_rest_seconds: 600, brutal_rest_bonus_seconds: 30,
            light_set_fraction: 0.6, light_set_rest_seconds: 60,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum MovementRole { Compound, Isolation }

pub fn movement_role(plan: &ExercisePlan) -> MovementRole {
    if is_compound(plan) { MovementRole::Compound } else { MovementRole::Isolation }
}

/// A learned role: median(realized ÷ base), clamped, and the rests it came from.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct RoleTuning { pub factor: f64, pub samples: u32 }

/// Kotlin `RestTuning`; `default()` is `NEUTRAL`.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct RestTuning { pub compound: Option<RoleTuning>, pub isolation: Option<RoleTuning> }

impl RestTuning {
    pub fn role(&self, role: MovementRole) -> Option<RoleTuning> {
        match role { MovementRole::Compound => self.compound, MovementRole::Isolation => self.isolation }
    }
}

/// The part of a stored rest event the tuning reads.
#[derive(Debug, Clone, PartialEq)]
pub struct RestEvent { pub exercise_id: String, pub realized_seconds: i32 }

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct RestSample { pub role: MovementRole, pub base_seconds: u32, pub realized_seconds: i32 }

/// Kotlin `RestAdvisor.samples`: drops insane intervals and lifts `plan_for` no longer knows.
pub fn samples(events: &[RestEvent], s: &RestSettings, plan_for: impl Fn(&str) -> Option<ExercisePlan>) -> Vec<RestSample> {
    events.iter().filter_map(|e| {
        if e.realized_seconds < s.min_sane_rest_seconds as i32 || e.realized_seconds > s.max_sane_rest_seconds as i32 { return None; }
        let plan = plan_for(&e.exercise_id)?;
        Some(RestSample { role: movement_role(&plan), base_seconds: base_rest_seconds(&plan, s.compound_base, s.isolation_base, None), realized_seconds: e.realized_seconds })
    }).collect()
}

/// Kotlin `RestAdvisor.tuning`.
pub fn tuning(samples: &[RestSample], s: &RestSettings) -> RestTuning {
    let role = |r: MovementRole| {
        let mut ratios: Vec<f64> = samples.iter().filter(|x| x.role == r && x.base_seconds > 0)
            .map(|x| x.realized_seconds as f64 / x.base_seconds as f64).collect();
        if ratios.is_empty() { return None; }
        ratios.sort_by(f64::total_cmp);
        let mid = ratios.len() / 2;
        let median = if ratios.len() % 2 == 1 { ratios[mid] } else { (ratios[mid - 1] + ratios[mid]) / 2.0 };
        Some(RoleTuning { factor: median.clamp(1.0 - s.max_rest_adjust, 1.0 + s.max_rest_adjust), samples: ratios.len() as u32 })
    };
    RestTuning { compound: role(MovementRole::Compound), isolation: role(MovementRole::Isolation) }
}

/// Kotlin `PerformedSet`: the set that just ended.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct PerformedSet {
    pub reps: Option<u32>,
    pub weight_lb: Option<f64>,
    /// The heaviest known working weight: last time's frontier or today's heaviest so far.
    pub reference_weight_lb: Option<f64>,
}

/// Kotlin `RestPrescription`. `light` rests are not evidence of the owner's pace.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct RestPrescription { pub seconds: u32, pub reason: String, pub light: bool }

/// Kotlin `RestAdvisor.isLight`.
pub fn is_light(performed: Option<&PerformedSet>, s: &RestSettings) -> bool {
    let Some(p) = performed else { return false };
    match (p.weight_lb, p.reference_weight_lb) { (Some(w), Some(r)) => r > 0.0 && w <= r * s.light_set_fraction, _ => false }
}

/// Kotlin `Double.roundToInt` (half up).
fn round_half_up(x: f64) -> i64 { (x + 0.5).floor() as i64 }

fn round_to(value: f64, step: u32) -> u32 { (round_half_up(value / step as f64) * step as i64).max(step as i64) as u32 }

/// Kotlin `RestAdvisor.restSeconds`: the rest after a set of `plan` and its reason line. The
/// exercise's saved rest wins outright; then the base (compound or isolation, plus the heavy bonus
/// when the set was heavy), bent shorter by the learned pace, capped for a feeler set, then
/// −30 s after an easy set (never under a minute, never longer), +15 s after a hard one, +30 s after
/// a brutal one.
pub fn rest_for(
    plan: &ExercisePlan, last_effort: Option<Effort>, saved_seconds: Option<u32>, tuning: &RestTuning,
    s: &RestSettings, performed: Option<&PerformedSet>,
) -> RestPrescription {
    if let Some(saved) = saved_seconds {
        return RestPrescription { seconds: saved, reason: "your custom rest for this exercise".into(), light: false };
    }
    let role = movement_role(plan);
    let light = is_light(performed, s);
    let performed_reps = if light { Some(u32::MAX) } else { performed.and_then(|p| p.reps).filter(|r| *r > 0) };
    let base = base_rest_seconds(plan, s.compound_base, s.isolation_base, performed_reps);
    let label = if role == MovementRole::Compound { "compound" } else { "isolation" };
    let mut parts = vec![format!("{label} base {}", mm_ss(base as i64))];
    let mut seconds = base;
    // Only shortening: completion-to-completion intervals cannot prove a need for more.
    if let Some(t) = tuning.role(role).filter(|t| t.samples >= s.min_rest_samples) {
        let factor = t.factor.min(1.0);
        seconds = round_to(base as f64 * factor, s.rest_round_seconds);
        let pct = round_half_up((factor - 1.0) * 100.0);
        if pct.abs() >= 1 && seconds != base {
            let pct_part = if pct < 0 { format!("−{}% to match your usual rest", -pct) } else { format!("+{pct}% to match your usual rest") };
            parts.push(format!("{pct_part} (from {} rest{} logged)", t.samples, if t.samples == 1 { "" } else { "s" }));
        }
    }
    if light {
        seconds = seconds.min(s.light_set_rest_seconds);
        parts.push(format!("light set (≤{}% of your working weight) · capped at {}",
            round_half_up(s.light_set_fraction * 100.0), mm_ss(s.light_set_rest_seconds as i64)));
    }
    match last_effort {
        Some(Effort::Easy) => {
            let eased = seconds.saturating_sub(30).max(seconds.min(60));
            if eased < seconds {
                parts.push(format!("−{}s after an easy set", seconds - eased));
                seconds = eased;
            }
        }
        Some(Effort::Hard) => { seconds += 15; parts.push("+15s after a hard set".into()); }
        Some(Effort::Brutal) => {
            seconds += s.brutal_rest_bonus_seconds;
            parts.push(format!("+{}s after a brutal set", s.brutal_rest_bonus_seconds));
        }
        _ => {}
    }
    RestPrescription { seconds, reason: parts.join(" · "), light }
}

/// Kotlin `RestAdvisor.paceReading`: what the timer has learned, for Session settings.
pub fn pace_reading(tuning: &RestTuning, s: &RestSettings) -> Option<String> {
    let role = |r, base: u32, name: &str| {
        let t = tuning.role(r).filter(|t| t.samples >= s.min_rest_samples)?;
        let seconds = round_to(base as f64 * t.factor.min(1.0), s.rest_round_seconds);
        let phrase = if seconds < base { format!("{name} about {}", mm_ss(seconds as i64)) } else { format!("{name} the full {}", mm_ss(base as i64)) };
        Some((phrase, t.samples))
    };
    let parts: Vec<(String, u32)> = [
        role(MovementRole::Compound, s.compound_base, "compounds"),
        role(MovementRole::Isolation, s.isolation_base, "isolations"),
    ].into_iter().flatten().collect();
    if parts.is_empty() { return None; }
    let names: Vec<&str> = parts.iter().map(|p| p.0.as_str()).collect();
    Some(format!("Your pace so far: {}, from {} rests.", names.join(", "), parts.iter().map(|p| p.1).sum::<u32>()))
}

/// "2:30", "0:07": minutes bare, seconds padded, a negative as "0:00" (`RestCountdown.formatMmSs`;
/// `RestAdvisor.mmss` is the same on the values it gets).
pub fn mm_ss(seconds: i64) -> String {
    let s = seconds.max(0);
    format!("{}:{:02}", s / 60, s % 60)
}

// ── The timer ────────────────────────────────────────────────────────────────

/// The controls' "rest for" lengths (`RestTimerBubble.REST_PRESETS`). A preset restarts the rest
/// at that length from now ([`RestTimer::start`]); it does not add.
pub const PRESETS: [u32; 5] = [60, 90, 120, 180, 300];
/// The controls' nudge, either way.
pub const NUDGE_SECONDS: i32 = 30;
/// `RestTimerController.DEFAULT_REST_SECONDS`, for a start with no length.
pub const DEFAULT_REST_SECONDS: u32 = 150;
/// The most a running timer reads.
pub const MAX_REST_SECONDS: u32 = 3600;
/// The warning tick's threshold.
pub const WARNING_SECONDS: u32 = 10;
/// The idle cadence for a timer with no boundary to land on.
pub const TICK_MS: i64 = 1_000;

/// Whole seconds left of `ms`, rounded up so 200 ms reads 1; never negative.
fn ceil_seconds(ms: i64) -> u32 { if ms <= 0 { 0 } else { ((ms + 999) / 1000) as u32 } }

/// One rest (`RestTimerState` plus the controller's end instant). Times are milliseconds on one
/// monotonic clock the caller owns (the phone: `elapsedRealtime`); no timer is `None` at the
/// caller. A running timer is its end instant; a paused one its frozen remainder.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct RestTimer {
    pub total_seconds: u32,
    pub end_at_ms: i64,
    /// `Some` while paused: the seconds left when it was paused.
    pub paused_remaining: Option<u32>,
}

impl RestTimer {
    /// `start(seconds)`: a fresh rest from now. The presets and the set's prescription both start here.
    pub fn start(now_ms: i64, seconds: u32) -> Self {
        RestTimer { total_seconds: seconds, end_at_ms: now_ms + seconds as i64 * 1000, paused_remaining: None }
    }

    /// Kotlin `restore`: a rest that outlived its process. Refuses a record with nothing left; the
    /// caller also skips it while a timer exists (a newer rest wins). The total absorbs a larger
    /// remainder so the ring never reads past full.
    pub fn restore(now_ms: i64, total_seconds: i32, remaining_seconds: i32, paused: bool) -> Option<Self> {
        if total_seconds <= 0 || remaining_seconds <= 0 { return None; }
        let (total, rem) = (total_seconds as u32, remaining_seconds as u32);
        Some(RestTimer { total_seconds: total.max(rem), end_at_ms: now_ms + rem as i64 * 1000, paused_remaining: paused.then_some(rem) })
    }

    pub fn is_paused(&self) -> bool { self.paused_remaining.is_some() }

    /// Milliseconds left on a running timer (negative once over); a paused one its frozen seconds.
    pub fn remaining_ms(&self, now_ms: i64) -> i64 {
        match self.paused_remaining { Some(s) => s as i64 * 1000, None => self.end_at_ms - now_ms }
    }

    /// Kotlin `remainingNow`: whole seconds left, rounded up, from 0 to [`MAX_REST_SECONDS`].
    pub fn remaining_seconds(&self, now_ms: i64) -> u32 {
        match self.paused_remaining { Some(s) => s, None => ceil_seconds(self.remaining_ms(now_ms)).min(MAX_REST_SECONDS) }
    }

    /// The rest is over: the screen buzzes and the bubble reads done.
    pub fn is_finished(&self, now_ms: i64) -> bool { self.remaining_seconds(now_ms) == 0 }

    /// Freezes the remainder (rounded up, as Kotlin freezes it).
    pub fn pause(&self, now_ms: i64) -> Self { RestTimer { paused_remaining: Some(self.remaining_seconds(now_ms)), ..*self } }

    /// Kotlin `resume`: `None` when the rest is already over ("Resume" then means back to work,
    /// so the timer goes); a running timer is unchanged. The end is rebuilt from whole seconds, so a
    /// fraction of a second frozen by the round-up is given back, as in Kotlin.
    pub fn resume(&self, now_ms: i64) -> Option<Self> {
        let rem = self.remaining_seconds(now_ms);
        if rem == 0 { return None; }
        let Some(_) = self.paused_remaining else { return Some(*self) };
        Some(RestTimer { end_at_ms: now_ms + rem as i64 * 1000, paused_remaining: None, ..*self })
    }

    /// Back to the full length, paused.
    pub fn reset(&self) -> Self { RestTimer { paused_remaining: Some(self.total_seconds), ..*self } }

    /// ±30 s (or any amount), clamped at zero, and running afterwards: a paused (or already
    /// finished) timer restarts from its remainder plus `seconds`; a running one moves its end.
    /// −30 s with under 30 s left ends the rest. The total is unchanged, as in Kotlin, so the ring
    /// clamps ([`Self::ring_progress`]).
    pub fn add_seconds(&self, now_ms: i64, seconds: i32) -> Self {
        let rem = self.remaining_seconds(now_ms);
        if self.is_paused() || rem == 0 {
            let updated = (rem as i64 + seconds as i64).max(0);
            RestTimer { end_at_ms: now_ms + updated * 1000, paused_remaining: None, ..*self }
        } else {
            let end = self.end_at_ms + seconds as i64 * 1000;
            RestTimer { end_at_ms: end.max(now_ms), ..*self }
        }
    }

    /// `updateRestForLatestEffort`: a rating changes the open rest by `delta` seconds, keeping the
    /// time already rested and a pause. A finished rest is left alone (the caller also leaves a
    /// skipped or hand-set one).
    pub fn reprice(&self, now_ms: i64, delta: i32) -> Self {
        if delta == 0 || self.is_finished(now_ms) { return *self; }
        let moved = self.add_seconds(now_ms, delta);
        if self.is_paused() { moved.pause(now_ms) } else { moved }
    }

    /// Ring fill from 1 at the start to 0 at zero.
    pub fn ring_progress(&self, now_ms: i64) -> f32 { ring_progress(self.remaining_seconds(now_ms) as i64, self.total_seconds as i64) }

    /// Milliseconds until the shown figure changes ([`ms_until_next_tick`]).
    pub fn ms_until_next_tick(&self, now_ms: i64) -> i64 {
        if self.is_paused() { TICK_MS } else { ms_until_next_tick(self.remaining_ms(now_ms)) }
    }

    /// The payload the phone publishes to the watch: the end on `wall_now_ms`'s clock and the
    /// moment of publishing, so the watch counts a duration ([`watch_remaining_seconds`]).
    pub fn payload(&self, now_ms: i64, wall_now_ms: i64) -> TimerPayload {
        TimerPayload {
            end_at_ms: wall_now_ms + self.remaining_ms(now_ms), total_seconds: self.total_seconds as i32,
            paused: self.is_paused(), paused_remaining_seconds: self.paused_remaining.unwrap_or(0) as i32,
            published_at_ms: wall_now_ms,
        }
    }
}

// ── The two clocks ───────────────────────────────────────────────────────────

/// One moment read on both clocks the app has: `boot_ms` is the boot clock (Linux
/// `CLOCK_BOOTTIME`, Android's `SystemClock.elapsedRealtime()`), which keeps counting while the
/// phone sleeps, never jumps, and starts again at zero on every boot; `wall_ms` is the wall clock
/// (epoch ms), which survives a reboot but may be set backwards or forwards at any time. A running
/// [`RestTimer`]'s `end_at_ms` is on the boot clock.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Clocks { pub boot_ms: i64, pub wall_ms: i64 }

impl Clocks {
    /// When the boot clock read zero, on the wall clock: constant within one boot, unless the wall
    /// clock is set.
    pub fn booted_at(&self) -> i64 { self.wall_ms - self.boot_ms }
}

/// How far the boot moment may drift between saving a rest and reading it back before the two are
/// taken for different boots (or a wall clock that was set): NTP's small corrections stay inside it.
pub const SAME_BOOT_SLACK_MS: i64 = 10_000;

impl RestTimer {
    /// The end of a running rest on the wall clock, kept beside it in the draft so a rest saved
    /// before a reboot can be read back after it ([`Self::reclock`]).
    pub fn ends_wall(&self, at: Clocks) -> i64 { at.wall_ms + (self.end_at_ms - at.boot_ms) }

    /// A saved rest put on this boot's clock. A paused rest holds no instant and comes back as it
    /// was. A running one saved on this same boot keeps its end, which the boot clock cannot have
    /// moved. Otherwise (the phone restarted, or the wall clock was set since) the time left is
    /// read from the wall clock, and is never more than the rest's total, so a wall clock set
    /// backwards cannot lengthen a rest; a rest whose end has passed comes back over. A row from
    /// before the wall column (`ends_wall` `None`) is trusted to this boot, again at most its total.
    pub fn reclock(&self, ends_wall: Option<i64>, at: Clocks) -> RestTimer {
        if self.is_paused() { return *self; }
        let cap = at.boot_ms + self.total_seconds as i64 * 1000;
        let Some(wall) = ends_wall else { return RestTimer { end_at_ms: self.end_at_ms.min(cap), ..*self } };
        let saved_boot = wall - self.end_at_ms;
        if (saved_boot - at.booted_at()).abs() <= SAME_BOOT_SLACK_MS { return *self; }
        let left = (wall - at.wall_ms).clamp(0, self.total_seconds as i64 * 1000);
        RestTimer { end_at_ms: at.boot_ms + left, ..*self }
    }
}

/// Kotlin `RestCountdown.ringProgress`: an unknown total is an empty ring; clamped to 0..1.
pub fn ring_progress(remaining_seconds: i64, total_seconds: i64) -> f32 {
    if total_seconds <= 0 { 0.0 } else { (remaining_seconds as f32 / total_seconds as f32).clamp(0.0, 1.0) }
}

/// Kotlin `RestCountdown.msUntilNextTick` on a running remainder: wait until the rounded-up figure
/// drops, a whole second when it sits exactly on one, the idle second once over.
pub fn ms_until_next_tick(remaining_ms: i64) -> i64 {
    if remaining_ms <= 0 { TICK_MS } else { (remaining_ms - 1).rem_euclid(1000) + 1 }
}

/// Kotlin `TimerStateDto`'s timer fields.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct TimerPayload {
    /// The end, on the PHONE's clock.
    pub end_at_ms: i64,
    pub total_seconds: i32,
    pub paused: bool,
    pub paused_remaining_seconds: i32,
    /// The phone's clock when published; 0 from a phone too old to send it.
    pub published_at_ms: i64,
}

/// Kotlin `RestCountdown.remainingMs`: `now` and `received` on the WATCH's clock, so skew between
/// the two devices cancels; a payload without `published_at_ms` reads the raw instant.
pub fn watch_remaining_ms(p: &TimerPayload, now_ms: i64, received_at_ms: i64) -> i64 {
    if p.published_at_ms > 0 { (p.end_at_ms - p.published_at_ms) - (now_ms - received_at_ms) } else { p.end_at_ms - now_ms }
}

/// Kotlin `RestCountdown.remainingSeconds`.
pub fn watch_remaining_seconds(p: &TimerPayload, now_ms: i64, received_at_ms: i64) -> u32 {
    if p.paused { return p.paused_remaining_seconds.max(0) as u32; }
    ceil_seconds(watch_remaining_ms(p, now_ms, received_at_ms))
}

/// Kotlin `RestCountdown.msUntilNextTick`.
pub fn watch_ms_until_next_tick(p: &TimerPayload, now_ms: i64, received_at_ms: i64) -> i64 {
    if p.paused { TICK_MS } else { ms_until_next_tick(watch_remaining_ms(p, now_ms, received_at_ms)) }
}

/// A moment that earns a buzz.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RestCue { CountdownTick, Finished }

/// Kotlin `RestTimerHapticCues`: fed each reading, says which cues this step earns. The warning
/// fires when the countdown descends into the last [`WARNING_SECONDS`] (never on a rest that starts
/// inside it; a skipped tick still counts once), the finish on the not-finished to finished edge.
/// Seeded with the first reading, so a rebuilt screen replays nothing.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RestCues { prev_seconds: Option<u32>, prev_finished: bool }

impl RestCues {
    pub fn new(seconds_remaining: Option<u32>, finished: bool) -> Self { RestCues { prev_seconds: seconds_remaining, prev_finished: finished } }

    /// `seconds_remaining` is `None` when no rest is running.
    pub fn advance(&mut self, seconds_remaining: Option<u32>, finished: bool) -> Vec<RestCue> {
        let mut cues = Vec::new();
        if let (false, Some(s), Some(prev)) = (finished, seconds_remaining, self.prev_seconds) {
            if prev > WARNING_SECONDS && (1..=WARNING_SECONDS).contains(&s) { cues.push(RestCue::CountdownTick); }
        }
        if finished && !self.prev_finished { cues.push(RestCue::Finished); }
        self.prev_seconds = seconds_remaining;
        self.prev_finished = finished;
        cues
    }
}

#[cfg(test)]
mod tests;
