//! Two-way sync between this store and another copy of it (apps/avex/docs/RS_SYNC.md, section 2;
//! "As built: slice A"). relay-money's `sync.rs` (docs/MONEY.md, "Sync"), followed as is: a device
//! sends the rows it changed since its last sync with the cursor this store gave it then; this
//! store applies them, newest `updated_at` winning per row, and answers with every row it numbered
//! above that cursor. References travel as uids, so local ids never leave a copy.
//!
//! What Avex adds: REAL columns; rows with a natural key beside the uid (a date's weigh-in, a
//! dumbbell's weight), matched by uid and then by that key; heart-rate samples applied after every
//! other table; the `holds` probe; and [`Avex::apply_changes`], the phone's own apply of an answer,
//! which can `settle` what newest-wins alone leaves wrong (two open workouts, two active programs,
//! record flags and totals).

use super::records::{recompute_lift, refresh_totals, stamp};
use super::{invalid, stamp_ok, Avex, AvexError, Result, SessionId, METRICS};
use crate::sync_wire::{Change, Holds, SyncOut};
use rusqlite::types::Value as Sql;
use rusqlite::{params, Connection, OptionalExtension};
use serde_json::{Map, Value};
use std::collections::{BTreeSet, HashSet};
use std::path::PathBuf;

