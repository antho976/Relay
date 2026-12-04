//! The one-time import of the Kotlin app's backup (RS_STORE.md section 5). It replaces everything:
//! the Room file and the DataStore bytes are read and checked in memory first, then one
//! transaction clears the store, refills it and recomputes every record flag and session total with
//! the ported rules. A refusal or a failure anywhere leaves the store as it was. Imported rows keep
//! Room's ids and take derived uids (`imp:<room table>:<id>` or a natural key), so a second import
//! of the same backup writes the same rows.
//!
//! relay-gym takes the backup's parts already unpacked: it does not unzip and does not copy photo
//! files; the app does both.

pub mod prefs_pb;
mod room;

pub use room::KEPT_SETTINGS;

use super::records::{recompute_lift, refresh_totals};
use super::{invalid, Avex, AvexError, Result, SessionId};
use rusqlite::{params_from_iter, Connection, OpenFlags};
use std::path::Path;

/// Room's schema version the import reads (`ForgeDatabase/40.json`).
pub const ROOM_VERSION: i64 = 40;
/// `identityHash` of `ForgeDatabase/40.json`; Room writes it into `room_master_table`.
pub const ROOM_IDENTITY_HASH: &str = "7ab0fc5f63598ee9b2d52bf834388a43";
/// The first bytes of a password-protected backup (`BackupCrypto`, "AVEXENC\0").
pub const ENCRYPTED_MAGIC: &[u8; 8] = b"AVEXENC\0";
/// The refusal of a password-protected backup, in the store's words: the app says the same when
/// it sees [`ENCRYPTED_MAGIC`] at the head of the file picked, before it unzips anything.
pub const ENCRYPTED_REFUSAL: &str = "That backup is password-protected. In Avex, make a backup without a password and import that";

/// The backup's parts, unpacked by the app from the ZIP.
#[derive(Debug, Clone, Copy)]
pub struct KotlinBackup<'a> {
    /// `database.db`.
    pub db: &'a Path,
    /// `settings.preferences_pb`, when the ZIP had it.
    pub prefs: Option<&'a [u8]>,
    /// `progress_photos/index.json`, when the ZIP had it.
    pub photo_index: Option<&'a [u8]>,
}

impl KotlinBackup<'_> {
    /// True when `head`, the first bytes of the file the person picked, is a password-protected
    /// backup: the app checks this before it unzips, and the import refuses such a `database.db`.
    pub fn is_encrypted(head: &[u8]) -> bool {
        head.starts_with(ENCRYPTED_MAGIC)
    }
}

/// How a logged dumbbell load is read (review decision 2): one dumbbell, or the pair's total.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum DumbbellLoad {
    #[default]
    PerDumbbell,
    /// Every dumbbell set's load is halved, so the store holds one dumbbell as it always does.
    Pair,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct ImportOptions {
    pub dumbbell_load: DumbbellLoad,
    /// The stamp every imported row takes, and the program's `created_at`. The same backup with the
    /// same `now` writes the same rows.
    pub now: i64,
    /// Test seam: fail after every row is written, before the commit.
    #[doc(hidden)]
    pub fail_before_commit: bool,
}

/// One place where Kotlin's stored figure and the ported rules' disagree.
#[derive(Debug, Clone, PartialEq)]
pub struct Mismatch {
    pub session: SessionId,
    pub started_at: i64,
    /// `volume_lb`, `set_count`, `pr_count` (a session's) or `was_pr` (an exercise's).
    pub what: &'static str,
    /// The exercise id, for `was_pr`.
    pub exercise: String,
    pub kotlin: f64,
    pub ported: f64,
}

/// Session figures summed over the import.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct ImportTotals {
    pub sessions: i64,
    pub sets: i64,
    pub volume_lb: f64,
    pub prs: i64,
}

