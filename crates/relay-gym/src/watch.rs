//! The phone end of the watch, its pure rules (Avex RS stage 4): which lift the wrist is on
//! (Kotlin `CurrentSlotResolver`), what is republished and when (`WearStatePublisher`), the
//! identity the wrist's buzz is acknowledged by and whether that silences the phone
//! (`WearConnection.hapticAckedFor`), the glance the idle screen, tiles and complications read, and
//! the windows and caps of the commands. The store's side is `avex::watch`. No clock is read: every
//! time comes in.

use crate::wire::{self, Config, GlanceToday, SessionLive, TimerState, Wire};

/// How long after a set the wrist may undo it (Kotlin `SetLogUseCase.UNDO_WINDOW_MS`).
pub const UNDO_WINDOW_MS: i64 = 15_000;
/// How long after a set the wrist may rate it (`RPE_WINDOW_MS`).
pub const RPE_WINDOW_MS: i64 = 10 * 60_000;
/// How long a command's ack is kept to answer a resend (`WearCommandLedger.RETENTION_MS`).
pub const LEDGER_RETENTION_MS: i64 = 7 * 24 * 60 * 60 * 1000;
/// How many per-command ack items stay on the Data Layer (`WearStatePublisher.ACK_HISTORY`).
pub const ACK_HISTORY: usize = 10;
/// `endAtMs` jitter between two computations of the same rest that is not a new rest.
pub const TIMER_REPUBLISH_SLOP_MS: i64 = 1_500;
/// How long past the rest's end the phone waits for the wrist's buzz to be acknowledged
/// (`WorkoutSessionService.HAPTIC_ACK_GRACE_MS`), when a watch is reachable.
pub const HAPTIC_ACK_GRACE_MS: i64 = 2_500;
/// How recent an ack must be to count (`HAPTIC_ACK_WINDOW_MS`).
pub const HAPTIC_ACK_WINDOW_MS: i64 = 8_000;

// `WearHrIngest`'s bounds.
pub const HR_CLOCK_SKEW_TOLERANCE_MS: i64 = 60_000;
pub const HR_MIN_BPM: i32 = 25;
pub const HR_MAX_BPM: i32 = 240;
/// About four hours at 1 Hz.
pub const HR_MAX_SAMPLES_PER_SESSION: i64 = 15_000;

/// Kotlin `CurrentSlotResolver.resolve`: follow the lifter. The slot of the latest set while it is
/// short of its plan; else the next incomplete slot after it (wrapping), passing slots finished
/// early; with every slot done, the last logged (else the last). -1 only with no slots.
pub fn resolve_slot(planned: &[u32], done: &[u32], last_logged: Option<usize>, early_done: &[usize]) -> i64 {
    if planned.is_empty() {
        return -1;
    }
    let incomplete = |i: usize| done[i] < planned[i] && !early_done.contains(&i);
    if let Some(l) = last_logged.filter(|&l| done[l] < planned[l]) {
        return l as i64;
    }
    let start = last_logged.map_or(0, |l| l + 1);
    for offset in 0..planned.len() {
        let i = (start + offset) % planned.len();
        if incomplete(i) {
            return i as i64;
        }
    }
    last_logged.unwrap_or(planned.len() - 1) as i64
}

/// `WearStatePublisher.hapticIdentityAfter`: the `endAtMs` the wrist will quote back in its buzz
/// ack, once `dto` has been published. A running rest is its end; a rest that ran out (published
/// paused at zero) keeps the previous identity, which is what the wrist acks with; a stop or a
/// manual pause clears it.
pub fn haptic_identity_after(previous: i64, dto: Option<&TimerState>) -> i64 {
    match dto {
        None => 0,
        Some(t) if !t.paused => t.end_at_ms,
        Some(t) if t.paused_remaining_seconds <= 0 => previous,
        Some(_) => 0,
    }
}

/// The wrist's last buzz ack (`WearConnection.recordHapticAck`): the newest wins.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct HapticAcks {
    pub at_ms: i64,
    pub timer_end_at_ms: i64,
}

impl HapticAcks {
    pub fn record(&mut self, timer_end_at_ms: i64, at_ms: i64) {
        if at_ms > self.at_ms {
            *self = HapticAcks { at_ms, timer_end_at_ms };
        }
    }

    /// `hapticAckedFor`: the wrist buzzed for the rest published as `timer_end_at_ms`, within
    /// `window_ms` of `now_ms`. A zero identity on either side never matches: the phone then buzzes
    /// late rather than nobody buzzing.
    pub fn acked_for(&self, timer_end_at_ms: i64, window_ms: i64, now_ms: i64) -> bool {
        timer_end_at_ms != 0 && timer_end_at_ms == self.timer_end_at_ms && now_ms - self.at_ms <= window_ms
    }
}

/// What the phone holds out to the wrist now. `None`: the item is deleted.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Desired {
    pub session: Option<SessionLive>,
    pub timer: Option<TimerState>,
    pub config: Config,
    pub glance: Option<GlanceToday>,
}

/// One Data Layer write.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Op {
    Put(String, Vec<u8>),
    Delete(String),
}