/// How many copies of the store a replace or an import keeps in `avex-backups/` beside `avex.db`:
/// the newest this many, and the first of each of the last [`SNAPSHOT_DAYS`] days (relay-money's).
pub const SNAPSHOTS_KEPT: usize = 10;
pub const SNAPSHOT_DAYS: usize = 14;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
enum Kind {
    Int,
    OptInt,
    /// New beside money's kinds: Avex keeps pounds, kilometres and RPE as REAL.
    Real,
    OptReal,
    Text,
    OptText,
    Bool,
    /// A reference to another table's row, by uid on the wire and by id here.
    Ref(&'static str),
}

struct Col {
    json: &'static str,
    sql: &'static str,
    kind: Kind,
}

const fn col(json: &'static str, sql: &'static str, kind: Kind) -> Col {
    Col { json, sql, kind }
}

/// A column that travels under its own name.
const fn c(sql: &'static str, kind: Kind) -> Col {
    Col { json: sql, sql, kind }
}

use Kind::{Bool, Int, OptInt, OptReal, OptText, Real, Ref, Text};

/// The synced tables, in the order a batch is applied: what a row refers to comes first, and the
/// heart-rate samples last of all (RS_SYNC.md, review decision 2), so a first sync's history is in
/// before its samples. Columns travel under their SQL names; a reference under the name of what it
/// points at.
const TABLES: &[(&str, &[Col])] = &[
    ("program", &[
        c("created_at", Int), c("seed", Int), c("days_per_week", Int), c("goal", Text), c("experience", Text), c("emphasis", Text),
        c("session_minutes", OptInt), c("deload", Bool), c("params", Text), c("active", Bool),
    ]),
    ("program_day", &[
        col("program", "program_id", Ref("program")), c("day_key", Text), c("position", Int), c("name", Text), c("word", Text),
        c("accent_hex", Text), c("archetype", Text), c("weekday", OptInt),
    ]),
    ("program_slot", &[
        col("day", "day_id", Ref("program_day")), c("slot_key", Text), c("position", Int), c("exercise_id", Text), c("sets", Int),
        c("reps", Text), c("source", Text), c("locked", Bool), c("cue", Text), c("original_exercise_id", OptText),
    ]),
    ("warmup_item", &[c("day_key", Text), c("label", Text), c("position", Int), c("duration_hint", Text)]),
    ("session", &[
        c("day_key", Text), c("started_at", Int), c("finished_at", OptInt), c("active_seconds", Int), c("total_volume_lb", Real),
        c("pr_count", Int), c("set_count", Int), c("session_type", Text), c("intensity", Text), c("is_untracked", Bool),
        c("journal", Text), c("tags", Text), c("deload_marked_here", Bool),
    ]),
    ("session_segment", &[
        col("session", "session_id", Ref("session")), c("started_at", Int), c("ended_at", OptInt), c("last_seen_at", OptInt),
    ]),
    ("logged_exercise", &[
        col("session", "session_id", Ref("session")), c("exercise_id", Text), c("slot_key", OptText), c("name", Text), c("unit", Text),
        c("order_index", Int), c("difficulty", OptText), c("hit_full_target", Bool), c("was_pr", Bool), c("skipped", Bool),
        c("note", Text), c("superset_group", OptText),
    ]),
    ("logged_set", &[
        col("exercise", "logged_exercise_id", Ref("logged_exercise")), c("set_index", Int), c("weight_text", Text),
        c("weight_lb", OptReal), c("plates", OptReal), c("reps", Int), c("rpe", OptReal), c("to_failure", Bool),
        c("difficulty_tag", OptText), c("set_type", OptText), c("duration_seconds", OptInt), c("is_assisted", Bool),
        c("is_amrap", Bool), c("drop_annotation", OptText), c("completed_at", Int), c("is_pr", Bool),
    ]),
    ("rest_event", &[
        col("session", "session_id", Ref("session")), c("exercise_id", Text), c("set_index", Int), c("planned_seconds", Int),
        c("realized_seconds", Int), c("ended_by", Text), c("seconds_added", Int), c("logged_at", Int),
    ]),
    ("exercise_pref", &[
        c("exercise_id", Text), c("rest_seconds", OptInt), c("liking", OptText), c("pinned", Bool), c("pinned_note", Text), c("note", Text),
    ]),
    ("dumbbell", &[c("weight_lb", Real), c("pairs", Int)]),
    ("bodyweight", &[c("date", Text), c("weight_lb", Real), c("recorded_at", Int), c("note", Text), c("source", Text)]),
    ("body_metric", &[c("kind", Text), c("date", Text), c("value", Real), c("recorded_at", Int), c("source", Text)]),
    ("checkin", &[
        c("date", Text), c("sleep_quality", OptInt), c("soreness", OptInt), c("stress", OptInt), c("motivation", OptInt), c("sick", Bool),
        c("sore_muscles", Text), c("skipped", Bool), c("recorded_at", Int),
    ]),
    ("rest_day", &[c("date", Text), c("type", Text), c("note", Text)]),
    ("injury", &[c("scope", Text), c("target_key", Text), c("note", Text), c("started_at", Int), c("cleared_at", OptInt)]),
    ("vacation", &[c("start_date", Text), c("end_date", Text), c("label", Text)]),
    ("cardio", &[
        c("date", Int), c("type", Text), c("duration_min", Int), c("distance_km", OptReal), c("effort", OptText), c("rest_reason", OptText),
        c("note", OptText), c("interval_count", OptInt), c("hr_zone", OptText), c("incline_pct", OptReal), c("laps", OptInt),
        c("elevation_m", OptReal), c("conditions", OptText), c("planned_uid", OptText), c("source", Text),
    ]),
    ("coach_pass", &[c("week_id", Text), c("ran_at", Int), c("status", Text), c("hold_reason", OptText), c("report", OptText)]),
    ("coach_change", &[
        c("week_id", Text), c("scope", Text), c("scope_key", Text), c("type", Text), c("target_key", Text), c("target_name", Text),
        c("day_key", Text), c("summary", Text), c("reason", Text), c("evidence", Text), c("payload", OptText), c("status", Text),
        c("applied_at", OptInt), c("watch_until", OptInt), c("outcome", Text), c("outcome_at", OptInt), c("undo_data", OptText),
        c("undo_expires_at", OptInt), c("lesson_id", OptText),
    ]),
    ("training_block", &[
        c("phase", Text), c("week_index", Int), c("planned_weeks", Int), c("intent", Text), c("started_at", Int),
        c("last_advanced_week", Text), c("ended_at", OptInt),
    ]),
    ("photo", &[c("file_name", Text), c("taken_at", Int), c("title", Text), c("note", Text), c("pose", Text), c("weight_lb", OptReal)]),
    ("lesson_event", &[c("lesson_id", Text), c("kind", Text), c("at_ms", Int)]),
    ("hr_sample", &[col("session", "session_id", Ref("session")), c("at_ms", Int), c("bpm", Int)]),
];

/// The columns of a synced table that never travel as row fields: the local id, the uid and the
/// stamp (both travel in the envelope), the soft delete (the envelope's `deleted`), the number.
pub const NEVER_TRAVEL: &[&str] = &["id", "uid", "updated_at", "deleted", "seq"];

/// The tables with a UNIQUE natural key beside the uid, and its columns (RS_SYNC.md, review
/// decision 4): matched by uid, then by this key, so two copies' rows for one date end as one.
const NATURAL: &[(&str, &[&str])] = &[
    ("exercise_pref", &["exercise_id"]),
    ("dumbbell", &["weight_lb"]),
    ("bodyweight", &["date"]),
    ("body_metric", &["kind", "date"]),
    ("checkin", &["date"]),
    ("rest_day", &["date"]),
    ("coach_pass", &["week_id"]),
    ("photo", &["file_name"]),
];

/// The settings that travel: what the program is made from, the gear, rest and effort, the
/// schedule, cardio, the owner, and the coach's own state.
pub const SYNCED_SETTINGS: &[&str] = &[
    // The program's inputs (Kotlin's DataStore keys, as the import keeps them).
    "days_per_week", "user_goal", "program_experience", "program_emphasis", "program_generation_intent", "session_minutes",
    "program_generation_seed", "priority_muscles", "muscle_skip", "muscle_light", "problem_areas",
    // Gear.
    "plate_weight_lb", "stack_plates", "dumbbell_load_basis",
    // Rest and effort.
    "rest_compound_seconds", "rest_isolation_seconds", "effort_prompt",
    // The schedule.
    "schedule_weekly", "schedule_mode", "first_day_monday", "plan_since", "written_plan",
    // A body part left out for one week (skip.rs): what it replaced and when it ends.
    "skip_week_parts", "skip_week_until", "skip_from_program", "skip_from_schedule",
    // Cardio.
    "cardio_weekly_target_min", "cardio_in_plan",
    // The owner.
    "user_name", "user_age_years", "max_hr_override", "member_since_ms",
    // The warm-up and the coach.
    "warmup_disabled_until_ms", "deload_week_start_ms", "block_deload_owed", "deload_applied_at", "deload_from_program",
    "gear_advice_quiet_until",
];

/// This device's own settings: never sent, never taken. With them, every key under `sync.`
/// ([`DEVICE_PREFIXES`]).
pub const DEVICE_SETTINGS: &[&str] = &[
    "today_day", "time_zone", "swap_dislike_prompt", "rest_timer_alert_enabled", "haptic_strength", "keep_screen_on",
    "training_reminder_enabled", "training_reminder_hour", "quiet_hours_enabled", "quiet_hours_start", "quiet_hours_end",
    "quiet_hours_schedule", "avex_rs.imported",
    // Avex RS's Appearance (the phone's look and launcher icon) and when its feed was last opened.
    "accent_color_hex", "accent_enabled", "amoled_mode", "app_icon", "accent_from_icon", "feed_seen",
    // What Train's two readings show on this phone.
    "train_readings",
];

/// Prefixes of this device's own settings: the sync state (`sync.generation`, `sync.device.*`, and
/// what the app keeps of its link).
pub const DEVICE_PREFIXES: &[&str] = &["sync."];

/// Whether `key` travels.
pub fn is_synced_setting(key: &str) -> bool {
    SYNCED_SETTINGS.contains(&key)
}

/// Whether `key` is this device's own.
pub fn is_device_setting(key: &str) -> bool {
    DEVICE_SETTINGS.contains(&key) || DEVICE_PREFIXES.iter().any(|p| key.starts_with(p))
}

/// The prefixes of uids both copies derive the same way (RS_SYNC.md, "Derived uids"); with them,
/// each body metric's kind and `:`. Such a row's tombstone is kept through a replace, as money's.
pub const DERIVED: &[&str] = &["ex:", "db:", "bw:", "ci:", "rd:", "pass:", "hr:", "ph:", "imp:", "plan:", "chg:"];

pub fn is_derived(uid: &str) -> bool {
    DERIVED.iter().any(|p| uid.starts_with(p))
        || METRICS.iter().any(|(kind, ..)| uid.len() > kind.len() && uid.starts_with(kind) && uid.as_bytes()[kind.len()] == b':')
}

/// The stamp of a tombstone a replace keeps (money's `KEPT_STAMP`): older than any edit.
const KEPT_STAMP: i64 = 1;

fn spec(table: &str) -> Option<&'static [Col]> {
    TABLES.iter().find(|(t, _)| *t == table).map(|(_, c)| *c)
}

