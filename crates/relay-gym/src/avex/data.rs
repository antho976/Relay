//! Settings ▸ Your data: clearing one kind of data, and the spreadsheet exports.
//!
//! A clear is a soft delete of every live row of its tables, each a stamped change, as a single
//! delete is (`delete_cardio`, `discard_workout`), so sync carries it like any other edit. The
//! caller keeps a copy of the store first ([`Avex::snapshot`]): a clear has no Undo but the copy.

use super::records::stamp;
use super::{Avex, Result};
use rusqlite::params;

/// What a clear removes.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ClearKind {
    /// Every workout with its lifts, sets, rests and heart rate (records go with them), and an
    /// open workout.
    Workouts,
    Cardio,
    /// Weigh-ins, body measurements and check-ins.
    Body,
    Photos,
    /// The coach's weekly passes and changes.
    Coach,
    /// Lessons opened and read.
    Lessons,
}

impl ClearKind {
    pub const ALL: [ClearKind; 6] = [ClearKind::Workouts, ClearKind::Cardio, ClearKind::Body, ClearKind::Photos, ClearKind::Coach, ClearKind::Lessons];

    fn tables(self) -> &'static [&'static str] {
        match self {
            ClearKind::Workouts => &["logged_set", "logged_exercise", "rest_event", "hr_sample", "session_segment", "session"],
            ClearKind::Cardio => &["cardio"],
            ClearKind::Body => &["bodyweight", "body_metric", "checkin"],
            ClearKind::Photos => &["photo"],
            ClearKind::Coach => &["coach_change", "coach_pass"],
            ClearKind::Lessons => &["lesson_event"],
        }
    }

    /// The tables whose live rows are counted for the row's reading: every one a person would
    /// miss, so a kind holding only check-ins, or only weekly passes, is not read as empty.
    fn counted(self) -> &'static [&'static str] {
        match self {
            ClearKind::Workouts => &["session"],
            ClearKind::Cardio => &["cardio"],
            ClearKind::Body => &["bodyweight", "body_metric", "checkin"],
            ClearKind::Photos => &["photo"],
            ClearKind::Coach => &["coach_change", "coach_pass"],
            ClearKind::Lessons => &["lesson_event"],
        }
    }
}

/// A group of settings that Settings resets to the defaults together.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SettingsGroup {
    /// Effort, rest times, the rest alert and the warm-up.
    Workout,
    /// The weekly goal, age and max heart rate.
    Cardio,
    /// The training reminder, its hour and quiet hours.
    Phone,
}

/// One CSV field: quoted when it holds a comma, a quote or a line break.
fn field(s: &str) -> String {
    if s.contains([',', '"', '\n', '\r']) { format!("\"{}\"", s.replace('"', "\"\"")) } else { s.to_string() }
}

fn num(v: Option<f64>) -> String {
    v.map_or(String::new(), |v| if v.fract() == 0.0 { format!("{v:.0}") } else { format!("{v}") })
}

/// A millisecond instant as `YYYY-MM-DD HH:MM` on the phone's clock (a spreadsheet reads it as a
/// date, and an evening session stays on its own day).
fn when(ms: i64, tz: &jiff::tz::TimeZone) -> String {
    jiff::Timestamp::from_millisecond(ms).map(|t| t.to_zoned(tz.clone()).strftime("%Y-%m-%d %H:%M").to_string()).unwrap_or_default()
}

impl Avex {
    /// How many live rows of this kind there are (finished workouts for `Workouts`; weigh-ins,
    /// measurements and check-ins for `Body`; changes and weekly passes for `Coach`).
    pub fn clear_count(&self, k: ClearKind) -> Result<u32> {
        let extra = if k == ClearKind::Workouts { " AND finished_at IS NOT NULL" } else { "" };
        let mut n = 0i64;
        for t in k.counted() {
            n += self.conn.prepare_cached(&format!("SELECT COUNT(*) FROM {t} WHERE deleted = 0{extra}"))?.query_row([], |r| r.get::<_, i64>(0))?;
        }
        Ok(n as u32)
    }

