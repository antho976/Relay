//! Stage 5, cardio in the store (RS_STORE.md, "As built: stage 5"): a session logged, edited,
//! deleted (softly, so Undo restores it) and read; the conditioning week the coach lays out
//! (Kotlin `ConditioningRepository.week`), its planned sessions and which a logged session marked
//! done (`planned_uid`); the tab's week and progress reads. The rules are [`crate::cardio`]'s; this
//! file only reads and writes. Distances are kilometres here, as the table holds them.

use super::coach::CoachRead;
use super::records::stamp;
use super::{invalid, new_uid, Avex, AvexError, Result};
use crate::cardio::base::{self, BaseRead};
use crate::cardio::plan::{self, DayKind, PlanDay, PlanInputs, Prescription, Profile};
use crate::cardio::{self as c, CardioEntry, CardioType, Condition, Effort, RestReason};
use crate::progression::BlockPhase;
use crate::week::life::LifeState;
use crate::week::{self as wk, DAY_MS};
use jiff::civil::Date;
use jiff::tz::TimeZone;
use rusqlite::{params, OptionalExtension};

/// The owner's weekly minutes (Kotlin's `cardio_weekly_target_min`; 0 or unset is the 150 floor).
pub const CARDIO_GOAL_KEY: &str = "cardio_weekly_target_min";
/// Kotlin's `cardio_in_plan`: "false" keeps cardio out of the week (default on).
pub const CARDIO_IN_PLAN_KEY: &str = "cardio_in_plan";

/// What a session is logged or edited with. `distance_km` in kilometres ([`crate::cardio::mi_to_km`]
/// from the miles typed).
#[derive(Debug, Clone, PartialEq, Default)]
pub struct CardioInput {
    pub date: i64,
    pub kind: String,
    pub duration_min: i32,
    pub distance_km: Option<f64>,
    pub effort: Option<String>,
    pub rest_reason: Option<String>,
    pub note: Option<String>,
    pub interval_count: Option<i32>,
    pub hr_zone: Option<String>,
    pub incline_pct: Option<f64>,
    pub laps: Option<i32>,
    pub elevation_m: Option<f64>,
    pub conditions: Option<String>,
    /// The planned session it is logged against (`plan:<week id>:<weekday>`).
    pub planned_uid: Option<String>,
}

impl CardioInput {
    /// The fields the type has, checked; what the type does not have is dropped (Kotlin's save
    /// gated the same way), and a rest day is no minutes and no distance.
    fn checked(&self) -> Result<CardioInput> {
        let Some(t) = CardioType::parse(&self.kind) else { return invalid(format!("{} is not a cardio type", self.kind)) };
        let mut x = self.clone();
        let fields = t.fields();
        if t.is_rest() {
            x.duration_min = 0;
            x.distance_km = None;
            x.effort = None;
            x.hr_zone = None;
            x.interval_count = None;
            if x.rest_reason.is_some() && RestReason::from_code(x.rest_reason.as_deref()).is_none() { return invalid("A rest day's reason is planned, sore, sick or busy"); }
        } else {
            if !(1..=1440).contains(&x.duration_min) { return invalid("A session lasts 1 to 1,440 minutes"); }
            x.rest_reason = None;
            if !t.has_distance() { x.distance_km = None; }
            if let Some(d) = x.distance_km {
                if !d.is_finite() || !(0.0..=1000.0).contains(&d) { return invalid("A distance is 0 to 621 miles"); }
                if d == 0.0 { x.distance_km = None; }
            }
            if x.effort.is_some() && Effort::from_code(x.effort.as_deref()).is_none() { return invalid("Effort is easy, moderate or hard"); }
            if x.hr_zone.as_deref().is_some_and(|z| !["1", "2", "3", "4", "5"].contains(&z)) { return invalid("A heart-rate zone is 1 to 5"); }
            if !t.is_hiit() { x.interval_count = None; }
            if x.interval_count.is_some_and(|n| !(1..=100).contains(&n)) { return invalid("Intervals are 1 to 100"); }
        }
        if !fields.contains(&c::CardioField::Incline) { x.incline_pct = None; }
        if !fields.contains(&c::CardioField::Laps) { x.laps = None; }
        if !fields.contains(&c::CardioField::Elevation) { x.elevation_m = None; }
        if x.incline_pct.is_some_and(|p| !p.is_finite() || !(0.0..=40.0).contains(&p)) { return invalid("An incline is 0 to 40%"); }
        if x.laps.is_some_and(|n| !(0..=10_000).contains(&n)) { return invalid("Laps are 0 to 10,000"); }
        if x.elevation_m.is_some_and(|m| !m.is_finite() || !(0.0..=10_000.0).contains(&m)) { return invalid("Elevation is 0 to 10,000 m"); }
        x.conditions = Condition::encode(&Condition::decode(x.conditions.as_deref()));
        x.note = x.note.map(|n| n.trim().to_string()).filter(|n| !n.is_empty());
        if x.planned_uid.as_deref().is_some_and(|p| !p.starts_with("plan:")) { return invalid("Not a planned session"); }
        Ok(x)
    }
}