fn natural(table: &str) -> Option<&'static [&'static str]> {
    NATURAL.iter().find(|(t, _)| *t == table).map(|(_, k)| *k)
}

/// The synced tables in apply order.
pub fn tables() -> impl Iterator<Item = &'static str> {
    TABLES.iter().map(|(t, _)| *t)
}

/// Where `table`'s changes go in a batch: settings first, then [`TABLES`]' order. A device that
/// splits its changes over several requests keeps this order across them.
pub fn order(table: &str) -> usize {
    if table == "settings" {
        return 0;
    }
    TABLES.iter().position(|(t, _)| *t == table).map_or(usize::MAX, |i| i + 1)
}

/// The device names a sync takes, as money's handler: 1 to 64 printable characters.
pub fn device_ok(device: &str) -> bool {
    let n = device.chars().count();
    (1..=64).contains(&n) && !device.chars().any(char::is_control)
}

fn id_of(c: &Connection, table: &str, uid: &str) -> Result<Option<i64>> {
    Ok(c.prepare_cached(&format!("SELECT id FROM {table} WHERE uid = ?1"))?.query_row([uid], |r| r.get(0)).optional()?)
}

fn uid_of(c: &Connection, table: &str, id: i64) -> Result<Option<String>> {
    Ok(c.prepare_cached(&format!("SELECT uid FROM {table} WHERE id = ?1"))?.query_row([id], |r| r.get(0)).optional()?)
}

/// A wire value as SQL, references resolved to local ids. `Err(())`: a value of the wrong shape,
/// or a reference to a row this store does not have; the change is skipped.
fn to_sql(c: &Connection, col: &Col, v: Option<&Value>) -> Result<std::result::Result<Sql, ()>> {
    let v = v.filter(|v| !v.is_null());
    Ok(match (col.kind, v) {
        (Int | OptInt, Some(Value::Number(n))) => n.as_i64().map(Sql::Integer).ok_or(()),
        (Real | OptReal, Some(Value::Number(n))) => n.as_f64().filter(|f| f.is_finite()).map(Sql::Real).ok_or(()),
        (Bool, Some(Value::Bool(b))) => Ok(Sql::Integer(i64::from(*b))),
        (Text | OptText, Some(Value::String(s))) => Ok(Sql::Text(s.clone())),
        (OptInt | OptReal | OptText, None) => Ok(Sql::Null),
        (Ref(t), Some(Value::String(uid))) => match id_of(c, t, uid)? {
            Some(id) => Ok(Sql::Integer(id)),
            None => Err(()),
        },
        _ => Err(()),
    })
}

fn to_json(c: &Connection, col: &Col, v: Sql) -> Result<Value> {
    Ok(match (col.kind, v) {
        (_, Sql::Null) => Value::Null,
        (Bool, Sql::Integer(i)) => Value::Bool(i != 0),
        (Ref(t), Sql::Integer(id)) => uid_of(c, t, id)?.map_or(Value::Null, Value::String),
        (Real | OptReal, Sql::Integer(i)) => Value::from(i as f64),
        (_, Sql::Integer(i)) => Value::from(i),
        (_, Sql::Text(s)) => Value::String(s),
        (_, Sql::Real(f)) => Value::from(f),
        (_, Sql::Blob(_)) => Value::Null,
    })
}