    /// Soft-deletes every live row of this kind in one transaction. Returns how many rows of the
    /// counted tables went. An open workout goes with `Workouts` (its draft too).
    pub fn clear_kind(&mut self, k: ClearKind, now: i64) -> Result<u32> {
        let n = self.clear_count(k)?;
        let tx = self.conn.transaction()?;
        for t in k.tables() {
            tx.prepare_cached(&format!("UPDATE {t} SET deleted = 1, {} WHERE deleted = 0", stamp("?1")))?.execute(params![now])?;
        }
        if k == ClearKind::Workouts {
            tx.execute("DELETE FROM workout_draft", [])?;
        }
        tx.commit()?;
        Ok(n)
    }

    /// Puts a group of settings back to the defaults: each key cleared, so it reads as unset
    /// (a synced key as an empty stamped value, which travels).
    pub fn reset_settings(&mut self, g: SettingsGroup, now: i64) -> Result<()> {
        let keys: &[&str] = match g {
            SettingsGroup::Workout => &["rest_compound_seconds", "rest_isolation_seconds", super::REST_ALERT_KEY, "effort_prompt", super::WARMUP_OFF_KEY],
            SettingsGroup::Cardio => &["user_age_years", "max_hr_override"],
            SettingsGroup::Phone => &[crate::reminder::ENABLED_KEY, crate::reminder::HOUR_KEY, crate::reminder::QUIET_KEY],
        };
        for k in keys {
            self.clear_setting(k, now)?;
        }
        if g == SettingsGroup::Cardio {
            self.set_cardio_goal(None, now)?;
        }
        Ok(())
    }

    /// Starts over: every row and setting goes but which phones sync, quietly (no tombstones, so
    /// nothing tells a server to delete), and the store takes a new generation, so a server this
    /// phone synced with refuses it until it is set up again. The caller keeps a copy first
    /// ([`Avex::snapshot`]) and disconnects sync.
    ///
    /// The owner's dumbbells are seeded again exactly as a new store's are (`schema.rs`): the first
    /// run builds its plan round the weights owned, and tells the owner which they are.
    pub fn erase_all(&mut self, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        Avex::clear(&tx, true, now)?;
        tx.execute("INSERT INTO dumbbell (uid, weight_lb, pairs, updated_at) VALUES ('db:10', 10, 1, 0), ('db:20', 20, 1, 0)", [])?;
        tx.commit()?;
        Ok(())
    }

    /// Every logged set of every finished workout, oldest first: one row a set.
    pub fn csv_workouts(&self, tz: &jiff::tz::TimeZone) -> Result<String> {
        let mut out = String::from("date,workout,exercise,set,weight,weight_lb,reps,rpe,warmup,pr,note\n");
        let mut q = self.conn.prepare_cached(
            "SELECT s.started_at, s.day_key, le.name, ls.set_index, ls.weight_text, ls.weight_lb, ls.reps, ls.rpe, ls.set_type, ls.is_pr, le.note
             FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE ls.deleted = 0 AND le.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL
             ORDER BY s.started_at, le.order_index, ls.set_index",
        )?;
        let rows = q.query_map([], |r| {
            Ok((
                r.get::<_, i64>(0)?,
                r.get::<_, String>(1)?,
                r.get::<_, String>(2)?,
                r.get::<_, i64>(3)?,
                r.get::<_, String>(4)?,
                r.get::<_, Option<f64>>(5)?,
                r.get::<_, i64>(6)?,
                r.get::<_, Option<f64>>(7)?,
                r.get::<_, Option<String>>(8)?,
                r.get::<_, bool>(9)?,
                r.get::<_, String>(10)?,
            ))
        })?;
        for row in rows {
            let (at, day, name, idx, wt, lb, reps, rpe, kind, pr, note) = row?;
            out.push_str(&format!(
                "{},{},{},{},{},{},{},{},{},{},{}\n",
                when(at, tz),
                field(&day),
                field(&name),
                idx + 1,
                field(&wt),
                num(lb),
                reps,
                num(rpe),
                if kind.as_deref() == Some("warmup") { "yes" } else { "" },
                if pr { "yes" } else { "" },
                field(&note),
            ));
        }
        Ok(out)
    }

