//! Record flags and session totals, kept true inside the write that changes them. The rules are
//! `crate::records::pr_flags` and `crate::units::session_volume_lb`; this file only feeds them rows
//! and writes back what changed, each change stamped so sync carries it.
//!
//! Every live set counts, warm-ups included: the ported rules take the sets they are given and
//! Kotlin's `LoggedSet` counts warm-ups toward volume and records (GYMAP-46; review decision 9).

use super::{Result, SessionId};
use crate::e1rm::LiftSet;
use rusqlite::{params, Connection};
use std::collections::{BTreeSet, HashMap};

/// The stamp an update writes, `now` being parameter `p`: never backwards, saturating at
/// [`super::STAMP_CEILING`] (relay-money's rule).
pub(crate) fn stamp(p: &str) -> String {
    format!("updated_at = MAX({p}, MIN(updated_at, 4000000000000000) + 1)")
}

/// Replays one lift oldest-first through [`crate::records::pr_flags`] in one query and writes back
/// the set flags, exercise `was_pr` and finished sessions' `pr_count` that changed. Returns the
/// sessions whose flags changed.
pub(crate) fn recompute_lift(conn: &Connection, exercise_id: &str, now: i64) -> Result<BTreeSet<SessionId>> {
    // (set id, lift, is_pr now, logged exercise, session)
    let rows: Vec<(i64, LiftSet, bool, i64, SessionId)> = conn.prepare_cached(
        "SELECT ls.id, ls.weight_lb, ls.reps, ls.is_assisted, ls.duration_seconds, ls.is_pr, le.id, s.id
         FROM logged_exercise le JOIN session s ON s.id = le.session_id JOIN logged_set ls ON ls.logged_exercise_id = le.id
         WHERE le.exercise_id = ?1 AND le.deleted = 0 AND s.deleted = 0 AND ls.deleted = 0
         ORDER BY s.started_at, s.id, le.order_index, ls.set_index, ls.id",
    )?.query_map([exercise_id], |r| Ok((
        r.get(0)?,
        LiftSet { weight_lb: r.get(1)?, reps: r.get(2)?, assisted: r.get(3)?, duration_seconds: r.get(4)? },
        r.get(5)?, r.get(6)?, r.get(7)?,
    )))?.collect::<rusqlite::Result<_>>()?;

    let mut set_flag = conn.prepare_cached(&format!("UPDATE logged_set SET is_pr = ?1, {} WHERE id = ?2", stamp("?3")))?;
    let mut prior: Vec<LiftSet> = Vec::new();
    let mut was_pr: HashMap<i64, bool> = HashMap::new();
    let mut changed = BTreeSet::new();
    let mut i = 0;
    while i < rows.len() {
        let session = rows[i].4;
        let end = rows[i..].iter().position(|r| r.4 != session).map_or(rows.len(), |n| i + n);
        let current: Vec<LiftSet> = rows[i..end].iter().map(|r| r.1).collect();
        let (flags, _) = crate::records::pr_flags(&prior, !prior.is_empty(), &current);
        for (row, flag) in rows[i..end].iter().zip(flags) {
            *was_pr.entry(row.3).or_default() |= flag;
            if row.2 != flag {
                set_flag.execute(params![flag, row.0, now])?;
                changed.insert(session);
            }
        }
        prior.extend(current);
        i = end;
    }

    // Exercises of the lift whose flag differs, those left with no live set included.
    let exercises: Vec<(i64, bool, SessionId)> = conn.prepare_cached(
        "SELECT id, was_pr, session_id FROM logged_exercise WHERE exercise_id = ?1 AND deleted = 0",
    )?.query_map([exercise_id], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))?.collect::<rusqlite::Result<_>>()?;
    let mut le_flag = conn.prepare_cached(&format!("UPDATE logged_exercise SET was_pr = ?1, {} WHERE id = ?2", stamp("?3")))?;
    for (id, stored, session) in exercises {
        let flag = was_pr.get(&id).copied().unwrap_or(false);
        if flag != stored {
            le_flag.execute(params![flag, id, now])?;
            changed.insert(session);
        }
    }
    for s in &changed {
        refresh_totals(conn, *s, now)?;
    }
    Ok(changed)
}

/// What a finished session stores about itself: volume, set count and record count.
#[derive(Debug, Clone, Copy, PartialEq)]
pub(crate) struct Totals {
    pub volume_lb: f64,
    pub set_count: i64,
    pub pr_count: i64,
}

pub(crate) fn totals_of(conn: &Connection, session: SessionId) -> Result<Totals> {
    let sets: Vec<(Option<f64>, i32, Option<i32>)> = conn.prepare_cached(
        "SELECT ls.weight_lb, ls.reps, ls.duration_seconds FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
         WHERE le.session_id = ?1 AND le.deleted = 0 AND ls.deleted = 0",
    )?.query_map([session], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))?.collect::<rusqlite::Result<_>>()?;
    // Kotlin: `prCount = loggedExerciseDao.forSession(id).count { it.wasPr }`, `setCount = sets.size`.
    let pr_count: i64 = conn.prepare_cached("SELECT COUNT(*) FROM logged_exercise WHERE session_id = ?1 AND deleted = 0 AND was_pr = 1")?
        .query_row([session], |r| r.get(0))?;
    Ok(Totals { set_count: sets.len() as i64, volume_lb: crate::units::session_volume_lb(sets), pr_count })
}

/// Rewrites a finished session's stored totals when they no longer match its sets. A workout in
/// progress keeps zeros until it is finished, as Kotlin's does.
pub(crate) fn refresh_totals(conn: &Connection, session: SessionId, now: i64) -> Result<()> {
    let finished: bool = conn.prepare_cached("SELECT finished_at IS NOT NULL AND deleted = 0 FROM session WHERE id = ?1")?
        .query_row([session], |r| r.get(0))?;
    if !finished { return Ok(()); }
    let t = totals_of(conn, session)?;
    conn.prepare_cached(&format!(
        "UPDATE session SET total_volume_lb = ?1, set_count = ?2, pr_count = ?3, {}
         WHERE id = ?4 AND (total_volume_lb <> ?1 OR set_count <> ?2 OR pr_count <> ?3)"
    , stamp("?5")))?.execute(params![t.volume_lb, t.set_count, t.pr_count, session, now])?;
    Ok(())
}