/// What [`Avex::apply_changes`] did.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Applied {
    pub applied: usize,
    pub skipped: usize,
    /// This store's cursor once the changes were in and before `settle` wrote anything: the mark a
    /// phone keeps as "sent or received up to here", so what `settle` stamped goes out next time.
    pub mark: i64,
    pub settled: Settled,
}

/// What `settle` changed, each a stamped edit that syncs on.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Settled {
    /// Open workouts finished because a newer one is open (their uids).
    pub finished: Vec<String>,
    /// Programs no longer active because a newer one is (their uids).
    pub deactivated: Vec<String>,
    /// Lifts whose record flags were replayed.
    pub lifts: usize,
}

/// The rows a batch touched that `settle` reads: sets, logged exercises and sessions, by uid.
#[derive(Default)]
struct Touched {
    rows: Vec<(String, String)>,
}

impl Avex {
    /// Applies `changes` from `device` and answers with this store's changes after `since`, at
    /// most `limit` of them (relay-money's `sync_page`; RS_SYNC.md section 2).
    ///
    /// - With `replace`, this store is erased first and becomes the device's. A store that holds
    ///   anything ([`Avex::holds_anything`]) is copied to `avex-backups/` first, and a copy that
    ///   cannot be made refuses the replace ([`AvexError::Invalid`]). Derived uids deleted here stay
    ///   deleted through it.
    /// - Otherwise `generation` is the one this store gave the device last time: a device whose
    ///   store is not this one any more (cleared, imported into or replaced since, or a cursor this
    ///   store never gave) is refused with [`AvexError::Stale`], and takes this store whole.
    /// - A change stamped outside [`stamp_ok`] at `now` is not applied and counts as skipped.
    /// - The answer goes in the order this store numbered its changes; with `limit`, when some are
    ///   left, `more` is set and `cursor` is the last one sent, to ask from. A device applies the
    ///   pages together once `more` is false.
    /// - A probe (no replace, `since` 0, no generation, no changes, `limit` 1) is answered with
    ///   [`Holds`] too, for the first sync's question.
    ///
    /// `now` is the caller's clock (ms), as every write here takes it: the bound on stamps, and
    /// the time `sync.device.<device>` records.
    #[allow(clippy::too_many_arguments)]
    pub fn sync_page(
        &mut self,
        device: &str,
        replace: bool,
        since: i64,
        generation: Option<&str>,
        changes: &[Change],
        limit: Option<usize>,
        now: i64,
    ) -> Result<SyncOut> {
        if !device_ok(device) {
            return invalid("A device's name is 1 to 64 printable characters");
        }
        if limit == Some(0) {
            return invalid("A page holds at least one change");
        }
        if !replace {
            let mine = self.generation()?;
            if generation.is_some_and(|g| g != mine) || since > self.cursor()? {
                return Err(AvexError::Stale(
                    "This copy of Avex changed since the phone last synced: erased, imported into or replaced. Take this copy, or send the phone's again.".into(),
                ));
            }
        }
        if replace && self.holds_anything()? {
            self.snapshot()?;
        }
        let probe = !replace && since == 0 && generation.is_none() && changes.is_empty() && limit == Some(1);
        let tx = self.conn.transaction()?;
        let kept = if replace { derived_buried(&tx)? } else { Vec::new() };
        if replace {
            Avex::clear(&tx, true, now)?;
        }
        let (applied, skipped, _) = apply_batch(&tx, changes, now)?;
        keep_buried(&tx, &kept)?;
        let (out, page) = if replace { (Vec::new(), None) } else { changed_since(&tx, since, &applied, limit)? };
        tx.prepare_cached(
            "INSERT INTO settings (key, value, updated_at) VALUES (?1, ?2, 0) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
        )?.execute(params![format!("sync.device.{device}"), now.to_string()])?;
        tx.commit()?;
        let cursor = match page {
            Some(last) => last,
            None => self.cursor()?,
        };
        Ok(SyncOut {
            cursor,
            generation: self.generation()?,
            changes: out,
            replaced: replace,
            applied: applied.len(),
            skipped,
            more: page.is_some(),
            holds: if probe { Some(self.holds()?) } else { None },
        })
    }

    /// The phone's apply of an answer (or of a whole store's pages, together), in one transaction:
    /// the same rule as [`Avex::sync_page`]'s, with nothing answered. With `replace`, this store is
    /// erased first and takes the changes whole, a copy kept first as a replace does (a whole pull;
    /// RS_SYNC.md: never while a workout is open, which the app checks). With `settle`, then:
    ///
    /// - at most one open workout: the newest start stays open, every other is finished at its last
    ///   set (its start when it has none), its draft dropped and its totals written;
    /// - one active program: the highest `(updated_at, uid)`, as every read picks it;
    /// - the record flags of every lift a touched set, logged exercise or session holds replayed,
    ///   and those sessions' totals rewritten.
    ///
    /// Each is a stamped edit, so it flows back. The server and the PC never settle.
    pub fn apply_changes(&mut self, changes: &[Change], replace: bool, settle: bool, now: i64) -> Result<Applied> {
        if replace && self.holds_anything()? {
            self.snapshot()?;
        }
        let tx = self.conn.transaction()?;
        let kept = if replace { derived_buried(&tx)? } else { Vec::new() };
        if replace {
            Avex::clear(&tx, true, now)?;
        }
        let (applied, skipped, touched) = apply_batch(&tx, changes, now)?;
        keep_buried(&tx, &kept)?;
        let mark: i64 = tx.prepare_cached("SELECT n FROM sync_counter")?.query_row([], |r| r.get(0))?;
        let settled = if settle { settle_in(&tx, &touched, now)? } else { Settled::default() };
        tx.commit()?;
        Ok(Applied { applied: applied.len(), skipped, mark, settled })
    }

