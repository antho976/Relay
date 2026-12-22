//! Stage 9: Health Connect's rows in the store (RS_STORE.md, "As built: stage 9"), and the week the
//! training reminder reads. The rows come from [`crate::health::rows`]; this only writes them, in
//! one transaction, by these rules:
//! - a daily reading (`health_reading`) is replaced whole for every date its read covered;
//! - a weigh-in lands in `bodyweight` with `source = 'health_connect'`, keyed by its date (the
//!   table's one row a date): a date the owner logged by hand, or deleted, is left alone, and a
//!   re-read changes the row only when the scale's figure for that date changed;
//! - a recorded session lands in `cardio` under uid `hc:<Health Connect record id>`: a uid already
//!   there (even deleted, or edited since) is never touched again, and a session overlapping one
//!   the owner logged by hand is not brought in.

use super::{Avex, Result};
use crate::health::{DayReading, Kind, Rows};
use crate::reminder::{self, Prefs, Week};
use crate::week::{date_of, start_of_day_ms, DAY_MS};
use jiff::civil::Date;
use jiff::tz::TimeZone;
use rusqlite::{params, OptionalExtension};

/// What one apply wrote.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct HealthApplied {
    pub readings: usize,
    pub weights: usize,
    pub sessions: usize,
}

/// The reminder's settings and week, read together.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct ReminderWeek {
    pub prefs: Prefs,
    pub week: Week,
}

impl Avex {
    /// When each kind was last read without error.
    pub fn health_last_read(&self) -> Result<Vec<(Kind, i64)>> {
        let rows: Vec<(String, i64)> = self.conn.prepare_cached("SELECT kind, read_at FROM health_read ORDER BY kind")?
            .query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        Ok(rows.into_iter().filter_map(|(k, at)| Some((Kind::parse(&k)?, at))).collect())
    }

    /// Writes one read's rows (see the module's rules).
    pub fn apply_health(&mut self, rows: &Rows, now: i64) -> Result<HealthApplied> {
        let mut n = HealthApplied::default();
        let tx = self.conn.transaction()?;
        for (kind, first) in &rows.replaces {
            tx.prepare_cached("DELETE FROM health_reading WHERE kind = ?1 AND date >= ?2")?.execute(params![kind.code(), first.to_string()])?;
        }
        for r in &rows.readings {
            n.readings += tx.prepare_cached(
                "INSERT OR REPLACE INTO health_reading (date, kind, value, at_ms, source, read_at) VALUES (?1, ?2, ?3, ?4, 'health_connect', ?5)",
            )?.execute(params![r.date.to_string(), r.kind.code(), r.value, r.at, now])?;
        }
        for w in &rows.weights {
            let day = w.date.to_string();
            let have: Option<(String, bool, f64)> = tx.prepare_cached("SELECT source, deleted, weight_lb FROM bodyweight WHERE date = ?1")?
                .query_row([&day], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).optional()?;
            n.weights += match have {
                None => tx.prepare_cached(
                    "INSERT INTO bodyweight (uid, date, weight_lb, recorded_at, source, updated_at) VALUES ('bw:' || ?1, ?1, ?2, ?3, 'health_connect', ?4)",
                )?.execute(params![day, w.lb, w.at, now])?,
                Some((src, false, lb)) if src == "health_connect" && (lb - w.lb).abs() > 1e-9 => tx.prepare_cached(&format!(
                    "UPDATE bodyweight SET weight_lb = ?2, recorded_at = ?3, {} WHERE date = ?1", super::records::stamp("?4")))?
                    .execute(params![day, w.lb, w.at, now])?,
                _ => 0,
            };
        }
        for s in &rows.sessions {
            let uid = format!("hc:{}", s.id);
            let end = s.start + s.minutes as i64 * 60_000;
            let known = tx.prepare_cached("SELECT 1 FROM cardio WHERE uid = ?1")?.query_row([&uid], |_| Ok(())).optional()?.is_some();
            let by_hand = tx.prepare_cached(
                "SELECT 1 FROM cardio WHERE deleted = 0 AND source = 'manual' AND type <> 'rest' AND date < ?2 AND date + MAX(duration_min, 1) * 60000 > ?1 LIMIT 1",
            )?.query_row(params![s.start, end], |_| Ok(())).optional()?.is_some();
            if known || by_hand { continue; }
            n.sessions += tx.prepare_cached(
                "INSERT INTO cardio (uid, date, type, duration_min, note, source, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, 'health_connect', ?6)",
            )?.execute(params![uid, s.start, s.kind, s.minutes, (!s.title.trim().is_empty()).then(|| s.title.trim().to_string()), now])?;
        }
        for (kind, _) in &rows.read {
            tx.prepare_cached("INSERT OR REPLACE INTO health_read (kind, read_at) VALUES (?1, ?2)")?.execute(params![kind.code(), now])?;
        }
        tx.commit()?;
        Ok(n)
    }