    /// Every cardio session, oldest first.
    pub fn csv_cardio(&self, tz: &jiff::tz::TimeZone) -> Result<String> {
        let mut out = String::from("date,type,minutes,distance_km,effort,hr_zone,incline_pct,laps,elevation_m,source,note\n");
        let mut q = self.conn.prepare_cached(
            "SELECT date, type, duration_min, distance_km, effort, hr_zone, incline_pct, laps, elevation_m, source, note
             FROM cardio WHERE deleted = 0 ORDER BY date, id",
        )?;
        let rows = q.query_map([], |r| {
            Ok((
                r.get::<_, i64>(0)?,
                r.get::<_, String>(1)?,
                r.get::<_, i64>(2)?,
                r.get::<_, Option<f64>>(3)?,
                r.get::<_, Option<String>>(4)?,
                r.get::<_, Option<String>>(5)?,
                r.get::<_, Option<f64>>(6)?,
                r.get::<_, Option<i64>>(7)?,
                r.get::<_, Option<f64>>(8)?,
                r.get::<_, String>(9)?,
                r.get::<_, Option<String>>(10)?,
            ))
        })?;
        for row in rows {
            let (at, kind, min, km, effort, zone, incline, laps, elev, source, note) = row?;
            out.push_str(&format!(
                "{},{},{},{},{},{},{},{},{},{},{}\n",
                when(at, tz),
                field(&kind),
                min,
                num(km),
                field(effort.as_deref().unwrap_or("")),
                field(zone.as_deref().unwrap_or("")),
                num(incline),
                laps.map_or(String::new(), |l| l.to_string()),
                num(elev),
                field(&source),
                field(note.as_deref().unwrap_or("")),
            ));
        }
        Ok(out)
    }