    /// Every row, synced setting and tombstone this store numbered above `since`, as the phone
    /// collects what it sends; with `limit`, the first that many and the number of the last one
    /// when more are left. In apply order.
    pub fn changes_since(&self, since: i64, limit: Option<usize>) -> Result<(Vec<Change>, Option<i64>)> {
        changed_since(&self.conn, since, &HashSet::new(), limit)
    }

    /// Whether a live workout, cardio session or weigh-in is here: what a replace or an import
    /// keeps a copy of first. The seeded dumbbells and settings are not the owner's history.
    pub fn holds_anything(&self) -> Result<bool> {
        Ok(self.conn.prepare_cached(
            "SELECT EXISTS (SELECT 1 FROM session WHERE deleted = 0) OR EXISTS (SELECT 1 FROM cardio WHERE deleted = 0)
                 OR EXISTS (SELECT 1 FROM bodyweight WHERE deleted = 0)",
        )?.query_row([], |r| r.get(0))?)
    }

    /// What this store holds, for the first sync's question.
    pub fn holds(&self) -> Result<Holds> {
        let (sessions, s_last): (i64, Option<i64>) = self.conn.prepare_cached("SELECT COUNT(*), MAX(started_at) FROM session WHERE deleted = 0")?
            .query_row([], |r| Ok((r.get(0)?, r.get(1)?)))?;
        let (cardio, c_last): (i64, Option<i64>) = self.conn.prepare_cached("SELECT COUNT(*), MAX(date) FROM cardio WHERE deleted = 0")?
            .query_row([], |r| Ok((r.get(0)?, r.get(1)?)))?;
        Ok(Holds { sessions: sessions as u32, cardio: cardio as u32, last_at: s_last.max(c_last) })
    }

    /// Copies this store, whole, to `avex-backups/avex-<time>-<n>.db` beside its file (0700 folder,
    /// 0600 file), and keeps the newest [`SNAPSHOTS_KEPT`] and the first of each of the last
    /// [`SNAPSHOT_DAYS`] days: relay-money's `snapshot`, shared by a replace and the import. A copy
    /// is an `avex.db` like any other. `None` in memory.
    pub fn snapshot(&self) -> Result<Option<PathBuf>> {
        let Some(path) = &self.path else { return Ok(None) };
        let failed = |e: std::io::Error| AvexError::Invalid(format!("Could not keep a copy of Avex's store before replacing it, so nothing was replaced: {e}"));
        let dir = path.parent().filter(|d| !d.as_os_str().is_empty()).unwrap_or(std::path::Path::new(".")).join("avex-backups");
        private_dir(&dir).map_err(failed)?;
        // To the millisecond, so the names sort as the copies were made, two in one second included.
        let at = jiff::Timestamp::now();
        let name = format!("avex-{}.{:03}Z-{}.db", at.strftime("%Y%m%dT%H%M%S"), at.subsec_millisecond(), &super::new_uid()[..8]);
        let to = dir.join(name);
        self.conn.execute("VACUUM INTO ?1", [to.to_string_lossy().into_owned()])?;
        private_file(&to).map_err(failed)?;
        let mut kept: Vec<PathBuf> = std::fs::read_dir(&dir)
            .map_err(failed)?
            .filter_map(|e| e.ok().map(|e| e.path()))
            .filter(|p| p.file_name().and_then(|n| n.to_str()).is_some_and(|n| n.starts_with("avex-") && n.ends_with(".db")))
            .collect();
        kept.sort();
        let mut firsts: std::collections::BTreeMap<&str, &PathBuf> = std::collections::BTreeMap::new();
        for p in &kept {
            if let Some(day) = p.file_name().and_then(|n| n.to_str()).and_then(|n| n.get(5..13)) {
                firsts.entry(day).or_insert(p);
            }
        }
        let pinned: Vec<&PathBuf> = firsts.values().rev().take(SNAPSHOT_DAYS).copied().collect();
        for old in kept.iter().rev().skip(SNAPSHOTS_KEPT).filter(|p| !pinned.contains(p)) {
            let _ = std::fs::remove_file(old);
        }
        Ok(Some(to))
    }

    /// Devices that have synced with this store and when they last did (ms), newest first.
    pub fn synced_devices(&self) -> Result<Vec<(String, String)>> {
        let mut st = self.conn.prepare_cached(
            "SELECT substr(key, 13), value FROM settings WHERE key LIKE 'sync.device.%' ORDER BY CAST(value AS INTEGER) DESC",
        )?;
        let rows = st.query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?;
        Ok(rows.collect::<std::result::Result<_, _>>()?)
    }
}

