//! Stage 7: what Profile reads and writes (RS_STORE.md, "As built: stage 7"). Profile is read in
//! one batch ([`Avex::profile_rows`], a fixed eleven statements however long the history), and its
//! lenses and windows are worked out from those rows by [`crate::stats`] without another read.
//! One lift's page adds its own read ([`Avex::lift_page`]). Body weights, body metrics, photos and
//! the settings that survive are written here, each validated, with the soft deletes Undo needs.

use super::records::stamp;
use super::{invalid, Avex, AvexError, Result};
use crate::generator::{self, GenerationParams};
use crate::library::{self, ExerciseUnit};
use crate::stats::{self, Bout, Photo, WorkSet, Workout};
use jiff::civil::Date;
use jiff::tz::TimeZone;
use rusqlite::params;

/// The body metrics Profile logs: `body_fat` (percent), `lean_mass` (pounds), and Kotlin's
/// measurement keys (centimetres, Kotlin's canonical unit), with the bounds a value must sit in.
pub const METRICS: [(&str, &str, f64, f64); 7] = [
    ("body_fat", "Body fat", 2.0, 70.0),
    ("lean_mass", "Muscle", 40.0, 400.0),
    ("waist", "Waist", 5.0, 300.0),
    ("chest", "Chest", 5.0, 300.0),
    ("arms", "Arms", 5.0, 300.0),
    ("thighs", "Thighs", 5.0, 300.0),
    ("hips", "Hips", 5.0, 300.0),
];

/// Centimetres in an inch: sizes are kept in centimetres and read in inches.
pub const CM_PER_IN: f64 = 2.54;

/// A working set of a lift, with its workout.
#[derive(Debug, Clone, PartialEq)]
pub struct SetRow {
    pub session: i64,
    pub date: Date,
    pub exercise_id: String,
    pub name: String,
    /// `db|wt|plates|bw`, as logged.
    pub unit: String,
    pub set: WorkSet,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Metric {
    pub kind: String,
    pub date: Date,
    pub value: f64,
}

/// Everything Profile's four lenses read, in one batch.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct ProfileRows {
    pub name: String,
    /// The first program's day: planned days before it are never missed.
    pub plan_since: Option<Date>,
    /// The weekdays the schedule trains on, Monday first.
    pub plan: [bool; 7],
    /// Finished, tracked workouts, oldest first.
    pub workouts: Vec<Workout>,
    /// Their working sets (warm-ups, timed holds and assisted sets left out), oldest first.
    pub sets: Vec<SetRow>,
    /// Weigh-ins, oldest first.
    pub weights: Vec<(Date, f64)>,
    pub metrics: Vec<Metric>,
    /// Progress photos, oldest first.
    pub photos: Vec<Photo>,
    pub heaviest_pair: Option<f64>,
    pub plate_lb: f64,
}

impl ProfileRows {
    /// The lifts trained, each with its workouts' working sets, newest workout last.
    pub fn bouts(&self) -> Vec<(String, String, String, Vec<Bout>)> {
        let mut out: Vec<(String, String, String, Vec<Bout>)> = Vec::new();
        for r in &self.sets {
            let i = match out.iter().position(|l| l.0 == r.exercise_id) {
                Some(i) => i,
                None => {
                    out.push((r.exercise_id.clone(), r.name.clone(), r.unit.clone(), Vec::new()));
                    out.len() - 1
                }
            };
            let bouts = &mut out[i].3;
            match bouts.last_mut() {
                Some(b) if b.session == r.session => b.sets.push(r.set),
                _ => bouts.push(Bout { session: r.session, date: r.date, sets: vec![r.set] }),
            }
        }
        out
    }

    /// Working sets per muscle in the week starting `monday`.
    pub fn muscle_sets(&self, monday: Date) -> Vec<(library::MuscleGroup, u32)> {
        let end = monday.checked_add(jiff::Span::new().days(7)).unwrap_or(monday);
        let mut out: Vec<(library::MuscleGroup, u32)> = Vec::new();
        for r in self.sets.iter().filter(|r| r.date >= monday && r.date < end) {
            let Some(m) = library::by_id(&r.exercise_id).map(|d| d.muscle) else { continue };
            match out.iter_mut().find(|(x, _)| *x == m) {
                Some(e) => e.1 += 1,
                None => out.push((m, 1)),
            }
        }
        out
    }
}

