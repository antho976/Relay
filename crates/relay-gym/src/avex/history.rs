//! Stage 2: History and one workout's page (RS_STORE.md, "As built: stage 2 API"): the rows by
//! month with their filters, search and paging, the month headers' counts, a workout's page, and
//! deleting a workout from history.

use super::read::{session_row, LoggedExercise, SessionRow, SESSION_COLS};
use super::train::{previous_same_day, TopSet};
use std::collections::HashMap;
use super::write::soft_delete_session;
use super::{invalid, Avex, AvexError, Result, SessionId};
use crate::e1rm::{best_working_e1rm, LiftSet};
use rusqlite::{params, OptionalExtension};

/// History's type filter (Kotlin `HistoryKind`): everything, gym, cardio, or workouts with a record.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum HistoryKind { #[default] All, Gym, Cardio, Records }

impl HistoryKind {
    fn code(self) -> &'static str { match self { Self::All => "all", Self::Gym => "gym", Self::Cardio => "cardio", Self::Records => "records" } }
}

#[derive(Debug, Clone, PartialEq, Default)]
pub struct HistoryQuery {
    /// The range `[from_ms, to_ms)`, a month from [`month_range`]; `None` is open.
    pub from_ms: Option<i64>,
    pub to_ms: Option<i64>,
    pub kind: HistoryKind,
    /// Matched without case against a workout's day name, note, tags and lift names, and a cardio
    /// entry's type and note (and the word "cardio"), as Kotlin's search.
    pub text: String,
    pub limit: usize,
    pub offset: usize,
}