/// The week as the coach lays it out (Kotlin `ConditioningRepository.WeekRead`).
#[derive(Debug, Clone, PartialEq, Default)]
pub struct ConditioningWeek {
    /// `YYYY-Www`, the planned sessions' uids name it.
    pub week_id: String,
    /// Seven days, Monday first; empty when there is no layout (no schedule, no program, cardio
    /// out of the plan).
    pub days: Vec<PlanDay>,
    pub today_index: usize,
    /// The owner's weekly minutes, before a deload's halving.
    pub goal: i32,
    /// This week's minutes after a deload's halving.
    pub target_minutes: i32,
    pub done_minutes: i32,
    pub done_today: bool,
    /// Weekdays (0 Monday) with an active session.
    pub done_days: Vec<usize>,
    /// What today asks for: the day's session, or the finisher on a lifting day.
    pub today: Option<Prescription>,
    pub today_is_cardio_day: bool,
    pub profile: Profile,
    pub phase: Option<BlockPhase>,
}

impl ConditioningWeek {
    pub fn owed_minutes(&self) -> i32 { (self.target_minutes - self.done_minutes).max(0) }
}

/// A planned session's state on the tab.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PlannedState {
    /// A session was logged against it.
    Done,
    /// Today's, not done yet.
    Today,
    /// Still to come this week.
    ToCome,
    /// Its day went by with nothing logged against it.
    Missed,
}

/// One planned cardio session of the week (a cardio day, or a finisher on a lifting day).
#[derive(Debug, Clone, PartialEq)]
pub struct PlannedCardio {
    /// `plan:<week id>:<weekday>`: what a session logged against it carries.
    pub uid: String,
    pub weekday: usize,
    pub date: Date,
    /// The prescription for that day (today's carries what the week so far makes of it).
    pub prescription: Prescription,
    /// A finisher after a lifting day, not the day's session.
    pub finisher: bool,
    pub state: PlannedState,
    /// The session logged against it.
    pub logged: Option<i64>,
}

/// The Cardio tab's week.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct CardioWeek {
    pub monday: Option<Date>,
    pub goal: i32,
    /// The goal after a deload's halving: what the meter fills toward.
    pub target: i32,
    /// Whether the owner set the goal (else the 150-minute floor).
    pub personal_goal: bool,
    pub aggregate: c::WeekAggregate,
    /// Last week's distance to the same weekday, km.
    pub last_week_km: f64,
    pub week_streak: usize,
    pub planned: Vec<PlannedCardio>,
    /// This week's sessions, oldest first (rest days included).
    pub entries: Vec<CardioEntry>,
    /// The week's load in one line (Kotlin `describeWeek`).
    pub load_line: String,
}

/// The Progress lens for one type.
#[derive(Debug, Clone, PartialEq)]
pub struct CardioProgress {
    pub kind: String,
    /// Pace (s/mi) or speed (mph, a ride) over the last 12 weeks, or all time when thin.
    pub window: Option<c::PaceWindow>,
    pub bests: Option<c::Bests>,
    /// Sessions of the type set a best this calendar month (fastest or longest).
    pub bests_this_month: usize,
    /// Minutes a week, the last 12, the newest last (every type).
    pub weekly_minutes: Vec<i32>,
    pub base: BaseRead,
    /// Sessions of this type, all time.
    pub sessions: usize,
}

const COLS: &str = "id, date, type, duration_min, distance_km, effort, rest_reason, note, interval_count, hr_zone, incline_pct, laps, elevation_m, conditions, planned_uid";

fn entry(r: &rusqlite::Row) -> rusqlite::Result<CardioEntry> {
    Ok(CardioEntry { id: r.get(0)?, date: r.get(1)?, kind: r.get(2)?, duration_min: r.get(3)?, distance_km: r.get(4)?, effort: r.get(5)?, rest_reason: r.get(6)?,
        note: r.get(7)?, interval_count: r.get(8)?, hr_zone: r.get(9)?, incline_pct: r.get(10)?, laps: r.get(11)?, elevation_m: r.get(12)?, conditions: r.get(13)?, planned_uid: r.get(14)? })
}