#[cfg(unix)]
fn private_dir(dir: &std::path::Path) -> std::io::Result<()> {
    use std::os::unix::fs::{DirBuilderExt, PermissionsExt};
    std::fs::DirBuilder::new().recursive(true).mode(0o700).create(dir)?;
    std::fs::set_permissions(dir, std::fs::Permissions::from_mode(0o700))
}

#[cfg(not(unix))]
fn private_dir(dir: &std::path::Path) -> std::io::Result<()> {
    std::fs::create_dir_all(dir)
}

#[cfg(unix)]
fn private_file(path: &std::path::Path) -> std::io::Result<()> {
    use std::os::unix::fs::PermissionsExt;
    std::fs::set_permissions(path, std::fs::Permissions::from_mode(0o600))
}

#[cfg(not(unix))]
fn private_file(_path: &std::path::Path) -> std::io::Result<()> {
    Ok(())
}

/// Applies a batch in apply order, those stamped out of range skipped: the `(table, uid)`s
/// applied, how many were skipped, and what `settle` reads.
/// The `(table, uid)`s a batch applied.
type Keys = HashSet<(String, String)>;

fn apply_batch(c: &Connection, changes: &[Change], now: i64) -> Result<(Keys, usize, Touched)> {
    let (mut sorted, out_of_range): (Vec<&Change>, Vec<&Change>) = changes.iter().partition(|ch| stamp_ok(ch.updated_at, now));
    sorted.sort_by_key(|ch| order(&ch.table));
    let mut applied = HashSet::new();
    let mut skipped = out_of_range.len();
    let mut touched = Touched::default();
    for ch in sorted {
        if apply(c, ch)? {
            applied.insert((ch.table.clone(), ch.uid.clone()));
            if matches!(ch.table.as_str(), "logged_set" | "logged_exercise" | "session") {
                touched.rows.push((ch.table.clone(), ch.uid.clone()));
            }
        } else {
            skipped += 1;
        }
    }
    Ok((applied, skipped, touched))
}

/// Whether `(at, uid)` outranks a row `(mine, theirs)` that holds the same natural key.
fn outranks(at: i64, uid: &str, mine: i64, theirs: &str, theirs_deleted: bool) -> bool {
    // A deleted row holds its key for nobody: an edit as new as its delete takes it, which is how
    // the adopted row lands where the old uid's tombstone arrived first.
    if theirs_deleted { at >= mine } else { (at, uid) > (mine, theirs) }
}

