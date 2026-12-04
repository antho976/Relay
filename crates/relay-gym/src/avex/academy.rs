//! The Academy's reads and writes (stage 6): the `lesson_event` ledger, opened and finished
//! written once each, and what the lessons' "Your numbers" read. No migration: the table is
//! migration 1's, and the Kotlin backup's rows come in through the import.

use super::{new_uid, Avex, Result, SessionDetail};
use crate::academy::{self, Event, EventKind};
use crate::library::{self, ExerciseUnit};
use jiff::tz::TimeZone;
use rusqlite::params;

/// What the Academy reads besides the coach's data.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct AcademyReads {
    /// The whole ledger, oldest first (imported Kotlin rows included, under their own ids).
    pub events: Vec<Event>,
    /// The last finished workout, whole.
    pub last_workout: Option<SessionDetail>,
    /// The last finished workout with a dumbbell lift in it, whole (the light-dumbbell lesson).
    pub last_dumbbell: Option<SessionDetail>,
    /// This week's working sets per muscle (Monday on), most first: (muscle, sets).
    pub week_sets: Vec<(String, i64)>,
}

impl Avex {
    /// The ledger, oldest first.
    pub fn lesson_events(&self) -> Result<Vec<Event>> {
        Ok(self
            .conn
            .prepare_cached("SELECT lesson_id, kind, at_ms FROM lesson_event WHERE deleted = 0 ORDER BY at_ms, id")?
            .query_map([], |r| Ok(Event { lesson_id: r.get(0)?, kind: r.get(1)?, at_ms: r.get(2)? }))?
            .collect::<rusqlite::Result<_>>()?)
    }

    /// A lesson opened or finished, once each (Kotlin `record(once = true)`): a retired id records
    /// against the lesson that absorbed it, an unknown id records nothing. True when a row was
    /// written. Finishing also counts as opening.
    pub fn record_lesson(&mut self, lesson_id: &str, kind: EventKind, now: i64) -> Result<bool> {
        let Some(l) = academy::lesson(lesson_id) else { return Ok(false) };
        let tx = self.conn.transaction()?;
        let mut wrote = false;
        let kinds: &[EventKind] = if kind == EventKind::Completed { &[EventKind::Opened, EventKind::Completed] } else { &[kind] };
        for k in kinds {
            // Retired ids in the ledger count too: an imported "opened" under an old id is opened.
            let ids: Vec<String> = tx
                .prepare_cached("SELECT DISTINCT lesson_id FROM lesson_event WHERE kind = ?1 AND deleted = 0")?
                .query_map([k.code()], |r| r.get(0))?
                .collect::<rusqlite::Result<_>>()?;
            if ids.iter().any(|i| academy::canonical(i) == l.id) {
                continue;
            }
            tx.prepare_cached("INSERT INTO lesson_event (uid, lesson_id, kind, at_ms, updated_at) VALUES (?1, ?2, ?3, ?4, ?4)")?
                .execute(params![new_uid(), l.id, k.code(), now])?;
            wrote = true;
        }
        tx.commit()?;
        Ok(wrote)
    }

    /// Everything the Academy's pages read from the store at `now`.
    pub fn academy_reads(&self, now: i64, tz: &TimeZone) -> Result<AcademyReads> {
        let events = self.lesson_events()?;
        let recent = self.recent_sessions(12)?;
        let last_workout = match recent.first() {
            Some(r) => Some(self.session(r.session.id)?),
            None => None,
        };
        let mut last_dumbbell = None;
        for r in &recent {
            let d = if last_workout.as_ref().is_some_and(|w| w.session.id == r.session.id) {
                last_workout.clone().unwrap_or_else(|| unreachable!())
            } else {
                self.session(r.session.id)?
            };
            if d.exercises.iter().any(|e| e.logged.unit == ExerciseUnit::Dumbbell.code() && !e.logged.skipped) {
                last_dumbbell = Some(d);
                break;
            }
        }
        let from = crate::week::monday_start_ms(now, tz);
        let week = self.week(from, now + 1)?;
        let ids: Vec<i64> = week.sessions.iter().map(|s| s.id).collect();
        let many = self.exercises_of_many(&ids)?;
        let mut per: Vec<(String, i64)> = Vec::new();
        for ex in many.values().flatten().filter(|e| !e.skipped) {
            let Some(def) = library::by_id(&ex.exercise_id) else { continue };
            let n = ex.sets.iter().filter(|s| !s.is_warmup()).count() as i64;
            if n == 0 {
                continue;
            }
            let name = def.muscle.display_name().to_string();
            match per.iter_mut().find(|(m, _)| *m == name) {
                Some(p) => p.1 += n,
                None => per.push((name, n)),
            }
        }
        per.sort_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(&b.0)));
        Ok(AcademyReads { events, last_workout, last_dumbbell, week_sets: per })
    }
}