/// The uid of the planned session on `weekday` of the week `week_id`.
pub fn planned_uid(week_id: &str, weekday: usize) -> String { format!("plan:{week_id}:{weekday}") }

impl Avex {
    /// Log a session. Returns its id.
    pub fn log_cardio(&mut self, input: &CardioInput, now: i64) -> Result<i64> {
        let x = input.checked()?;
        self.conn.prepare_cached(
            "INSERT INTO cardio (uid, date, type, duration_min, distance_km, effort, rest_reason, note, interval_count, hr_zone, incline_pct, laps,
                                 elevation_m, conditions, planned_uid, source, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, 'manual', ?16)",
        )?.execute(params![new_uid(), x.date, x.kind, x.duration_min, x.distance_km, x.effort, x.rest_reason, x.note, x.interval_count, x.hr_zone,
            x.incline_pct, x.laps, x.elevation_m, x.conditions, x.planned_uid, now])?;
        Ok(self.conn.last_insert_rowid())
    }

    /// Change a logged session (every field; `planned_uid` as given).
    pub fn edit_cardio(&mut self, id: i64, input: &CardioInput, now: i64) -> Result<()> {
        let x = input.checked()?;
        let n = self.conn.prepare_cached(&format!(
            "UPDATE cardio SET date = ?2, type = ?3, duration_min = ?4, distance_km = ?5, effort = ?6, rest_reason = ?7, note = ?8, interval_count = ?9,
             hr_zone = ?10, incline_pct = ?11, laps = ?12, elevation_m = ?13, conditions = ?14, planned_uid = ?15, {} WHERE id = ?1 AND deleted = 0", stamp("?16")))?
            .execute(params![id, x.date, x.kind, x.duration_min, x.distance_km, x.effort, x.rest_reason, x.note, x.interval_count, x.hr_zone,
                x.incline_pct, x.laps, x.elevation_m, x.conditions, x.planned_uid, now])?;
        if n == 0 { return Err(AvexError::NotFound(format!("No cardio session {id}"))); }
        Ok(())
    }

    /// Delete a session, softly: [`Avex::restore_cardio`] brings it back (Undo).
    pub fn delete_cardio(&mut self, id: i64, now: i64) -> Result<()> { self.mark_cardio(id, true, now) }

    /// Undo of a delete.
    pub fn restore_cardio(&mut self, id: i64, now: i64) -> Result<()> { self.mark_cardio(id, false, now) }

    fn mark_cardio(&mut self, id: i64, deleted: bool, now: i64) -> Result<()> {
        let n = self.conn.prepare_cached(&format!("UPDATE cardio SET deleted = ?2, {} WHERE id = ?1 AND deleted <> ?2", stamp("?3")))?
            .execute(params![id, deleted, now])?;
        if n == 0 && self.conn.prepare_cached("SELECT 1 FROM cardio WHERE id = ?1")?.query_row([id], |_| Ok(())).optional()?.is_none() {
            return Err(AvexError::NotFound(format!("No cardio session {id}")));
        }
        Ok(())
    }

    /// One session (`NotFound` once deleted).
    pub fn cardio_entry(&self, id: i64) -> Result<CardioEntry> {
        self.conn.prepare_cached(&format!("SELECT {COLS} FROM cardio WHERE id = ?1 AND deleted = 0"))?.query_row([id], entry).optional()?
            .ok_or_else(|| AvexError::NotFound(format!("No cardio session {id}")))
    }

    /// Every session done in `[from_ms, to_ms)`, oldest first.
    pub fn cardio_between(&self, from_ms: i64, to_ms: i64) -> Result<Vec<CardioEntry>> {
        Ok(self.conn.prepare_cached(&format!("SELECT {COLS} FROM cardio WHERE deleted = 0 AND date >= ?1 AND date < ?2 ORDER BY date, id"))?
            .query_map(params![from_ms, to_ms], entry)?.collect::<rusqlite::Result<_>>()?)
    }

    /// The owner's weekly minutes: the setting when above zero, else the 150 floor; and whether set.
    pub fn cardio_goal(&self) -> Result<(i32, bool)> {
        let set = self.setting(CARDIO_GOAL_KEY)?.and_then(|v| v.parse::<i32>().ok()).filter(|m| *m > 0);
        Ok((set.unwrap_or(plan::HEALTH_FLOOR_MINUTES), set.is_some()))
    }

    /// Set the weekly minutes (`None`: back to the 150 floor).
    pub fn set_cardio_goal(&mut self, minutes: Option<i32>, now: i64) -> Result<()> {
        if minutes.is_some_and(|m| !(1..=3000).contains(&m)) { return invalid("A weekly goal is 1 to 3,000 minutes"); }
        self.set_setting(CARDIO_GOAL_KEY, &minutes.unwrap_or(0).to_string(), now)
    }

    /// The athlete's zones (Kotlin `ConditioningRepository.profile`).
    fn profile(&self, c: &CoachRead) -> Result<Profile> {
        let int = |k: &str| -> Result<Option<i32>> { Ok(self.setting(k)?.and_then(|v| v.parse::<i32>().ok()).filter(|v| *v > 0)) };
        Ok(Profile { max_hr_override: int("max_hr_override")?, age_years: int("user_age_years")?,
            resting_hr: c.snap.health.resting_hr.iter().max_by_key(|s| s.0).map(|s| s.1) })
    }

    /// The conditioning week at `now` (RS_SPEC 1.4): the layout, what is done, what today asks for.
    pub fn conditioning_week(&self, now: i64, tz: &TimeZone) -> Result<ConditioningWeek> {
        let c = self.coach_read(now, tz)?;
        let (_, life) = super::coach::readiness_of(&c, now, tz);
        self.conditioning_week_in(&c, &life, now, tz)
    }

    pub(crate) fn conditioning_week_in(&self, c: &CoachRead, life: &LifeState, now: i64, tz: &TimeZone) -> Result<ConditioningWeek> {
        let today = wk::date_of(now, tz);
        let today_index = today.weekday().to_monday_zero_offset() as usize;
        let week_start = wk::monday_start_ms(now, tz);
        let (goal, _) = self.cardio_goal()?;
        let mut w = ConditioningWeek { week_id: wk::week_id_of(today), today_index, goal, ..Default::default() };
        if self.setting(CARDIO_IN_PLAN_KEY)?.as_deref() == Some("false") { return Ok(w); }
        let phase = self.day_phase(now, tz)?;
        let target = plan::week_target(goal, phase);
        // Kotlin reads the last 120 days (`cardioDao.since`), the future included.
        let recent = self.cardio_between(now - 120 * DAY_MS, i64::MAX)?;
        let active: Vec<&CardioEntry> = recent.iter().filter(|e| e.rest_reason.is_none()).collect();
        let this_week: Vec<&&CardioEntry> = active.iter().filter(|e| e.date >= week_start).collect();
        let done: i32 = this_week.iter().map(|e| e.duration_min).sum();
        let mut done_days: Vec<usize> = this_week.iter().map(|e| wk::date_of(e.date, tz).weekday().to_monday_zero_offset() as usize).collect();
        done_days.sort_unstable();
        done_days.dedup();
        let done_today = done_days.contains(&today_index);
        let base_from = week_start - 14 * DAY_MS;
        let base_minutes: i32 = active.iter().filter(|e| e.date >= base_from && e.date < week_start).map(|e| e.duration_min).sum();
        let snaps: Vec<wk::CardioSnap> = recent.iter().map(CardioEntry::snap).collect();
        let ramp = plan::ramp_rate(&snaps, now);
        let allow_hard = base_minutes >= plan::HEALTH_FLOOR_MINUTES && phase != Some(BlockPhase::Deload) && ramp.is_none_or(|r| r <= plan::MAX_RAMP);
        let profile = self.profile(c)?;
        let schedule = self.schedule()?;
        let days = match (&schedule, c.snap.program.is_empty()) {
            (Some(s), false) => plan::layout(&PlanInputs {
                schedule: s.to_vec(),
                valid_keys: c.snap.program.iter().map(|d| d.day_key.clone()).collect(),
                lower_body_keys: c.snap.program.iter().filter(|d| plan::is_lower_body(&d.slots.iter().map(|s| s.muscle).collect::<Vec<_>>())).map(|d| d.day_key.clone()).collect(),
                target_minutes: target,
                allow_hard,
            }),
            _ => Vec::new(),
        };
        let resting = life.sick || life.layoff.as_ref().is_some_and(|l| l.away);
        let planned = days.get(today_index);
        let minutes = if resting { 0 } else { plan::minutes_today(&days, today_index, target, done, done_today) };
        let rx = planned.filter(|_| minutes > 0).map(|p| match p.kind {
            DayKind::Lift => plan::finisher(&profile, minutes),
            _ if p.hard => plan::intervals(&profile, true),
            _ => plan::steady(&profile, minutes, phase),
        });
        w.today_is_cardio_day = rx.is_some() && planned.is_some_and(|p| p.kind == DayKind::Cardio);
        w.today = rx;
        Ok(ConditioningWeek { days, target_minutes: target, done_minutes: done, done_today, done_days, profile, phase, ..w })
    }

    /// The Cardio tab's week at `now`.
    pub fn cardio_week(&self, now: i64, tz: &TimeZone) -> Result<CardioWeek> {
        let cw = self.conditioning_week(now, tz)?;
        let today = wk::date_of(now, tz);
        let monday = wk::monday_of(today);
        let start = wk::start_of_day_ms(monday, tz);
        let end = wk::start_of_day_ms(wk::plus_days(monday, 7), tz);
        let all = self.cardio_between(i64::MIN, i64::MAX)?;
        let entries: Vec<CardioEntry> = all.iter().filter(|e| e.date >= start && e.date < end).cloned().collect();
        let (goal, personal) = self.cardio_goal()?;
        let mut planned = Vec::new();
        for d in cw.days.iter().filter(|d| d.cardio_minutes > 0) {
            let uid = planned_uid(&cw.week_id, d.weekday);
            let logged = entries.iter().find(|e| e.planned_uid.as_deref() == Some(uid.as_str())).map(|e| e.id);
            let date = wk::plus_days(monday, d.weekday as i64);
            let finisher = d.kind == DayKind::Lift;
            // Today's carries what the week so far makes of it; the others are as planned.
            let rx = if let Some(t) = cw.today.clone().filter(|_| d.weekday == cw.today_index) { t }
                else if finisher { plan::finisher(&cw.profile, d.cardio_minutes) }
                else if d.hard { plan::intervals(&cw.profile, true) }
                else { plan::steady(&cw.profile, d.cardio_minutes, cw.phase) };
            let state = if logged.is_some() { PlannedState::Done } else if d.weekday == cw.today_index { PlannedState::Today }
                else if d.weekday < cw.today_index { PlannedState::Missed } else { PlannedState::ToCome };
            planned.push(PlannedCardio { uid, weekday: d.weekday, date, prescription: rx, finisher, state, logged });
        }
        let snaps: Vec<wk::CardioSnap> = all.iter().map(CardioEntry::snap).collect();
        Ok(CardioWeek {
            monday: Some(monday), goal, target: cw.target_minutes.max(if cw.days.is_empty() { plan::week_target(goal, cw.phase) } else { 0 }), personal_goal: personal,
            aggregate: c::week_aggregate(&entries, start, tz),
            last_week_km: c::last_week_to_date_km(&all, tz, today),
            week_streak: c::week_streak(&all, tz, today),
            planned, entries,
            load_line: plan::describe_week(&snaps.into_iter().filter(|s| s.date <= now).collect::<Vec<_>>(), now),
        })
    }

    /// The types the Progress lens can show: those with a paced session, most-logged first.
    pub fn cardio_progress_kinds(&self) -> Result<Vec<String>> {
        Ok(c::activity_records(&self.cardio_between(i64::MIN, i64::MAX)?).into_iter().map(|r| r.kind).collect())
    }

    /// The Progress lens for `kind` at `now`: its pace over 12 weeks (miles), its bests, the
    /// weekly minutes and the aerobic base.
    pub fn cardio_progress(&self, kind: &str, now: i64, tz: &TimeZone) -> Result<CardioProgress> {
        let all: Vec<CardioEntry> = self.cardio_between(i64::MIN, now + 1)?;
        let today = wk::date_of(now, tz);
        let series = c::pace_series(&all).into_iter().find(|s| s.kind == kind);
        let window = series.as_ref().and_then(|s| c::pace_window(s, wk::start_of_day_ms(today, tz), true, 12));
        let bests = c::bests(&all, kind, tz);
        let month_start = wk::start_of_day_ms(today.first_of_month(), tz);
        let bests_this_month = bests.as_ref().map_or(0, |b| {
            let mut ids: Vec<i64> = [b.fastest.as_ref(), b.longest.as_ref()].into_iter().flatten().filter(|e| e.date >= month_start).map(|e| e.id).collect();
            ids.dedup();
            ids.len()
        });
        let c = self.coach_read(now, tz)?;
        Ok(CardioProgress {
            kind: kind.into(), window, bests, bests_this_month,
            weekly_minutes: c::weekly_minutes(&all, tz, today, 12),
            base: base::assess(&all, &c.snap.health.resting_hr, now),
            sessions: all.iter().filter(|e| e.kind == kind).count(),
        })
    }
}

#[cfg(test)]
mod tests;
