//! `avex.db`, the SQLite store Avex RS keeps the owner's training in (apps/avex/docs/RS_STORE.md).
//!
//! One [`Avex`] owns one connection; the app keeps it behind one mutex on a worker thread. The
//! sync shape is relay-money's, followed as is: a local `id` and a permanent `uid` on every row,
//! `updated_at` stamped so it never goes backwards, soft deletes, a `seq` every change takes from
//! one counter, tombstones for rows erased outright, and a generation a replace renews. Writes take
//! their time from the caller, so the rules here never read the clock; only opening does, to repair
//! stamps a broken clock left.

mod academy;
mod after;
mod cardio;
mod data;
mod edit;
mod coach;
mod export_write;
mod health;
mod history;
mod lift;
mod import;
mod plan;
mod profile;
mod read;
mod records;
mod schema;
mod skip;
pub mod sync;
mod timer;
mod train;
mod workout;
mod watch;
mod write;

pub use academy::AcademyReads;
pub use after::{AfterWorkout, Why, CHANGES_A_WEEK, WRITTEN_PLAN_KEY};
pub use data::{ClearKind, SettingsGroup};
pub use cardio::{planned_uid, CardioInput, CardioProgress, CardioWeek, ConditioningWeek, PlannedCardio, PlannedState, CARDIO_GOAL_KEY, CARDIO_IN_PLAN_KEY};
pub use coach::{checkin_line, parse_json, BlockState, CheckinInput, CheckinPreview, CoachChange, FatigueReading, PassOutcome, Today, WeekReport, DELOAD_APPLIED_AT, DELOAD_FROM_PROGRAM, GEAR_QUIET_UNTIL, TIME_ZONE};
pub use export_write::{write as write_export, Extras, Segment};
pub use import::{prefs_pb, DumbbellLoad, KEPT_SETTINGS, ImportOptions, ImportReport, KotlinBackup, ImportTotals, Mismatch, ENCRYPTED_MAGIC, ENCRYPTED_REFUSAL, ROOM_IDENTITY_HASH, ROOM_VERSION};
pub use read::{ActiveWorkout, Draft, LiftSession, LoggedExercise, LoggedSet, Program, ProgramDay, ProgramSlot, SessionRow};
pub use lift::LiftPoint;
pub use edit::MAX_SETS as MAX_SLOT_SETS;
pub use health::{HealthApplied, Holiday, ReminderWeek, HOLIDAY_MAX_DAYS};
pub use history::{duration_minutes, month_range, CardioRow, ExerciseDetail, HistoryCounts, HistoryKind, HistoryQuery, HistoryRow, HrSummary, LiftDelta, MonthCount, SessionDetail, WorkoutRow};
pub use profile::{LiftPage, LiftTarget, Metric, ProfileRows, ProfileSettings, SetRow, SettingEdit, CM_PER_IN, EXPERIENCE, GOALS, IMPORTED_KEY, MAX_LIFTS_PER_DAY, METRICS, REST_ALERT_KEY, WARMUP_OFF_FOREVER};
pub use plan::{encode_schedule, home_ramp, home_warmup, parse_schedule, week_from_history, DayView, PLAN_SINCE_KEY, DumbbellPair, SetTarget, SlotView, WarmupItem, SCHEDULE_KEY};
pub use schema::SYNCED_TABLES;
pub use skip::{SkipFor, SkipPart, Skips, SKIP_DAYS_MAX, SKIP_FROM_PROGRAM, SKIP_FROM_SCHEDULE, SKIP_WEEK_PARTS, SKIP_WEEK_UNTIL};
pub use timer::{fit_to_time, warmup_off_until, NewRest, RestEnd, TimeFit, TimedExercise, WarmupOff, MIN_FIT_EXERCISES, WARMUP_OFF_KEY};
pub use train::{BodyWeight, CardioMark, RecentSession, SameDay, TopSet, WeekView};
pub use workout::{ExercisePref, Liking, NoteTarget, SwapScope};
pub use watch::{current_lift, session_live, timer_state, big_jump, wrist_load, HrIngest, WatchLog};
pub use write::{FinishSummary, Load, LogSet, Logged, SetEdit};

use rusqlite::{params, Connection, OptionalExtension};
use std::path::{Path, PathBuf};