/// One lift of a History row against its own last time: the change in best working estimated max,
/// in percent; `None` with nothing to compare (first time, bodyweight, holds). Under half a percent
/// is 0, a stub (Kotlin `deltaBars`).
#[derive(Debug, Clone, PartialEq)]
pub struct LiftDelta {
    pub exercise_id: String,
    pub name: String,
    pub pct: Option<f64>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct WorkoutRow {
    pub session: SessionRow,
    /// The day's name (the newest program day with the key, else the key made readable).
    pub name: String,
    pub duration_minutes: Option<i64>,
    pub top_set: Option<TopSet>,
    pub has_record: bool,
    /// One per lift done (skipped ones left out), in order: the small bars.
    pub lifts: Vec<LiftDelta>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct CardioRow {
    pub id: i64,
    pub date: i64,
    pub kind: String,
    pub duration_min: i64,
    pub distance_km: Option<f64>,
    pub note: Option<String>,
}

#[derive(Debug, Clone, PartialEq)]
pub enum HistoryRow { Workout(Box<WorkoutRow>), Cardio(CardioRow) }

impl HistoryRow {
    pub fn date(&self) -> i64 { match self { HistoryRow::Workout(w) => w.session.started_at, HistoryRow::Cardio(c) => c.date } }
}

/// History's count line: "6 workouts and 1 cardio session since Sep 2026".
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct HistoryCounts {
    pub workouts: i64,
    pub cardio: i64,
    /// The oldest match's date (epoch ms); `None` with nothing matched.
    pub first_at: Option<i64>,
}

/// A month header: "13 sessions · 1 PR" (cardio counts as a session, records are workouts' `pr_count`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MonthCount {
    pub year: i16,
    pub month: i8,
    pub sessions: i64,
    pub prs: i64,
}

/// Heart rate on a workout's page, from the watch's samples (Kotlin `buildSessionHrView`, without
/// the chart's downsampling). `None` under ten samples.
#[derive(Debug, Clone, PartialEq)]
pub struct HrSummary {
    pub avg_bpm: i64,
    pub max_bpm: i64,
    /// Average bpm per lift, in the order first seen; a lift owns the time from just after the
    /// previous lift's last set to its own last set.
    pub per_exercise: Vec<(String, i64)>,
    /// Mean drop over the first minute of the rests a minute or longer.
    pub avg_hrr60: Option<i64>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ExerciseDetail {
    /// The lift as logged: its sets (each with RPE and record flag), note, effort, record flag.
    pub logged: LoggedExercise,
    pub top_weight_lb: Option<f64>,
    /// The first set at the top weight.
    pub top_set_index: Option<usize>,
    pub volume_lb: f64,
    /// Best working estimated max (`e1rm`), and whether it tops every earlier workout's.
    pub e1rm_lb: Option<f64>,
    pub e1rm_is_best: bool,
    /// The heaviest set of the lift's previous workout.
    pub prev_top_weight_lb: Option<f64>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct SessionDetail {
    pub session: SessionRow,
    pub name: String,
    pub duration_minutes: Option<i64>,
    /// The previous finished workout on the same day key: the figures' "against last time".
    pub previous: Option<SessionRow>,
    pub avg_rpe: Option<f64>,
    /// Lifts with a set, skipped ones left out, in order.
    pub exercises: Vec<ExerciseDetail>,
    /// `(at_ms, bpm)`, oldest first.
    pub hr_samples: Vec<(i64, i64)>,
    pub hr: Option<HrSummary>,
}

impl SessionDetail {
    pub fn volume_change_lb(&self) -> Option<f64> { self.previous.as_ref().map(|p| self.session.total_volume_lb - p.total_volume_lb) }
    pub fn set_count_change(&self) -> Option<i64> { self.previous.as_ref().map(|p| self.session.set_count - p.set_count) }
    pub fn duration_change_minutes(&self) -> Option<i64> {
        let p = self.previous.as_ref()?;
        Some(duration_minutes(&self.session)? - duration_minutes(p)?)
    }
}

/// Kotlin `sessionDurationMinutes`: active seconds, else the wall time; at least 1 when above zero.
pub fn duration_minutes(s: &SessionRow) -> Option<i64> {
    let seconds = if s.active_seconds > 0 { s.active_seconds } else { (s.finished_at? - s.started_at) / 1000 };
    Some(if seconds <= 0 { 0 } else { (seconds / 60).max(1) })
}

/// `[start, end)` of a calendar month in `tz`, for [`HistoryQuery`].
pub fn month_range(year: i16, month: i8, tz: &jiff::tz::TimeZone) -> Result<(i64, i64)> {
    let bad = |e: jiff::Error| AvexError::Invalid(format!("No month {year}-{month}: {e}"));
    let first = jiff::civil::Date::new(year, month, 1).map_err(bad)?;
    let next = first.checked_add(jiff::Span::new().months(1)).map_err(bad)?;
    let ms = |d: jiff::civil::Date| d.to_zoned(tz.clone()).map(|z| z.timestamp().as_millisecond()).map_err(bad);
    Ok((ms(first)?, ms(next)?))
}

/// Kotlin's `humanizeDayKey`: "legs_b" reads "Legs B".
fn humanize(day_key: &str) -> String {
    let h: Vec<String> = day_key.split(['_', '-', ' ']).filter(|p| !p.trim().is_empty()).map(|p| {
        let mut c = p.chars();
        c.next().map_or(String::new(), |f| f.to_uppercase().chain(c).collect())
    }).collect();
    if h.is_empty() { day_key.to_string() } else { h.join(" ") }
}

impl Avex {
    /// The name of each day key as the newest program that had such a day called it, else the
    /// key made readable: a past workout keeps its name after the plan changed under it.
    pub fn day_names_of(&self, keys: &[&str]) -> Result<HashMap<String, String>> {
        day_names(&self.conn, keys)
    }
}

/// The newest program day's name for each key (one query), else the key made readable.
fn day_names(conn: &rusqlite::Connection, keys: &[&str]) -> Result<HashMap<String, String>> {
    let json = to_json(keys)?;
    let mut out: HashMap<String, String> = HashMap::new();
    let mut stmt = conn.prepare_cached(
        "SELECT day_key, name FROM program_day WHERE day_key IN (SELECT value FROM json_each(?1)) AND deleted = 0 ORDER BY program_id DESC, id DESC",
    )?;
    for row in stmt.query_map([&json], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)))? {
        let (k, n) = row?;
        out.entry(k).or_insert(n);
    }
    for k in keys {
        out.entry(k.to_string()).or_insert_with(|| humanize(k));
    }
    Ok(out)
}

fn to_json<T: serde::Serialize + ?Sized>(v: &T) -> Result<String> {
    serde_json::to_string(v).map_err(|e| AvexError::Invalid(e.to_string()))
}

/// A session's heaviest set as [`super::train::TOP_SET_SQL`] picks it, from the session's
/// exercises already read: lifts not skipped, sets with a weight and no hold, by pounds then reps,
/// the first in order on a tie.
fn top_of(exercises: &[LoggedExercise]) -> Option<TopSet> {
    let mut best: Option<(&LoggedExercise, &super::read::LoggedSet, f64)> = None;
    for e in exercises.iter().filter(|e| !e.skipped) {
        for st in e.sets.iter().filter(|st| st.duration_seconds.is_none()) {
            let Some(w) = st.weight_lb else { continue };
            if best.is_none_or(|(_, b, bw)| w > bw || (w == bw && st.reps > b.reps)) {
                best = Some((e, st, w));
            }
        }
    }
    best.map(|(e, st, w)| TopSet {
        exercise_id: e.exercise_id.clone(), name: e.name.clone(), weight_text: st.weight_text.clone(), weight_lb: w, reps: st.reps, unit: e.unit.clone(),
    })
}

/// The ids, dates and kinds of everything a query matches, newest first, before paging.
const MATCH_SQL: &str = "
    SELECT 0, s.id, s.started_at, s.pr_count FROM session s
    WHERE s.finished_at IS NOT NULL AND s.deleted = 0 AND (?1 IS NULL OR s.started_at >= ?1) AND (?2 IS NULL OR s.started_at < ?2)
      AND ?3 IN ('all', 'gym', 'records') AND (?3 <> 'records' OR s.pr_count > 0)
      AND (?4 = '' OR instr(lower(s.journal), ?4) > 0 OR instr(lower(s.tags), ltrim(?4, '#')) > 0 OR instr(lower(s.day_key), ?4) > 0
           OR EXISTS (SELECT 1 FROM program_day pd WHERE pd.day_key = s.day_key AND pd.deleted = 0 AND instr(lower(pd.name), ?4) > 0)
           OR EXISTS (SELECT 1 FROM logged_exercise le WHERE le.session_id = s.id AND le.deleted = 0 AND instr(lower(le.name), ?4) > 0))
    UNION ALL
    SELECT 1, c.id, c.date, 0 FROM cardio c
    WHERE c.deleted = 0 AND (?1 IS NULL OR c.date >= ?1) AND (?2 IS NULL OR c.date < ?2) AND ?3 IN ('all', 'cardio')
      AND (?4 = '' OR instr(lower(c.type || ' ' || IFNULL(c.note, '') || ' cardio'), ?4) > 0)
    ORDER BY 3 DESC, 1, 2 DESC";

impl Avex {
    fn matches(&self, q: &HistoryQuery, page: Option<(usize, usize)>) -> Result<Vec<(bool, i64, i64, i64)>> {
        let needle = q.text.trim().to_lowercase();
        let (limit, offset) = page.map_or((-1, 0), |(l, o)| (l as i64, o as i64));
        Ok(self.conn.prepare_cached(&format!("{MATCH_SQL} LIMIT ?5 OFFSET ?6"))?
            .query_map(params![q.from_ms, q.to_ms, q.kind.code(), needle, limit, offset], |r| Ok((r.get::<_, i64>(0)? == 1, r.get(1)?, r.get(2)?, r.get(3)?)))?
            .collect::<rusqlite::Result<_>>()?)
    }