/// Applies one change; false when it was older than what is here or could not be placed.
fn apply(c: &Connection, ch: &Change) -> Result<bool> {
    if ch.table == "settings" {
        if !is_synced_setting(&ch.uid) {
            return Ok(false);
        }
        let mine: Option<i64> = c.prepare_cached("SELECT updated_at FROM settings WHERE key = ?1")?.query_row([&ch.uid], |r| r.get(0)).optional()?;
        if mine.is_some_and(|m| m >= ch.updated_at) {
            return Ok(false);
        }
        if ch.deleted {
            c.prepare_cached("DELETE FROM settings WHERE key = ?1")?.execute([&ch.uid])?;
            return Ok(true);
        }
        let Some(value) = ch.row.get("value").and_then(|v| match v {
            Value::String(s) => Some(s.clone()),
            Value::Number(n) => Some(n.to_string()),
            Value::Bool(b) => Some(if *b { "1".into() } else { "0".into() }),
            _ => None,
        }) else {
            return Ok(false);
        };
        c.prepare_cached(
            "INSERT INTO settings (key, value, updated_at) VALUES (?1, ?2, ?3)
             ON CONFLICT(key) DO UPDATE SET value = excluded.value, updated_at = excluded.updated_at",
        )?.execute(params![ch.uid, value, ch.updated_at])?;
        return Ok(true);
    }
    let Some(cols) = spec(&ch.table) else { return Ok(false) };
    let table = ch.table.as_str();
    // An erased row stays erased against anything older.
    let buried: Option<i64> = c.prepare_cached("SELECT updated_at FROM tombstones WHERE tbl = ?1 AND uid = ?2")?
        .query_row(params![table, ch.uid], |r| r.get(0)).optional()?;
    if buried.is_some_and(|t| t >= ch.updated_at) {
        return Ok(false);
    }
    let existing: Option<(i64, i64)> = c.prepare_cached(&format!("SELECT id, updated_at FROM {table} WHERE uid = ?1"))?
        .query_row([&ch.uid], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
    if existing.is_some_and(|(_, mine)| mine >= ch.updated_at) {
        return Ok(false);
    }
    if ch.deleted {
        match existing {
            Some((id, _)) => {
                c.prepare_cached(&format!("UPDATE {table} SET deleted = 1, updated_at = ?2 WHERE id = ?1"))?.execute(params![id, ch.updated_at])?;
            }
            None => {
                c.prepare_cached("INSERT OR REPLACE INTO tombstones (tbl, uid, updated_at) VALUES (?1, ?2, ?3)")?
                    .execute(params![table, ch.uid, ch.updated_at])?;
            }
        }
        return Ok(true);
    }
    let mut values = Vec::with_capacity(cols.len());
    for col in cols {
        match to_sql(c, col, ch.row.get(col.json))? {
            Ok(v) => values.push(v),
            Err(()) => return Ok(false),
        }
    }
    // Another row holding this one's natural key (the same date's weigh-in under another uid): the
    // newer takes the key and its uid; the older goes, with a tombstone so every copy drops it.
    if let Some(keys) = natural(table) {
        let key_vals: Vec<Sql> = keys.iter().map(|k| values[cols.iter().position(|col| col.sql == *k).expect("a natural key is a synced column")].clone()).collect();
        let wh: Vec<String> = keys.iter().enumerate().map(|(i, k)| format!("{k} = ?{}", i + 2)).collect();
        let sql = format!("SELECT id, updated_at, uid, deleted FROM {table} WHERE uid <> ?1 AND {}", wh.join(" AND "));
        let mut args: Vec<Sql> = vec![Sql::Text(ch.uid.clone())];
        args.extend(key_vals);
        let other: Option<(i64, i64, String, bool)> = c.prepare_cached(&sql)?
            .query_row(rusqlite::params_from_iter(args), |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?))).optional()?;
        if let Some((id, mine, theirs, deleted)) = other {
            if !outranks(ch.updated_at, &ch.uid, mine, &theirs, deleted) {
                return Ok(false);
            }
            c.prepare_cached(&format!("DELETE FROM {table} WHERE id = ?1"))?.execute([id])?;
            c.prepare_cached(
                "INSERT INTO tombstones (tbl, uid, updated_at) VALUES (?1, ?2, ?3)
                 ON CONFLICT(tbl, uid) DO UPDATE SET updated_at = MAX(tombstones.updated_at, excluded.updated_at)",
            )?.execute(params![table, theirs, ch.updated_at])?;
        }
    }
    match existing {
        Some((id, _)) => {
            let sets: Vec<String> = cols.iter().enumerate().map(|(i, col)| format!("{} = ?{}", col.sql, i + 3)).collect();
            let sql = format!("UPDATE {table} SET updated_at = ?2, deleted = 0, {} WHERE id = ?1", sets.join(", "));
            let mut args: Vec<Sql> = vec![id.into(), ch.updated_at.into()];
            args.extend(values);
            c.prepare_cached(&sql)?.execute(rusqlite::params_from_iter(args))?;
        }
        None => {
            let names: Vec<&str> = cols.iter().map(|col| col.sql).collect();
            let marks: Vec<String> = (0..cols.len()).map(|i| format!("?{}", i + 3)).collect();
            let sql = format!("INSERT INTO {table} (uid, updated_at, {}) VALUES (?1, ?2, {})", names.join(", "), marks.join(", "));
            let mut args: Vec<Sql> = vec![ch.uid.clone().into(), ch.updated_at.into()];
            args.extend(values);
            c.prepare_cached(&sql)?.execute(rusqlite::params_from_iter(args))?;
        }
    }
    c.prepare_cached("DELETE FROM tombstones WHERE tbl = ?1 AND uid = ?2")?.execute(params![table, ch.uid])?;
    Ok(true)
}

/// Every derived uid this store holds deleted, as `(table, uid)`: its tombstones and its deleted
/// rows (money's `derived_buried`).
fn derived_buried(c: &Connection) -> Result<Vec<(String, String)>> {
    let mut out = Vec::new();
    for (table, _) in TABLES {
        let mut st = c.prepare_cached(&format!("SELECT uid FROM {table} WHERE deleted = 1"))?;
        let uids: Vec<String> = st.query_map([], |r| r.get(0))?.collect::<std::result::Result<_, _>>()?;
        out.extend(uids.into_iter().filter(|u| is_derived(u)).map(|u| (table.to_string(), u)));
    }
    let mut st = c.prepare_cached("SELECT tbl, uid FROM tombstones")?;
    let rows: Vec<(String, String)> = st.query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<std::result::Result<_, _>>()?;
    out.extend(rows.into_iter().filter(|(t, u)| spec(t).is_some() && is_derived(u)));
    Ok(out)
}

/// The kept tombstones of a replace, for the derived uids the device did not send.
fn keep_buried(c: &Connection, kept: &[(String, String)]) -> Result<()> {
    for (table, uid) in kept {
        let here = c.prepare_cached(&format!("SELECT 1 FROM {table} WHERE uid = ?1"))?.exists([uid])?;
        if !here {
            c.prepare_cached("INSERT OR IGNORE INTO tombstones (tbl, uid, updated_at) VALUES (?1, ?2, ?3)")?
                .execute(params![table, uid, KEPT_STAMP])?;
        }
    }
    Ok(())
}