    /// The daily readings taken from `from_ms` to `to_ms`, oldest first.
    pub fn health_readings(&self, from_ms: i64, to_ms: i64) -> Result<Vec<DayReading>> {
        let rows: Vec<(String, String, f64, i64)> = self.conn.prepare_cached(
            "SELECT date, kind, value, at_ms FROM health_reading WHERE at_ms >= ?1 AND at_ms <= ?2 ORDER BY date, kind",
        )?.query_map([from_ms, to_ms], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?)))?.collect::<rusqlite::Result<_>>()?;
        Ok(rows.into_iter().filter_map(|(d, k, value, at)| Some(DayReading { date: d.parse().ok()?, kind: Kind::parse(&k)?, value, at })).collect())
    }

    /// Profile › Body's "From the watch": the seven dates ending `today` against the seven before.
    pub fn watch_week(&self, today: Date, tz: &TimeZone) -> Result<crate::health::WatchWeek> {
        let to = start_of_day_ms(today, tz) + 2 * DAY_MS;
        Ok(crate::health::watch_week(&self.health_readings(to - 17 * DAY_MS, to)?, today))
    }

    /// The reminder's settings (Kotlin's keys; off, 18:00, no quiet hours unless set).
    pub fn reminder_prefs(&self) -> Result<Prefs> {
        let s = |k: &str| self.setting(k);
        Ok(Prefs::read(s(reminder::ENABLED_KEY)?.as_deref(), s(reminder::HOUR_KEY)?.as_deref(), s(reminder::QUIET_KEY)?.as_deref(),
            s(reminder::QUIET_START_KEY)?.as_deref(), s(reminder::QUIET_END_KEY)?.as_deref()))
    }

    /// The reminder's settings (Kotlin's keys) and the week it reads, around `now`.
    pub fn reminder_week(&self, now: i64, tz: &TimeZone) -> Result<ReminderWeek> {
        let prefs = self.reminder_prefs()?;
        let schedule = self.schedule()?.unwrap_or_default();
        let names = self.program()?.map(|p| p.days.iter().map(|d| (d.day_key.clone(), d.name.clone())).collect()).unwrap_or_default();
        let since = now - 40 * DAY_MS;
        let starts: Vec<i64> = self.conn.prepare_cached("SELECT started_at FROM session WHERE deleted = 0 AND started_at >= ?1 ORDER BY started_at")?
            .query_map([since], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
        let mut trained: Vec<Date> = starts.iter().map(|at| date_of(*at, tz)).collect();
        trained.dedup();
        let last: Option<i64> = self.conn.prepare_cached("SELECT MAX(started_at) FROM session WHERE deleted = 0 AND finished_at IS NOT NULL AND is_untracked = 0")?
            .query_row([], |r| r.get(0))?;
        let holidays = self.conn.prepare_cached("SELECT start_date, end_date FROM vacation WHERE deleted = 0")?
            .query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)))?.collect::<rusqlite::Result<Vec<_>>>()?
            .into_iter().filter_map(|(a, b)| Some((a.parse().ok()?, b.parse().ok()?))).collect();
        Ok(ReminderWeek { prefs, week: Week { schedule, names, trained, holidays, last_trained: last.map(|at| date_of(at, tz)) } })
    }
}

/// A holiday the owner set: its row and its first and last days. The reminder stays quiet on its
/// days and the coach reads them (readiness, the weekly pass).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Holiday {
    pub id: i64,
    pub start: Date,
    pub end: Date,
}

/// The longest holiday, in days.
pub const HOLIDAY_MAX_DAYS: i64 = 90;