/// Bumped with every entry appended to `schema::MIGRATIONS`; every earlier version must stay openable.
pub const SCHEMA_VERSION: i64 = 8;

/// A workout's `session.id`.
pub type SessionId = i64;

/// How far ahead of this clock a device's stamp may be, as relay-money's (`ledger.rs`).
pub const STAMP_AHEAD_MS: i64 = 24 * 60 * 60 * 1000;

/// Where the stamp arithmetic saturates, written out in the SQL as `MIN(updated_at,
/// 4000000000000000) + 1`: the year 128,000, far past any clock and far from an overflow.
pub const STAMP_CEILING: i64 = 4_000_000_000_000_000;

/// A stamp this store takes from a device: 0 (a seeded row) to a day ahead of `now`.
pub fn stamp_ok(at: i64, now: i64) -> bool {
    (0..=now.saturating_add(STAMP_AHEAD_MS)).contains(&at)
}

#[derive(Debug)]
pub enum AvexError {
    Sql(rusqlite::Error),
    /// A refusal the person can act on: a finished workout, a lift not in the library.
    Invalid(String),
    NotFound(String),
    /// A device synced with a store this one no longer is: it must take this store whole.
    Stale(String),
    /// A dumbbell or stack load the owner's gear does not have (RS_SPEC section 2).
    NotOwned(String),
}

impl std::fmt::Display for AvexError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            AvexError::Sql(e) => write!(f, "avex store: {e}"),
            AvexError::Invalid(m) | AvexError::NotFound(m) | AvexError::Stale(m) | AvexError::NotOwned(m) => f.write_str(m),
        }
    }
}

impl std::error::Error for AvexError {}

impl From<rusqlite::Error> for AvexError {
    fn from(e: rusqlite::Error) -> Self {
        AvexError::Sql(e)
    }
}

pub type Result<T> = std::result::Result<T, AvexError>;

pub(crate) fn invalid<T>(m: impl Into<String>) -> Result<T> {
    Err(AvexError::Invalid(m.into()))
}

fn now_ms() -> i64 {
    jiff::Timestamp::now().as_millisecond()
}

pub(crate) fn new_uid() -> String {
    uuid::Uuid::new_v4().to_string()
}

pub struct Avex {
    pub(crate) conn: Connection,
    /// The file, for the copy an import keeps beside it; `None` in memory.
    pub(crate) path: Option<PathBuf>,
}

/// 0600 on the store and its `-wal` and `-shm` files, as relay-money's `private`.
#[cfg(unix)]
fn private(path: &Path) {
    use std::os::unix::fs::PermissionsExt;
    for side in ["", "-wal", "-shm"] {
        let mut name = path.as_os_str().to_owned();
        name.push(side);
        let _ = std::fs::set_permissions(Path::new(&name), std::fs::Permissions::from_mode(0o600));
    }
}

#[cfg(not(unix))]
fn private(_path: &Path) {}

impl Avex {
    pub fn open(path: &Path) -> Result<Avex> {
        let conn = Connection::open(path)?;
        conn.pragma_update(None, "journal_mode", "WAL")?;
        private(path);
        conn.busy_timeout(std::time::Duration::from_secs(5))?;
        Avex::init(conn, Some(path.to_path_buf()))
    }

    pub fn open_in_memory() -> Result<Avex> {
        Avex::init(Connection::open_in_memory()?, None)
    }

    fn init(conn: Connection, path: Option<PathBuf>) -> Result<Avex> {
        let mut avex = Avex { conn, path };
        avex.migrate()?;
        let now = now_ms();
        avex.repair_stamps(now)?;
        if avex.setting("sync.generation")?.is_none() {
            Avex::set_setting_in(&avex.conn, "sync.generation", &new_uid(), now)?;
        }
        Ok(avex)
    }

    fn migrate(&mut self) -> Result<()> {
        let have: i64 = self.conn.pragma_query_value(None, "user_version", |r| r.get(0))?;
        if have > SCHEMA_VERSION {
            return invalid(format!("avex.db is version {have}; this build reads up to {SCHEMA_VERSION}"));
        }
        let tx = self.conn.transaction()?;
        for (i, sql) in schema::MIGRATIONS.iter().enumerate().skip(have as usize) {
            tx.execute_batch(sql)?;
            tx.pragma_update(None, "user_version", (i + 1) as i64)?;
        }
        tx.commit()?;
        Ok(())
    }