/// What the import did. `kotlin` and `ported` are the stage-1 check: the same sessions, sets,
/// volume and records; `mismatches` says where they part.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct ImportReport {
    pub dumbbell_load: DumbbellLoad,
    /// The plate weight plate counts were derived with (DataStore `plate_weight_lb`, else 15).
    pub plate_lb: f64,
    pub sessions: usize,
    pub exercises: usize,
    pub sets: usize,
    pub segments: usize,
    pub rest_events: usize,
    pub hr_samples: usize,
    pub program_days: usize,
    pub program_slots: usize,
    pub warmup_items: usize,
    pub exercise_prefs: usize,
    pub bodyweights: usize,
    pub body_metrics: usize,
    pub checkins: usize,
    pub rest_days: usize,
    pub injuries: usize,
    pub vacations: usize,
    pub cardio: usize,
    pub coach_passes: usize,
    pub coach_changes: usize,
    pub training_blocks: usize,
    pub lesson_events: usize,
    pub photos: usize,
    /// Settings rows written, `dumbbell_load_basis` included.
    pub settings: usize,
    /// Kotlin sessions never finished: left out with everything under them.
    pub unfinished_dropped: Vec<SessionId>,
    /// Rows whose session or exercise is not in the backup at all.
    pub orphans_dropped: usize,
    /// Slots a program customization removed.
    pub removed_slots: usize,
    /// Exercises the person added to a day by hand (`custom_…`), as `day/id`: dropped.
    pub custom_dropped: Vec<String>,
    /// Ids no table names; their exercises are called by the id made readable.
    pub unknown_ids: Vec<String>,
    /// Plate sets whose pounds are not a whole number of plates: (set id, lb, plates).
    pub plates_not_whole: Vec<(i64, f64, f64)>,
    /// DataStore keys not carried.
    pub settings_dropped: Vec<String>,
    pub kotlin: ImportTotals,
    pub ported: ImportTotals,
    pub mismatches: Vec<Mismatch>,
}

impl std::fmt::Display for ImportReport {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        writeln!(f, "Imported with dumbbell loads read as {:?}, plates at {} lb.", self.dumbbell_load, crate::units::trim_decimal(self.plate_lb))?;
        writeln!(f, "Sessions {}, exercises {}, sets {}, sittings {}, rests {}, heart-rate samples {}.",
            self.sessions, self.exercises, self.sets, self.segments, self.rest_events, self.hr_samples)?;
        writeln!(f, "Program: {} days, {} slots ({} removed by a customization), {} warm-up items; {} movement preferences.",
            self.program_days, self.program_slots, self.removed_slots, self.warmup_items, self.exercise_prefs)?;
        writeln!(f, "Body weights {}, body metrics {}, check-ins {}, rest days {}, injuries {}, vacations {}, cardio {}.",
            self.bodyweights, self.body_metrics, self.checkins, self.rest_days, self.injuries, self.vacations, self.cardio)?;
        writeln!(f, "Coach passes {}, coach changes {}, training blocks {}, lesson events {}, photos {}, settings {}.",
            self.coach_passes, self.coach_changes, self.training_blocks, self.lesson_events, self.photos, self.settings)?;
        writeln!(f, "Left out: {} unfinished sessions {:?}, {} orphan rows, {} hand-added exercises {:?}.",
            self.unfinished_dropped.len(), self.unfinished_dropped, self.orphans_dropped, self.custom_dropped.len(), self.custom_dropped)?;
        writeln!(f, "Ids no table names: {:?}", self.unknown_ids)?;
        writeln!(f, "Plate sets not whole plates: {:?}", self.plates_not_whole)?;
        writeln!(f, "Settings not carried: {:?}", self.settings_dropped)?;
        let t = |x: &ImportTotals| format!("{} sessions, {} sets, {} lb, {} records", x.sessions, x.sets, crate::units::trim_decimal(x.volume_lb), x.prs);
        writeln!(f, "Kotlin stored: {}", t(&self.kotlin))?;
        writeln!(f, "Ported rules:  {}", t(&self.ported))?;
        writeln!(f, "{} mismatches:", self.mismatches.len())?;
        for m in &self.mismatches {
            let at = jiff::Timestamp::from_millisecond(m.started_at).map(|t| t.strftime("%Y-%m-%d").to_string()).unwrap_or_default();
            writeln!(f, "  session {} ({at}) {}{}: Kotlin {}, ported {}", m.session, m.what,
                if m.exercise.is_empty() { String::new() } else { format!(" {}", m.exercise) },
                crate::units::trim_decimal(m.kotlin), crate::units::trim_decimal(m.ported))?;
        }
        Ok(())
    }
}