impl Avex {
    /// The holidays not over by `today`, earliest first.
    pub fn holidays(&self, today: Date) -> Result<Vec<Holiday>> {
        let rows = self.conn.prepare_cached("SELECT id, start_date, end_date FROM vacation WHERE deleted = 0")?
            .query_map([], |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?)))?
            .collect::<rusqlite::Result<Vec<_>>>()?;
        let mut v: Vec<Holiday> = rows.into_iter()
            .filter_map(|(id, a, b)| Some(Holiday { id, start: a.parse().ok()?, end: b.parse().ok()? }))
            .filter(|h| h.end >= today)
            .collect();
        v.sort_by_key(|h| (h.start, h.id));
        Ok(v)
    }

    /// Set a holiday from `start` to `end`, both days included.
    pub fn add_holiday(&mut self, start: Date, end: Date, now: i64) -> Result<i64> {
        if end < start { return super::invalid("A holiday ends on or after its first day"); }
        if (end - start).get_days() as i64 >= HOLIDAY_MAX_DAYS { return super::invalid(format!("A holiday is {HOLIDAY_MAX_DAYS} days at most")); }
        self.conn.prepare_cached("INSERT INTO vacation (uid, start_date, end_date, updated_at) VALUES (?1, ?2, ?3, ?4)")?
            .execute(params![super::new_uid(), start.to_string(), end.to_string(), now])?;
        Ok(self.conn.last_insert_rowid())
    }

    /// Take a holiday away.
    pub fn remove_holiday(&mut self, id: i64, now: i64) -> Result<()> {
        self.conn.prepare_cached(&format!("UPDATE vacation SET deleted = 1, {} WHERE id = ?1 AND deleted = 0", super::records::stamp("?2")))?
            .execute(params![id, now])?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::health::{parse, rows, NIGHT_REACH_MS};
    use crate::week::{plus_days, HOUR_MS};
    use jiff::civil::date;

    const TUE: Date = date(2026, 12, 1);

    #[test]
    fn a_holiday_set_is_listed_quiets_the_reminder_and_is_taken_away() {
        let mut a = Avex::open_in_memory().unwrap();
        assert!(a.add_holiday(date(2026, 12, 24), date(2026, 12, 23), 1).is_err(), "ends before it starts");
        assert!(a.add_holiday(TUE, date(2027, 6, 1), 1).is_err(), "too long");
        let id = a.add_holiday(date(2026, 12, 24), date(2027, 1, 2), 1).unwrap();
        let past = a.add_holiday(date(2026, 11, 1), date(2026, 11, 3), 1).unwrap();
        let h = a.holidays(TUE).unwrap();
        assert_eq!(h, vec![Holiday { id, start: date(2026, 12, 24), end: date(2027, 1, 2) }], "the one over is not listed");
        let r = a.reminder_week(at(TUE, 9.0), &tz()).unwrap();
        assert!(r.week.holidays.contains(&(date(2026, 12, 24), date(2027, 1, 2))));
        a.remove_holiday(id, 2).unwrap();
        a.remove_holiday(past, 2).unwrap();
        assert!(a.holidays(TUE).unwrap().is_empty());
        assert!(a.reminder_week(at(TUE, 9.0), &tz()).unwrap().week.holidays.is_empty());
    }
    fn tz() -> TimeZone { TimeZone::UTC }
    fn at(d: Date, h: f64) -> i64 { start_of_day_ms(d, &tz()) + (h * HOUR_MS as f64) as i64 }
    fn done(k: Kind, from: Date) -> String {
        format!("done\t{}\t{}\t{}\n", k.code(), start_of_day_ms(from, &tz()) - if k == Kind::Sleep { NIGHT_REACH_MS } else { 0 }, at(TUE, 9.0))
    }
    fn apply(a: &mut Avex, text: &str, now: i64) -> HealthApplied {
        a.apply_health(&rows(&parse(text), &tz()), now).unwrap()
    }

    #[test]
    fn readings_are_replaced_on_reread_and_the_read_is_stamped() {
        let mut a = Avex::open_in_memory().unwrap();
        assert!(a.health_last_read().unwrap().is_empty());
        let mon = plus_days(TUE, -1);
        let first = format!("{}sleep\t{}\t{}\to\nsleep\t{}\t{}\to\n", done(Kind::Sleep, plus_days(TUE, -3)),
            at(plus_days(mon, -1), 23.0), at(mon, 6.0), at(mon, 23.0), at(TUE, 5.0));
        assert_eq!(apply(&mut a, &first, at(TUE, 9.0)).readings, 2);
        // A re-read: Tuesday's night grew (the watch synced late) and Monday's is gone from the source.
        let again = format!("{}sleep\t{}\t{}\to\n", done(Kind::Sleep, plus_days(TUE, -3)), at(mon, 23.0), at(TUE, 7.0));
        apply(&mut a, &again, at(TUE, 12.0));
        let r = a.health_readings(0, i64::MAX).unwrap();
        assert_eq!(r.iter().map(|r| (r.date, r.value)).collect::<Vec<_>>(), vec![(TUE, 480.0)]);
        assert_eq!(a.health_last_read().unwrap(), vec![(Kind::Sleep, at(TUE, 12.0))]);
        // A read starting later leaves the dates before it as they were.
        let later = format!("{}steps\t{}\t5000\n", done(Kind::Steps, TUE), start_of_day_ms(TUE, &tz()));
        apply(&mut a, &later, at(TUE, 15.0));
        assert_eq!(a.health_readings(0, i64::MAX).unwrap().len(), 2);
    }

    #[test]
    fn the_owners_weigh_in_wins_and_a_reread_writes_a_weigh_in_once() {
        let mut a = Avex::open_in_memory().unwrap();
        let mon = plus_days(TUE, -1);
        a.log_body_weight(mon, 172.0, at(mon, 8.0)).unwrap();
        let text = format!("{}weight\t{}\t78.0\tw1\nweight\t{}\t77.5\tw2\n", done(Kind::Weight, plus_days(TUE, -3)), at(mon, 7.0), at(TUE, 7.0));
        assert_eq!(apply(&mut a, &text, at(TUE, 9.0)).weights, 1, "Tuesday only: Monday was typed by hand");
        let seq = a.cursor().unwrap();
        assert_eq!(apply(&mut a, &text, at(TUE, 12.0)).weights, 0, "the same answer again writes nothing");
        assert_eq!(a.cursor().unwrap(), seq, "no row was stamped");
        let w = a.body_weights(mon, TUE).unwrap();
        assert_eq!(w.iter().map(|w| (w.weight_lb, w.source.as_str())).collect::<Vec<_>>(), vec![(172.0, "manual"), (170.9, "health_connect")]);
        // The scale's figure for Tuesday corrected: the Health Connect row follows.
        apply(&mut a, &text.replace("77.5", "77.0"), at(TUE, 15.0));
        assert_eq!(a.body_weights(TUE, TUE).unwrap()[0].weight_lb, 169.8);
        // The owner types over it: theirs from then on.
        a.log_body_weight(TUE, 171.0, at(TUE, 16.0)).unwrap();
        apply(&mut a, &text, at(TUE, 18.0));
        assert_eq!(a.body_weights(TUE, TUE).unwrap()[0].weight_lb, 171.0);
        // Deleted by the owner: not brought back.
        a.delete_body_weight(TUE, at(TUE, 19.0)).unwrap();
        apply(&mut a, &text, at(TUE, 20.0));
        assert!(a.body_weights(TUE, TUE).unwrap().is_empty());
    }

    #[test]
    fn a_recorded_session_comes_in_once_and_never_over_the_owners_own() {
        let mut a = Avex::open_in_memory().unwrap();
        let mon = plus_days(TUE, -1);
        // The owner logged Monday's run by hand at 07:00 for 30 minutes.
        a.log_cardio(&crate::avex::CardioInput { date: at(mon, 7.0), kind: "run".into(), duration_min: 30, ..Default::default() }, at(mon, 8.0)).unwrap();
        let text = format!("{}exercise\t{}\t{}\t56\tsh-1\tsamsung\t\nexercise\t{}\t{}\t79\tsh-2\tsamsung\tEvening walk\n", done(Kind::Exercise, plus_days(TUE, -3)),
            at(mon, 7.1), at(mon, 7.6), at(TUE, 18.0), at(TUE, 18.75));
        assert_eq!(apply(&mut a, &text, at(TUE, 19.0)).sessions, 1);
        assert_eq!(apply(&mut a, &text, at(TUE, 20.0)).sessions, 0, "by its record id, once");
        let (kind, min, src, note): (String, i64, String, Option<String>) = a.conn.query_row(
            "SELECT type, duration_min, source, note FROM cardio WHERE uid = 'hc:sh-2'", [], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?))).unwrap();
        assert_eq!((kind.as_str(), min, src.as_str(), note.as_deref()), ("walk", 45, "health_connect", Some("Evening walk")));
        // Deleted by the owner: a re-read does not bring it back.
        let id: i64 = a.conn.query_row("SELECT id FROM cardio WHERE uid = 'hc:sh-2'", [], |r| r.get(0)).unwrap();
        a.delete_cardio(id, at(TUE, 21.0)).unwrap();
        assert_eq!(apply(&mut a, &text, at(TUE, 22.0)).sessions, 0);
    }

    #[test]
    fn with_no_readings_the_coach_reads_exactly_as_before() {
        let a = Avex::open_in_memory().unwrap();
        let c = a.coach_read(at(TUE, 9.0), &tz()).unwrap();
        assert_eq!(c.snap.health, crate::week::HealthSnap::default());
    }

    #[test]
    fn the_coach_reads_the_stored_nights() {
        let mut a = Avex::open_in_memory().unwrap();
        let mon = plus_days(TUE, -1);
        apply(&mut a, &format!("{}sleep\t{}\t{}\to\n", done(Kind::Sleep, plus_days(TUE, -3)), at(mon, 23.0), at(TUE, 4.5)), at(TUE, 9.0));
        let c = a.coach_read(at(TUE, 9.0), &tz()).unwrap();
        assert_eq!(c.snap.health.sleep_nights, vec![(at(TUE, 4.5), 330)]);
        // Read at 03:00, before the night ended: not there yet.
        assert!(a.coach_read(at(TUE, 3.0), &tz()).unwrap().snap.health.sleep_nights.is_empty());
    }
}