/// One lift's page: its finished workouts (every working set, newest last), and the coach's next
/// target for it when the program has it.
#[derive(Debug, Clone, PartialEq)]
pub struct LiftPage {
    pub exercise_id: String,
    pub name: String,
    pub unit: ExerciseUnit,
    pub bouts: Vec<Bout>,
    pub heaviest_pair: Option<f64>,
    pub plate_lb: f64,
    pub target: Option<LiftTarget>,
}

/// The coach's next workout of a lift, as the workout screen would prescribe it.
#[derive(Debug, Clone, PartialEq)]
pub struct LiftTarget {
    pub day_name: String,
    /// The first set's load and reps.
    pub load: Option<super::Load>,
    pub reps: Option<i32>,
    /// The range the reps are drawn from ("15-20"), widened at a fixed weight.
    pub range: Option<String>,
    pub reason: String,
}

/// The surviving settings (RS_SPEC 6; the rest of Kotlin's are left out, section 9).
#[derive(Debug, Clone, PartialEq, Default)]
pub struct ProfileSettings {
    pub name: String,
    pub schedule: Option<[String; 7]>,
    /// From the active program: days, goal, experience, about this many minutes.
    pub days_per_week: Option<i32>,
    pub goal: String,
    pub experience: String,
    pub session_minutes: Option<i32>,
    /// The program's day names, in order (what a rebuild replaces).
    pub day_names: Vec<String>,
    /// Minutes a week, and whether it was set by hand.
    pub cardio_goal: (i32, bool),
    pub age: Option<i32>,
    pub max_hr: Option<i32>,
    pub rest_compound: u32,
    pub rest_isolation: u32,
    pub rest_alert: bool,
    /// `last`, `every` or `off` (Kotlin's `effort_prompt`).
    pub effort_prompt: String,
    pub warmup_on: bool,
    /// When the Kotlin backup was brought in (ms), and the workouts it held.
    pub imported: Option<(i64, i64)>,
    /// The training reminder (stage 9; Kotlin's keys).
    pub reminder: crate::reminder::Prefs,
    /// The body parts left out, this week or for good (`skip.rs`). While one is out for the week
    /// the fields above read the plan it comes back to, not the week's variant.
    pub skips: super::Skips,
}

/// A change to one setting. Each is validated; a refusal says what is allowed.
#[derive(Debug, Clone, PartialEq)]
pub enum SettingEdit {
    Name(String),
    CardioGoal(Option<i32>),
    Age(Option<i32>),
    MaxHr(Option<i32>),
    Rest { compound: u32, isolation: u32 },
    RestAlert(bool),
    EffortPrompt(String),
    Warmup(bool),
    /// The training reminder on or off.
    Reminder(bool),
    /// Its hour, 0 to 23.
    ReminderHour(u8),
    /// Quiet hours on (Kotlin's window, 22:00 to 07:00 unless the import brought another) or off.
    QuietHours(bool),
}

/// Kotlin's `rest_timer_alert_enabled`: on unless "false".
pub const REST_ALERT_KEY: &str = "rest_timer_alert_enabled";
/// Set by the app when the Kotlin backup was brought in: "<ms>|<workouts>".
pub const IMPORTED_KEY: &str = "avex_rs.imported";
/// "Warm-up off" holds the warm-up page off until this far (year 9999).
pub const WARMUP_OFF_FOREVER: i64 = 253_402_300_799_000;

pub const GOALS: [(&str, &str); 4] = [
    ("build_muscle", "Build muscle"),
    ("get_stronger", "Get stronger"),
    ("lose_weight", "Lose weight"),
    ("general_fitness", "General fitness"),
];
/// The most lifts a day of a plan built here holds ([`crate::splits::cap_lifts`]). The owner,
/// 2026-12-04: seven on Upper B is one too many; five or six is right.
pub const MAX_LIFTS_PER_DAY: u32 = 6;
pub const EXPERIENCE: [(&str, &str); 3] = [("beginner", "Beginner"), ("intermediate", "Intermediate"), ("advanced", "Advanced")];