/// Opens `database.db` read-only and refuses anything but Room version 40 with 40.json's identity.
fn open_room(path: &Path) -> Result<Connection> {
    let mut head = [0u8; 16];
    let n = std::fs::File::open(path).and_then(|mut f| std::io::Read::read(&mut f, &mut head))
        .map_err(|e| AvexError::Invalid(format!("The backup's database cannot be read: {e}")))?;
    if KotlinBackup::is_encrypted(&head[..n]) {
        return invalid(ENCRYPTED_REFUSAL);
    }
    if &head[..n] != b"SQLite format 3\0" {
        return invalid("The backup's database.db is not a SQLite database");
    }
    let conn = Connection::open_with_flags(path, OpenFlags::SQLITE_OPEN_READ_ONLY | OpenFlags::SQLITE_OPEN_NO_MUTEX)?;
    let version: i64 = conn.pragma_query_value(None, "user_version", |r| r.get(0))?;
    if version != ROOM_VERSION {
        return invalid(format!(
            "The backup's database is version {version}; this import reads version {ROOM_VERSION} only. Update Avex on the phone and back up again"
        ));
    }
    let hash: Option<String> = conn.query_row("SELECT identity_hash FROM room_master_table WHERE id = 42", [], |r| r.get(0)).ok();
    if hash.as_deref() != Some(ROOM_IDENTITY_HASH) {
        return invalid(format!(
            "The backup's database is version {ROOM_VERSION} but not the schema this import knows (identity {})",
            hash.as_deref().unwrap_or("missing")
        ));
    }
    Ok(conn)
}

impl Avex {
    /// Replaces everything in the store with the Kotlin app's backup (RS_STORE.md section 5).
    pub fn import_kotlin(&mut self, src: &KotlinBackup, opts: &ImportOptions) -> Result<ImportReport> {
        // Read and check everything before the store is touched.
        let room = open_room(src.db)?;
        let prefs = match src.prefs {
            Some(b) => prefs_pb::decode(b).map_err(|e| AvexError::Invalid(format!("The backup's settings do not read: {e}")))?,
            None => Default::default(),
        };
        let mut plan = room::read(&room, &prefs, src.photo_index, opts)?;
        drop(room);

        // The wrong file erases this store: a copy is kept first, the sync's replace's own
        // (`Avex::snapshot`, relay-money's retention).
        if self.holds_anything()? {
            self.snapshot()?;
        }

        let now = opts.now;
        let tx = self.conn.transaction()?;
        Avex::clear(&tx, true, now)?;
        tx.execute_batch("INSERT INTO dumbbell (uid, weight_lb, pairs, updated_at) VALUES ('db:10', 10, 1, 0), ('db:20', 20, 1, 0);")?;
        for (k, value) in &plan.settings {
            Avex::set_setting_in(&tx, k, value, now)?;
        }
        let stamp = rusqlite::types::Value::from(now);
        for ins in &plan.rows {
            let n = ins.vals.len();
            let marks: Vec<String> = (1..=n + 1).map(|i| format!("?{i}")).collect();
            let sql = format!("INSERT INTO {} ({}, updated_at) VALUES ({})", ins.table, ins.cols, marks.join(", "));
            tx.prepare_cached(&sql)?.execute(params_from_iter(ins.vals.iter().chain(std::iter::once(&stamp))))?;
        }
        for lift in &plan.lifts {
            recompute_lift(&tx, lift, now)?;
        }
        let sessions: Vec<SessionId> = plan.kotlin_sessions.iter().map(|k| k.id).collect();
        for s in sessions {
            refresh_totals(&tx, s, now)?;
        }
        // Room's ids in a revert's payload or a deload's undo become uids, as migration 8 made them.
        tx.execute_batch(super::schema::UIDS_FOR_IDS)?;
        room::compare(&tx, &mut plan)?;
        if opts.fail_before_commit {
            return invalid("import stopped before its commit (test)");
        }
        tx.commit()?;
        Ok(plan.report)
    }
}
