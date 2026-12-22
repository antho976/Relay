//! Stage 2: what the Train page reads (the week, the recent workouts, the last workout against the
//! one before it on the same day) and body weight (RS_STORE.md, "As built: stage 2 API").

use super::read::{session_row, SessionRow, SESSION_COLS};
use super::records::stamp;
use super::{invalid, Avex, AvexError, Result, SessionId};
use rusqlite::{params, OptionalExtension};

/// A cardio entry as the week's marks need it.
#[derive(Debug, Clone, PartialEq)]
pub struct CardioMark {
    pub id: i64,
    /// When it was done, ms.
    pub date: i64,
    /// `cardio.type`, as Kotlin stores it.
    pub kind: String,
    pub duration_min: i64,
}

#[derive(Debug, Clone, PartialEq)]
pub struct WeekView {
    /// Finished workouts started in the range, oldest first (untracked ones included and flagged).
    pub sessions: Vec<SessionRow>,
    pub cardio: Vec<CardioMark>,
}

/// A workout's heaviest set (by pounds): what a History or Recent row leads with.
#[derive(Debug, Clone, PartialEq)]
pub struct TopSet {
    pub exercise_id: String,
    pub name: String,
    pub weight_text: String,
    pub weight_lb: f64,
    pub reps: i32,
    /// The lift's unit as logged (`db|wt|plates|bw`): a stack's top set reads in plates.
    pub unit: String,
}

#[derive(Debug, Clone, PartialEq)]
pub struct RecentSession {
    pub session: SessionRow,
    /// Live sets (warm-ups included, as `set_count`).
    pub sets: i64,
    /// Lifts with a set, skipped ones left out.
    pub lifts: i64,
    pub top_set: Option<TopSet>,
    pub has_record: bool,
}

/// The last finished workout and the finished workout before it with the same day key.
#[derive(Debug, Clone, PartialEq)]
pub struct SameDay {
    pub last: SessionRow,
    pub previous: Option<SessionRow>,
}

impl SameDay {
    /// The last workout's volume minus the previous same-day one's; `None` without one.
    pub fn volume_change_lb(&self) -> Option<f64> {
        self.previous.as_ref().map(|p| self.last.total_volume_lb - p.total_volume_lb)
    }
}

/// One weigh-in (`bodyweight`, one per date).
#[derive(Debug, Clone, PartialEq)]
pub struct BodyWeight {
    /// `YYYY-MM-DD`.
    pub date: String,
    pub weight_lb: f64,
    pub recorded_at: i64,
    pub note: String,
    pub source: String,
}

/// The heaviest set of a session, from `query_row` on [`TOP_SET_SQL`].
pub(crate) const TOP_SET_SQL: &str =
    "SELECT le.exercise_id, le.name, ls.weight_text, ls.weight_lb, ls.reps, le.unit FROM logged_exercise le JOIN logged_set ls ON ls.logged_exercise_id = le.id
     WHERE le.session_id = ?1 AND le.deleted = 0 AND le.skipped = 0 AND ls.deleted = 0 AND ls.weight_lb IS NOT NULL AND ls.duration_seconds IS NULL
     ORDER BY ls.weight_lb DESC, ls.reps DESC, le.order_index, ls.set_index LIMIT 1";

pub(crate) fn top_set(conn: &rusqlite::Connection, s: SessionId) -> Result<Option<TopSet>> {
    Ok(conn.prepare_cached(TOP_SET_SQL)?.query_row([s], |r| Ok(TopSet {
        exercise_id: r.get(0)?, name: r.get(1)?, weight_text: r.get(2)?, weight_lb: r.get(3)?, reps: r.get(4)?, unit: r.get(5)?,
    })).optional()?)
}

/// Kotlin `SessionDao.previousFinishedForDay`: the finished, tracked workout on the same day key
/// that finished before this one (ties by id).
pub(crate) fn previous_same_day(conn: &rusqlite::Connection, s: &SessionRow) -> Result<Option<SessionRow>> {
    Ok(conn.prepare_cached(&format!(
        "SELECT {SESSION_COLS} FROM session
         WHERE day_key = ?1 AND finished_at IS NOT NULL AND deleted = 0 AND is_untracked = 0 AND id <> ?2
           AND (finished_at < ?3 OR (finished_at = ?3 AND id < ?2))
         ORDER BY finished_at DESC, id DESC LIMIT 1"
    ))?.query_row(params![s.day_key, s.id, s.finished_at.unwrap_or(i64::MAX)], session_row).optional()?)
}