    /// relay-money's `repair_stamps`: a stamp more than a day past `now`, or one an edit's `+ 1`
    /// overflowed into a real, becomes `now`. Run on every open; it finds nothing after the first.
    fn repair_stamps(&mut self, now: i64) -> Result<usize> {
        let tx = self.conn.transaction()?;
        let mut n = 0;
        for t in SYNCED_TABLES.iter().copied().chain(["tombstones", "settings"]) {
            n += tx.execute(
                &format!("UPDATE {t} SET updated_at = ?1 WHERE typeof(updated_at) <> 'integer' OR updated_at > ?2"),
                params![now, now.saturating_add(STAMP_AHEAD_MS)],
            )?;
        }
        tx.commit()?;
        Ok(n)
    }

    /// The cursor a device stores: the highest change number so far.
    pub fn cursor(&self) -> Result<i64> {
        Ok(self.conn.prepare_cached("SELECT n FROM sync_counter")?.query_row([], |r| r.get(0))?)
    }

    /// The store's generation: set when it is created, renewed by every clear (an import).
    pub fn generation(&self) -> Result<String> {
        self.setting("sync.generation")?.ok_or_else(|| AvexError::NotFound("avex.db has no generation".into()))
    }

    /// One setting's value; `None` when unset. An empty value reads as unset: it is how a synced
    /// key is cleared (RS_SYNC.md, review decision 6), so no reader has to know.
    pub fn setting(&self, key: &str) -> Result<Option<String>> {
        Ok(self.conn.prepare_cached("SELECT value FROM settings WHERE key = ?1 AND value <> ''")?.query_row([key], |r| r.get(0)).optional()?)
    }

    /// One settings row (the Kotlin DataStore key, the value as text), stamped as relay-money stamps.
    pub fn set_setting(&mut self, key: &str, value: &str, now: i64) -> Result<()> {
        Avex::set_setting_in(&self.conn, key, value, now)
    }

    fn set_setting_in(conn: &Connection, key: &str, value: &str, now: i64) -> Result<()> {
        conn.prepare_cached(
            "INSERT INTO settings (key, value, updated_at) VALUES (?1, ?2, ?3)
             ON CONFLICT(key) DO UPDATE SET value = excluded.value, updated_at = MAX(excluded.updated_at, MIN(settings.updated_at, 4000000000000000) + 1)",
        )?.execute(params![key, value, now])?;
        Ok(())
    }