/// What was last published, so only a change is published again (`WearStatePublisher`'s
/// `distinctUntilChanged` and the timer's structural test). Starts as "nothing known": the first
/// round deletes a session and a rest that a killed process left on the Data Layer.
#[derive(Clone, Debug, Default)]
pub struct Publisher {
    started: bool,
    session: Option<SessionLive>,
    timer: Option<TimerState>,
    config: Option<Config>,
    /// The glance without its stamp.
    glance: Option<GlanceToday>,
    /// The haptic identity ([`haptic_identity_after`]).
    pub identity: i64,
    /// Whether a session was live: its end republishes the glance (Kotlin's `sawLiveSession`).
    saw_session: bool,
}

/// `WearStatePublisher`'s structural timer test: a rest appearing or going, a pause, a total
/// change, the end moving past the slop, or the paused seconds changing.
pub fn timer_changed(prev: Option<&TimerState>, next: Option<&TimerState>) -> bool {
    match (prev, next) {
        (None, None) => false,
        (None, Some(_)) | (Some(_), None) => true,
        (Some(p), Some(n)) => {
            n.paused != p.paused
                || n.total_seconds != p.total_seconds
                || (!n.paused && (n.end_at_ms - p.end_at_ms).abs() > TIMER_REPUBLISH_SLOP_MS)
                || (n.paused && n.paused_remaining_seconds != p.paused_remaining_seconds)
        }
    }
}

impl Publisher {
    /// The writes that bring the wrist to `d`. A glance is republished when its words or counts
    /// change, and when a live session ends.
    pub fn diff(&mut self, d: &Desired) -> Vec<Op> {
        let mut ops = Vec::new();
        let first = !self.started;
        self.started = true;
        if first || d.session != self.session {
            match &d.session {
                Some(s) => ops.push(Op::Put(wire::PATH_SESSION_LIVE.into(), s.encode())),
                None => ops.push(Op::Delete(wire::PATH_SESSION_LIVE.into())),
            }
            self.session = d.session.clone();
        }
        if first || timer_changed(self.timer.as_ref(), d.timer.as_ref()) {
            self.identity = haptic_identity_after(self.identity, d.timer.as_ref());
            match &d.timer {
                Some(t) => ops.push(Op::Put(wire::PATH_TIMER_STATE.into(), t.encode())),
                None => ops.push(Op::Delete(wire::PATH_TIMER_STATE.into())),
            }
            self.timer = d.timer.clone();
        }
        if self.config.as_ref() != Some(&d.config) {
            ops.push(Op::Put(wire::PATH_CONFIG.into(), d.config.encode()));
            self.config = Some(d.config.clone());
        }
        let ended = !first && self.saw_session && d.session.is_none();
        self.saw_session = d.session.is_some();
        if let Some(g) = &d.glance {
            let bare = GlanceToday { computed_at_ms: 0, ..g.clone() };
            if ended || self.glance.as_ref() != Some(&bare) {
                ops.push(Op::Put(wire::PATH_GLANCE_TODAY.into(), g.encode()));
                self.glance = Some(bare);
            }
        }
        ops
    }

    /// The wrist went away and came back (a watch paired, the link rebuilt): everything is sent
    /// again on the next round.
    pub fn forget(&mut self) {
        let identity = self.identity;
        *self = Publisher { identity, ..Publisher::default() };
    }
}

/// What the glance is made of, read by the caller from what Train shows.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct GlanceInputs {
    /// Today's answer's headline ("Upper A", "Rest today").
    pub headline: Option<String>,
    pub reason: Option<String>,
    /// The day today's answer names, else the next one ("Lower A").
    pub next_day: Option<String>,
    /// The readiness adjustment, -5 to 5 (0: as planned); `None` below the data gates.
    pub adjustment: Option<i32>,
    pub done: u32,
    /// The week's lifting days; `None` with no schedule.
    pub planned: Option<u32>,
    /// This week's volume, pounds.
    pub volume_lb: f64,
}

/// `/glance/today`, stamped `now_ms`.
pub fn glance(g: &GlanceInputs, now_ms: i64) -> GlanceToday {
    GlanceToday {
        load_adjustment_percent: g.adjustment.filter(|a| (-5..=5).contains(a)),
        next_day_title: g.next_day.clone().filter(|s| !s.is_empty()),
        directive_headline: g.headline.clone().filter(|s| !s.is_empty()),
        directive_reason: g.reason.clone().filter(|s| !s.is_empty()),
        week_sessions_done: g.done as i32,
        week_sessions_planned: g.planned.filter(|p| *p > 0).map(|p| p as i32),
        week_volume_text: (g.volume_lb > 0.0).then(|| volume_compact(g.volume_lb)),
        ..GlanceToday::new(now_ms)
    }
}

/// Kotlin `formatVolumeCompact` in pounds: "12.4k lb", "980 lb".
pub fn volume_compact(lb: f64) -> String {
    let v = if lb.is_finite() { lb } else { 0.0 };
    if v >= 1000.0 {
        let s = format!("{:.1}", v / 1000.0);
        let s = s.trim_end_matches('0').trim_end_matches('.');
        format!("{s}k lb")
    } else {
        format!("{} lb", v.round() as i64)
    }
}

#[cfg(test)]
mod tests;