    /// Weigh-ins, then body measurements, oldest first.
    pub fn csv_body(&self) -> Result<String> {
        let mut out = String::from("date,kind,value,unit,source\n");
        let mut q = self.conn.prepare_cached("SELECT date, weight_lb, source FROM bodyweight WHERE deleted = 0 ORDER BY date")?;
        for row in q.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, f64>(1)?, r.get::<_, String>(2)?)))? {
            let (d, lb, src) = row?;
            out.push_str(&format!("{},weight,{},lb,{}\n", field(&d), num(Some(lb)), field(&src)));
        }
        let mut q = self.conn.prepare_cached("SELECT date, kind, value, source FROM body_metric WHERE deleted = 0 ORDER BY date, kind")?;
        for row in q.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, f64>(2)?, r.get::<_, String>(3)?)))? {
            let (d, kind, v, src) = row?;
            let unit = match kind.as_str() {
                "body_fat" => "%",
                "lean_mass" => "lb",
                _ => "cm",
            };
            out.push_str(&format!("{},{},{},{unit},{}\n", field(&d), field(&kind), num(Some(v)), field(&src)));
        }
        Ok(out)
    }

    /// A whole copy of the store as one SQLite file at `to` (`VACUUM INTO`; the file must not exist).
    pub fn copy_to(&self, to: &std::path::Path) -> Result<()> {
        self.conn.execute("VACUUM INTO ?1", [to.to_string_lossy().into_owned()])?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn csv_fields_are_quoted_only_when_needed() {
        assert_eq!(field("Bench press"), "Bench press");
        assert_eq!(field("Row, one arm"), "\"Row, one arm\"");
        assert_eq!(field("say \"hi\""), "\"say \"\"hi\"\"\"");
        assert_eq!(num(Some(20.0)), "20");
        assert_eq!(num(Some(12.5)), "12.5");
        assert_eq!(num(None), "");
    }

    #[test]
    fn every_clear_touches_only_tables_that_soft_delete() {
        let a = Avex::open_in_memory().unwrap();
        for k in ClearKind::ALL {
            for t in k.tables() {
                let has: bool = a.conn.prepare(&format!("SELECT COUNT(*) FROM pragma_table_info('{t}') WHERE name IN ('deleted', 'updated_at')")).unwrap()
                    .query_row([], |r| r.get::<_, i64>(0)).unwrap() == 2;
                assert!(has, "{t} has no deleted/updated_at");
            }
        }
    }

    #[test]
    fn settings_reset_reads_back_as_the_defaults() {
        use super::super::SettingEdit;
        let mut a = Avex::open_in_memory().unwrap();
        let fresh = a.profile_settings(0).unwrap();
        a.set_profile(&SettingEdit::Rest { compound: 240, isolation: 120 }, 1_000).unwrap();
        a.set_profile(&SettingEdit::EffortPrompt("off".into()), 1_000).unwrap();
        a.set_profile(&SettingEdit::Warmup(false), 1_000).unwrap();
        a.set_profile(&SettingEdit::Age(Some(40)), 1_000).unwrap();
        a.set_profile(&SettingEdit::CardioGoal(Some(200)), 1_000).unwrap();
        a.set_profile(&SettingEdit::Reminder(true), 1_000).unwrap();
        a.set_profile(&SettingEdit::ReminderHour(6), 1_000).unwrap();
        for g in [SettingsGroup::Workout, SettingsGroup::Cardio, SettingsGroup::Phone] {
            a.reset_settings(g, 2_000).unwrap();
        }
        let back = a.profile_settings(3_000).unwrap();
        assert_eq!((back.rest_compound, back.rest_isolation), (fresh.rest_compound, fresh.rest_isolation));
        assert_eq!(back.effort_prompt, fresh.effort_prompt);
        assert_eq!(back.warmup_on, fresh.warmup_on);
        assert_eq!(back.age, None);
        assert_eq!(back.cardio_goal, fresh.cardio_goal);
        assert_eq!(back.reminder, fresh.reminder);
    }

    #[test]
    fn erasing_everything_leaves_the_gear_a_new_store_has() {
        let fresh = Avex::open_in_memory().unwrap().gear().unwrap();
        assert_eq!(fresh.dumbbells(), [10.0, 20.0], "a new store owns the two pairs");
        let mut a = Avex::open_in_memory().unwrap();
        a.add_dumbbells(25.0, 1_000).unwrap();
        a.set_setting("user_name", "Antho", 1_000).unwrap();
        a.erase_all(2_000).unwrap();
        assert_eq!(a.gear().unwrap(), fresh, "the first run after an erase builds round the same weights");
        assert_eq!(a.setting("user_name").unwrap(), None);
    }

    #[test]
    fn clearing_on_an_empty_store_is_zero_and_exports_are_headers() {
        let mut a = Avex::open_in_memory().unwrap();
        for k in ClearKind::ALL {
            assert_eq!(a.clear_kind(k, 1_000).unwrap(), 0);
        }
        assert_eq!(a.csv_workouts(&jiff::tz::TimeZone::UTC).unwrap().lines().count(), 1);
        assert_eq!(a.csv_cardio(&jiff::tz::TimeZone::UTC).unwrap().lines().count(), 1);
        assert_eq!(a.csv_body().unwrap().lines().count(), 1);
    }

    #[test]
    fn an_evening_session_exports_on_its_own_day_in_the_phones_zone() {
        use super::super::CardioInput;
        let mut a = Avex::open_in_memory().unwrap();
        // 23:30 on Saturday 28 November at UTC-5 is 04:30 on the 29th in UTC.
        let at = jiff::Timestamp::from_second(1_795_926_600).unwrap().as_millisecond();
        a.log_cardio(&CardioInput { date: at, kind: "run".into(), duration_min: 30, ..Default::default() }, at).unwrap();
        let tz = jiff::tz::TimeZone::fixed(jiff::tz::offset(-5));
        let csv = a.csv_cardio(&tz).unwrap();
        assert!(csv.lines().nth(1).is_some_and(|l| l.starts_with("2026-11-28 23:30,")), "{csv}");
    }

    #[test]
    fn a_kind_holding_only_check_ins_is_counted_and_cleared() {
        use super::super::CheckinInput;
        let mut a = Avex::open_in_memory().unwrap();
        let day = jiff::civil::date(2026, 11, 30);
        a.log_checkin(day, &CheckinInput { sleep_quality: Some(4), ..Default::default() }, 1_000).unwrap();
        assert_eq!(a.clear_count(ClearKind::Body).unwrap(), 1, "a check-in with no weigh-in is something to delete");
        assert_eq!(a.clear_kind(ClearKind::Body, 2_000).unwrap(), 1);
        assert_eq!(a.clear_count(ClearKind::Body).unwrap(), 0);
        assert!(a.checkin(day).unwrap().is_none());
    }
}