    /// Erases every row, as relay-money's `clear`, and renews the generation. Unless `quietly`,
    /// each live row leaves a tombstone so a device that synced learns it is gone; the import
    /// (slice D) clears quietly, since it replaces everything. The draft goes, as does every
    /// setting but which phones sync.
    pub(crate) fn clear(tx: &rusqlite::Transaction, quietly: bool, now: i64) -> Result<()> {
        for t in SYNCED_TABLES.iter().filter(|_| !quietly) {
            tx.execute(
                &format!(
                    "INSERT OR REPLACE INTO tombstones (tbl, uid, updated_at)
                     SELECT '{t}', uid, MAX(?1, MIN(updated_at, 4000000000000000) + 1) FROM {t} WHERE deleted = 0"
                ),
                [now],
            )?;
        }
        for t in SYNCED_TABLES.iter().copied().chain(["workout_draft"]) {
            tx.execute(&format!("DELETE FROM {t}"), [])?;
        }
        tx.execute("DELETE FROM settings WHERE key NOT LIKE 'sync.device.%'", [])?;
        if quietly {
            tx.execute("DELETE FROM tombstones", [])?;
        }
        Avex::set_setting_in(tx, "sync.generation", &new_uid(), now)?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp_dir() -> PathBuf {
        let dir = std::env::temp_dir().join(format!("relay-gym-avex-{}", new_uid()));
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }

    fn version(a: &Avex) -> i64 {
        a.conn.pragma_query_value(None, "user_version", |r| r.get(0)).unwrap()
    }

    fn seq_of(a: &Avex, table: &str, uid: &str) -> i64 {
        a.conn.query_row(&format!("SELECT seq FROM {table} WHERE uid = ?1"), [uid], |r| r.get(0)).unwrap()
    }

    #[test]
    fn every_migration_has_its_version() {
        assert_eq!(SCHEMA_VERSION as usize, schema::MIGRATIONS.len());
    }

    #[test]
    fn an_empty_store_is_at_the_schema_version_with_a_generation() {
        let a = Avex::open_in_memory().unwrap();
        assert_eq!(version(&a), SCHEMA_VERSION);
        assert_eq!(a.generation().unwrap().len(), 36);
        // The seeded pairs, stamped 0 under derived uids.
        let at: i64 = a.conn.query_row("SELECT MAX(updated_at) FROM dumbbell WHERE uid IN ('db:10', 'db:20')", [], |r| r.get(0)).unwrap();
        assert_eq!(at, 0);
    }

    #[test]
    fn a_newer_store_is_refused_naming_its_version() {
        let conn = Connection::open_in_memory().unwrap();
        conn.pragma_update(None, "user_version", SCHEMA_VERSION + 1).unwrap();
        match Avex::init(conn, None) {
            Err(AvexError::Invalid(m)) => assert_eq!(m, format!("avex.db is version {}; this build reads up to {SCHEMA_VERSION}", SCHEMA_VERSION + 1)),
            other => panic!("{:?}", other.err()),
        }
    }

    #[test]
    fn a_store_file_reopens_with_its_rows_and_generation_and_stays_private() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        let generation = {
            let mut a = Avex::open(&path).unwrap();
            a.set_setting("user_name", "Antho", 1_000).unwrap();
            a.generation().unwrap()
        };
        use std::os::unix::fs::PermissionsExt;
        std::fs::set_permissions(&path, std::fs::Permissions::from_mode(0o644)).unwrap();
        let a = Avex::open(&path).unwrap();
        assert_eq!(a.setting("user_name").unwrap().as_deref(), Some("Antho"));
        assert_eq!(a.generation().unwrap(), generation, "a reopen is the same store");
        for file in ["avex.db", "avex.db-wal", "avex.db-shm"] {
            assert_eq!(std::fs::metadata(dir.join(file)).unwrap().permissions().mode() & 0o777, 0o600, "{file}");
        }
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    /// The first case of "every earlier version opens": a file written at version 1, with rows in
    /// it, opened by this build.
    #[test]
    fn a_version_1_file_opens_with_everything_in_it() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        {
            let conn = Connection::open(&path).unwrap();
            conn.execute_batch(schema::MIGRATIONS[0]).unwrap();
            conn.pragma_update(None, "user_version", 1).unwrap();
            conn.execute_batch(
                "INSERT INTO session (id, uid, day_key, started_at, finished_at, total_volume_lb, pr_count, set_count, updated_at)
                     VALUES (7, 's7', 'push', 1000, 5000, 400, 0, 2, 5000);
                 INSERT INTO logged_exercise (id, uid, session_id, exercise_id, name, unit, order_index, updated_at)
                     VALUES (1, 'le1', 7, 'db_bench', 'Dumbbell Bench Press', 'db', 0, 5000);
                 INSERT INTO logged_set (uid, logged_exercise_id, set_index, weight_text, weight_lb, reps, completed_at, updated_at)
                     VALUES ('ls1', 1, 0, '20', 20, 10, 2000, 5000), ('ls2', 1, 1, '20', 20, 10, 3000, 5000);",
            ).unwrap();
        }
        let a = Avex::open(&path).unwrap();
        assert_eq!(version(&a), SCHEMA_VERSION);
        // Migration 2: the draft's two columns, with their defaults.
        let cols: Vec<String> = a.conn.prepare("SELECT name FROM pragma_table_info('workout_draft')").unwrap()
            .query_map([], |r| r.get(0)).unwrap().map(|n| n.unwrap()).collect();
        assert!(cols.contains(&"finished_early".to_string()) && cols.contains(&"fit_skipped".to_string()));
        let last = a.last_session_of("db_bench", None).unwrap().unwrap();
        assert_eq!((last.session, last.sets.len()), (7, 2));
        assert_eq!(a.lift_sets("db_bench").unwrap().len(), 2);
        assert!(a.cursor().unwrap() >= 4, "the rows were numbered as they went in");
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    /// A version 1 file holding an open workout's draft upgrades to version 2 and the draft reads.
    #[test]
    fn a_version_1_draft_upgrades_and_reads() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        {
            let conn = Connection::open(&path).unwrap();
            conn.execute_batch(schema::MIGRATIONS[0]).unwrap();
            conn.pragma_update(None, "user_version", 1).unwrap();
            conn.execute_batch(
                "INSERT INTO session (id, uid, day_key, started_at, updated_at) VALUES (3, 's3', 'push', 1000, 1000);
                 INSERT INTO workout_draft (session_id, rest_ends_at, rest_total, today_swaps, updated_at) VALUES (3, 9000, 90, '{\"push-0\":\"push-up\"}', 1000);",
            ).unwrap();
        }
        let mut a = Avex::open(&path).unwrap();
        let d = a.active_workout().unwrap().unwrap().draft.unwrap();
        assert_eq!((d.finished_early.as_str(), d.fit_skipped.as_str(), d.today_swaps.as_str()), ("[]", "[]", r#"{"push-0":"push-up"}"#));
        assert_eq!(d.rest_timer(), Some(crate::rest::RestTimer { total_seconds: 90, end_at_ms: 9000, paused_remaining: None }));
        a.finish_exercise_early(3, "db-bench-press", true, 2_000).unwrap();
        assert_eq!(a.active_workout().unwrap().unwrap().draft.unwrap().finished_early, r#"["db-bench-press"]"#);
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    /// "Every earlier version opens", version 2: a file holding an open workout's draft at
    /// version 2 upgrades to 3, the draft reads with the warm-up not done and no lift open, and
    /// both new columns take writes.
    #[test]
    fn a_version_2_draft_upgrades_and_reads() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        {
            let conn = Connection::open(&path).unwrap();
            conn.execute_batch(schema::MIGRATIONS[0]).unwrap();
            conn.execute_batch(schema::MIGRATIONS[1]).unwrap();
            conn.pragma_update(None, "user_version", 2).unwrap();
            conn.execute_batch(
                "INSERT INTO session (id, uid, day_key, started_at, updated_at) VALUES (4, 's4', 'push', 1000, 1000);
                 INSERT INTO workout_draft (session_id, rest_ends_at, rest_total, finished_early, updated_at) VALUES (4, 9000, 90, '[\"db-fly\"]', 1000);",
            ).unwrap();
        }
        let mut a = Avex::open(&path).unwrap();
        assert_eq!(version(&a), SCHEMA_VERSION);
        let d = a.active_workout().unwrap().unwrap().draft.unwrap();
        assert_eq!((d.lifting, d.open_lift.clone(), d.finished_early.as_str()), (false, None, r#"["db-fly"]"#));
        a.complete_warmup(4, 2_000).unwrap();
        a.set_open_lift(4, Some("db-fly"), 2_001).unwrap();
        let d = a.active_workout().unwrap().unwrap().draft.unwrap();
        assert_eq!((d.lifting, d.open_lift.as_deref(), d.rest_total), (true, Some("db-fly"), Some(90)));
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    /// "Every earlier version opens", version 3: a file with a program slot swapped for every week
    /// (and an open draft) upgrades to 4; the slot reads with no original (the swap predates the
    /// column, so there is nothing to go back to), and the next every-week swap keeps one.
    #[test]
    fn a_version_3_file_upgrades_and_reads() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        {
            let conn = Connection::open(&path).unwrap();
            for m in &schema::MIGRATIONS[..3] { conn.execute_batch(m).unwrap(); }
            conn.pragma_update(None, "user_version", 3).unwrap();
            conn.execute_batch(
                "INSERT INTO program (id, uid, created_at, seed, days_per_week, goal, experience, emphasis, params, active, updated_at) VALUES (1, 'p1', 1, 7, 3, 'build_muscle', 'beginner', '', '{}', 1, 1);
                 INSERT INTO program_day (id, uid, program_id, day_key, position, name, word, accent_hex, archetype, updated_at)
                     VALUES (1, 'd1', 1, 'push', 0, 'Push', 'PUSH', '#fff', 'push', 1);
                 INSERT INTO program_slot (uid, day_id, slot_key, position, exercise_id, sets, reps, source, locked, updated_at)
                     VALUES ('s1', 1, 'push-0', 0, 'db-fly', 3, '8-12', 'user', 1, 1);
                 INSERT INTO session (id, uid, day_key, started_at, updated_at) VALUES (5, 's5', 'push', 1000, 1000);
                 INSERT INTO workout_draft (session_id, lifting, open_lift, updated_at) VALUES (5, 1, 'db-fly', 1000);",
            ).unwrap();
        }
        let mut a = Avex::open(&path).unwrap();
        assert_eq!(version(&a), SCHEMA_VERSION);
        let d = a.active_workout().unwrap().unwrap().draft.unwrap();
        assert_eq!((d.lifting, d.open_lift.as_deref()), (true, Some("db-fly")));
        let slot = a.conn.query_row("SELECT exercise_id, original_exercise_id FROM program_slot", [], |r| Ok((r.get::<_, String>(0)?, r.get::<_, Option<String>>(1)?))).unwrap();
        assert_eq!(slot, ("db-fly".to_string(), None));
        a.conn.execute("UPDATE program_slot SET original_exercise_id = 'db-bench-press'", []).unwrap();
        a.restore_slot(Some(5), "push-0", 2_000).unwrap();
        let back: String = a.conn.query_row("SELECT exercise_id FROM program_slot", [], |r| r.get(0)).unwrap();
        assert_eq!(back, "db-bench-press");
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    /// "Every earlier version opens", version 4: an open workout resting at version 4 (its end on
    /// whatever clock wrote it) upgrades to 5; the rest reads as it was, with no wall end, and is
    /// trusted to this boot up to its total; a rest saved now keeps both ends.
    #[test]
    fn a_version_4_rest_upgrades_and_reads() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        {
            let conn = Connection::open(&path).unwrap();
            for m in &schema::MIGRATIONS[..4] { conn.execute_batch(m).unwrap(); }
            conn.pragma_update(None, "user_version", 4).unwrap();
            conn.execute_batch(
                "INSERT INTO session (id, uid, day_key, started_at, updated_at) VALUES (6, 's6', 'push', 1000, 1000);
                 INSERT INTO workout_draft (session_id, rest_ends_at, rest_total, lifting, open_lift, updated_at) VALUES (6, 9000, 90, 1, 'db-fly', 1000);",
            ).unwrap();
        }
        let mut a = Avex::open(&path).unwrap();
        assert_eq!(version(&a), SCHEMA_VERSION);
        let d = a.active_workout().unwrap().unwrap().draft.unwrap();
        assert_eq!((d.rest_ends_at, d.rest_ends_wall, d.lifting), (Some(9000), None, true));
        let now = crate::rest::Clocks { boot_ms: 5_000, wall_ms: 2_000_000 };
        assert_eq!(a.rest_timer_now(6, now).unwrap().map(|t| t.remaining_ms(5_000)), Some(4_000));
        let t = crate::rest::RestTimer::start(5_000, 120);
        a.save_rest_timer(6, Some(&t), now, 2_000).unwrap();
        let d = a.active_workout().unwrap().unwrap().draft.unwrap();
        assert_eq!((d.rest_ends_at, d.rest_ends_wall), (Some(125_000), Some(2_120_000)));
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    /// "Every earlier version opens", version 5: an open workout resting at version 5 upgrades to
    /// 6 with its rest and sets as they were, and the watch's ledger starts empty.
    #[test]
    fn a_version_5_store_upgrades_with_an_empty_watch_ledger() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        {
            let conn = Connection::open(&path).unwrap();
            for m in &schema::MIGRATIONS[..5] { conn.execute_batch(m).unwrap(); }
            conn.pragma_update(None, "user_version", 5).unwrap();
            conn.execute_batch(
                "INSERT INTO session (id, uid, day_key, started_at, updated_at) VALUES (6, 's6', 'push', 1000, 1000);
                 INSERT INTO logged_exercise (id, uid, session_id, exercise_id, name, unit, order_index, updated_at) VALUES (1, 'le1', 6, 'db-curl', 'DB Curl', 'db', 0, 1000);
                 INSERT INTO logged_set (uid, logged_exercise_id, set_index, weight_text, weight_lb, reps, completed_at, updated_at) VALUES ('w-1', 1, 0, '20', 20, 10, 1500, 1500);
                 INSERT INTO workout_draft (session_id, rest_ends_at, rest_total, rest_ends_wall, lifting, updated_at) VALUES (6, 9000, 90, 2009000, 1, 1000);",
            ).unwrap();
        }
        let mut a = Avex::open(&path).unwrap();
        assert_eq!(version(&a), SCHEMA_VERSION);
        let w = a.active_workout().unwrap().unwrap();
        assert_eq!((w.exercises[0].sets.len(), w.draft.unwrap().rest_ends_wall), (1, Some(2_009_000)));
        assert_eq!(a.watch_ack("c-1").unwrap(), None);
        let ack = crate::wire::CmdAck { kind: crate::wire::CmdAck::KIND_LOG_SET.into(), set_id: Some(1), ..crate::wire::CmdAck::new("c-1", true, 5) };
        assert!(a.record_watch_ack(&ack, 5).unwrap());
        assert_eq!(a.watch_ack("c-1").unwrap(), Some(ack));
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    /// "Every earlier version opens", version 6: a store with a weigh-in and a cardio session
    /// upgrades to 7 with them as they were and Health Connect's tables empty.
    #[test]
    fn a_version_6_store_upgrades_with_empty_health_tables() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        {
            let conn = Connection::open(&path).unwrap();
            for m in &schema::MIGRATIONS[..6] { conn.execute_batch(m).unwrap(); }
            conn.pragma_update(None, "user_version", 6).unwrap();
            conn.execute_batch(
                "INSERT INTO bodyweight (uid, date, weight_lb, recorded_at, updated_at) VALUES ('bw:2026-11-30', '2026-11-30', 172, 1000, 1000);
                 INSERT INTO cardio (uid, date, type, duration_min, updated_at) VALUES ('c1', 1000, 'walk', 30, 1000);",
            ).unwrap();
        }
        let mut a = Avex::open(&path).unwrap();
        assert_eq!(version(&a), SCHEMA_VERSION);
        let d: jiff::civil::Date = "2026-11-30".parse().unwrap();
        assert_eq!(a.body_weights(d, d).unwrap()[0].source, "manual");
        assert!(a.health_last_read().unwrap().is_empty() && a.health_readings(0, i64::MAX).unwrap().is_empty());
        let rows = crate::health::rows(&crate::health::parse("done\tsteps\t0\t5\nsteps\t1764460800000\t8000\n"), &jiff::tz::TimeZone::UTC);
        a.apply_health(&rows, 5).unwrap();
        assert_eq!(a.health_readings(0, i64::MAX).unwrap().len(), 1);
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn every_synced_table_has_both_triggers_and_a_seq_index() {
        let a = Avex::open_in_memory().unwrap();
        let names: Vec<String> = a.conn.prepare("SELECT name FROM sqlite_master WHERE type IN ('trigger', 'index')").unwrap()
            .query_map([], |r| r.get(0)).unwrap().map(|n| n.unwrap()).collect();
        for t in SYNCED_TABLES {
            for suffix in ["_seq_insert", "_seq_update", "_seq"] {
                assert!(names.contains(&format!("{t}{suffix}")), "{t}{suffix}");
            }
            let cols: Vec<String> = a.conn.prepare(&format!("SELECT name FROM pragma_table_info('{t}')")).unwrap()
                .query_map([], |r| r.get(0)).unwrap().map(|n| n.unwrap()).collect();
            for c in ["id", "uid", "updated_at", "deleted", "seq"] {
                assert!(cols.iter().any(|x| x == c), "{t}.{c}");
            }
        }
        for t in ["settings", "tombstones"] {
            assert!(names.contains(&format!("{t}_seq_insert")) && names.contains(&format!("{t}_seq_update")), "{t}");
        }
        // The draft is local: no sync columns, no triggers.
        assert!(!names.iter().any(|n| n.starts_with("workout_draft_seq")));
        let tables: i64 = a.conn.query_row("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table'", [], |r| r.get(0)).unwrap();
        assert_eq!(tables as usize, SYNCED_TABLES.len() + 7, "the synced tables, sync_counter, tombstones, settings, workout_draft, wear_command, health_reading, health_read");
        assert!(!names.iter().any(|n| n.starts_with("wear_command_seq")), "the watch's ledger is local too");
    }

    #[test]
    fn an_insert_and_an_update_each_take_the_next_seq() {
        let mut a = Avex::open_in_memory().unwrap();
        let start = a.cursor().unwrap();
        a.conn.execute("INSERT INTO bodyweight (uid, date, weight_lb, recorded_at, updated_at) VALUES ('bw:2026-12-01', '2026-12-01', 180, 1, 1)", []).unwrap();
        assert_eq!(seq_of(&a, "bodyweight", "bw:2026-12-01"), start + 1);
        a.conn.execute("UPDATE bodyweight SET weight_lb = 181, updated_at = 2", []).unwrap();
        assert_eq!(seq_of(&a, "bodyweight", "bw:2026-12-01"), start + 2);
        assert_eq!(a.cursor().unwrap(), start + 2);
        a.set_setting("plate_weight_lb", "15", 3).unwrap();
        let s: i64 = a.conn.query_row("SELECT seq FROM settings WHERE key = 'plate_weight_lb'", [], |r| r.get(0)).unwrap();
        assert_eq!(s, start + 3);
    }

    #[test]
    fn the_stamp_never_goes_backwards_and_saturates() {
        let mut a = Avex::open_in_memory().unwrap();
        a.set_setting("k", "a", 5_000).unwrap();
        a.set_setting("k", "b", 1_000).unwrap();
        let at = |a: &Avex| -> (String, i64) { a.conn.query_row("SELECT typeof(updated_at), updated_at FROM settings WHERE key = 'k'", [], |r| Ok((r.get(0)?, r.get(1)?))).unwrap() };
        assert_eq!(at(&a).1, 5_001, "a slow clock still moves the stamp on");
        a.set_setting("k", "c", 9_000).unwrap();
        assert_eq!(at(&a).1, 9_000);
        a.conn.execute("UPDATE settings SET updated_at = 9223372036854775807 WHERE key = 'k'", []).unwrap();
        a.set_setting("k", "d", 9_000).unwrap();
        assert_eq!(at(&a), ("integer".to_string(), STAMP_CEILING + 1));
        assert!(stamp_ok(0, 1) && stamp_ok(1 + STAMP_AHEAD_MS, 1) && !stamp_ok(2 + STAMP_AHEAD_MS, 1) && !stamp_ok(-1, 1));
    }

    #[test]
    fn repair_stamps_brings_back_a_far_future_stamp() {
        let mut a = Avex::open_in_memory().unwrap();
        // Far past the real clock, so the generation stamped at open is not out of range.
        let now = 4_000_000_000_000;
        a.conn.execute_batch(
            "INSERT INTO bodyweight (uid, date, weight_lb, recorded_at, updated_at) VALUES ('bw:a', '2026-12-01', 180, 1, 9223372036854775807);
             UPDATE bodyweight SET updated_at = updated_at + 1;
             INSERT INTO session (uid, day_key, started_at, updated_at) VALUES ('s', 'push', 1, 1764547200000);
             INSERT INTO tombstones (tbl, uid, updated_at) VALUES ('session', 'gone', 9.5e18);",
        ).unwrap();
        assert_eq!(a.repair_stamps(now).unwrap(), 2, "the overflowed real and the tombstone, not the sane session");
        let bw: (String, i64) = a.conn.query_row("SELECT typeof(updated_at), updated_at FROM bodyweight", [], |r| Ok((r.get(0)?, r.get(1)?))).unwrap();
        assert_eq!(bw, ("integer".to_string(), now));
        assert_eq!(a.repair_stamps(now).unwrap(), 0, "nothing after the first");
    }

    #[test]
    fn clear_erases_everything_leaves_tombstones_and_renews_the_generation() {
        let mut a = Avex::open_in_memory().unwrap();
        let before = a.generation().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        a.set_setting("sync.device.pixel", "1", 1).unwrap();
        let tx = a.conn.transaction().unwrap();
        Avex::clear(&tx, false, 2_000).unwrap();
        tx.commit().unwrap();
        assert_ne!(a.generation().unwrap(), before);
        assert!(a.active_workout().unwrap().is_none());
        let stones: i64 = a.conn.query_row("SELECT COUNT(*) FROM tombstones WHERE tbl = 'session'", [], |r| r.get(0)).unwrap();
        assert_eq!(stones, 1, "session {s}");
        assert!(a.setting("sync.device.pixel").unwrap().is_some());
        let tx = a.conn.transaction().unwrap();
        Avex::clear(&tx, true, 3_000).unwrap();
        tx.commit().unwrap();
        let stones: i64 = a.conn.query_row("SELECT COUNT(*) FROM tombstones", [], |r| r.get(0)).unwrap();
        assert_eq!(stones, 0, "a quiet clear leaves none");
    }
}