/// Every row, synced setting and tombstone numbered above `since`, but the ones this sync just
/// applied (money's `changed_since`). With `limit`, the first that many in the order they were
/// numbered, and the number of the last one when more are left. Each answer, a page or whole, goes
/// in apply order.
fn changed_since(c: &Connection, since: i64, applied: &HashSet<(String, String)>, limit: Option<usize>) -> Result<(Vec<Change>, Option<i64>)> {
    let per_table = limit.map_or(-1, |l| i64::try_from(l.saturating_add(applied.len()).saturating_add(1)).unwrap_or(i64::MAX));
    let mut out: Vec<(i64, Change)> = Vec::new();
    let mut st = c.prepare_cached("SELECT key, value, updated_at, seq FROM settings WHERE seq > ?1")?;
    let rows: Vec<(String, String, i64, i64)> = st.query_map([since], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?)))?.collect::<std::result::Result<_, _>>()?;
    for (key, value, updated_at, seq) in rows {
        if is_synced_setting(&key) && !applied.contains(&("settings".to_string(), key.clone())) {
            let mut row = Map::new();
            row.insert("value".into(), Value::String(value));
            out.push((seq, Change { table: "settings".into(), uid: key, updated_at, deleted: false, row }));
        }
    }
    for (table, cols) in TABLES {
        let names: Vec<&str> = cols.iter().map(|col| col.sql).collect();
        let sql = format!("SELECT uid, updated_at, deleted, seq, {} FROM {table} WHERE seq > ?1 ORDER BY seq LIMIT ?2", names.join(", "));
        let rows: Vec<(String, i64, bool, i64, Vec<Sql>)> = {
            let mut st = c.prepare_cached(&sql)?;
            let mapped = st.query_map(params![since, per_table], |r| {
                let mut vals = Vec::with_capacity(cols.len());
                for i in 0..cols.len() {
                    vals.push(r.get::<_, Sql>(i + 4)?);
                }
                Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, vals))
            })?;
            mapped.collect::<std::result::Result<_, _>>()?
        };
        for (uid, updated_at, deleted, seq, vals) in rows {
            if applied.contains(&(table.to_string(), uid.clone())) {
                continue;
            }
            let mut row = Map::new();
            for (col, v) in cols.iter().zip(vals) {
                row.insert(col.json.into(), to_json(c, col, v)?);
            }
            out.push((seq, Change { table: table.to_string(), uid, updated_at, deleted, row }));
        }
    }
    let mut st = c.prepare_cached("SELECT tbl, uid, updated_at, seq FROM tombstones WHERE seq > ?1 ORDER BY seq LIMIT ?2")?;
    let rows: Vec<(String, String, i64, i64)> =
        st.query_map(params![since, per_table], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?)))?.collect::<std::result::Result<_, _>>()?;
    for (table, uid, updated_at, seq) in rows {
        if !applied.contains(&(table.clone(), uid.clone())) {
            out.push((seq, Change { table, uid, updated_at, deleted: true, row: Map::new() }));
        }
    }
    let page = match limit.filter(|&l| out.len() > l) {
        Some(limit) => {
            out.sort_by_key(|(seq, _)| *seq);
            out.truncate(limit);
            out.last().map(|(seq, _)| *seq)
        }
        None => None,
    };
    // In apply order, rows before their table's tombstones (the sort is stable), the samples last.
    out.sort_by_key(|(_, ch)| order(&ch.table));
    Ok((out.into_iter().map(|(_, ch)| ch).collect(), page))
}

/// `settle` (RS_SYNC.md, "Conflict rule"), inside the apply's transaction.
fn settle_in(c: &Connection, touched: &Touched, now: i64) -> Result<Settled> {
    let mut settled = Settled::default();
    let mut sessions: BTreeSet<SessionId> = BTreeSet::new();
    // One open workout: the newest start.
    let open: Vec<(SessionId, String)> = c.prepare_cached(
        "SELECT id, uid FROM session WHERE deleted = 0 AND finished_at IS NULL ORDER BY started_at DESC, uid DESC",
    )?.query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
    for (id, uid) in open.into_iter().skip(1) {
        c.prepare_cached(&format!(
            "UPDATE session SET finished_at = COALESCE((SELECT MAX(ls.completed_at) FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
                                                         WHERE le.session_id = ?1 AND ls.deleted = 0 AND le.deleted = 0), started_at), {}
             WHERE id = ?1", stamp("?2")))?.execute(params![id, now])?;
        c.prepare_cached("DELETE FROM workout_draft WHERE session_id = ?1")?.execute([id])?;
        sessions.insert(id);
        settled.finished.push(uid);
    }
    // One active program: the one every read picks.
    let active: Vec<(i64, String)> = c.prepare_cached(
        "SELECT id, uid FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC",
    )?.query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
    for (id, uid) in active.into_iter().skip(1) {
        c.prepare_cached(&format!("UPDATE program SET active = 0, {} WHERE id = ?1", stamp("?2")))?.execute(params![id, now])?;
        settled.deactivated.push(uid);
    }
    // The records of what the apply touched.
    let mut lifts: BTreeSet<String> = BTreeSet::new();
    for (table, uid) in &touched.rows {
        let sql = match table.as_str() {
            "logged_set" => "SELECT le.exercise_id, le.session_id FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id WHERE ls.uid = ?1",
            "logged_exercise" => "SELECT exercise_id, session_id FROM logged_exercise WHERE uid = ?1",
            _ => "SELECT le.exercise_id, s.id FROM session s LEFT JOIN logged_exercise le ON le.session_id = s.id WHERE s.uid = ?1",
        };
        let rows: Vec<(Option<String>, SessionId)> = c.prepare_cached(sql)?.query_map([uid], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        for (lift, session) in rows {
            lifts.extend(lift);
            sessions.insert(session);
        }
    }
    for lift in &lifts {
        recompute_lift(c, lift, now)?;
    }
    settled.lifts = lifts.len();
    for s in sessions {
        refresh_totals(c, s, now)?;
    }
    Ok(settled)
}

#[cfg(test)]
mod tests;