impl Avex {
    /// Finished workouts started in `[from_ms, to_ms)` and cardio done in it, oldest first: the
    /// marks of This week.
    pub fn week(&self, from_ms: i64, to_ms: i64) -> Result<WeekView> {
        let sessions = self.conn.prepare_cached(&format!(
            "SELECT {SESSION_COLS} FROM session WHERE started_at >= ?1 AND started_at < ?2 AND finished_at IS NOT NULL AND deleted = 0
             ORDER BY started_at, id"
        ))?.query_map(params![from_ms, to_ms], session_row)?.collect::<rusqlite::Result<_>>()?;
        let cardio = self.conn.prepare_cached(
            "SELECT id, date, type, duration_min FROM cardio WHERE date >= ?1 AND date < ?2 AND deleted = 0 ORDER BY date, id",
        )?.query_map(params![from_ms, to_ms], |r| Ok(CardioMark { id: r.get(0)?, date: r.get(1)?, kind: r.get(2)?, duration_min: r.get(3)? }))?
            .collect::<rusqlite::Result<_>>()?;
        Ok(WeekView { sessions, cardio })
    }

    /// The `limit` most recent finished workouts, newest first, each with its set and lift counts,
    /// its heaviest set and whether it set a record.
    pub fn recent_sessions(&self, limit: usize) -> Result<Vec<RecentSession>> {
        let sessions: Vec<SessionRow> = self.conn.prepare_cached(&format!(
            "SELECT {SESSION_COLS} FROM session WHERE finished_at IS NOT NULL AND deleted = 0 ORDER BY started_at DESC, id DESC LIMIT ?1"
        ))?.query_map([limit as i64], session_row)?.collect::<rusqlite::Result<_>>()?;
        sessions.into_iter().map(|session| {
            let (sets, lifts): (i64, i64) = self.conn.prepare_cached(
                "SELECT COUNT(*), COUNT(DISTINCT CASE WHEN le.skipped = 0 THEN le.id END) FROM logged_exercise le
                 JOIN logged_set ls ON ls.logged_exercise_id = le.id WHERE le.session_id = ?1 AND le.deleted = 0 AND ls.deleted = 0",
            )?.query_row([session.id], |r| Ok((r.get(0)?, r.get(1)?)))?;
            let top_set = top_set(&self.conn, session.id)?;
            Ok(RecentSession { has_record: session.pr_count > 0, sets, lifts, top_set, session })
        }).collect()
    }

