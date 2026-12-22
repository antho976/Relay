//! Stage 3, the coach's slow loops in the store (RS_STORE.md, "As built: stage 3 pass"): the weekly
//! pass run once per ISO week and applied in one transaction, the undo of any change, the outcome
//! watch, the deload week and its restore, the check-in and rest-day flags, and the reads the Train
//! page and the record draw. The rules are [`crate::week`]'s; this file only reads and writes.

use super::read::{Program, ProgramSlot};
use super::records::stamp;
use super::{invalid, new_uid, Avex, AvexError, Result};
use crate::coach::{GearAdvice, GearThresholds};
use crate::gear::Gear;
use crate::library::{self, ExerciseUnit, MuscleGroup};
use crate::progression::{best_working_e1rm, AdaptThresholds, BlockPhase, Bout, EffortRating, ReadinessScale};
use crate::week::block::{self, Block};
use crate::week::directive::{self, Directive, DirectiveInputs};
use crate::week::fatigue::{self, FatigueCheck};
use crate::week::gearpass::{self, SlotExtra};
use crate::week::life::{self, LifeState};
use crate::week::planner::{self, Decision, PassInputs, PassStatus};
use crate::week::readiness::{self, ReadinessInputs};
use crate::week::review;
use crate::week::watch::{self, Change, Verdict};
use crate::week::{self as wk, CardioSnap, CheckinSnap, DaySnap, InjurySnap, SessionSnap, SlotSnap, Snapshot, WeighIn, DAY_MS};
use jiff::civil::Date;
use jiff::tz::TimeZone;
use rusqlite::{params, Connection, OptionalExtension};
use serde_json::{json, Value};
use std::collections::{BTreeMap, BTreeSet};

/// When the running deload was applied (ms); stays after the restore, as the fatigue read's
/// "last deload" (Kotlin read it from the deload-tagged sessions of that week).
pub const DELOAD_APPLIED_AT: &str = "deload_applied_at";
/// The program the running deload replaced; empty once restored.
pub const DELOAD_FROM_PROGRAM: &str = "deload_from_program";
/// Until when "Not now" keeps the gear advice quiet (ms).
pub const GEAR_QUIET_UNTIL: &str = "gear_advice_quiet_until";
/// The owner's time zone (IANA name) for the reads that take none; UTC when unset or unknown.
pub const TIME_ZONE: &str = "time_zone";

/// The kinds that edit a program slot (their `undo_data` holds the slots before).
const SLOT_KINDS: [&str; 7] = ["swap", "rep_shift", "volume_up", "volume_down", "band_up", "harder_variant", "tempo"];

/// One `coach_change` row.
#[derive(Debug, Clone, PartialEq)]
pub struct CoachChange {
    pub id: i64,
    pub week_id: String,
    pub kind: String,
    pub target_key: String,
    pub target_name: String,
    pub day_key: String,
    pub summary: String,
    pub reason: String,
    pub evidence: Value,
    pub payload: Option<String>,
    /// `applied`, `reverted`, `skipped`; `proposed` for gear advice awaiting "Bought them" / "Not now";
    /// imported Kotlin rows may hold `shadow`, `proposed`, `folded`.
    pub status: String,
    pub applied_at: Option<i64>,
    pub watch_until: Option<i64>,
    pub outcome: String,
    pub outcome_at: Option<i64>,
    pub undo_data: Option<String>,
    /// The lesson that explains it (`lesson_id`): written by the pass from the kind
    /// (`academy::lesson_for_change`), or the Kotlin reason's own id on an imported row.
    pub lesson_id: Option<String>,
}

impl CoachChange {
    fn watch(&self) -> Change {
        Change { id: self.id, kind: self.kind.clone(), target_key: self.target_key.clone(), target_name: self.target_name.clone(),
            summary: self.summary.clone(), day_key: self.day_key.clone(), payload: self.payload.clone(), status: self.status.clone(),
            applied_at: self.applied_at, outcome: self.outcome.clone(), undo_data: self.undo_data.clone() }
    }
    /// Days left in its watch window at `now`, 0 once closed; `None` when not watched.
    pub fn days_left(&self, now: i64) -> Option<i64> {
        self.watch_until.filter(|_| self.status == "applied" && self.outcome == watch::PENDING).map(|w| ((w - now).max(0) + DAY_MS - 1) / DAY_MS)
    }
}

/// One `coach_pass` row with its changes.
#[derive(Debug, Clone, PartialEq)]
pub struct WeekReport {
    pub week_id: String,
    pub ran_at: i64,
    /// `applied` (it changed something), `hold`; imported Kotlin rows: `shadow`, `proposed`, `error`.
    pub status: String,
    pub hold_reason: Option<String>,
    /// The report JSON (RS_STORE.md "As built: stage 3 pass"); `Null` for an imported Kotlin pass.
    pub report: Value,
    pub changes: Vec<CoachChange>,
}

/// The fatigue table with every reading live.
#[derive(Debug, Clone, PartialEq)]
pub struct FatigueReading {
    /// `None` under the data gates or inside 10 days of a deload.
    pub score: Option<i32>,
    pub threshold: i32,
    pub checks: Vec<FatigueCheck>,
}

/// The block's state for the Train page.
#[derive(Debug, Clone, PartialEq)]
pub struct BlockState {
    pub block: Block,
    pub weeks_to_deload: i32,
    pub describe: String,
    pub purpose: String,
    pub deload_running: bool,
}

/// Today's answer.
#[derive(Debug, Clone, PartialEq)]
pub struct Today {
    pub directive: Directive,
    pub readiness: Option<ReadinessScale>,
    pub life: LifeState,
    /// The running deload, when there is one: Avex RS's line under a training day (new).
    pub deload_note: Option<String>,
}

/// The morning check-in (`checkin`), one per date.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct CheckinInput {
    pub sleep_quality: Option<i32>,
    pub soreness: Option<i32>,
    pub stress: Option<i32>,
    pub motivation: Option<i32>,
    pub sick: bool,
    pub sore_muscles: Vec<MuscleGroup>,
    pub skipped: bool,
}

/// What a check-in would do to today ([`Avex::checkin_preview`]).
#[derive(Debug, Clone, PartialEq)]
pub struct CheckinPreview {
    /// Today's readiness percent with these answers (0: as planned).
    pub percent: i32,
    /// "Today: targets ease 3%".
    pub line: String,
    /// The readiness's parts, " · " joined; empty at 0.
    pub reason: String,
}

/// What a pass did.
#[derive(Debug, Clone, PartialEq)]
pub struct PassOutcome {
    /// The pass already ran this week: nothing was written.
    pub already_ran: bool,
    pub report: WeekReport,
    pub verdicts: Vec<Verdict>,
}

/// What the rules read, gathered once.
pub(crate) struct CoachRead {
    pub snap: Snapshot,
    pub extras: BTreeMap<String, SlotExtra>,
    pub gear: Gear,
    pub program: Option<Program>,
    pub checkins: Vec<CheckinSnap>,
    pub injuries: Vec<InjurySnap>,
    pub vacations: Vec<(Date, Date)>,
    pub changes: Vec<CoachChange>,
}

fn ex_name(id: &str) -> String { planner::exercise_name(id) }

fn slot_json(s: &ProgramSlot, uid: &str) -> Value {
    json!({"uid": uid, "exercise_id": s.exercise_id, "original_exercise_id": s.original_exercise_id, "sets": s.sets, "reps": s.reps,
           "cue": s.cue, "source": s.source, "locked": s.locked})
}

fn change_row(r: &rusqlite::Row) -> rusqlite::Result<CoachChange> {
    let ev: String = r.get(9)?;
    Ok(CoachChange {
        id: r.get(0)?, week_id: r.get(1)?, kind: r.get(2)?, target_key: r.get(3)?, target_name: r.get(4)?, day_key: r.get(5)?,
        summary: r.get(6)?, reason: r.get(7)?, payload: r.get(8)?, evidence: serde_json::from_str(&ev).unwrap_or(Value::Null),
        status: r.get(10)?, applied_at: r.get(11)?, watch_until: r.get(12)?, outcome: r.get(13)?, outcome_at: r.get(14)?, undo_data: r.get(15)?,
        lesson_id: r.get(16)?,
    })
}
const CHANGE_COLS: &str = "id, week_id, type, target_key, target_name, day_key, summary, reason, payload, evidence, status, applied_at, watch_until, outcome, outcome_at, undo_data, lesson_id";

/// [`Avex::setting`] inside a transaction: an empty value reads as unset.
fn setting_in(c: &Connection, key: &str) -> Result<Option<String>> {
    Ok(c.prepare_cached("SELECT value FROM settings WHERE key = ?1 AND value <> ''")?.query_row([key], |r| r.get(0)).optional()?)
}
fn set_in(c: &Connection, key: &str, value: &str, now: i64) -> Result<()> {
    c.prepare_cached(
        "INSERT INTO settings (key, value, updated_at) VALUES (?1, ?2, ?3)
         ON CONFLICT(key) DO UPDATE SET value = excluded.value, updated_at = MAX(excluded.updated_at, MIN(settings.updated_at, 4000000000000000) + 1)",
    )?.execute(params![key, value, now])?;
    Ok(())
}
fn ms_setting(c: &Connection, key: &str) -> Result<Option<i64>> { Ok(setting_in(c, key)?.and_then(|v| v.parse().ok())) }

impl Avex {
    /// The owner's zone (`time_zone`), UTC when unset or not a known name.
    pub fn time_zone(&self) -> Result<TimeZone> {
        Ok(self.setting(TIME_ZONE)?.and_then(|n| TimeZone::get(&n).ok()).unwrap_or(TimeZone::UTC))
    }