fn date_of(ms: i64, tz: &TimeZone) -> Date {
    jiff::Timestamp::from_millisecond(ms).map(|t| t.to_zoned(tz.clone()).date()).unwrap_or_default()
}

fn parse_date(s: &str) -> Date {
    s.parse().unwrap_or_default()
}

impl Avex {
    /// Profile's rows, in a fixed eleven statements.
    pub fn profile_rows(&self, tz: &TimeZone) -> Result<ProfileRows> {
        let name = self.setting("user_name")?.unwrap_or_default();
        let since: Option<i64> = self.conn.prepare_cached("SELECT MIN(created_at) FROM program WHERE deleted = 0")?.query_row([], |r| r.get(0))?;
        let plan = match self.schedule()? {
            Some(s) => std::array::from_fn(|i| !s[i].is_empty() && s[i] != "rest"),
            None => [false; 7],
        };
        let mut workouts: Vec<Workout> = self.conn.prepare_cached(
            "SELECT id, started_at, total_volume_lb, pr_count, session_type FROM session
             WHERE finished_at IS NOT NULL AND deleted = 0 AND is_untracked = 0 ORDER BY started_at, id",
        )?.query_map([], |r| {
            let ty: String = r.get(4)?;
            Ok(Workout { id: r.get(0)?, date: date_of(r.get(1)?, tz), volume_lb: r.get(2)?, sets: 0, records: r.get::<_, i64>(3)? as u32, deload: ty == "deload" })
        })?.collect::<rusqlite::Result<_>>()?;
        let sets: Vec<SetRow> = self.conn.prepare_cached(
            "SELECT s.id, s.started_at, le.exercise_id, le.name, le.unit, ls.weight_lb, ls.reps, ls.rpe, ls.to_failure
             FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE ls.deleted = 0 AND le.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL AND s.is_untracked = 0
               AND (ls.set_type IS NULL OR ls.set_type <> 'warmup') AND ls.duration_seconds IS NULL AND ls.is_assisted = 0
             ORDER BY s.started_at, s.id, le.order_index, ls.set_index",
        )?.query_map([], |r| Ok(SetRow {
            session: r.get(0)?, date: date_of(r.get(1)?, tz), exercise_id: r.get(2)?, name: r.get(3)?, unit: r.get(4)?,
            set: WorkSet { weight_lb: r.get(5)?, reps: r.get(6)?, rpe: r.get(7)?, to_failure: r.get(8)? },
        }))?.collect::<rusqlite::Result<_>>()?;
        for w in workouts.iter_mut() {
            w.sets = sets.iter().filter(|s| s.session == w.id).count() as u32;
        }
        let weights = self.conn.prepare_cached("SELECT date, weight_lb FROM bodyweight WHERE deleted = 0 ORDER BY date")?
            .query_map([], |r| Ok((parse_date(&r.get::<_, String>(0)?), r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        let metrics = self.conn.prepare_cached("SELECT kind, date, value FROM body_metric WHERE deleted = 0 ORDER BY date, kind")?
            .query_map([], |r| Ok(Metric { kind: r.get(0)?, date: parse_date(&r.get::<_, String>(1)?), value: r.get(2)? }))?.collect::<rusqlite::Result<_>>()?;
        let photos = self.photos(tz)?;
        let gear = self.gear()?;
        Ok(ProfileRows {
            name,
            // A week read from the history says since when it stood; else the first program's day.
            plan_since: self.setting(super::PLAN_SINCE_KEY)?.and_then(|v| v.parse().ok()).or(since.map(|m| date_of(m, tz))),
            plan,
            workouts,
            sets,
            weights,
            metrics,
            photos,
            heaviest_pair: gear.heaviest_dumbbell(),
            plate_lb: gear.plate_lb,
        })
    }

    /// Progress photos, oldest first.
    pub fn photos(&self, tz: &TimeZone) -> Result<Vec<Photo>> {
        Ok(self.conn.prepare_cached("SELECT id, file_name, taken_at, pose, weight_lb FROM photo WHERE deleted = 0 ORDER BY taken_at, id")?
            .query_map([], |r| {
                let at: i64 = r.get(2)?;
                Ok(Photo { id: r.get(0)?, file_name: r.get(1)?, taken_at: at, date: date_of(at, tz), pose: r.get(3)?, weight_lb: r.get(4)? })
            })?.collect::<rusqlite::Result<_>>()?)
    }

    /// One lift's page: its working sets by workout, and the coach's next target for it.
    pub fn lift_page(&self, exercise_id: &str, tz: &TimeZone, now: i64) -> Result<LiftPage> {
        let rows: Vec<(i64, i64, String, String, WorkSet)> = self.conn.prepare_cached(
            "SELECT s.id, s.started_at, le.name, le.unit, ls.weight_lb, ls.reps, ls.rpe, ls.to_failure
             FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE le.exercise_id = ?1 AND ls.deleted = 0 AND le.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL AND s.is_untracked = 0
               AND (ls.set_type IS NULL OR ls.set_type <> 'warmup') AND ls.duration_seconds IS NULL AND ls.is_assisted = 0
             ORDER BY s.started_at, s.id, ls.set_index",
        )?.query_map([exercise_id], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?,
            WorkSet { weight_lb: r.get(4)?, reps: r.get(5)?, rpe: r.get(6)?, to_failure: r.get(7)? })))?.collect::<rusqlite::Result<_>>()?;
        let def = library::by_id(exercise_id);
        let name = def.map(|d| d.name.to_string()).or_else(|| rows.last().map(|r| r.2.clone()))
            .ok_or_else(|| AvexError::NotFound(format!("No lift {exercise_id}")))?;
        let unit = def.map(|d| d.unit).or_else(|| rows.last().and_then(|r| ExerciseUnit::from_code(&r.3))).unwrap_or(ExerciseUnit::Dumbbell);
        let mut bouts: Vec<Bout> = Vec::new();
        for (s, at, _, _, set) in rows {
            match bouts.last_mut() {
                Some(b) if b.session == s => b.sets.push(set),
                _ => bouts.push(Bout { session: s, date: date_of(at, tz), sets: vec![set] }),
            }
        }
        let gear = self.gear()?;
        let target = match self.program()? {
            Some(p) => {
                let day = p.days.iter().find(|d| d.slots.iter().any(|s| s.exercise_id == exercise_id));
                match day {
                    Some(d) => self.day_with_targets_at(&d.day_key, Some(now))?.and_then(|v| {
                        let slot = v.slots.iter().find(|s| s.exercise_id == exercise_id)?;
                        let first = slot.targets.first();
                        Some(LiftTarget {
                            day_name: d.name.clone(),
                            load: first.and_then(|t| t.load),
                            reps: first.and_then(|t| t.reps),
                            range: slot.target_range.clone(),
                            reason: slot.target_reason.clone(),
                        })
                    }),
                    None => None,
                }
            }
            None => None,
        };
        Ok(LiftPage { exercise_id: exercise_id.to_string(), name, unit, bouts, heaviest_pair: gear.heaviest_dumbbell(), plate_lb: gear.plate_lb, target })
    }

    /// One reading of a body metric per kind and date: a second replaces the first. Validated
    /// against [`METRICS`]' bounds; the uid is `<kind>:<date>`, as the import names them.
    pub fn log_body_metric(&mut self, kind: &str, date: Date, value: f64, now: i64) -> Result<()> {
        let Some((_, label, lo, hi)) = METRICS.iter().find(|m| m.0 == kind) else { return invalid(format!("No body metric {kind}")) };
        if !value.is_finite() || value < *lo || value > *hi {
            return invalid(format!("{label} is between {} and {}", crate::units::trim_decimal(*lo), crate::units::trim_decimal(*hi)));
        }
        self.conn.prepare_cached(
            "INSERT INTO body_metric (uid, kind, date, value, recorded_at, updated_at) VALUES (?1 || ':' || ?2, ?1, ?2, ?3, ?4, ?4)
             ON CONFLICT(kind, date) DO UPDATE SET value = excluded.value, recorded_at = excluded.recorded_at, source = 'manual', deleted = 0,
                 updated_at = MAX(excluded.updated_at, MIN(body_metric.updated_at, 4000000000000000) + 1)",
        )?.execute(params![kind, date.to_string(), value, now])?;
        Ok(())
    }

    /// Deletes a kind's reading on a date (soft); Undo logs it again.
    pub fn delete_body_metric(&mut self, kind: &str, date: Date, now: i64) -> Result<()> {
        let n = self.conn.prepare_cached(&format!("UPDATE body_metric SET deleted = 1, {} WHERE kind = ?1 AND date = ?2 AND deleted = 0", stamp("?3")))?
            .execute(params![kind, date.to_string(), now])?;
        if n == 0 { return Err(AvexError::NotFound(format!("No {kind} on {date}"))); }
        Ok(())
    }

    /// A photo the app has already copied into its photos folder as `file_name`: its row, with the
    /// pose (`FRONT`, `SIDE`, `BACK` or empty) and the day's weigh-in when there is one. Returns
    /// its id.
    pub fn add_photo(&mut self, file_name: &str, taken_at: i64, pose: &str, weight_lb: Option<f64>, now: i64) -> Result<i64> {
        if file_name.is_empty() || file_name.contains('/') || file_name.contains('\\') || file_name.starts_with('.') {
            return invalid("A photo's file is a plain name in the photos folder");
        }
        if !pose.is_empty() && !stats::POSES.contains(&pose) {
            return invalid("A pose is front, side or back");
        }
        self.conn.prepare_cached(
            "INSERT INTO photo (uid, file_name, taken_at, pose, weight_lb, updated_at) VALUES ('ph:' || ?1, ?1, ?2, ?3, ?4, ?5)",
        )?.execute(params![file_name, taken_at, pose, weight_lb, now])?;
        Ok(self.conn.last_insert_rowid())
    }

    /// Deletes a photo's row (soft; the file stays until it is purged, so Undo can bring it back).
    pub fn delete_photo(&mut self, id: i64, now: i64) -> Result<()> { self.mark_photo(id, true, now) }

    pub fn restore_photo(&mut self, id: i64, now: i64) -> Result<()> { self.mark_photo(id, false, now) }

    fn mark_photo(&mut self, id: i64, deleted: bool, now: i64) -> Result<()> {
        let n = self.conn.prepare_cached(&format!("UPDATE photo SET deleted = ?1, {} WHERE id = ?2 AND deleted = ?3", stamp("?4")))?
            .execute(params![deleted, id, !deleted, now])?;
        if n == 0 { return Err(AvexError::NotFound(format!("No photo {id}"))); }
        Ok(())
    }

    /// The files of photos deleted before `before` (ms), and their rows gone for good. The app
    /// deletes the files; Undo's window has passed by then.
    pub fn purge_photos(&mut self, before: i64) -> Result<Vec<String>> {
        let tx = self.conn.transaction()?;
        let files: Vec<String> = tx.prepare_cached("SELECT file_name FROM photo WHERE deleted = 1 AND updated_at < ?1")?
            .query_map([before], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
        tx.prepare_cached("DELETE FROM photo WHERE deleted = 1 AND updated_at < ?1")?.execute([before])?;
        tx.commit()?;
        Ok(files)
    }

    pub fn profile_settings(&self, now: i64) -> Result<ProfileSettings> {
        let num = |k: &str| -> Result<Option<i32>> { Ok(self.setting(k)?.and_then(|v| v.trim().parse().ok())) };
        // Settings are the plan's: under a week's variant (a body part left out until Monday) they
        // read the program and schedule that come back.
        let (p, schedule) = match self.week_skip_base()? {
            Some((p, week)) => (Some(p), Some(week)),
            None => (self.program()?, self.schedule()?),
        };
        let (rest, _) = self.rest_inputs()?;
        Ok(ProfileSettings {
            name: self.setting("user_name")?.unwrap_or_default(),
            schedule,
            days_per_week: p.as_ref().map(|p| p.params.days_per_week),
            goal: p.as_ref().map(|p| p.params.goal.clone()).unwrap_or_else(|| "build_muscle".into()),
            experience: p.as_ref().map(|p| p.params.experience.clone()).unwrap_or_else(|| "intermediate".into()),
            session_minutes: p.as_ref().and_then(|p| p.params.session_minutes),
            day_names: p.as_ref().map(|p| p.days.iter().map(|d| d.name.clone()).collect()).unwrap_or_default(),
            cardio_goal: self.cardio_goal()?,
            age: num("user_age_years")?,
            max_hr: num("max_hr_override")?,
            rest_compound: rest.compound_base,
            rest_isolation: rest.isolation_base,
            rest_alert: self.setting(REST_ALERT_KEY)?.as_deref() != Some("false"),
            effort_prompt: match self.setting("effort_prompt")?.as_deref() {
                Some("every") => "every".into(),
                Some("off") => "off".into(),
                _ => "last".into(),
            },
            warmup_on: !self.warmup_off(now)?,
            imported: self.setting(IMPORTED_KEY)?.and_then(|v| {
                let (a, b) = v.split_once('|')?;
                Some((a.parse().ok()?, b.parse().ok()?))
            }),
            reminder: self.reminder_prefs()?,
            skips: self.skips()?,
        })
    }

    /// Changes one setting, validated: a refusal is [`AvexError::Invalid`] in words.
    pub fn set_profile(&mut self, e: &SettingEdit, now: i64) -> Result<()> {
        match e {
            SettingEdit::Name(n) => {
                let n = n.trim();
                if n.is_empty() || n.chars().count() > 40 { return invalid("A name is 1 to 40 letters"); }
                self.set_setting("user_name", n, now)
            }
            SettingEdit::CardioGoal(m) => {
                if m.is_some_and(|m| !(10..=1500).contains(&m)) { return invalid("A cardio goal is 10 to 1,500 minutes a week"); }
                self.set_cardio_goal(*m, now)
            }
            SettingEdit::Age(a) => match a {
                Some(a) if !(13..=100).contains(a) => invalid("An age is 13 to 100"),
                Some(a) => self.set_setting("user_age_years", &a.to_string(), now),
                None => self.clear_setting("user_age_years", now),
            },
            SettingEdit::MaxHr(h) => match h {
                Some(h) if !(120..=230).contains(h) => invalid("A max heart rate is 120 to 230 bpm"),
                Some(h) => self.set_setting("max_hr_override", &h.to_string(), now),
                None => self.clear_setting("max_hr_override", now),
            },
            SettingEdit::Rest { compound, isolation } => {
                for v in [compound, isolation] {
                    if !(30..=600).contains(v) || v % 15 != 0 { return invalid("A rest is 0:30 to 10:00, in steps of 15 seconds"); }
                }
                let tx = self.conn.transaction()?;
                Avex::set_setting_in(&tx, "rest_compound_seconds", &compound.to_string(), now)?;
                Avex::set_setting_in(&tx, "rest_isolation_seconds", &isolation.to_string(), now)?;
                tx.commit()?;
                Ok(())
            }
            SettingEdit::RestAlert(on) => self.set_setting(REST_ALERT_KEY, if *on { "true" } else { "false" }, now),
            SettingEdit::EffortPrompt(p) => {
                if !["last", "every", "off"].contains(&p.as_str()) { return invalid("Effort is asked after the last set, every set, or never"); }
                self.set_setting("effort_prompt", p, now)
            }
            SettingEdit::Warmup(on) => {
                let v = if *on { "0".to_string() } else { WARMUP_OFF_FOREVER.to_string() };
                self.set_setting(super::WARMUP_OFF_KEY, &v, now)
            }
            SettingEdit::Reminder(on) => self.set_setting(crate::reminder::ENABLED_KEY, if *on { "true" } else { "false" }, now),
            SettingEdit::ReminderHour(h) => {
                if *h > 23 { return invalid("The reminder's hour is 0 to 23"); }
                self.set_setting(crate::reminder::HOUR_KEY, &h.to_string(), now)
            }
            SettingEdit::QuietHours(on) => self.set_setting(crate::reminder::QUIET_KEY, if *on { "true" } else { "false" }, now),
        }
    }

    /// An unset setting reads as its default. A synced key is cleared by writing an empty value,
    /// stamped, so the clearing travels (RS_SYNC.md, review decision 6: sync carries no deleted
    /// setting, and every reader takes `""` as unset); a key of this device's own row goes.
    pub(super) fn clear_setting(&mut self, key: &str, now: i64) -> Result<()> {
        if super::sync::is_synced_setting(key) {
            return self.set_setting(key, "", now);
        }
        self.conn.prepare_cached("DELETE FROM settings WHERE key = ?1")?.execute([key])?;
        Ok(())
    }

    /// Keeps the program and moves its days to these weekdays (Monday first): the program's days
    /// in order onto the days chosen. Refused unless as many days are chosen as the program has.
    pub fn move_days(&mut self, days: [bool; 7], now: i64) -> Result<()> {
        if self.skips()?.week_until.is_some() {
            return invalid("A body part is left out for some days. Move the days once it is back, or put it back first.");
        }
        let p = self.program()?.ok_or_else(|| AvexError::NotFound("There is no program".into()))?;
        let n = days.iter().filter(|d| **d).count();
        if n != p.days.len() {
            return invalid(format!("The program has {} days; pick {} weekdays, or rebuild it", p.days.len(), p.days.len()));
        }
        let mut week: [String; 7] = Default::default();
        for (wd, d) in (0..7).filter(|i| days[*i]).zip(&p.days) {
            week[wd] = d.day_key.clone();
        }
        self.set_schedule(&week, now)
    }

    /// Builds a new program (RS_SPEC 1.1) for these weekdays, goal, experience and session length,
    /// keeping the active program's other inputs and preferences; the old one stays, inactive, and
    /// the history is untouched. Returns the new program's id.
    pub fn rebuild_program(&mut self, days: [bool; 7], goal: &str, experience: &str, session_minutes: Option<i32>, seed: i64, now: i64) -> Result<i64> {
        let n = days.iter().filter(|d| **d).count();
        if n == 0 { return invalid("Pick at least one day"); }
        if !GOALS.iter().any(|g| g.0 == goal) { return invalid("No such goal"); }
        if !EXPERIENCE.iter().any(|g| g.0 == experience) { return invalid("No such experience"); }
        if session_minutes.is_some_and(|m| !(20..=120).contains(&m)) { return invalid("A session is 20 to 120 minutes, or any length"); }
        // A body part left out for this week only does not go into the new plan (`skip.rs`).
        self.end_week_skip(now)?;
        let old = self.program()?;
        let mut params = old.as_ref().map(|p| p.params.clone()).unwrap_or_else(|| GenerationParams::new(n as i32));
        params.days_per_week = n as i32;
        params.goal = goal.into();
        params.experience = experience.into();
        params.session_minutes = session_minutes;
        params.max_lifts = Some(MAX_LIFTS_PER_DAY);
        // What is left out for good stays out of the new plan, and the week is made whole round it.
        params.adapt = true;
        params.premade = true;
        params.deload = false;
        let mut prefs = old.as_ref().map(|p| p.prefs.clone()).unwrap_or_default();
        prefs.recent = old.iter().flat_map(|p| p.days.iter().flat_map(|d| d.slots.iter().map(|s| s.exercise_id.clone()))).collect();
        let gear = self.gear()?;
        let made = generator::generate(&params, &gear, &prefs, seed);
        let id = self.save_program(&params, &prefs, seed, &made, now)?;
        let mut week: [String; 7] = Default::default();
        for (wd, d) in (0..7).filter(|i| days[*i]).zip(&made) {
            week[wd] = d.key.clone();
        }
        self.set_schedule(&week, now)?;
        Ok(id)
    }
}

#[cfg(test)]
mod tests;