    /// History's rows, newest first, `limit` from `offset`: each workout with its date, name,
    /// duration, heaviest set, record flag and each lift against its own last time; each cardio
    /// entry as stored. Workouts in progress and deleted rows never show. A page is read in a fixed
    /// number of statements however many workouts and lifts it holds (the match, the sessions, the
    /// cardio, the exercises and their sets, each lift's last time and its sets, the day names).
    pub fn history_rows(&self, q: &HistoryQuery) -> Result<Vec<HistoryRow>> {
        let found = self.matches(q, Some((q.limit, q.offset)))?;
        let gym: Vec<SessionId> = found.iter().filter(|m| !m.0).map(|m| m.1).collect();
        let cardio: Vec<i64> = found.iter().filter(|m| m.0).map(|m| m.1).collect();
        let mut cardio_rows: HashMap<i64, CardioRow> = HashMap::new();
        if !cardio.is_empty() {
            let mut stmt = self.conn.prepare_cached(
                "SELECT id, date, type, duration_min, distance_km, note FROM cardio WHERE id IN (SELECT value FROM json_each(?1))",
            )?;
            for c in stmt.query_map([to_json(&cardio)?], |r| Ok(CardioRow { id: r.get(0)?, date: r.get(1)?, kind: r.get(2)?, duration_min: r.get(3)?, distance_km: r.get(4)?, note: r.get(5)? }))? {
                let c = c?;
                cardio_rows.insert(c.id, c);
            }
        }
        let mut sessions: HashMap<SessionId, SessionRow> = HashMap::new();
        let mut exercises = HashMap::new();
        let mut last = HashMap::new();
        let mut names = HashMap::new();
        if !gym.is_empty() {
            let mut stmt = self.conn.prepare_cached(&format!("SELECT {SESSION_COLS} FROM session WHERE id IN (SELECT value FROM json_each(?1))"))?;
            for r in stmt.query_map([to_json(&gym)?], session_row)? {
                let r = r?;
                sessions.insert(r.id, r);
            }
            exercises = self.exercises_of_many(&gym)?;
            let pairs: Vec<(SessionId, String)> = exercises.iter()
                .flat_map(|(s, es)| es.iter().filter(|e| !e.skipped && !e.sets.is_empty()).map(|e| (*s, e.exercise_id.clone())))
                .collect();
            last = self.last_sessions_of(&pairs)?;
            let keys: Vec<&str> = sessions.values().map(|s| s.day_key.as_str()).collect();
            names = day_names(&self.conn, &keys)?;
        }
        let mut rows = Vec::new();
        for (cardio, id, ..) in found {
            if cardio {
                if let Some(c) = cardio_rows.remove(&id) { rows.push(HistoryRow::Cardio(c)); }
                continue;
            }
            let Some(session) = sessions.remove(&id) else { continue };
            let es = exercises.remove(&id).unwrap_or_default();
            let mut lifts = Vec::new();
            for e in es.iter().filter(|e| !e.skipped && !e.sets.is_empty()) {
                let now = best_working_e1rm(&e.sets.iter().map(|s| s.lift()).collect::<Vec<_>>());
                let prev = match now {
                    Some(_) => last.get(&(id, e.exercise_id.clone())).and_then(|sets| best_working_e1rm(&sets.iter().map(|s| s.lift()).collect::<Vec<_>>())),
                    None => None,
                };
                let pct = now.zip(prev).filter(|(_, p)| *p > 0.0).map(|(n, p)| (n - p) / p * 100.0).map(|p| if p.abs() < 0.5 { 0.0 } else { p });
                lifts.push(LiftDelta { exercise_id: e.exercise_id.clone(), name: e.name.clone(), pct });
            }
            rows.push(HistoryRow::Workout(Box::new(WorkoutRow {
                name: names.get(&session.day_key).cloned().unwrap_or_else(|| humanize(&session.day_key)), duration_minutes: duration_minutes(&session),
                top_set: top_of(&es), has_record: session.pr_count > 0, lifts, session,
            })));
        }
        Ok(rows)
    }