    /// Every coach change, oldest first.
    fn changes(&self) -> Result<Vec<CoachChange>> {
        Ok(self.conn.prepare_cached(&format!("SELECT {CHANGE_COLS} FROM coach_change WHERE deleted = 0 ORDER BY id"))?
            .query_map([], change_row)?.collect::<rusqlite::Result<_>>()?)
    }

    /// The running deload's start, when `now` is inside its week ([`wk::deload_week_end_ms`]).
    pub fn deload_running(&self, now: i64, tz: &TimeZone) -> Result<Option<i64>> {
        let from = setting_in(&self.conn, DELOAD_FROM_PROGRAM)?.filter(|v| !v.is_empty());
        Ok(ms_setting(&self.conn, DELOAD_APPLIED_AT)?.filter(|at| from.is_some() && now < wk::deload_week_end_ms(*at, tz)))
    }

    /// Everything the rules read at `now`: the snapshot (finished, tracked sessions up to now), the
    /// slots' cues and swaps, the gear, the check-ins, injuries, holidays and the coach's record.
    pub(crate) fn coach_read(&self, now: i64, tz: &TimeZone) -> Result<CoachRead> {
        let program = self.program()?;
        let gear = self.gear()?;
        let mut snap = Snapshot::new(now, tz.clone());
        snap.plate_lb = gear.plate_lb;
        snap.max_db_lb = gear.heaviest_dumbbell();
        snap.last_deload_applied_ms = ms_setting(&self.conn, DELOAD_APPLIED_AT)?.filter(|at| *at <= now);
        let mut extras = BTreeMap::new();
        if let Some(p) = &program {
            snap.held_muscles = p.params.skip_muscles.iter().chain(&p.params.light_muscles).copied().collect();
            let hardest = crate::generator::difficulty_rank(crate::program::goal_profiles::max_difficulty(&p.params.experience));
            let mut exclude: BTreeSet<String> = p.prefs.disliked.iter().cloned().collect();
            exclude.extend(p.days.iter().flat_map(|d| d.slots.iter().map(|s| s.exercise_id.clone())));
            for d in &p.days {
                let mut slots = Vec::new();
                for s in &d.slots {
                    let def = library::by_id(&s.exercise_id);
                    let (name, unit, muscle) = match def {
                        Some(d) => (d.name.to_string(), d.unit, d.muscle),
                        None => (ex_name(&s.exercise_id), library::unit_of(&s.exercise_id).unwrap_or(ExerciseUnit::Dumbbell), MuscleGroup::Core),
                    };
                    // A swap stays on the slot's muscle (a lift kept for the lower back, on those)
                    // and inside what the owner's level is handed: the whole pool once turned a
                    // front raise into a hammer curl.
                    let cands = def.map(|d| crate::generator::rank_swap_candidates(d, p.params.swap_pool(d).into_iter().filter(|c| crate::generator::difficulty_rank(c.difficulty) <= hardest).collect::<Vec<_>>().as_slice(), &exclude)
                        .into_iter().map(|c| c.id.to_string()).collect()).unwrap_or_default();
                    slots.push(SlotSnap { exercise_id: s.exercise_id.clone(), name, muscle, unit, target_sets: s.sets as i32, reps_text: s.reps.clone(), swap_candidate_ids: cands });
                    extras.entry(s.exercise_id.clone()).or_insert(SlotExtra { cue: s.cue.clone(), original_exercise_id: s.original_exercise_id.clone() });
                }
                snap.program.push(DaySnap { day_key: d.day_key.clone(), name: d.name.clone(), slots });
            }
        }
        snap.sessions = self.conn.prepare_cached(
            "SELECT started_at, finished_at, total_volume_lb, session_type, deload_marked_here, day_key FROM session
             WHERE deleted = 0 AND finished_at IS NOT NULL AND is_untracked = 0 AND finished_at <= ?1 ORDER BY started_at, id",
        )?.query_map([now], |r| Ok(SessionSnap { started_at: r.get(0)?, finished_at: r.get(1)?, total_volume_lb: r.get(2)?, session_type: r.get(3)?,
            deload_marked_here: r.get(4)?, is_untracked: false, day_key: r.get(5)? }))?.collect::<rusqlite::Result<_>>()?;
        let mut sets: BTreeMap<i64, Vec<crate::progression::ProgSet>> = BTreeMap::new();
        for row in self.conn.prepare_cached(&format!(
            "SELECT ls.logged_exercise_id, {} FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE ls.deleted = 0 AND le.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL AND s.is_untracked = 0 AND s.finished_at <= ?1
             ORDER BY ls.logged_exercise_id, ls.set_index, ls.id", super::read::SET_COLS))?
            .query_map([now], |r| Ok((r.get::<_, i64>(0)?, super::read::set_row(r, 1)?)))? {
            let (le, s) = row?;
            sets.entry(le).or_default().push(s.prog());
        }
        for row in self.conn.prepare_cached(
            "SELECT le.id, le.exercise_id, le.difficulty, le.skipped, s.started_at, s.session_type FROM logged_exercise le JOIN session s ON s.id = le.session_id
             WHERE le.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL AND s.is_untracked = 0 AND s.finished_at <= ?1
             ORDER BY s.started_at, s.id, le.order_index, le.id",
        )?.query_map([now], |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, Option<String>>(2)?, r.get::<_, bool>(3)?,
            r.get::<_, i64>(4)?, r.get::<_, String>(5)?)))? {
            let (le, id, diff, skipped, at, ty) = row?;
            snap.history.entry(id.clone()).or_default().push(Bout {
                session_started_at: at, effort: diff.as_deref().and_then(EffortRating::from_code), skipped, swapped_name: None,
                sets: sets.remove(&le).unwrap_or_default(), session_type: ty, performed_exercise_id: Some(id),
            });
        }
        snap.cardio = self.conn.prepare_cached(
            "SELECT date, type, duration_min, effort, rest_reason, hr_zone FROM cardio WHERE deleted = 0 AND date <= ?1 ORDER BY date DESC, id DESC",
        )?.query_map([now], |r| Ok(CardioSnap { date: r.get(0)?, kind: r.get(1)?, duration_min: r.get(2)?, effort: r.get(3)?, rest_reason: r.get(4)?, hr_zone: r.get(5)? }))?
            .collect::<rusqlite::Result<_>>()?;
        // Avex RS's rest-day flags: a sick or sore rest day is a rest entry with that reason (new: Kotlin's
        // coach read the reason off a cardio rest row only).
        let rest: Vec<(String, String)> = self.conn.prepare_cached("SELECT date, type FROM rest_day WHERE deleted = 0 AND type IN ('sick', 'sore')")?
            .query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        for (date, kind) in rest {
            let Ok(d) = date.parse::<Date>() else { continue };
            let at = wk::start_of_day_ms(d, tz);
            if at <= now { snap.cardio.push(CardioSnap { date: at, kind: "rest".into(), rest_reason: Some(kind), ..Default::default() }); }
        }
        snap.cardio.sort_by_key(|c| std::cmp::Reverse(c.date));
        snap.bodyweight = self.conn.prepare_cached("SELECT recorded_at, weight_lb FROM bodyweight WHERE deleted = 0 AND recorded_at <= ?1 ORDER BY recorded_at DESC")?
            .query_map([now], |r| Ok(WeighIn { recorded_at: r.get(0)?, weight_lb: r.get(1)? }))?.collect::<rusqlite::Result<_>>()?;
        // Stage 9: Health Connect's readings (none until it is granted: then every driver is as before).
        snap.health = crate::health::snap(&self.health_readings(now - crate::health::SNAP_DAYS * wk::DAY_MS, now)?);
        let checkins = self.conn.prepare_cached(
            "SELECT sleep_quality, soreness, stress, motivation, sick, sore_muscles, skipped, recorded_at FROM checkin WHERE deleted = 0 AND recorded_at <= ?1 ORDER BY recorded_at",
        )?.query_map([now], |r| Ok(CheckinSnap { sleep_quality: r.get(0)?, soreness: r.get(1)?, stress: r.get(2)?, motivation: r.get(3)?, sick: r.get(4)?,
            sore_muscles: r.get(5)?, skipped: r.get(6)?, recorded_at: r.get(7)? }))?.collect::<rusqlite::Result<_>>()?;
        let injuries = self.conn.prepare_cached("SELECT scope, target_key, cleared_at FROM injury WHERE deleted = 0 AND started_at <= ?1")?
            .query_map([now], |r| Ok(InjurySnap { scope: r.get(0)?, target_key: r.get(1)?, cleared_at: r.get::<_, Option<i64>>(2)?.filter(|c| *c <= now) }))?
            .collect::<rusqlite::Result<_>>()?;
        let vacations = self.conn.prepare_cached("SELECT start_date, end_date FROM vacation WHERE deleted = 0")?
            .query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)))?.collect::<rusqlite::Result<Vec<_>>>()?
            .into_iter().filter_map(|(a, b)| Some((a.parse().ok()?, b.parse().ok()?))).collect();
        Ok(CoachRead { snap, extras, gear, program, checkins, injuries, vacations, changes: self.changes()? })
    }

    /// The active training block, if any.
    pub fn block(&self) -> Result<Option<Block>> {
        Ok(self.conn.prepare_cached(
            "SELECT id, phase, week_index, planned_weeks, intent, started_at, last_advanced_week, ended_at FROM training_block
             WHERE deleted = 0 AND ended_at IS NULL ORDER BY id DESC LIMIT 1",
        )?.query_row([], |r| Ok(Block {
            id: r.get(0)?, phase: block::phase_from_code(&r.get::<_, String>(1)?).unwrap_or(BlockPhase::Accumulate), week_index: r.get(2)?,
            planned_weeks: r.get(3)?, intent: r.get(4)?, started_at: r.get(5)?, last_advanced_week: r.get(6)?, ended_at: r.get(7)?,
        })).optional()?)
    }

    /// The block for the Train page: "Week 2 of 5. Building volume. Deload in 3 weeks."
    pub fn block_state(&self, now: i64, tz: &TimeZone) -> Result<Option<BlockState>> {
        let running = self.deload_running(now, tz)?.is_some();
        Ok(self.block()?.map(|b| BlockState { weeks_to_deload: block::weeks_to_deload(&b), describe: block::describe(&b), purpose: block::purpose(&b), block: b, deload_running: running }))
    }

    /// The phase today's targets read: the deload while one is running, else the block's.
    pub fn day_phase(&self, now: i64, tz: &TimeZone) -> Result<Option<BlockPhase>> {
        if self.deload_running(now, tz)?.is_some() { return Ok(Some(BlockPhase::Deload)); }
        Ok(self.block()?.map(|b| b.phase))
    }

    /// The life state and readiness at `now`.
    pub fn readiness(&self, now: i64, tz: &TimeZone) -> Result<(Option<ReadinessScale>, LifeState)> {
        let c = self.coach_read(now, tz)?;
        Ok(readiness_of(&c, now, tz))
    }

    /// The fatigue table, every reading live (RS_SPEC 1.3's table and 3.1's record).
    pub fn fatigue_reading(&self, now: i64, tz: &TimeZone) -> Result<FatigueReading> {
        let c = self.coach_read(now, tz)?;
        let t = AdaptThresholds::default();
        Ok(FatigueReading { score: fatigue::fatigue(&c.snap, &t).map(|f| f.score), threshold: t.deload_score_threshold, checks: fatigue::checks(&c.snap, &t) })
    }

    /// The standing gear advice (live), and until when "Not now" keeps it quiet.
    pub fn standing_gear_advice(&self, now: i64, tz: &TimeZone) -> Result<(Option<GearAdvice>, Option<i64>)> {
        let c = self.coach_read(now, tz)?;
        let quiet = ms_setting(&self.conn, GEAR_QUIET_UNTIL)?.filter(|q| *q > now);
        Ok((gearpass::advice(&c.snap, &c.gear, &GearThresholds::default()), quiet))
    }

    /// Today's answer (RS_SPEC 1.4): train this day, rest, or take it easy, with one line of reason.
    /// The schedule's weekday names the day; without a schedule, the program's next day in turn.
    pub fn today(&self, now: i64, tz: &TimeZone) -> Result<Today> {
        let c = self.coach_read(now, tz)?;
        let (scale, life) = readiness_of(&c, now, tz);
        let t = AdaptThresholds::default();
        let today = wk::date_of(now, tz);
        let schedule = self.schedule()?;
        let idx = today.weekday().to_monday_zero_offset() as usize;
        let (next, upcoming, up_in) = match &schedule {
            Some(w) => {
                let next = Some(w[idx].as_str()).filter(|k| !k.is_empty());
                let up = (1..7).map(|d| (d, &w[(idx + d) % 7])).find(|(_, k)| !k.is_empty());
                (next.map(str::to_string), up.map(|(_, k)| k.clone()), up.map_or(0, |(d, _)| d as i64))
            }
            None => (self.next_day_in_turn(c.program.as_ref())?, None, 0),
        };
        let names: BTreeMap<String, String> = c.program.as_ref().map(|p| p.days.iter().map(|d| (d.day_key.clone(), d.name.clone())).collect()).unwrap_or_default();
        let name = |k: &str| names.get(k).cloned().unwrap_or_else(|| k.to_string());
        let target = c.program.as_ref().map(|p| p.params.days_per_week.max(1) as usize);
        let d = directive::compute(&c.snap, &DirectiveInputs {
            readiness: scale.as_ref(), life: &life, next_up_day_key: next.as_deref(), day_name: &name, trained_today: directive::trained_today(&c.snap),
            weekday_mode: schedule.is_some(), sessions_this_week: directive::sessions_since(&c.snap, wk::monday_start_ms(now, tz)), weekly_target: target,
            upcoming_day_key: upcoming.as_deref(), upcoming_in_days: up_in,
        }, &t);
        // Stage 5: the week's cardio laid over the answer (Kotlin `DirectiveRepository`): a weekday
        // schedule reads its layout; sequence mode answers day by day.
        let week = self.conditioning_week_in(&c, &life, now, tz)?;
        let weekday_mode = schedule.is_some();
        let day_by_day = (!weekday_mode && week.target_minutes > 0).then(|| {
            let yesterday = wk::plus_days(today, -1);
            let lifted_yesterday = c.snap.sessions.iter().any(|x| x.finished_at.is_some() && !x.is_untracked && wk::date_of(x.started_at, tz) == yesterday);
            let lifts_left = target.unwrap_or(0) as i64 - directive::sessions_since(&c.snap, wk::monday_start_ms(now, tz)) as i64;
            let resting = life.sick || life.layoff.as_ref().is_some_and(|l| l.away);
            let owed = week.owed_minutes();
            directive::DayByDay {
                lifted_yesterday,
                week_has_room: (7 - idx as i64) > lifts_left.max(0),
                cardio: (!(resting || week.done_today || owed < crate::cardio::plan::MIN_SESSION))
                    .then(|| crate::cardio::plan::steady(&week.profile, owed.min(crate::cardio::plan::TYPICAL_SESSION), week.phase)),
                next_day_name: d.day_key.as_deref().map(name),
            }
        });
        let d = directive::with_week(d, week.today.as_ref(), week.today_is_cardio_day, day_by_day.as_ref());
        let deload_note = (self.deload_running(now, tz)?.is_some() && d.kind == directive::Kind::Train)
            .then(|| "Deload week: the same lifts with fewer sets, each a rep or two short of last time.".to_string());
        Ok(Today { directive: d, readiness: scale, life, deload_note })
    }

    /// The program day after the one last trained, in the program's order (sequence mode).
    fn next_day_in_turn(&self, p: Option<&Program>) -> Result<Option<String>> {
        let Some(p) = p else { return Ok(None) };
        let last: Option<String> = self.conn.prepare_cached("SELECT day_key FROM session WHERE deleted = 0 AND finished_at IS NOT NULL ORDER BY started_at DESC LIMIT 1")?
            .query_row([], |r| r.get(0)).optional()?;
        let i = last.and_then(|l| p.days.iter().position(|d| d.day_key == l)).map_or(0, |i| (i + 1) % p.days.len().max(1));
        Ok(p.days.get(i).map(|d| d.day_key.clone()))
    }

    /// The calls the rules make at `now`, written nowhere (the real-backup comparison): Kotlin's
    /// ladder when `kotlin`, else the gear ladder. Inputs are rebuilt from the record as the pass
    /// builds them, with the block phase given (Kotlin's block is not replayed).
    pub fn coach_calls_at(&self, now: i64, tz: &TimeZone, phase: Option<BlockPhase>, kotlin: bool) -> Result<planner::PassResult> {
        let c = self.coach_read(now, tz)?;
        let t = AdaptThresholds::default();
        let before: Vec<Change> = c.changes.iter().filter(|d| d.applied_at.is_some_and(|a| a < now)).map(CoachChange::watch).collect();
        let program = c.program.as_ref();
        let inputs = PassInputs {
            experience: program.map_or("intermediate".into(), |p| p.params.experience.clone()),
            sessions_target: program.map_or(0, |p| p.params.days_per_week.max(0) as usize),
            locked_exercise_ids: program.map(|p| p.days.iter().flat_map(|d| &d.slots).filter(|s| s.locked).map(|s| s.exercise_id.clone()).collect()).unwrap_or_default(),
            volume_net_by_muscle: watch::volume_bias(&before),
            declined_structural: watch::declined(&before),
            block_phase: phase,
            peak_keeps_sets: true,
            ..Default::default()
        };
        Ok(if kotlin { planner::evaluate(&c.snap, &inputs, &t) } else { gearpass::run(&c.snap, &inputs, &t, &c.gear, &GearThresholds::default(), &c.extras) })
    }

    // ── The check-in and the rest-day flags ──────────────────────────────────

    /// The morning check-in for `date`: one per date, a second replaces the first.
    pub fn log_checkin(&mut self, date: Date, c: &CheckinInput, now: i64) -> Result<()> {
        for v in [c.sleep_quality, c.soreness, c.stress, c.motivation].into_iter().flatten() {
            if !(1..=5).contains(&v) { return invalid("A check-in answer is 1 to 5"); }
        }
        let muscles = c.sore_muscles.iter().map(|m| m.code()).collect::<Vec<_>>().join(",");
        self.conn.prepare_cached(&format!(
            "INSERT INTO checkin (uid, date, sleep_quality, soreness, stress, motivation, sick, sore_muscles, skipped, recorded_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?10)
             ON CONFLICT(date) DO UPDATE SET sleep_quality = excluded.sleep_quality, soreness = excluded.soreness, stress = excluded.stress,
               motivation = excluded.motivation, sick = excluded.sick, sore_muscles = excluded.sore_muscles, skipped = excluded.skipped,
               recorded_at = excluded.recorded_at, deleted = 0, {}", stamp("excluded.updated_at")))?
            .execute(params![format!("ci:{date}"), date.to_string(), c.sleep_quality, c.soreness, c.stress, c.motivation, c.sick, muscles, c.skipped, now])?;
        Ok(())
    }

    /// What saving these answers as `date`'s check-in would do to today, without saving them: the
    /// store's own readiness at `now` with this check-in in place of the date's (Kotlin's sheet
    /// spoke only for the answers; this is the whole of today's readiness, as the targets read it).
    pub fn checkin_preview(&self, date: Date, c: &CheckinInput, now: i64, tz: &TimeZone) -> Result<CheckinPreview> {
        let mut r = self.coach_read(now, tz)?;
        r.checkins.retain(|x| wk::date_of(x.recorded_at, tz) != date);
        r.checkins.push(CheckinSnap { sleep_quality: c.sleep_quality, soreness: c.soreness, stress: c.stress, motivation: c.motivation, sick: c.sick,
            sore_muscles: c.sore_muscles.iter().map(|m| m.code()).collect::<Vec<_>>().join(","), skipped: c.skipped, recorded_at: now });
        let (scale, life) = readiness_of(&r, now, tz);
        let percent = scale.as_ref().map_or(0, |s| s.percent);
        Ok(CheckinPreview { percent, line: checkin_line(percent, life.sick), reason: scale.map(|s| s.reason).unwrap_or_default() })
    }

    /// The check-in of `date`, if one was logged.
    pub fn checkin(&self, date: Date) -> Result<Option<(CheckinInput, i64)>> {
        Ok(self.conn.prepare_cached(
            "SELECT sleep_quality, soreness, stress, motivation, sick, sore_muscles, skipped, recorded_at FROM checkin WHERE date = ?1 AND deleted = 0",
        )?.query_row([date.to_string()], |r| Ok((CheckinInput {
            sleep_quality: r.get(0)?, soreness: r.get(1)?, stress: r.get(2)?, motivation: r.get(3)?, sick: r.get(4)?,
            sore_muscles: r.get::<_, String>(5)?.split(',').filter_map(|m| MuscleGroup::from_code(m.trim())).collect(), skipped: r.get(6)?,
        }, r.get(7)?))).optional()?)
    }

    /// Flags `date` a rest day: `planned`, `travel`, `sick` or `sore` (the last two feed the fatigue
    /// read and, for sick, the life state). One per date; a second replaces the first.
    pub fn set_rest_day(&mut self, date: Date, kind: &str, now: i64) -> Result<()> {
        if !matches!(kind, "planned" | "travel" | "sick" | "sore") { return invalid(format!("{kind} is not a rest-day kind")); }
        self.conn.prepare_cached(&format!(
            "INSERT INTO rest_day (uid, date, type, updated_at) VALUES (?1, ?2, ?3, ?4)
             ON CONFLICT(date) DO UPDATE SET type = excluded.type, deleted = 0, {}", stamp("excluded.updated_at")))?
            .execute(params![format!("rd:{date}"), date.to_string(), kind, now])?;
        Ok(())
    }

    /// Clears the rest-day flag of `date`.
    pub fn clear_rest_day(&mut self, date: Date, now: i64) -> Result<()> {
        self.conn.prepare_cached(&format!("UPDATE rest_day SET deleted = 1, {} WHERE date = ?2 AND deleted = 0", stamp("?1")))?
            .execute(params![now, date.to_string()])?;
        Ok(())
    }

    // ── The reads of the record ──────────────────────────────────────────────

    /// The pass of the week holding `now`, with its changes; `None` before it has run.
    pub fn coach_week(&self, now: i64, tz: &TimeZone) -> Result<Option<WeekReport>> {
        let id = wk::week_id_at(now, tz);
        Ok(self.coach_record(Some(&id), 1)?.into_iter().find(|w| w.week_id == id))
    }

    /// The record: every week's pass with its changes and their outcomes, newest first, `limit`
    /// weeks starting at `from_week` (inclusive) and going back; `None` starts at the newest.
    pub fn coach_record(&self, from_week: Option<&str>, limit: usize) -> Result<Vec<WeekReport>> {
        #[allow(clippy::type_complexity)]
        let rows: Vec<(String, i64, String, Option<String>, Option<String>)> = self.conn.prepare_cached(
            "SELECT week_id, ran_at, status, hold_reason, report FROM coach_pass WHERE deleted = 0 AND week_id <= ?1 ORDER BY week_id DESC LIMIT ?2",
        )?.query_map(params![from_week.unwrap_or("9999-W99"), limit as i64], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?)))?
            .collect::<rusqlite::Result<_>>()?;
        let mut out = Vec::new();
        for (week_id, ran_at, status, hold_reason, report) in rows {
            let changes = self.conn.prepare_cached(&format!("SELECT {CHANGE_COLS} FROM coach_change WHERE deleted = 0 AND week_id = ?1 ORDER BY id"))?
                .query_map([&week_id], change_row)?.collect::<rusqlite::Result<_>>()?;
            out.push(WeekReport { week_id, ran_at, status, hold_reason, report: report.and_then(|r| serde_json::from_str(&r).ok()).unwrap_or(Value::Null), changes });
        }
        Ok(out)
    }

    /// One change.
    pub fn coach_change(&self, id: i64) -> Result<Option<CoachChange>> {
        Ok(self.conn.prepare_cached(&format!("SELECT {CHANGE_COLS} FROM coach_change WHERE id = ?1 AND deleted = 0"))?.query_row([id], change_row).optional()?)
    }

    // ── The weekly pass ──────────────────────────────────────────────────────

    /// Runs the week's pass at `now` (RS_SPEC 1.3), once per ISO week: in one transaction it
    /// restores a deload whose week is over, judges the changes whose 14 days are up, advances the
    /// block (starting one when none runs, and serving its deload week), runs the rules on the
    /// owner's gear, applies every surviving change to the program's slots with its evidence and its
    /// undo, records the gear advice, and writes the pass with its report. A second run in the week
    /// changes nothing, except Kotlin's one exception: a learning hold whose session count is stale.
    pub fn run_weekly_pass(&mut self, now: i64, tz: &TimeZone) -> Result<PassOutcome> {
        let week_id = wk::week_id_at(now, tz);
        let tx = self.conn.unchecked_transaction()?;
        let existing: Option<(String, Option<String>)> = tx.prepare_cached("SELECT status, hold_reason FROM coach_pass WHERE week_id = ?1 AND deleted = 0")?
            .query_row([&week_id], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
        if let Some((status, hold)) = &existing {
            let count: i64 = tx.prepare_cached("SELECT COUNT(*) FROM session WHERE deleted = 0 AND finished_at IS NOT NULL AND is_untracked = 0 AND finished_at <= ?1")?
                .query_row([now], |r| r.get(0))?;
            let quoted = hold.as_deref().filter(|h| planner::is_learning_hold(Some(h)))
                .and_then(|h| h.split(". ").nth(1)).and_then(|t| t.split(' ').next()).and_then(|n| n.parse::<i64>().ok());
            let changes: i64 = tx.prepare_cached("SELECT COUNT(*) FROM coach_change WHERE week_id = ?1 AND deleted = 0")?.query_row([&week_id], |r| r.get(0))?;
            let stale = status == "hold" && quoted.is_some_and(|q| q != count) && changes == 0;
            if !stale {
                drop(tx);
                let report = self.coach_record(Some(&week_id), 1)?.into_iter().next().ok_or_else(|| AvexError::NotFound(week_id.clone()))?;
                return Ok(PassOutcome { already_ran: true, report, verdicts: Vec::new() });
            }
            tx.execute("DELETE FROM coach_pass WHERE week_id = ?1", [&week_id])?;
        }
        let t = AdaptThresholds::default();
        let gt = GearThresholds::default();

        // A deload whose week is over goes back to the program it replaced, then a body part left
        // out for one week comes back (in that order: a deload may have replaced that week's plan).
        self.restore_deload_if_due(&tx, now, tz)?;
        self.restore_week_skip_in(&tx, now, tz)?;

        // The block: started when none runs, advanced to this week, its deload served on entry.
        let c0 = self.coach_read(now, tz)?;
        let score0 = fatigue::fatigue(&c0.snap, &t).map_or(0, |f| f.score);
        let trained: BTreeSet<Date> = c0.snap.sessions.iter().map(|s| wk::monday_of(wk::date_of(s.started_at, tz))).collect();
        let before = match self.block()? {
            Some(b) => b,
            None => self.insert_block(&tx, &block::start(now, &week_id, block::DEFAULT_WEEKS, block::DEFAULT_INTENT), now)?,
        };
        let mut after = block::advance(&before, &week_id, now, score0, &t, &|d| trained.contains(&d));
        let mut served_deload = None;
        if after != before {
            self.update_block(&tx, &after, now)?;
            if block::enters_deload(&before, &after) && self.deload_running(now, tz)?.is_none() {
                served_deload = self.serve_deload(&tx, now)?;
            }
        }
        if !after.is_active() {
            after = self.insert_block(&tx, &block::start(now, &week_id, block::DEFAULT_WEEKS, block::DEFAULT_INTENT), now)?;
        }

        // The watch: verdicts on what is due.
        let c = self.coach_read(now, tz)?;
        let (_, life) = readiness_of(&c, now, tz);
        let pending: Vec<Change> = c.changes.iter().filter(|d| d.status == "applied" && d.outcome == watch::PENDING && d.kind != "gear_advice").map(CoachChange::watch).collect();
        let verdicts = watch::evaluate(&pending, &c.snap, &t, &life);
        for v in &verdicts {
            tx.prepare_cached(&format!("UPDATE coach_change SET outcome = ?1, outcome_at = ?2, {} WHERE id = ?3", stamp("?2")))?.execute(params![v.outcome, now, v.change_id])?;
        }
        let all: Vec<Change> = self.changes()?.iter().map(CoachChange::watch).collect();
        let failed: Vec<Change> = all.iter().filter(|d| d.status == "applied" && d.outcome == watch::FAILED).cloned().collect();
        let reason = |d: &Change| verdicts.iter().find(|v| v.change_id == d.id).and_then(|v| v.reason.clone()).unwrap_or_else(|| watch::default_revert_reason(d));
        let reverts = watch::revert_proposals(&failed, &reason);

        // The inputs, as Kotlin's repository derives them (one mode: no trust ladder).
        let muscle_of = |id: &str| c.snap.program.iter().flat_map(|d| &d.slots).find(|s| s.exercise_id == id).map(|s| s.muscle);
        let program = c.program.as_ref();
        let mut locked: BTreeSet<String> = program.map(|p| p.days.iter().flat_map(|d| &d.slots).filter(|s| s.locked).map(|s| s.exercise_id.clone()).collect()).unwrap_or_default();
        locked.extend(reverts.iter().map(|r| r.target_key.clone()));
        let inputs = PassInputs {
            experience: program.map_or("intermediate".into(), |p| p.params.experience.clone()),
            sessions_target: program.map_or(0, |p| p.params.days_per_week.max(0) as usize),
            locked_exercise_ids: locked,
            volume_locked_muscles: watch::volume_locked(&pending, &verdicts, &muscle_of),
            volume_net_by_muscle: watch::volume_bias(&all),
            revert_proposals: reverts,
            declined_structural: watch::declined(&all),
            block_phase: Some(after.phase),
            peak_keeps_sets: true,
        };

        let on_holiday = c.vacations.iter().any(|(a, b)| { let d = wk::date_of(now, tz); *a <= d && d <= *b });
        let result = if on_holiday {
            planner::PassResult { status: PassStatus::Hold, hold_reason: Some("On holiday. The coach is paused until you're back.".into()), decisions: Vec::new() }
        } else {
            gearpass::run(&c.snap, &inputs, &t, &c.gear, &gt, &c.extras)
        };
        let f = fatigue::fatigue(&c.snap, &t);
        let mut written = Vec::new();
        for d in &result.decisions {
            if let Some(id) = self.apply_decision(&tx, &week_id, d, &c, f.as_ref(), now, tz)? { written.push(id); }
        }
        if let Some(program_id) = &served_deload {
            // The block's deload served on entry is this week's change too (Kotlin served it in
            // BlockRepository and the pass then held; here it is recorded so it can be undone).
            let d = planner::deload_decision("Scheduled deload: the block's build weeks are done, and this is the week that turns them into adaptation.".into());
            written.push(self.insert_change(&tx, &week_id, &d, &evidence_for(&d, &c, f.as_ref()), "applied", Some(&json!({"program_uid": program_id}).to_string()), now)?);
        }
        // The gear advice: a change of its own, outside the cap, while not quieted.
        let quiet = ms_setting(&tx, GEAR_QUIET_UNTIL)?.is_some_and(|q| q > now);
        let advice = gearpass::advice(&c.snap, &c.gear, &gt);
        if let (Some(a), false) = (&advice, quiet || on_holiday) {
            let payload = a.size_lb.map_or("stack".to_string(), crate::units::trim_decimal);
            let open: bool = tx.prepare_cached("SELECT COUNT(*) FROM coach_change WHERE type = 'gear_advice' AND status = 'proposed' AND payload = ?1 AND deleted = 0")?
                .query_row([&payload], |r| r.get::<_, i64>(0))? > 0;
            if !open {
                let d = Decision { kind: "gear_advice".into(), target_key: "gear".into(), target_name: "Gear".into(),
                    summary: a.size_lb.map_or("The stack is outgrown".into(), |s| format!("Buy {} lb dumbbells", crate::units::trim_decimal(s))),
                    reason: a.text.clone(), day_key: String::new(), payload: Some(payload) };
                let ev = json!({"kind": "gear_advice", "reason": a.text, "advice": {"size_lb": a.size_lb, "unchanged": a.unchanged,
                    "lifts": a.lifts.iter().map(|(n, at, reps, pred)| json!({"name": n, "at_lb": at, "reps": reps, "predicted_reps": pred})).collect::<Vec<_>>()}});
                written.push(self.insert_change(&tx, &week_id, &d, &ev, "proposed", None, now)?);
            }
        }

        // The pass and its report.
        let has_deload = result.decisions.iter().any(|d| d.kind == "deload") || served_deload.is_some();
        let rv = review::assemble(&c.snap, wk::monday_start_ms(now, tz), inputs.sessions_target, has_deload, Some(&after), &t);
        let status = if result.decisions.is_empty() && served_deload.is_none() { "hold" } else { "applied" };
        let report = json!({
            "review": rv,
            "fatigue": {"score": f.as_ref().map(|f| f.score), "threshold": t.deload_score_threshold,
                        "checks": fatigue::checks(&c.snap, &t)},
            "block": {"phase": block::phase_code(after.phase), "week_index": after.week_index, "planned_weeks": after.planned_weeks,
                      "describe": block::describe(&after)},
            "verdicts": verdicts.iter().map(|v| json!({"change": v.change_id, "outcome": v.outcome, "reason": v.reason})).collect::<Vec<_>>(),
            "cardio": cardio_report(self.conditioning_week_in(&c, &readiness_of(&c, now, tz).1, now, tz)?, rv.cardio_minutes_last_week,
                &self.cardio_between(now - 120 * DAY_MS, now + 1)?, &c, now),
        });
        tx.prepare_cached("INSERT INTO coach_pass (uid, week_id, ran_at, status, hold_reason, report, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?3)
                           ON CONFLICT(uid) DO UPDATE SET ran_at = excluded.ran_at, status = excluded.status, hold_reason = excluded.hold_reason,
                           report = excluded.report, deleted = 0, updated_at = MAX(excluded.updated_at, coach_pass.updated_at + 1)")?
            .execute(params![format!("pass:{week_id}"), week_id, now, status, result.hold_reason, report.to_string()])?;
        tx.commit()?;
        let report = self.coach_record(Some(&week_id), 1)?.into_iter().next().ok_or_else(|| AvexError::NotFound(week_id.clone()))?;
        Ok(PassOutcome { already_ran: false, report, verdicts })
    }

    fn insert_block(&self, c: &Connection, b: &Block, now: i64) -> Result<Block> {
        c.prepare_cached("INSERT INTO training_block (uid, phase, week_index, planned_weeks, intent, started_at, last_advanced_week, ended_at, updated_at)
                          VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)")?
            .execute(params![new_uid(), block::phase_code(b.phase), b.week_index, b.planned_weeks, b.intent, b.started_at, b.last_advanced_week, b.ended_at, now])?;
        Ok(Block { id: c.last_insert_rowid(), ..b.clone() })
    }

    fn update_block(&self, c: &Connection, b: &Block, now: i64) -> Result<()> {
        c.prepare_cached(&format!("UPDATE training_block SET phase = ?1, week_index = ?2, last_advanced_week = ?3, ended_at = ?4, {} WHERE id = ?6", stamp("?5")))?
            .execute(params![block::phase_code(b.phase), b.week_index, b.last_advanced_week, b.ended_at, now, b.id])?;
        Ok(())
    }

    /// The deload week (RS_SPEC 1.1): the active program made again at deload volume. The
    /// generator runs with the program's stored seed and inputs and `deload` set (55% of the sets,
    /// one allowed per slot), and each slot takes its deload set count from the generator's slot at
    /// the same day and place when that is the same lift; otherwise (a program not made by this
    /// generator, an imported one, a slot the coach or the owner changed the lift of) it takes
    /// `max(1, round(sets × 0.55))`, never more than it had. Everything else of the slot (its lift,
    /// range, cue, swap and lock) and the days (their keys, which the schedule names) are copied as
    /// they are. The program it replaced is kept, untouched, and comes back at the end of the week
    /// ([`Self::restore_deload_if_due`]). Returns the replaced program's uid.
    fn serve_deload(&self, c: &Connection, now: i64) -> Result<Option<String>> {
        let Some(p) = self.program()? else { return Ok(None) };
        let gear = self.gear()?;
        let mut params = p.params.clone();
        params.deload = true;
        let generated = crate::generator::generate(&params, &gear, &p.prefs, p.seed);
        c.prepare_cached(&format!("UPDATE program SET active = 0, {} WHERE active = 1", stamp("?1")))?.execute([now])?;
        c.prepare_cached(
            "INSERT INTO program (uid, created_at, seed, days_per_week, goal, experience, emphasis, session_minutes, deload, params, active, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, 1, ?9, 1, ?2)",
        )?.execute(params![new_uid(), now, p.seed, params.days_per_week, params.goal, params.experience, params.emphasis, params.session_minutes,
            super::read::params_json(&params, &p.prefs).to_string()])?;
        let program = c.last_insert_rowid();
        for d in &p.days {
            c.prepare_cached("INSERT INTO program_day (uid, program_id, day_key, position, name, word, accent_hex, archetype, weekday, updated_at)
                              VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)")?
                .execute(params![new_uid(), program, d.day_key, d.position, d.name, d.word, d.accent_hex, d.archetype, d.weekday, now])?;
            let day = c.last_insert_rowid();
            let gen_day = generated.iter().find(|g| g.key == d.day_key);
            for (j, s) in d.slots.iter().enumerate() {
                let plan_pick = s.original_exercise_id.as_deref().unwrap_or(&s.exercise_id);
                let sets = gen_day.and_then(|g| g.exercises.get(j)).filter(|e| e.lib_id == plan_pick).map(|e| e.sets)
                    .unwrap_or_else(|| ((s.sets as f64 * crate::generator::DELOAD_FACTOR).round() as u32).max(1))
                    .min(s.sets);
                c.prepare_cached("INSERT INTO program_slot (uid, day_id, slot_key, position, exercise_id, sets, reps, source, locked, cue, original_exercise_id, updated_at)
                                  VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)")?
                    .execute(params![new_uid(), day, s.slot_key, s.position, s.exercise_id, sets, s.reps, s.source, s.locked, s.cue, s.original_exercise_id, now])?;
            }
        }
        set_in(c, DELOAD_APPLIED_AT, &now.to_string(), now)?;
        // By uid (RS_SYNC.md: no local id in a synced value), so another copy restores the same one.
        set_in(c, DELOAD_FROM_PROGRAM, &p.uid, now)?;
        Ok(Some(p.uid))
    }

    /// Puts back the program a deload replaced once its week is over (Kotlin `restoreAfterDeload`,
    /// which regenerated from the seed; here the replaced program itself comes back, its slots as
    /// they were). Returns whether it restored.
    pub fn restore_deload(&mut self, now: i64, tz: &TimeZone) -> Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let done = self.restore_deload_if_due(&tx, now, tz)?;
        tx.commit()?;
        Ok(done)
    }

    fn restore_deload_if_due(&self, c: &Connection, now: i64, tz: &TimeZone) -> Result<bool> {
        let Some(from) = program_from_setting(c, setting_in(c, DELOAD_FROM_PROGRAM)?.as_deref())? else { return Ok(false) };
        let Some(at) = ms_setting(c, DELOAD_APPLIED_AT)? else { return Ok(false) };
        if now < wk::deload_week_end_ms(at, tz) { return Ok(false); }
        self.reactivate(c, from, now)?;
        set_in(c, DELOAD_FROM_PROGRAM, "", now)?;
        Ok(true)
    }

    pub(super) fn reactivate(&self, c: &Connection, program: i64, now: i64) -> Result<()> {
        c.prepare_cached(&format!("UPDATE program SET active = 0, {} WHERE active = 1 AND id != ?2", stamp("?1")))?.execute(params![now, program])?;
        c.prepare_cached(&format!("UPDATE program SET active = 1, {} WHERE id = ?2 AND active = 0", stamp("?1")))?.execute(params![now, program])?;
        Ok(())
    }

    #[allow(clippy::too_many_arguments)]
    fn insert_change(&self, c: &Connection, week_id: &str, d: &Decision, evidence: &Value, status: &str, undo: Option<&str>, now: i64) -> Result<i64> {
        let applied = (status == "applied").then_some(now);
        let watched = d.kind != "gear_advice" && d.kind != "revert";
        let uid = change_uid(c, week_id, d)?;
        c.prepare_cached(
            "INSERT INTO coach_change (uid, week_id, scope, scope_key, type, target_key, target_name, day_key, summary, reason, evidence, payload, status,
                                       applied_at, watch_until, outcome, undo_data, updated_at, lesson_id)
             VALUES (?1, ?2, 'week', ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, 'pending', ?14, ?15, ?16)",
        )?.execute(params![uid, week_id, d.kind, d.target_key, d.target_name, d.day_key, d.summary, d.reason, evidence.to_string(), d.payload,
            status, applied, applied.filter(|_| watched).map(|a| a + watch::WINDOW_DAYS * DAY_MS), undo, now, crate::academy::lesson_for_change(&d.kind)])?;
        Ok(c.last_insert_rowid())
    }

    /// Applies one surviving call; `None` when there was nothing to change (the slot is gone or
    /// already holds the value, Kotlin's "retire unperformed").
    #[allow(clippy::too_many_arguments)]
    fn apply_decision(&self, c: &Connection, week_id: &str, d: &Decision, r: &CoachRead, f: Option<&fatigue::FatigueAssessment>, now: i64, tz: &TimeZone) -> Result<Option<i64>> {
        let ev = evidence_for(d, r, f);
        match d.kind.as_str() {
            "deload" => {
                if self.deload_running(now, tz)?.is_some() { return Ok(None); }
                let Some(from) = self.serve_deload(c, now)? else { return Ok(None) };
                Ok(Some(self.insert_change(c, week_id, d, &ev, "applied", Some(&json!({"program_uid": from}).to_string()), now)?))
            }
            "revert" => {
                // The watch names the change by its local id; the row keeps its uid, so the
                // reference reads the same on every copy.
                let Some(orig) = change_from_payload(c, d.payload.as_deref())? else { return Ok(None) };
                let orig_uid: String = c.prepare_cached("SELECT uid FROM coach_change WHERE id = ?1")?.query_row([orig], |r| r.get(0))?;
                let status = if self.undo_in(c, orig, now, true)? { "applied" } else { "skipped" };
                let d = Decision { payload: Some(orig_uid), ..d.clone() };
                Ok(Some(self.insert_change(c, week_id, &d, &ev, status, None, now)?))
            }
            k if SLOT_KINDS.contains(&k) => {
                let Some(p) = self.program()? else { return Ok(None) };
                // A swap moves the lift on every day it is on (Kotlin keyed swaps by lift); the rest act on the day's slot.
                let by_lift = matches!(k, "swap" | "harder_variant");
                // Two stalled lifts can be offered the same replacement in one pass: the second is dropped.
                if by_lift && p.days.iter().flat_map(|x| &x.slots).any(|s| Some(&s.exercise_id) == d.payload.as_ref()) { return Ok(None); }
                let slots: Vec<&ProgramSlot> = p.days.iter().filter(|x| by_lift || x.day_key == d.day_key).flat_map(|x| &x.slots)
                    .filter(|s| s.exercise_id == d.target_key && !s.locked).collect();
                let mut before = Vec::new();
                for s in &slots {
                    let uid: String = c.prepare_cached("SELECT uid FROM program_slot WHERE id = ?1")?.query_row([s.id], |r| r.get(0))?;
                    let payload = d.payload.clone().unwrap_or_default();
                    let (ex, orig, sets, reps, cue) = match k {
                        "swap" | "harder_variant" => (payload.clone(), s.original_exercise_id.clone().or(Some(s.exercise_id.clone())), s.sets, s.reps.clone(), s.cue.clone()),
                        "rep_shift" | "band_up" => (s.exercise_id.clone(), s.original_exercise_id.clone(), s.sets, payload.clone(), s.cue.clone()),
                        "tempo" => (s.exercise_id.clone(), s.original_exercise_id.clone(), s.sets, s.reps.clone(), payload.clone()),
                        _ => {
                            let delta = if k == "volume_up" { 1 } else { -1 };
                            let n = (s.sets as i32 + delta).clamp(1, planner::MAX_SLOT_SETS) as u32;
                            (s.exercise_id.clone(), s.original_exercise_id.clone(), n, s.reps.clone(), s.cue.clone())
                        }
                    };
                    if ex == s.exercise_id && sets == s.sets && reps == s.reps && cue == s.cue { continue; }
                    before.push(slot_json(s, &uid));
                    c.prepare_cached(&format!("UPDATE program_slot SET exercise_id = ?1, original_exercise_id = ?2, sets = ?3, reps = ?4, cue = ?5, source = 'coach', {}
                                               WHERE id = ?7", stamp("?6")))?
                        .execute(params![ex, orig, sets, reps, cue, now, s.id])?;
                }
                if before.is_empty() { return Ok(None); }
                Ok(Some(self.insert_change(c, week_id, d, &ev, "applied", Some(&json!({"slots": before}).to_string()), now)?))
            }
            _ => Ok(None),
        }
    }

    /// Undoes a change: puts back exactly what it did (RS_PLAN, one mode: every change can be
    /// undone). A slot change restores each slot's lift, swap, sets, reps, cue, source and lock as
    /// they were; a deload brings back the program it replaced. Refused, as Kotlin refuses it, when a
    /// newer applied change holds one of the same slots (undo that first), when a slot left the
    /// active program, or when the owner has since kept a slot as theirs. A put-back and the gear
    /// advice are not undone. Marks the change reverted with a failed outcome (Kotlin's
    /// `markReverted`). Returns whether it ran.
    pub fn undo_coach_change(&mut self, id: i64, now: i64) -> Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let done = self.undo_in(&tx, id, now, false)?;
        tx.commit()?;
        Ok(done)
    }

    fn undo_in(&self, c: &Connection, id: i64, now: i64, _corrective: bool) -> Result<bool> {
        let Some(d) = c.prepare_cached(&format!("SELECT {CHANGE_COLS} FROM coach_change WHERE id = ?1 AND deleted = 0"))?.query_row([id], change_row).optional()? else {
            return Ok(false);
        };
        if d.status != "applied" { return Ok(false); }
        let mut undo: Value = d.undo_data.as_deref().and_then(|u| serde_json::from_str(u).ok()).unwrap_or(Value::Null);
        // What the change put in place, kept for a redo (`redo_coach_change`).
        let redo: Value;
        if d.kind == "deload" {
            let Some(from) = program_in(c, &undo)? else { return Ok(false) };
            let running: Option<String> = c.prepare_cached("SELECT uid FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1")?
                .query_row([], |r| r.get(0)).optional()?;
            redo = json!({"program_uid": running});
            self.reactivate(c, from, now)?;
            set_in(c, DELOAD_FROM_PROGRAM, "", now)?;
        } else if SLOT_KINDS.contains(&d.kind.as_str()) {
            let Some(slots) = undo.get("slots").and_then(Value::as_array) else { return Ok(false) };
            let uids: BTreeSet<&str> = slots.iter().filter_map(|s| s.get("uid")?.as_str()).collect();
            // Per-slot LIFO: a newer applied change on one of these slots owns it now.
            let newer: Vec<String> = c.prepare_cached("SELECT undo_data FROM coach_change WHERE id > ?1 AND status = 'applied' AND deleted = 0 AND undo_data IS NOT NULL")?
                .query_map([id], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
            if newer.iter().filter_map(|u| serde_json::from_str::<Value>(u).ok()).any(|v| v.get("slots").and_then(Value::as_array)
                .is_some_and(|a| a.iter().any(|s| s.get("uid").and_then(Value::as_str).is_some_and(|u| uids.contains(u))))) { return Ok(false); }
            for s in slots {
                let uid = s.get("uid").and_then(Value::as_str).unwrap_or_default();
                let live: Option<bool> = c.prepare_cached(
                    "SELECT ps.locked FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
                     WHERE ps.uid = ?1 AND ps.deleted = 0 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1)")?.query_row([uid], |r| r.get(0)).optional()?;
                match live {
                    None => return Ok(false),
                    Some(true) if !s.get("locked").and_then(Value::as_bool).unwrap_or(false) => return Ok(false),
                    _ => {}
                }
            }
            let mut after = Vec::new();
            for s in slots {
                let uid = s.get("uid").and_then(Value::as_str).unwrap_or_default();
                after.push(slot_now(c, uid)?);
            }
            for s in slots { write_slot(c, s, now)?; }
            redo = json!({"slots": after});
        } else {
            return Ok(false);
        }
        if let Value::Object(m) = &mut undo {
            m.insert("redo".into(), json!({"put": redo, "outcome": d.outcome, "outcome_at": d.outcome_at}));
        }
        c.prepare_cached(&format!("UPDATE coach_change SET status = 'reverted', outcome = CASE WHEN outcome = 'pending' THEN 'failed' ELSE outcome END,
                                   outcome_at = IFNULL(outcome_at, ?1), undo_data = ?3, {} WHERE id = ?2", stamp("?1")))?.execute(params![now, id, undo.to_string()])?;
        Ok(true)
    }

    /// Puts back a change the owner undid (the Undo snackbar's "Put it back"): the slots (or the
    /// deload program) as the change left them, its status `applied` and its watch as it was. Refused
    /// (false) when the change was not undone by the owner, when a newer applied change holds one of
    /// its slots, when a slot left the active program or changed since the undo, or, for a deload,
    /// when its week is over.
    pub fn redo_coach_change(&mut self, id: i64, now: i64, tz: &TimeZone) -> Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let done = self.redo_in(&tx, id, now, tz)?;
        tx.commit()?;
        Ok(done)
    }

    /// Whether [`Self::redo_coach_change`] would run now (the snackbar offers it only then).
    pub fn can_redo_coach_change(&self, id: i64, now: i64, tz: &TimeZone) -> Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let ok = self.redo_in(&tx, id, now, tz)?;
        drop(tx);
        Ok(ok)
    }

    fn redo_in(&self, c: &Connection, id: i64, now: i64, tz: &TimeZone) -> Result<bool> {
        let Some(d) = c.prepare_cached(&format!("SELECT {CHANGE_COLS} FROM coach_change WHERE id = ?1 AND deleted = 0"))?.query_row([id], change_row).optional()? else {
            return Ok(false);
        };
        if d.status != "reverted" { return Ok(false); }
        let mut undo: Value = d.undo_data.as_deref().and_then(|u| serde_json::from_str(u).ok()).unwrap_or(Value::Null);
        let Some(redo) = undo.get("redo").cloned() else { return Ok(false) };
        // A put-back of this change (a `revert` row naming it) was the coach's, not the owner's: not redone.
        let put_back: i64 = c.prepare_cached("SELECT COUNT(*) FROM coach_change WHERE type = 'revert' AND payload IN (?1, (SELECT uid FROM coach_change WHERE id = ?2)) AND deleted = 0")?
            .query_row(params![id.to_string(), id], |r| r.get(0))?;
        if put_back > 0 { return Ok(false); }
        if d.kind == "deload" {
            let Some(program) = program_in(c, &redo["put"])? else { return Ok(false) };
            let Some(at) = ms_setting(c, DELOAD_APPLIED_AT)? else { return Ok(false) };
            if now >= wk::deload_week_end_ms(at, tz) { return Ok(false); }
            let from = match program_in(c, &undo)? {
                Some(id) => c.prepare_cached("SELECT uid FROM program WHERE id = ?1")?.query_row([id], |r| r.get::<_, String>(0)).optional()?.unwrap_or_default(),
                None => String::new(),
            };
            self.reactivate(c, program, now)?;
            set_in(c, DELOAD_FROM_PROGRAM, &from, now)?;
        } else {
            let (Some(before), Some(after)) = (undo.get("slots").and_then(Value::as_array), redo["put"].get("slots").and_then(Value::as_array)) else { return Ok(false) };
            let uids: BTreeSet<&str> = before.iter().filter_map(|s| s.get("uid")?.as_str()).collect();
            let newer: Vec<String> = c.prepare_cached("SELECT undo_data FROM coach_change WHERE id > ?1 AND status = 'applied' AND deleted = 0 AND undo_data IS NOT NULL")?
                .query_map([id], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
            if newer.iter().filter_map(|u| serde_json::from_str::<Value>(u).ok()).any(|v| v.get("slots").and_then(Value::as_array)
                .is_some_and(|a| a.iter().any(|s| s.get("uid").and_then(Value::as_str).is_some_and(|u| uids.contains(u))))) { return Ok(false); }
            for s in before {
                let uid = s.get("uid").and_then(Value::as_str).unwrap_or_default();
                let live: Option<bool> = c.prepare_cached(
                    "SELECT 1 FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
                     WHERE ps.uid = ?1 AND ps.deleted = 0 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1)")?.query_row([uid], |r| r.get(0)).optional()?;
                if live.is_none() || slot_now(c, uid)? != *s { return Ok(false); }
            }
            for s in after { write_slot(c, s, now)?; }
        }
        let outcome = redo.get("outcome").and_then(Value::as_str).unwrap_or(watch::PENDING).to_string();
        let outcome_at = redo.get("outcome_at").and_then(Value::as_i64);
        if let Value::Object(m) = &mut undo { m.remove("redo"); }
        c.prepare_cached(&format!("UPDATE coach_change SET status = 'applied', outcome = ?1, outcome_at = ?2, undo_data = ?3, {} WHERE id = ?5", stamp("?4")))?
            .execute(params![outcome, outcome_at, undo.to_string(), now, id])?;
        Ok(true)
    }

    /// Settles the changes whose 14 days are up (and any already failing) and puts back each that
    /// failed, newest first, as a `revert` change of this week (Kotlin proposed the put-back; one
    /// mode applies it). Returns the verdicts.
    pub fn watch_outcomes(&mut self, now: i64, tz: &TimeZone) -> Result<Vec<Verdict>> {
        let t = AdaptThresholds::default();
        let c = self.coach_read(now, tz)?;
        let (_, life) = readiness_of(&c, now, tz);
        let pending: Vec<Change> = c.changes.iter().filter(|d| d.status == "applied" && d.outcome == watch::PENDING && d.kind != "gear_advice").map(CoachChange::watch).collect();
        let verdicts = watch::evaluate(&pending, &c.snap, &t, &life);
        let tx = self.conn.unchecked_transaction()?;
        for v in &verdicts {
            tx.prepare_cached(&format!("UPDATE coach_change SET outcome = ?1, outcome_at = ?2, {} WHERE id = ?3", stamp("?2")))?.execute(params![v.outcome, now, v.change_id])?;
        }
        let all: Vec<Change> = self.changes()?.iter().map(CoachChange::watch).collect();
        let failed: Vec<Change> = all.into_iter().filter(|d| d.status == "applied" && d.outcome == watch::FAILED).collect();
        let reason = |d: &Change| verdicts.iter().find(|v| v.change_id == d.id).and_then(|v| v.reason.clone()).unwrap_or_else(|| watch::default_revert_reason(d));
        let week_id = wk::week_id_at(now, tz);
        for d in watch::revert_proposals(&failed, &reason) {
            self.apply_decision(&tx, &week_id, &d, &c, None, now, tz)?;
        }
        tx.commit()?;
        Ok(verdicts)
    }

    /// "Bought them": the advice's pair joins the gear, so the next workout's targets can use it.
    pub fn gear_bought(&mut self, change_id: i64, now: i64) -> Result<()> {
        let Some(d) = self.coach_change(change_id)? else { return Err(AvexError::NotFound(format!("coach change {change_id}"))) };
        if d.kind != "gear_advice" || d.status != "proposed" { return invalid("Only open gear advice can be bought"); }
        if let Some(lb) = d.payload.as_deref().and_then(|p| p.parse::<f64>().ok()) { self.add_dumbbells(lb, now)?; }
        self.conn.prepare_cached(&format!("UPDATE coach_change SET status = 'applied', applied_at = ?1, outcome = 'ok', outcome_at = ?1, {} WHERE id = ?2", stamp("?1")))?
            .execute(params![now, change_id])?;
        Ok(())
    }

    /// "Not now" on the standing advice, whether or not a pass recorded it: quiet for
    /// [`GearThresholds::advice_quiet_weeks`], and any open advice change is put off with it.
    pub fn quiet_gear_advice(&mut self, now: i64) -> Result<()> {
        let until = now + GearThresholds::default().advice_quiet_weeks * 7 * DAY_MS;
        let tx = self.conn.unchecked_transaction()?;
        set_in(&tx, GEAR_QUIET_UNTIL, &until.to_string(), now)?;
        tx.prepare_cached(&format!("UPDATE coach_change SET status = 'skipped', {} WHERE type = 'gear_advice' AND status = 'proposed' AND deleted = 0", stamp("?1")))?
            .execute(params![now])?;
        tx.commit()?;
        Ok(())
    }

    /// "Not now": the advice goes quiet for [`GearThresholds::advice_quiet_weeks`].
    pub fn gear_not_now(&mut self, change_id: i64, now: i64) -> Result<()> {
        let Some(d) = self.coach_change(change_id)? else { return Err(AvexError::NotFound(format!("coach change {change_id}"))) };
        if d.kind != "gear_advice" || d.status != "proposed" { return invalid("Only open gear advice can be put off"); }
        let until = now + GearThresholds::default().advice_quiet_weeks * 7 * DAY_MS;
        let tx = self.conn.unchecked_transaction()?;
        set_in(&tx, GEAR_QUIET_UNTIL, &until.to_string(), now)?;
        tx.prepare_cached(&format!("UPDATE coach_change SET status = 'skipped', {} WHERE id = ?2", stamp("?1")))?.execute(params![now, change_id])?;
        tx.commit()?;
        Ok(())
    }
}

/// A JSON text as a value (an `evidence` or `undo_data` read by a page that takes no JSON crate).
pub fn parse_json(s: &str) -> Option<Value> { serde_json::from_str(s).ok() }

/// The week's report's cardio (stage 5): last week's minutes, this week's goal and plan, the
/// load line and the aerobic base (RS_STORE.md, "As built: stage 5").
fn cardio_report(w: super::cardio::ConditioningWeek, last_week: i32, recent: &[crate::cardio::CardioEntry], c: &CoachRead, now: i64) -> Value {
    let snaps: Vec<CardioSnap> = recent.iter().map(crate::cardio::CardioEntry::snap).collect();
    let b = crate::cardio::base::assess(recent, &c.snap.health.resting_hr, now);
    json!({
        "minutes_last_week": last_week,
        "goal": w.goal,
        "target": w.target_minutes,
        "plan": w.days.iter().filter(|d| d.cardio_minutes > 0).map(|d| json!({
            "uid": super::cardio::planned_uid(&w.week_id, d.weekday), "weekday": d.weekday,
            "kind": match d.kind { crate::cardio::plan::DayKind::Lift => "finisher", _ if d.hard => "intervals", _ => "steady" },
            "minutes": d.cardio_minutes,
        })).collect::<Vec<_>>(),
        "load": crate::cardio::plan::describe_week(&snaps, now),
        "base": {"trend": b.trend.code(), "reading": b.reading, "confident": b.confident},
    })
}

/// The program a deload's `undo_data` (or its redo's `put`) names: `program_uid`, or `program`, the
/// local id written before migration 8 (RS_SYNC.md: readers take both shapes).
fn program_in(c: &Connection, v: &Value) -> Result<Option<i64>> {
    if let Some(uid) = v.get("program_uid").and_then(Value::as_str) {
        return Ok(c.prepare_cached("SELECT id FROM program WHERE uid = ?1")?.query_row([uid], |r| r.get(0)).optional()?);
    }
    Ok(v.get("program").and_then(Value::as_i64))
}

/// The program `deload_from_program` names: a uid, or a local id as written before migration 8;
/// unset or empty is none.
fn program_from_setting(c: &Connection, v: Option<&str>) -> Result<Option<i64>> {
    let Some(v) = v.filter(|v| !v.is_empty()) else { return Ok(None) };
    if let Ok(id) = v.parse::<i64>() { return Ok(Some(id)); }
    Ok(c.prepare_cached("SELECT id FROM program WHERE uid = ?1")?.query_row([v], |r| r.get(0)).optional()?)
}

/// The change a `revert`'s payload names: its uid, or its local id (the watch's, and every row
/// written before migration 8).
fn change_from_payload(c: &Connection, p: Option<&str>) -> Result<Option<i64>> {
    let Some(p) = p.filter(|p| !p.is_empty()) else { return Ok(None) };
    if let Ok(id) = p.parse::<i64>() { return Ok(Some(id)); }
    Ok(c.prepare_cached("SELECT id FROM coach_change WHERE uid = ?1")?.query_row([p], |r| r.get(0)).optional()?)
}

/// A coach change's derived uid (RS_SYNC.md, "Derived uids"): `chg:<week>:<type>:<target>:<day>`,
/// with the payload for a put-back and for gear advice, whose target says too little. The same
/// decision made on two copies collides at sync instead of applying twice. Should this copy hold
/// the uid already (a second call of the same kind in one week), the next free `:<n>` is taken.
fn change_uid(c: &Connection, week_id: &str, d: &Decision) -> Result<String> {
    let mut base = format!("chg:{week_id}:{}:{}:{}", d.kind, d.target_key, d.day_key);
    if matches!(d.kind.as_str(), "revert" | "gear_advice") {
        base.push(':');
        base.push_str(d.payload.as_deref().unwrap_or_default());
    }
    let taken = |u: &str| -> Result<bool> { Ok(c.prepare_cached("SELECT 1 FROM coach_change WHERE uid = ?1")?.exists([u])?) };
    if !taken(&base)? { return Ok(base); }
    let mut n = 2;
    loop {
        let u = format!("{base}:{n}");
        if !taken(&u)? { return Ok(u); }
        n += 1;
    }
}

/// One slot as `undo_data` keeps it, read now.
fn slot_now(c: &Connection, uid: &str) -> Result<Value> {
    Ok(c.prepare_cached("SELECT exercise_id, original_exercise_id, sets, reps, cue, source, locked FROM program_slot WHERE uid = ?1")?
        .query_row([uid], |r| Ok(json!({"uid": uid, "exercise_id": r.get::<_, String>(0)?, "original_exercise_id": r.get::<_, Option<String>>(1)?,
            "sets": r.get::<_, i64>(2)?, "reps": r.get::<_, String>(3)?, "cue": r.get::<_, String>(4)?, "source": r.get::<_, String>(5)?,
            "locked": r.get::<_, bool>(6)?}))).optional()?.unwrap_or(Value::Null))
}

/// Writes one slot back as `undo_data` keeps it.
fn write_slot(c: &Connection, s: &Value, now: i64) -> Result<()> {
    c.prepare_cached(&format!("UPDATE program_slot SET exercise_id = ?1, original_exercise_id = ?2, sets = ?3, reps = ?4, cue = ?5, source = ?6, locked = ?7, {}
                               WHERE uid = ?9", stamp("?8")))?
        .execute(params![s["exercise_id"].as_str(), s["original_exercise_id"].as_str(), s["sets"].as_i64(), s["reps"].as_str(), s["cue"].as_str(),
            s["source"].as_str(), s["locked"].as_bool(), now, s["uid"].as_str()])?;
    Ok(())
}

/// The check-in sheet's last line (Kotlin `checkinEffectLine`), from today's readiness percent.
pub fn checkin_line(percent: i32, sick: bool) -> String {
    match (sick, percent) {
        (true, p) if p < 0 => format!("Today: nothing pushed, targets ease {}%", -p),
        (true, _) => "Today: nothing pushed".into(),
        (_, p) if p < 0 => format!("Today: targets ease {}%", -p),
        (_, p) if p > 0 => format!("Today: targets up {p}%"),
        _ => "Today: targets as planned".into(),
    }
}

/// Readiness and the life state from what was read.
pub(crate) fn readiness_of(c: &CoachRead, now: i64, tz: &TimeZone) -> (Option<ReadinessScale>, LifeState) {
    let t = AdaptThresholds::default();
    let life = life::assess(&c.snap.sessions, &c.checkins, &c.snap.cardio, &c.injuries, now, tz);
    let vac = |d: Date| c.vacations.iter().any(|(a, b)| *a <= d && d <= *b);
    let r = readiness::assess(&ReadinessInputs { sessions: &c.snap.sessions, cardio: &c.snap.cardio, moods: &c.snap.moods, checkins: &c.checkins, health: Some(&c.snap.health) },
        now, tz, &vac, &life, &t);
    (r.scale, life)
}

/// A change's evidence (RS_STORE.md "As built: stage 3 pass").
fn evidence_for(d: &Decision, c: &CoachRead, f: Option<&fatigue::FatigueAssessment>) -> Value {
    let lift = (d.target_key != "week").then_some(d.target_key.as_str());
    let series: Vec<Value> = lift.and_then(|id| c.snap.history.get(id)).map(|h| {
        h[h.len().saturating_sub(12)..].iter().map(|b| json!({"at": b.session_started_at, "e1rm": best_working_e1rm(&b.sets), "skipped": b.skipped})).collect()
    }).unwrap_or_default();
    let with_fatigue = matches!(d.kind.as_str(), "deload" | "volume_up");
    json!({
        "kind": d.kind,
        "reason": d.reason,
        "lift": lift,
        "series": series,
        "fatigue": f.filter(|_| with_fatigue).map(|f| json!({"score": f.score, "drivers": f.drivers, "checks": f.checks})),
    })
}

#[cfg(test)]
pub(crate) mod tests;