    /// A workout's working sets by lift (warm-ups and skipped lifts left out), busiest first: what
    /// Train's Recent lights its small figure from, without reading the whole workout.
    pub fn session_lift_sets(&self, id: SessionId) -> Result<Vec<(String, u32)>> {
        Ok(self.conn.prepare_cached(
            "SELECT le.exercise_id, COUNT(*) FROM logged_exercise le JOIN logged_set ls ON ls.logged_exercise_id = le.id
             WHERE le.session_id = ?1 AND le.deleted = 0 AND le.skipped = 0 AND ls.deleted = 0 AND COALESCE(ls.set_type, '') <> 'warmup'
             GROUP BY le.exercise_id ORDER BY COUNT(*) DESC, le.exercise_id",
        )?.query_map([id], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?)
    }

    /// The last finished workout and the one before it **with the same day key** (an upper day is
    /// compared with the last upper day, never with whatever came before it).
    pub fn last_vs_same_day(&self) -> Result<Option<SameDay>> {
        let last = self.conn.prepare_cached(&format!(
            "SELECT {SESSION_COLS} FROM session WHERE finished_at IS NOT NULL AND deleted = 0 AND is_untracked = 0
             ORDER BY finished_at DESC, id DESC LIMIT 1"
        ))?.query_row([], session_row).optional()?;
        let Some(last) = last else { return Ok(None) };
        let previous = previous_same_day(&self.conn, &last)?;
        Ok(Some(SameDay { last, previous }))
    }

    /// One weigh-in per date: a second on the same date replaces the first (Kotlin's REPLACE). The
    /// uid is derived, `bw:<date>`, so both devices name the same row.
    pub fn log_body_weight(&mut self, date: jiff::civil::Date, lb: f64, now: i64) -> Result<()> {
        if !lb.is_finite() || lb <= 0.0 { return invalid("A body weight is above zero"); }
        let day = date.to_string();
        let tx = self.conn.transaction()?;
        tx.prepare_cached(
            "INSERT INTO bodyweight (uid, date, weight_lb, recorded_at, updated_at) VALUES ('bw:' || ?1, ?1, ?2, ?3, ?3)
             ON CONFLICT(date) DO UPDATE SET weight_lb = excluded.weight_lb, recorded_at = excluded.recorded_at, source = 'manual', deleted = 0,
                 updated_at = MAX(excluded.updated_at, MIN(bodyweight.updated_at, 4000000000000000) + 1)",
        )?.execute(params![day, lb, now])?;
        tx.commit()?;
        Ok(())
    }

    /// Deletes a date's weigh-in (soft, a stamped change).
    pub fn delete_body_weight(&mut self, date: jiff::civil::Date, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let n = tx.prepare_cached(&format!("UPDATE bodyweight SET deleted = 1, {} WHERE date = ?1 AND deleted = 0", stamp("?2")))?
            .execute(params![date.to_string(), now])?;
        if n == 0 { return Err(AvexError::NotFound(format!("No weigh-in on {date}"))); }
        tx.commit()?;
        Ok(())
    }

    /// Weigh-ins from `from` to `to`, both included, oldest first.
    pub fn body_weights(&self, from: jiff::civil::Date, to: jiff::civil::Date) -> Result<Vec<BodyWeight>> {
        Ok(self.conn.prepare_cached(
            "SELECT date, weight_lb, recorded_at, note, source FROM bodyweight WHERE date >= ?1 AND date <= ?2 AND deleted = 0 ORDER BY date",
        )?.query_map(params![from.to_string(), to.to_string()], |r| Ok(BodyWeight {
            date: r.get(0)?, weight_lb: r.get(1)?, recorded_at: r.get(2)?, note: r.get(3)?, source: r.get(4)?,
        }))?.collect::<rusqlite::Result<_>>()?)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::avex::workout::tests::{set, DB, STACK};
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

    #[test]
    fn the_week_at_zero_one_and_many() {
        let mut a = Avex::open_in_memory().unwrap();
        assert_eq!(a.week(0, 7 * DAY).unwrap(), WeekView { sessions: vec![], cardio: vec![] });
        let one = workout(&mut a, "upper", DAY, &[(DB, Load::Lb(20.0), 10)]);
        let w = a.week(0, 7 * DAY).unwrap();
        assert_eq!(w.sessions.iter().map(|s| s.id).collect::<Vec<_>>(), [one]);
        let two = workout(&mut a, "lower", 3 * DAY, &[(DB, Load::Lb(10.0), 10)]);
        let three = workout(&mut a, "upper", 5 * DAY, &[(DB, Load::Lb(20.0), 12)]);
        workout(&mut a, "upper", 8 * DAY, &[(DB, Load::Lb(20.0), 12)]); // next week
        let gone = workout(&mut a, "upper", 6 * DAY + 1, &[(DB, Load::Lb(20.0), 8)]);
        a.delete_workout(gone, 9 * DAY).unwrap();
        let open = a.start_workout("lower", 6 * DAY).unwrap(); // not finished
        a.conn.execute("INSERT INTO cardio (uid, date, type, duration_min, updated_at) VALUES ('c1', ?1, 'walk', 20, 1), ('c2', ?2, 'run', 30, 1)",
            params![4 * DAY, 9 * DAY]).unwrap();
        let w = a.week(0, 7 * DAY).unwrap();
        assert_eq!(w.sessions.iter().map(|s| s.id).collect::<Vec<_>>(), [one, two, three], "open {open} and deleted left out");
        assert_eq!(w.cardio.iter().map(|c| (c.kind.as_str(), c.duration_min)).collect::<Vec<_>>(), [("walk", 20)]);
    }

    #[test]
    fn recent_sessions_count_sets_and_lifts_with_the_top_set_and_record() {
        let mut a = Avex::open_in_memory().unwrap();
        assert!(a.recent_sessions(3).unwrap().is_empty());
        let one = workout(&mut a, "upper", 0, &[(DB, Load::Lb(10.0), 10)]);
        let r = a.recent_sessions(3).unwrap();
        assert_eq!((r.len(), r[0].session.id, r[0].sets, r[0].lifts, r[0].has_record), (1, one, 1, 1, false));
        let two = workout(&mut a, "upper", DAY, &[(DB, Load::Lb(20.0), 10), (DB, Load::Lb(20.0), 8), (STACK, Load::Plates(2.0), 10)]);
        let three = workout(&mut a, "lower", 2 * DAY, &[(DB, Load::Lb(10.0), 5)]);
        let four = workout(&mut a, "lower", 3 * DAY, &[(DB, Load::Lb(10.0), 5)]);
        let r = a.recent_sessions(3).unwrap();
        assert_eq!(r.iter().map(|x| x.session.id).collect::<Vec<_>>(), [four, three, two]);
        let t = &r[2];
        assert_eq!((t.sets, t.lifts, t.has_record), (3, 2, true));
        let top = t.top_set.clone().unwrap();
        assert_eq!((top.exercise_id.as_str(), top.weight_text.as_str(), top.weight_lb, top.reps), (STACK, "2 plates", 30.0, 10));
    }

    #[test]
    fn a_workouts_working_sets_are_counted_by_lift() {
        let mut a = Avex::open_in_memory().unwrap();
        let id = workout(&mut a, "upper", 0, &[(DB, Load::Lb(20.0), 10), (STACK, Load::Plates(2.0), 10), (STACK, Load::Plates(2.0), 9)]);
        assert_eq!(a.session_lift_sets(id).unwrap(), [(STACK.to_string(), 2), (DB.to_string(), 1)], "busiest first");
        a.conn.execute("UPDATE logged_set SET set_type = 'warmup' WHERE id = (SELECT MIN(ls.id) FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id WHERE le.session_id = ?1 AND le.exercise_id = ?2)", params![id, STACK]).unwrap();
        assert_eq!(a.session_lift_sets(id).unwrap().iter().map(|x| x.1).sum::<u32>(), 2, "a warm-up is not a working set");
        assert!(a.session_lift_sets(id + 99).unwrap().is_empty());
    }

    #[test]
    fn the_last_workout_is_compared_with_the_last_one_on_the_same_day() {
        let mut a = Avex::open_in_memory().unwrap();
        assert!(a.last_vs_same_day().unwrap().is_none());
        let upper = workout(&mut a, "upper", 0, &[(DB, Load::Lb(20.0), 10)]);
        let first = a.last_vs_same_day().unwrap().unwrap();
        assert_eq!((first.last.id, first.previous.clone(), first.volume_change_lb()), (upper, None, None));
        workout(&mut a, "lower", DAY, &[(DB, Load::Lb(10.0), 10)]);
        let upper2 = workout(&mut a, "upper", 2 * DAY, &[(DB, Load::Lb(20.0), 12)]);
        let c = a.last_vs_same_day().unwrap().unwrap();
        assert_eq!((c.last.id, c.previous.as_ref().map(|p| p.id)), (upper2, Some(upper)), "not the lower day in between");
        assert_eq!(c.volume_change_lb(), Some(40.0));
        // An untracked upper day is no comparison.
        let un = workout(&mut a, "upper", 3 * DAY, &[(DB, Load::Lb(20.0), 1)]);
        a.conn.execute("UPDATE session SET is_untracked = 1 WHERE id = ?1", [un]).unwrap();
        assert_eq!(a.last_vs_same_day().unwrap().unwrap().last.id, upper2);
    }

    #[test]
    fn body_weight_replaces_by_date_and_deletes() {
        let mut a = Avex::open_in_memory().unwrap();
        let d = jiff::civil::date(2026, 12, 1);
        a.log_body_weight(d, 181.0, 1_000).unwrap();
        a.log_body_weight(d, 180.4, 2_000).unwrap();
        a.log_body_weight(jiff::civil::date(2026, 11, 30), 182.0, 500).unwrap();
        let all = a.body_weights(jiff::civil::date(2026, 11, 1), d).unwrap();
        assert_eq!(all.iter().map(|b| (b.date.as_str(), b.weight_lb)).collect::<Vec<_>>(), [("2026-11-30", 182.0), ("2026-12-01", 180.4)]);
        let (uid, at): (String, i64) = a.conn.query_row("SELECT uid, updated_at FROM bodyweight WHERE date = '2026-12-01'", [], |r| Ok((r.get(0)?, r.get(1)?))).unwrap();
        assert_eq!((uid.as_str(), at), ("bw:2026-12-01", 2_000));
        a.delete_body_weight(d, 3_000).unwrap();
        assert_eq!(a.body_weights(d, d).unwrap(), vec![]);
        assert!(matches!(a.delete_body_weight(d, 3_001), Err(AvexError::NotFound(_))));
        a.log_body_weight(d, 179.0, 4_000).unwrap();
        assert_eq!(a.body_weights(d, d).unwrap()[0].weight_lb, 179.0, "the same row comes back");
        let rows: i64 = a.conn.query_row("SELECT COUNT(*) FROM bodyweight", [], |r| r.get(0)).unwrap();
        assert_eq!(rows, 2);
        assert!(matches!(a.log_body_weight(d, 0.0, 5_000), Err(AvexError::Invalid(_))));
    }
}