    /// For each (session, lift), the sets of that lift in the last finished session before it
    /// that logged it, as [`Avex::last_session_of`] with `before` gives them: two statements for
    /// every pair. A pair with no earlier session has no entry.
    fn last_sessions_of(&self, pairs: &[(SessionId, String)]) -> Result<HashMap<(SessionId, String), Vec<super::read::LoggedSet>>> {
        let mut out = HashMap::new();
        if pairs.is_empty() { return Ok(out); }
        let found: Vec<(SessionId, String, i64)> = self.conn.prepare_cached(
            "SELECT json_extract(p.value, '$[0]'), json_extract(p.value, '$[1]'), (
                SELECT s.id FROM logged_exercise le JOIN session s ON s.id = le.session_id
                WHERE le.exercise_id = json_extract(p.value, '$[1]') AND le.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL
                  AND s.id <> json_extract(p.value, '$[0]') AND s.started_at <= (SELECT started_at FROM session WHERE id = json_extract(p.value, '$[0]'))
                  AND EXISTS (SELECT 1 FROM logged_set ls WHERE ls.logged_exercise_id = le.id AND ls.deleted = 0)
                ORDER BY s.started_at DESC, s.id DESC LIMIT 1)
             FROM json_each(?1) p",
        )?.query_map([to_json(pairs)?], |r| Ok((r.get(0)?, r.get(1)?, r.get::<_, Option<i64>>(2)?)))?
            .filter_map(|r| match r { Ok((s, e, Some(p))) => Some(Ok((s, e, p))), Ok(_) => None, Err(e) => Some(Err(e)) })
            .collect::<rusqlite::Result<_>>()?;
        if found.is_empty() { return Ok(out); }
        let mut wanted: Vec<(i64, &str)> = found.iter().map(|f| (f.2, f.1.as_str())).collect();
        wanted.sort();
        wanted.dedup();
        let mut by: HashMap<(i64, String), Vec<super::read::LoggedSet>> = HashMap::new();
        let mut stmt = self.conn.prepare_cached(&format!(
            "SELECT le.session_id, le.exercise_id, {} FROM json_each(?1) w
             JOIN logged_exercise le ON le.session_id = json_extract(w.value, '$[0]') AND le.exercise_id = json_extract(w.value, '$[1]')
             JOIN logged_set ls ON ls.logged_exercise_id = le.id
             WHERE le.deleted = 0 AND ls.deleted = 0
             ORDER BY le.session_id, le.exercise_id, le.order_index, ls.set_index, ls.id",
            super::read::SET_COLS
        ))?;
        for row in stmt.query_map([to_json(&wanted)?], |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, super::read::set_row(r, 2)?)))? {
            let (s, e, set) = row?;
            by.entry((s, e)).or_default().push(set);
        }
        for (s, e, p) in found {
            if let Some(sets) = by.get(&(p, e.clone())) { out.insert((s, e), sets.clone()); }
        }
        Ok(out)
    }

    /// History's count line (Kotlin `historyMeta`) for a query, its paging ignored: how many
    /// workouts and cardio entries it matches and the date of the oldest.
    pub fn history_counts(&self, q: &HistoryQuery) -> Result<HistoryCounts> {
        let mut c = HistoryCounts::default();
        for (cardio, _, at, _) in self.matches(q, None)? {
            if cardio { c.cardio += 1 } else { c.workouts += 1 }
            c.first_at = Some(c.first_at.map_or(at, |f: i64| f.min(at)));
        }
        Ok(c)
    }

    /// The month headers for a query (its paging ignored): each month with something in it, newest
    /// first, with its count of entries and of records.
    pub fn history_months(&self, q: &HistoryQuery, tz: &jiff::tz::TimeZone) -> Result<Vec<MonthCount>> {
        let mut out: Vec<MonthCount> = Vec::new();
        for (_, _, at, prs) in self.matches(q, None)? {
            let d = jiff::Timestamp::from_millisecond(at).map(|t| t.to_zoned(tz.clone()).date()).unwrap_or_default();
            match out.last_mut() {
                Some(m) if m.year == d.year() && m.month == d.month() => { m.sessions += 1; m.prs += prs; }
                _ => out.push(MonthCount { year: d.year(), month: d.month(), sessions: 1, prs }),
            }
        }
        Ok(out)
    }

    /// Everything a workout's page prints. A workout in progress reads too (its totals are zero
    /// until it is finished). A fixed number of statements however many lifts it holds.
    pub fn session(&self, id: SessionId) -> Result<SessionDetail> {
        let session = self.conn.prepare_cached(&format!("SELECT {SESSION_COLS} FROM session WHERE id = ?1 AND deleted = 0"))?
            .query_row([id], session_row).optional()?.ok_or_else(|| AvexError::NotFound(format!("No workout {id}")))?;
        let logged = self.exercises_of(id)?;
        let done: Vec<&LoggedExercise> = logged.iter().filter(|e| !e.skipped && !e.sets.is_empty()).collect();
        // Every earlier set of each lift (the best estimated max before this workout), one query.
        let mut ids: Vec<&str> = done.iter().map(|e| e.exercise_id.as_str()).collect();
        ids.sort();
        ids.dedup();
        let mut prior: HashMap<String, Vec<LiftSet>> = HashMap::new();
        if !ids.is_empty() {
            let mut stmt = self.conn.prepare_cached(&format!(
                "SELECT le.exercise_id, {} FROM logged_exercise le JOIN session s ON s.id = le.session_id JOIN logged_set ls ON ls.logged_exercise_id = le.id
                 WHERE le.exercise_id IN (SELECT value FROM json_each(?1)) AND s.started_at < ?2 AND le.deleted = 0 AND s.deleted = 0 AND ls.deleted = 0",
                super::read::SET_COLS
            ))?;
            for row in stmt.query_map(params![to_json(&ids)?, session.started_at], |r| Ok((r.get::<_, String>(0)?, super::read::set_row(r, 1)?.lift())))? {
                let (e, l) = row?;
                prior.entry(e).or_default().push(l);
            }
        }
        let pairs: Vec<(SessionId, String)> = done.iter().filter(|e| e.sets.iter().any(|s| s.weight_lb.is_some()))
            .map(|e| (id, e.exercise_id.clone())).collect();
        let last = self.last_sessions_of(&pairs)?;
        let mut exercises = Vec::new();
        for e in done {
            let lift: Vec<LiftSet> = e.sets.iter().map(|s| s.lift()).collect();
            let top = e.sets.iter().filter_map(|s| s.weight_lb).max_by(f64::total_cmp);
            let e1rm = best_working_e1rm(&lift);
            let prior_best = prior.get(&e.exercise_id).and_then(|p| best_working_e1rm(p));
            let prev_top = match top {
                Some(_) => last.get(&(id, e.exercise_id.clone())).and_then(|l| l.iter().filter_map(|s| s.weight_lb).max_by(f64::total_cmp)),
                None => None,
            };
            exercises.push(ExerciseDetail {
                top_set_index: top.and_then(|t| e.sets.iter().position(|s| s.weight_lb == Some(t))), top_weight_lb: top,
                volume_lb: crate::units::session_volume_lb(e.sets.iter().map(|s| (s.weight_lb, s.reps, s.duration_seconds))),
                e1rm_is_best: matches!((e1rm, prior_best), (Some(n), Some(p)) if n > p + 1e-6), e1rm_lb: e1rm,
                prev_top_weight_lb: prev_top, logged: e.clone(),
            });
        }
        let rpes: Vec<f64> = exercises.iter().flat_map(|e| e.logged.sets.iter().filter_map(|s| s.rpe)).collect();
        let hr_samples: Vec<(i64, i64)> = self.conn.prepare_cached("SELECT at_ms, bpm FROM hr_sample WHERE session_id = ?1 AND deleted = 0 ORDER BY at_ms")?
            .query_map([id], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        let rests: Vec<(i64, i64)> = self.conn.prepare_cached("SELECT logged_at, realized_seconds FROM rest_event WHERE session_id = ?1 AND deleted = 0 ORDER BY logged_at")?
            .query_map([id], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        let mut marks: Vec<(i64, String)> = logged.iter().flat_map(|e| e.sets.iter().map(|s| (s.completed_at, e.name.clone()))).collect();
        marks.sort_by_key(|m| m.0);
        let name = day_names(&self.conn, &[session.day_key.as_str()])?.remove(&session.day_key).unwrap_or_else(|| humanize(&session.day_key));
        Ok(SessionDetail {
            name, duration_minutes: duration_minutes(&session),
            previous: previous_same_day(&self.conn, &session)?,
            avg_rpe: (!rpes.is_empty()).then(|| rpes.iter().sum::<f64>() / rpes.len() as f64),
            exercises, hr: hr_summary(&hr_samples, &marks, &rests), hr_samples, session,
        })
    }

    /// Deletes a finished workout from history: soft, with its exercises, sets, sittings, rests and
    /// heart rate, each a stamped change; the lifts it logged are replayed, so a record it held
    /// back comes back to a later workout. (An open workout is thrown away with `discard_workout`.)
    pub fn delete_workout(&mut self, s: SessionId, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let state: Option<(Option<i64>, bool)> = tx.prepare_cached("SELECT finished_at, deleted FROM session WHERE id = ?1")?
            .query_row([s], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
        match state {
            None | Some((_, true)) => return Err(AvexError::NotFound(format!("No workout {s}"))),
            Some((None, false)) => return invalid("That workout is still open"),
            Some((Some(_), false)) => {}
        }
        soft_delete_session(&tx, s, now)?;
        tx.commit()?;
        Ok(())
    }
}

/// Kotlin `buildSessionHrView` (its constants: ten samples at least, a 60 s window, 20 s tolerance).
fn hr_summary(samples: &[(i64, i64)], sets: &[(i64, String)], rests: &[(i64, i64)]) -> Option<HrSummary> {
    if samples.len() < 10 { return None; }
    let mut by_name: Vec<(String, i64, i64)> = Vec::new();
    let mut span_start = samples[0].0;
    let mut i = 0;
    while i < sets.len() {
        let name = &sets[i].1;
        let mut j = i;
        while j + 1 < sets.len() && sets[j + 1].1 == *name { j += 1; }
        let span_end = sets[j].0;
        let inside: Vec<i64> = samples.iter().filter(|(t, _)| (span_start..=span_end).contains(t)).map(|s| s.1).collect();
        if !inside.is_empty() {
            match by_name.iter_mut().find(|(n, ..)| n == name) {
                Some(acc) => { acc.1 += inside.iter().sum::<i64>(); acc.2 += inside.len() as i64; }
                None => by_name.push((name.clone(), inside.iter().sum(), inside.len() as i64)),
            }
        }
        span_start = span_end + 1;
        i = j + 1;
    }
    let nearest = |at: i64| samples.iter().min_by_key(|(t, _)| (t - at).abs()).filter(|(t, _)| (t - at).abs() <= 20_000).map(|s| s.1);
    let drops: Vec<i64> = rests.iter().filter(|(_, secs)| *secs >= 60).filter_map(|(end, secs)| {
        let start = end - secs * 1000;
        Some(nearest(start)? - nearest(start + 60_000)?)
    }).collect();
    Some(HrSummary {
        avg_bpm: (samples.iter().map(|s| s.1).sum::<i64>() as f64 / samples.len() as f64) as i64,
        max_bpm: samples.iter().map(|s| s.1).max().unwrap_or(0),
        per_exercise: by_name.into_iter().map(|(n, sum, count)| (n, (sum as f64 / count as f64) as i64)).collect(),
        avg_hrr60: (!drops.is_empty()).then(|| (drops.iter().sum::<i64>() as f64 / drops.len() as f64) as i64),
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::avex::workout::tests::{set, with_program, DB, STACK};
    use crate::avex::write::Load;

    const DAY: i64 = 86_400_000;

    fn workout(a: &mut Avex, day_key: &str, at: i64, sets: &[(&str, Load, i32)]) -> SessionId {
        let s = a.start_workout(day_key, at).unwrap();
        for (i, (ex, load, reps)) in sets.iter().enumerate() {
            a.log_set(&set(s, ex, *load, *reps, at + 1 + i as i64)).unwrap();
        }
        a.finish_workout(s, at + 3_600_000).unwrap();
        s
    }

    fn ids(rows: &[HistoryRow]) -> Vec<(char, i64)> {
        rows.iter().map(|r| match r { HistoryRow::Workout(w) => ('w', w.session.id), HistoryRow::Cardio(c) => ('c', c.id) }).collect()
    }

    fn all() -> HistoryQuery { HistoryQuery { limit: 100, ..Default::default() } }

    #[test]
    fn history_filters_search_and_pages() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        assert!(a.history_rows(&all()).unwrap().is_empty());
        let one = workout(&mut a, "push", 0, &[(DB, Load::Lb(10.0), 10)]);
        let two = workout(&mut a, "legs_b", DAY, &[(STACK, Load::Plates(3.0), 10)]);
        let three = workout(&mut a, "push", 2 * DAY, &[(DB, Load::Lb(20.0), 10)]);
        a.save_note(&crate::avex::workout::NoteTarget::Session(two), "Knee felt FINE", 3 * DAY).unwrap();
        a.conn.execute("INSERT INTO cardio (uid, date, type, duration_min, note, updated_at) VALUES ('c', ?1, 'walk', 30, 'Park loop', 1)", [DAY + 5]).unwrap();
        let open = a.start_workout("push", 4 * DAY).unwrap();
        let c = 1;
        assert_eq!(ids(&a.history_rows(&all()).unwrap()), [('w', three), ('c', c), ('w', two), ('w', one)], "open {open} left out");
        let kind = |k| HistoryQuery { kind: k, ..all() };
        assert_eq!(ids(&a.history_rows(&kind(HistoryKind::Gym)).unwrap()), [('w', three), ('w', two), ('w', one)]);
        assert_eq!(ids(&a.history_rows(&kind(HistoryKind::Cardio)).unwrap()), [('c', c)]);
        assert_eq!(ids(&a.history_rows(&kind(HistoryKind::Records)).unwrap()), [('w', three)]);
        let find = |t: &str| HistoryQuery { text: t.into(), ..all() };
        assert_eq!(ids(&a.history_rows(&find("fine")).unwrap()), [('w', two)], "the note, any case");
        assert_eq!(ids(&a.history_rows(&find("seated bench")).unwrap()), [('w', two)], "a lift's name");
        assert_eq!(ids(&a.history_rows(&find("PUSH")).unwrap()), [('w', three), ('w', one)], "the day's name");
        assert_eq!(ids(&a.history_rows(&find("park")).unwrap()), [('c', c)]);
        assert_eq!(ids(&a.history_rows(&find("cardio")).unwrap()), [('c', c)]);
        assert!(a.history_rows(&find("zzz")).unwrap().is_empty());
        let page = |limit, offset| HistoryQuery { limit, offset, ..all() };
        assert_eq!(ids(&a.history_rows(&page(2, 0)).unwrap()), [('w', three), ('c', c)]);
        assert_eq!(ids(&a.history_rows(&page(2, 2)).unwrap()), [('w', two), ('w', one)]);
        assert!(a.history_rows(&page(2, 4)).unwrap().is_empty());
        let range = HistoryQuery { from_ms: Some(DAY), to_ms: Some(2 * DAY), ..all() };
        assert_eq!(ids(&a.history_rows(&range).unwrap()), [('c', c), ('w', two)]);
        // The row: its name, heaviest set, record and the lift against its last time.
        let HistoryRow::Workout(w) = &a.history_rows(&all()).unwrap()[0] else { panic!() };
        assert_eq!((w.name.as_str(), w.has_record, w.duration_minutes), ("Push", true, Some(60)));
        assert_eq!(w.top_set.as_ref().map(|t| (t.weight_lb, t.reps)), Some((20.0, 10)));
        assert_eq!(w.lifts.len(), 1);
        assert!((w.lifts[0].pct.unwrap() - 100.0).abs() < 1e-9, "20 × 10 against 10 × 10");
        let HistoryRow::Workout(first) = &a.history_rows(&all()).unwrap()[3] else { panic!() };
        assert_eq!(first.lifts[0].pct, None, "first time on the lift");
        let HistoryRow::Workout(legs) = &a.history_rows(&kind(HistoryKind::Gym)).unwrap()[1] else { panic!() };
        assert_eq!(legs.name, "Legs B", "a key no program names, made readable");
    }

    #[test]
    fn month_headers_count_entries_and_records() {
        let mut a = Avex::open_in_memory().unwrap();
        let tz = jiff::tz::TimeZone::UTC;
        let (nov, dec) = (month_range(2026, 11, &tz).unwrap(), month_range(2026, 12, &tz).unwrap());
        assert_eq!(nov.1, dec.0);
        workout(&mut a, "push", nov.0 + DAY, &[(DB, Load::Lb(10.0), 10)]);
        workout(&mut a, "push", nov.0 + 2 * DAY, &[(DB, Load::Lb(20.0), 10)]);
        workout(&mut a, "push", dec.0 + DAY, &[(DB, Load::Lb(20.0), 12)]);
        let months = a.history_months(&all(), &tz).unwrap();
        assert_eq!(months, [MonthCount { year: 2026, month: 12, sessions: 1, prs: 1 }, MonthCount { year: 2026, month: 11, sessions: 2, prs: 1 }]);
        let dec_only = HistoryQuery { from_ms: Some(dec.0), to_ms: Some(dec.1), ..all() };
        assert_eq!(a.history_rows(&dec_only).unwrap().len(), 1);
        assert!(month_range(2026, 13, &tz).is_err());
    }

    #[test]
    fn a_workouts_page_against_the_last_workout_of_the_same_day() {
        let mut a = Avex::open_in_memory().unwrap();
        let first = workout(&mut a, "push", 0, &[(DB, Load::Lb(10.0), 10), (DB, Load::Lb(10.0), 10)]);
        workout(&mut a, "legs", DAY, &[(DB, Load::Lb(20.0), 15)]);
        let s = a.start_workout("push", 2 * DAY).unwrap();
        a.log_set(&crate::avex::write::LogSet { rpe: Some(8.0), ..set(s, DB, Load::Lb(10.0), 12, 2 * DAY + 1_000) }).unwrap();
        a.log_set(&crate::avex::write::LogSet { rpe: Some(9.0), ..set(s, DB, Load::Lb(20.0), 10, 2 * DAY + 200_000) }).unwrap();
        let skipped = a.skip_exercise(s, "db-fly", None, true, 2 * DAY + 210_000).unwrap();
        a.log_set(&set(s, STACK, Load::Plates(2.0), 10, 2 * DAY + 400_000)).unwrap();
        for k in 0..12 {
            a.conn.execute("INSERT INTO hr_sample (uid, session_id, at_ms, bpm, updated_at) VALUES (?1, ?2, ?3, ?4, 1)",
                params![format!("hr:{k}"), s, 2 * DAY + k * 40_000, 100 + k]).unwrap();
        }
        a.finish_workout(s, 2 * DAY + 600_000).unwrap();
        a.save_note(&crate::avex::workout::NoteTarget::Session(s), "good one", 2 * DAY + 700_000).unwrap();
        let d = a.session(s).unwrap();
        assert_eq!((d.name.as_str(), d.session.journal.as_str(), d.previous.as_ref().map(|p| p.id)), ("Push", "good one", Some(first)));
        assert_eq!(d.volume_change_lb(), Some(120.0 + 200.0 + 300.0 - 200.0));
        assert_eq!(d.set_count_change(), Some(1));
        assert_eq!(d.avg_rpe, Some(8.5));
        assert_eq!(d.exercises.len(), 2, "the skipped lift {skipped} is left out");
        let bench = &d.exercises[0];
        assert_eq!((bench.top_weight_lb, bench.top_set_index, bench.prev_top_weight_lb), (Some(20.0), Some(1), Some(20.0)));
        assert_eq!(bench.logged.sets.iter().map(|x| x.rpe).collect::<Vec<_>>(), [Some(8.0), Some(9.0)]);
        assert!((bench.e1rm_lb.unwrap() - crate::e1rm::epley(20.0, 10)).abs() < 1e-9);
        assert!(!bench.e1rm_is_best, "the legs day's 20 × 15 is higher");
        assert!(!bench.logged.was_pr, "the legs day's 20 × 15 already holds 20 lb at 10 or more reps");
        let hr = d.hr.unwrap();
        assert_eq!((hr.avg_bpm, hr.max_bpm), (105, 111));
        assert_eq!(hr.per_exercise.iter().map(|p| p.0.as_str()).collect::<Vec<_>>(), ["DB Bench Press", "Seated Bench Press"]);
        assert_eq!(d.hr_samples.len(), 12);
        assert!(matches!(a.session(999), Err(AvexError::NotFound(_))));
        // Under ten samples there is no reading.
        assert_eq!(a.session(first).unwrap().hr, None);
    }

    #[test]
    fn a_deleted_workout_gives_its_records_back() {
        let mut a = Avex::open_in_memory().unwrap();
        workout(&mut a, "push", 0, &[(DB, Load::Lb(10.0), 10)]);
        let gone = workout(&mut a, "push", DAY, &[(DB, Load::Lb(20.0), 10)]);
        let later = workout(&mut a, "push", 2 * DAY, &[(DB, Load::Lb(20.0), 10)]);
        assert_eq!(a.session(later).unwrap().session.pr_count, 0, "it only matched the 20s");
        let cursor = a.cursor().unwrap();
        a.delete_workout(gone, 3 * DAY).unwrap();
        assert!(a.cursor().unwrap() > cursor);
        let d = a.session(later).unwrap();
        assert_eq!((d.session.pr_count, d.exercises[0].logged.was_pr), (1, true), "the record comes back");
        assert!(matches!(a.session(gone), Err(AvexError::NotFound(_))));
        assert!(a.history_rows(&all()).unwrap().iter().all(|r| r.date() != DAY));
        assert!(matches!(a.delete_workout(gone, 4 * DAY), Err(AvexError::NotFound(_))));
        let open = a.start_workout("push", 5 * DAY).unwrap();
        assert!(matches!(a.delete_workout(open, 5 * DAY), Err(AvexError::Invalid(_))));
    }

    /// Counts the statements SQLite runs on `a`'s connection while `f` runs (`sqlite3_trace_v2`).
    fn statements<T>(a: &Avex, f: impl FnOnce(&Avex) -> T) -> (T, u32) {
        unsafe extern "C" fn count(_: std::ffi::c_uint, ctx: *mut std::ffi::c_void, _: *mut std::ffi::c_void, _: *mut std::ffi::c_void) -> std::ffi::c_int {
            // SAFETY: `ctx` is the `u32` below, alive while the trace is set.
            unsafe { *(ctx as *mut u32) += 1 };
            0
        }
        let mut n: u32 = 0;
        // SAFETY: the handle is `a`'s open connection; the trace is cleared before `n` goes.
        unsafe {
            let db = a.conn.handle();
            rusqlite::ffi::sqlite3_trace_v2(db, rusqlite::ffi::SQLITE_TRACE_STMT as _, Some(count), &mut n as *mut u32 as *mut _);
        }
        let out = f(a);
        unsafe { rusqlite::ffi::sqlite3_trace_v2(a.conn.handle(), 0, None, std::ptr::null_mut()) };
        (out, n)
    }

    /// Thirty workouts of `lifts` lifts each (two sets a lift, the load rising), a day apart.
    fn thirty(lifts: usize) -> Avex {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let pool = [DB, STACK, crate::avex::workout::tests::FLY, crate::avex::workout::tests::RAISE];
        for d in 0..30i64 {
            let s = a.start_workout("push", d * DAY).unwrap();
            for (k, ex) in pool.iter().take(lifts).enumerate() {
                let load = if *ex == STACK { Load::Plates(2.0 + (d % 3) as f64) } else { Load::Lb(10.0 + 10.0 * (d % 2) as f64) };
                for j in 0..2 {
                    a.log_set(&crate::avex::write::LogSet { rpe: Some(8.0), ..set(s, ex, load, 10 + j, d * DAY + 1 + (k * 2 + j as usize) as i64 * 1000) }).unwrap();
                }
            }
            a.finish_workout(s, d * DAY + 3_600_000).unwrap();
        }
        a
    }

    #[test]
    fn a_page_of_thirty_reads_in_a_fixed_number_of_statements() {
        let page = HistoryQuery { limit: 30, ..Default::default() };
        let (one, few) = (thirty(1), thirty(4));
        let (rows1, n1) = statements(&one, |a| a.history_rows(&page).unwrap());
        let (rows4, n4) = statements(&few, |a| a.history_rows(&page).unwrap());
        assert_eq!((rows1.len(), rows4.len()), (30, 30));
        assert_eq!(n1, n4, "four lifts a workout cost no more statements than one");
        assert!(n4 <= 8, "{n4} statements for a page");
        let id = |a: &Avex| match &a.history_rows(&page).unwrap()[0] { HistoryRow::Workout(w) => w.session.id, _ => panic!() };
        let (i1, i4) = (id(&one), id(&few));
        let (d1, s1b) = statements(&one, |a| a.session(i1).unwrap());
        let (d4, s4) = statements(&few, |a| a.session(i4).unwrap());
        assert_eq!((d1.exercises.len(), d4.exercises.len()), (1, 4));
        assert_eq!(s1b, s4, "a workout's page costs the same with one lift or four");
    }

    /// The batched reads give what the one-lift-at-a-time reads give.
    #[test]
    fn batched_rows_and_page_equal_the_reads_one_lift_at_a_time() {
        let a = thirty(4);
        let rows = a.history_rows(&HistoryQuery { limit: 30, ..Default::default() }).unwrap();
        for r in &rows {
            let HistoryRow::Workout(w) = r else { panic!() };
            let id = w.session.id;
            assert_eq!(w.top_set, crate::avex::train::top_set(&a.conn, id).unwrap());
            let es = a.exercises_of(id).unwrap();
            for (e, l) in es.iter().zip(&w.lifts) {
                let now = best_working_e1rm(&e.sets.iter().map(|s| s.lift()).collect::<Vec<_>>());
                let prev = a.last_session_of(&e.exercise_id, Some(id)).unwrap().and_then(|l| best_working_e1rm(&l.sets.iter().map(|s| s.lift()).collect::<Vec<_>>()));
                let pct = now.zip(prev).filter(|(_, p)| *p > 0.0).map(|(n, p)| (n - p) / p * 100.0).map(|p| if p.abs() < 0.5 { 0.0 } else { p });
                assert_eq!(l.pct, pct, "{} in workout {id}", e.exercise_id);
            }
            let d = a.session(id).unwrap();
            for x in &d.exercises {
                let prev = a.last_session_of(&x.logged.exercise_id, Some(id)).unwrap().and_then(|l| l.sets.iter().filter_map(|s| s.weight_lb).max_by(f64::total_cmp));
                assert_eq!(x.prev_top_weight_lb, prev);
            }
        }
    }

    #[test]
    fn the_count_line_counts_what_the_query_matches() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        assert_eq!(a.history_counts(&all()).unwrap(), HistoryCounts::default());
        workout(&mut a, "push", DAY, &[(DB, Load::Lb(10.0), 10)]);
        workout(&mut a, "push", 2 * DAY, &[(DB, Load::Lb(20.0), 10)]);
        a.conn.execute("INSERT INTO cardio (uid, date, type, duration_min, updated_at) VALUES ('c', 5, 'walk', 30, 1)", []).unwrap();
        assert_eq!(a.history_counts(&all()).unwrap(), HistoryCounts { workouts: 2, cardio: 1, first_at: Some(5) });
        let gym = HistoryQuery { kind: HistoryKind::Gym, ..all() };
        assert_eq!(a.history_counts(&gym).unwrap(), HistoryCounts { workouts: 2, cardio: 0, first_at: Some(DAY) });
        let paged = HistoryQuery { limit: 1, offset: 1, ..all() };
        assert_eq!(a.history_counts(&paged).unwrap().workouts, 2, "paging ignored");
        let none = HistoryQuery { text: "zzz".into(), ..all() };
        assert_eq!(a.history_counts(&none).unwrap(), HistoryCounts::default());
    }
}
