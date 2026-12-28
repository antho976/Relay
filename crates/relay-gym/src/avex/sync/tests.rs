// Sync between real stores in memory (and on disk where a copy is kept): a phone, the server's
// copy and the PC's, each an `Avex`, talking through `sync_page` in-process as the op will.

use super::*;
use crate::avex::coach::tests::{monday, owner, utc, week_of_training, workout, HOUR, RAISE};
use crate::avex::{CardioInput, LogSet, Load, SettingEdit, STAMP_AHEAD_MS, SYNCED_TABLES};
use jiff::civil::{date, Date};
use serde_json::json;
use std::collections::BTreeMap;

/// The page size every in-process exchange uses: small, so paging is always exercised.
const PAGE: usize = 7;

/// A copy that syncs with a server: a phone (it settles) or the PC (it does not).
struct Copy {
    a: Avex,
    name: String,
    cursor: i64,
    generation: Option<String>,
    /// This copy's own cursor up to which it has sent or received everything.
    mark: i64,
    settle: bool,
}

impl Copy {
    fn new(name: &str) -> Copy { Copy::of(Avex::open_in_memory().unwrap(), name) }

    fn of(a: Avex, name: &str) -> Copy {
        Copy { a, name: name.into(), cursor: 0, generation: None, mark: 0, settle: true }
    }

    /// One sync: what changed here since the mark goes up, the answer comes back in pages and is
    /// applied together.
    fn sync(&mut self, server: &mut Avex, now: i64) -> Result<Applied> {
        let (mine, _) = self.a.changes_since(self.mark, None)?;
        let (got, out) = pages(server, &self.name, self.cursor, self.generation.as_deref(), &mine, now)?;
        let applied = self.a.apply_changes(&got, false, self.settle, now)?;
        self.cursor = out.cursor;
        self.generation = Some(out.generation);
        self.mark = applied.mark;
        Ok(applied)
    }

    /// Takes the server's store whole: since 0, no generation, nothing sent; erased here first.
    fn take_whole(&mut self, server: &mut Avex, now: i64) -> Applied {
        let (got, out) = pages(server, &self.name, 0, None, &[], now).unwrap();
        let applied = self.a.apply_changes(&got, true, self.settle, now).unwrap();
        self.cursor = out.cursor;
        self.generation = Some(out.generation);
        self.mark = applied.mark;
        applied
    }

    /// Replaces the server's store with this one's (the owner's explicit choice).
    fn replace_server(&mut self, server: &mut Avex, now: i64) -> Result<SyncOut> {
        let (mine, _) = self.a.changes_since(0, None)?;
        let out = server.sync_page(&self.name, true, 0, None, &mine, Some(PAGE), now)?;
        self.cursor = out.cursor;
        self.generation = Some(out.generation.clone());
        self.mark = self.a.cursor()?;
        Ok(out)
    }
}

/// Every page of the answer to one request, concatenated, and the last answer.
fn pages(s: &mut Avex, device: &str, since: i64, generation: Option<&str>, first: &[Change], now: i64) -> Result<(Vec<Change>, SyncOut)> {
    let mut out = s.sync_page(device, false, since, generation, first, Some(PAGE), now)?;
    let mut all = out.changes.clone();
    while out.more {
        let g = out.generation.clone();
        out = s.sync_page(device, false, out.cursor, Some(&g), &[], Some(PAGE), now)?;
        all.extend(out.changes.clone());
    }
    Ok((all, out))
}

/// The store's live rows and synced settings, row for row: `(table, uid)` → `(stamp, fields)`.
fn dump(a: &Avex) -> BTreeMap<(String, String), (i64, Map<String, Value>)> {
    let (all, _) = a.changes_since(0, None).unwrap();
    all.into_iter().filter(|c| !c.deleted).map(|c| ((c.table, c.uid), (c.updated_at, c.row))).collect()
}

fn assert_same(a: &Avex, b: &Avex) {
    let (x, y) = (dump(a), dump(b));
    for (k, v) in &x {
        assert_eq!(Some(v), y.get(k), "{k:?}");
    }
    for k in y.keys() {
        assert!(x.contains_key(k), "only on the second: {k:?}");
    }
}

fn change(table: &str, uid: &str, at: i64, row: Value) -> Change {
    Change { table: table.into(), uid: uid.into(), updated_at: at, deleted: false, row: row.as_object().unwrap().clone() }
}

fn tomb(table: &str, uid: &str, at: i64) -> Change {
    Change { table: table.into(), uid: uid.into(), updated_at: at, deleted: true, row: Map::new() }
}

fn d(s: &str) -> Date { s.parse().unwrap() }

/// One finished workout of the dumbbell bench at `lb` for 10, 9 at `at`.
fn bench(a: &mut Avex, at: i64, lb: f64) -> SessionId {
    let s = a.start_workout("push", at).unwrap();
    for (i, reps) in [10, 9].into_iter().enumerate() {
        a.log_set(&LogSet { session: s, exercise_id: "db-bench-press".into(), slot_key: None, uid: None, load: Load::Lb(lb), reps, rpe: None,
            to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: at + 60_000 * (i as i64 + 1) }).unwrap();
    }
    a.finish_workout(s, at + HOUR).unwrap();
    s
}

fn count(a: &Avex, sql: &str) -> i64 { a.conn.query_row(sql, [], |r| r.get(0)).unwrap() }

// ── The spec ──

#[test]
fn the_spec_names_every_synced_table_and_every_column() {
    let mut listed: Vec<&str> = tables().collect();
    let mut synced: Vec<&str> = SYNCED_TABLES.to_vec();
    listed.sort();
    synced.sort();
    assert_eq!(listed, synced, "TABLES and SYNCED_TABLES name the same tables");
    assert_eq!(tables().last(), Some("hr_sample"), "the samples go last");
    let a = Avex::open_in_memory().unwrap();
    for (table, cols) in TABLES {
        let have: Vec<String> = a.conn.prepare(&format!("SELECT name FROM pragma_table_info('{table}')")).unwrap()
            .query_map([], |r| r.get(0)).unwrap().map(|n| n.unwrap()).collect();
        for h in &have {
            assert!(NEVER_TRAVEL.contains(&h.as_str()) || cols.iter().any(|c| c.sql == h), "{table}.{h} is neither synced nor named as never travelling");
        }
        for c in *cols {
            assert!(have.contains(&c.sql.to_string()), "{table}.{} is in the spec but not the table", c.sql);
            if let Kind::Ref(t) = c.kind {
                assert!(order(t) < order(table), "{table} refers to {t}, which must come first");
            }
        }
        // Every UNIQUE beside the uid is a natural key the apply matches by.
        let uniques: Vec<String> = a.conn.prepare(&format!(
            "SELECT group_concat(ii.name) FROM pragma_index_list('{table}') il JOIN pragma_index_info(il.name) ii WHERE il.\"unique\" = 1 GROUP BY il.name"))
            .unwrap().query_map([], |r| r.get(0)).unwrap().map(|n| n.unwrap()).collect();
        for u in uniques.iter().filter(|u| *u != "uid" && *u != "id") {
            let keys: Vec<&str> = u.split(',').collect();
            let mut want: Vec<&str> = natural(table).unwrap_or_else(|| panic!("{table} has UNIQUE ({u}) but no natural key")).to_vec();
            let mut got = keys.clone();
            want.sort();
            got.sort();
            assert_eq!(got, want, "{table}");
        }
    }
    assert!(is_derived("bw:2026-01-01") && is_derived("chg:2026-W02:deload:week:") && is_derived("waist:2026-01-01"));
    assert!(!is_derived("waist") && !is_derived("0b7e-…"));
}

// ── First sync, both ways ──

#[test]
fn a_first_push_into_an_empty_server_ends_row_for_row_equal() {
    let mut phone = Copy::of(owner(), "Avex (Pixel)");
    let tz = utc();
    for w in 0..2 { week_of_training(&mut phone.a, w, &[]); }
    phone.a.run_weekly_pass(monday(2) + 8 * HOUR, &tz).unwrap();
    phone.a.log_body_weight(d("2026-01-06"), 181.5, monday(1)).unwrap();
    phone.a.log_cardio(&CardioInput { date: monday(1), kind: "walk".into(), duration_min: 30, ..Default::default() }, monday(1)).unwrap();
    phone.a.set_setting("user_name", "Antho", 5).unwrap();
    let mut server = Avex::open_in_memory().unwrap();
    // The probe first: the server holds nothing.
    let probe = server.sync_page("Avex (Pixel)", false, 0, None, &[], Some(1), monday(3)).unwrap();
    assert_eq!(probe.holds, Some(Holds::default()));
    assert!(probe.more || probe.changes.len() <= 1);
    let applied = phone.sync(&mut server, monday(3)).unwrap();
    assert_same(&phone.a, &server);
    assert_eq!((applied.applied, applied.skipped), (0, 2), "nothing new came back: only the seed pairs, held at the same stamp");
    assert!(count(&server, "SELECT COUNT(*) FROM logged_set") > 50);
    // A probe of a server that holds the history now says so.
    let holds = server.sync_page("Other", false, 0, None, &[], Some(1), monday(3)).unwrap().holds.unwrap();
    assert_eq!((holds.sessions, holds.cardio), (6, 1));
    assert!(holds.last_at.is_some());
    // An answer asked for without a probe's shape carries no holds.
    assert!(server.sync_page("Other", false, 0, None, &[], Some(2), monday(3)).unwrap().holds.is_none());
    assert_eq!(server.synced_devices().unwrap().iter().filter(|(d, _)| d == "Avex (Pixel)").count(), 1);
}

#[test]
fn a_whole_pull_into_an_empty_phone_takes_the_server() {
    let mut first = Copy::of(owner(), "Avex (old)");
    for w in 0..2 { week_of_training(&mut first.a, w, &[]); }
    let mut server = Avex::open_in_memory().unwrap();
    first.sync(&mut server, monday(3)).unwrap();
    let mut fresh = Copy::new("Avex (new)");
    let got = fresh.take_whole(&mut server, monday(3));
    assert!(got.applied > 100);
    assert_same(&fresh.a, &server);
    assert_same(&fresh.a, &first.a);
    // The program reads the same on the new phone.
    assert_eq!(fresh.a.program().unwrap().unwrap().uid, first.a.program().unwrap().unwrap().uid);
    // And the next sync is a no-op both ways.
    let again = fresh.sync(&mut server, monday(3) + HOUR).unwrap();
    assert_eq!((again.applied, again.skipped), (0, 0));
}

// ── Merging ──

#[test]
fn edits_on_both_sides_converge_with_the_newer_winning() {
    let mut server = Avex::open_in_memory().unwrap();
    let mut a = Copy::new("A");
    let mut b = Copy::new("B");
    a.a.log_body_weight(d("2026-01-05"), 180.0, 1_000).unwrap();
    a.a.set_setting("user_name", "Antho", 1_000).unwrap();
    a.sync(&mut server, 2_000).unwrap();
    b.sync(&mut server, 2_000).unwrap();
    assert_same(&a.a, &b.a);
    // Both edit the same weigh-in and the name; B's edits are later.
    a.a.log_body_weight(d("2026-01-05"), 181.0, 3_000).unwrap();
    b.a.log_body_weight(d("2026-01-05"), 182.0, 4_000).unwrap();
    b.a.set_setting("user_name", "Anthony", 4_000).unwrap();
    a.a.set_setting("plate_weight_lb", "12.5", 3_500).unwrap();
    a.sync(&mut server, 5_000).unwrap();
    b.sync(&mut server, 5_000).unwrap();
    a.sync(&mut server, 5_000).unwrap();
    assert_same(&a.a, &b.a);
    assert_same(&a.a, &server);
    assert_eq!(a.a.body_weights(d("2026-01-05"), d("2026-01-05")).unwrap()[0].weight_lb, 182.0);
    assert_eq!(a.a.setting("user_name").unwrap().as_deref(), Some("Anthony"));
    assert_eq!(b.a.setting("plate_weight_lb").unwrap().as_deref(), Some("12.5"));
}

#[test]
fn deletes_travel_and_an_older_edit_does_not_bring_a_row_back() {
    let mut server = Avex::open_in_memory().unwrap();
    let mut a = Copy::new("A");
    let mut b = Copy::new("B");
    let id = a.a.log_cardio(&CardioInput { date: 1_000, kind: "walk".into(), duration_min: 30, ..Default::default() }, 1_000).unwrap();
    a.a.log_body_weight(d("2026-01-05"), 180.0, 1_000).unwrap();
    a.sync(&mut server, 2_000).unwrap();
    b.sync(&mut server, 2_000).unwrap();
    a.a.delete_cardio(id, 3_000).unwrap();
    a.a.delete_body_weight(d("2026-01-05"), 3_000).unwrap();
    a.sync(&mut server, 4_000).unwrap();
    b.sync(&mut server, 4_000).unwrap();
    assert_eq!(count(&b.a, "SELECT COUNT(*) FROM cardio WHERE deleted = 0"), 0);
    assert_eq!(count(&b.a, "SELECT COUNT(*) FROM bodyweight WHERE deleted = 0"), 0);
    // A stale copy of the cardio row, older than its delete, stays out.
    let uid: String = server.conn.query_row("SELECT uid FROM cardio", [], |r| r.get(0)).unwrap();
    let old = change("cardio", &uid, 2_500, json!({"date": 1_000, "type": "walk", "duration_min": 45, "source": "manual"}));
    let out = server.sync_page("C", false, 0, None, &[old], None, 5_000).unwrap();
    assert_eq!((out.applied, out.skipped), (0, 1));
    // A tombstone for a row never seen here is kept, and an older copy of that row stays out.
    let out = server.sync_page("C", false, 0, None, &[tomb("session", "never-here", 5_500)], None, 6_000).unwrap();
    assert_eq!(out.applied, 1);
    let late = change("session", "never-here", 5_000, json!({"day_key": "push", "started_at": 1, "finished_at": null, "active_seconds": 0,
        "total_volume_lb": 0.0, "pr_count": 0, "set_count": 0, "session_type": "normal", "intensity": "normal", "is_untracked": false,
        "journal": "", "tags": "", "deload_marked_here": false}));
    assert_eq!(server.sync_page("C", false, 0, None, &[late], None, 6_000).unwrap().skipped, 1);
    // A row erased outright on a copy (a clear) reaches the others as a tombstone.
    let tx = a.a.conn.transaction().unwrap();
    Avex::clear(&tx, false, 6_000).unwrap();
    tx.commit().unwrap();
    // Cleared, the copy is a new store: it pushes its tombstones as a merge from its old mark.
    let (mine, _) = a.a.changes_since(a.mark, None).unwrap();
    assert!(mine.iter().any(|c| c.deleted && c.table == "dumbbell"));
    let out = server.sync_page("A", false, a.cursor, a.generation.as_deref(), &mine, None, 7_000).unwrap();
    assert!(out.applied > 0);
    b.sync(&mut server, 7_000).unwrap();
    assert_eq!(count(&b.a, "SELECT COUNT(*) FROM dumbbell WHERE deleted = 0"), 0, "the seed pairs went with the clear");
}

#[test]
fn a_resent_batch_is_a_no_op() {
    let mut phone = Copy::of(owner(), "P");
    week_of_training(&mut phone.a, 0, &[]);
    let mut server = Avex::open_in_memory().unwrap();
    let (mine, _) = phone.a.changes_since(0, None).unwrap();
    let first = server.sync_page("P", false, 0, None, &mine, None, monday(2)).unwrap();
    assert_eq!(first.applied, mine.len() - 2, "all but the seed pairs, which the server holds at the same stamp");
    let cursor = server.cursor().unwrap();
    let again = server.sync_page("P", false, first.cursor, Some(&first.generation), &mine, None, monday(2)).unwrap();
    assert_eq!((again.applied, again.skipped), (0, mine.len()));
    assert!(again.changes.is_empty());
    assert_eq!(server.cursor().unwrap(), cursor + 1, "nothing written but the device's last-sync time");
}

#[test]
fn a_stale_generation_or_a_cursor_never_given_is_answered_as_stale() {
    let mut server = Avex::open_in_memory().unwrap();
    let mut a = Copy::new("A");
    a.a.log_body_weight(d("2026-01-05"), 180.0, 1_000).unwrap();
    a.sync(&mut server, 2_000).unwrap();
    // Another device replaces the server.
    let mut b = Copy::new("B");
    b.a.log_body_weight(d("2026-01-06"), 170.0, 1_000).unwrap();
    b.replace_server(&mut server, 3_000).unwrap();
    assert!(matches!(a.sync(&mut server, 4_000), Err(AvexError::Stale(_))));
    let mut fresh = Avex::open_in_memory().unwrap();
    assert!(matches!(fresh.sync_page("A", false, 5_000, None, &[], None, 4_000), Err(AvexError::Stale(_))));
    // Taking it whole mends it.
    a.take_whole(&mut server, 5_000);
    assert_same(&a.a, &server);
    assert!(a.sync(&mut server, 6_000).is_ok());
    // Bad requests are refused as such.
    assert!(matches!(server.sync_page("", false, 0, None, &[], None, 1), Err(AvexError::Invalid(_))));
    assert!(matches!(server.sync_page("A", false, 0, None, &[], Some(0), 1), Err(AvexError::Invalid(_))));
}

#[test]
fn paging_with_more_reassembles_every_change_once() {
    let mut phone = Copy::of(owner(), "P");
    for w in 0..2 { week_of_training(&mut phone.a, w, &[]); }
    let id = phone.a.log_cardio(&CardioInput { date: 1, kind: "walk".into(), duration_min: 30, ..Default::default() }, 1).unwrap();
    phone.a.delete_cardio(id, 2).unwrap();
    let whole = phone.a.sync_page("Q", false, 0, None, &[], None, monday(3)).unwrap();
    assert!(!whole.more && !serde_json::to_string(&whole).unwrap().contains("more"));
    let (paged, last) = pages(&mut phone.a, "Q", 0, None, &[], monday(3)).unwrap();
    let keys = |v: &[Change]| { let mut k: Vec<(String, String)> = v.iter().map(|c| (c.table.clone(), c.uid.clone())).collect(); k.sort(); k };
    assert_eq!(keys(&paged), keys(&whole.changes));
    assert_eq!(paged.len(), whole.changes.len(), "exactly once");
    assert_eq!(last.cursor, phone.a.cursor().unwrap());
    // Each page alone may refer to a later one; together they apply whole.
    let mut other = Avex::open_in_memory().unwrap();
    let got = other.apply_changes(&paged, true, false, monday(3)).unwrap();
    assert_eq!(got.skipped, 0);
    assert_same(&other, &phone.a);
}

// ── Replace and snapshot ──

fn temp_dir() -> PathBuf {
    let dir = std::env::temp_dir().join(format!("relay-gym-sync-{}", super::super::new_uid()));
    std::fs::create_dir_all(&dir).unwrap();
    dir
}

#[test]
fn a_replace_snapshots_first_and_a_failed_snapshot_refuses_it() {
    let dir = temp_dir();
    let mut server = Avex::open(&dir.join("avex.db")).unwrap();
    // Nothing to keep yet: the seed pairs are not the owner's.
    let mut b = Copy::new("B");
    b.a.log_body_weight(d("2026-01-06"), 170.0, 1_000).unwrap();
    b.replace_server(&mut server, 2_000).unwrap();
    let backups = dir.join("avex-backups");
    assert!(!backups.exists());
    let mut c = Copy::new("C");
    c.a.log_body_weight(d("2026-01-07"), 160.0, 1_000).unwrap();
    c.replace_server(&mut server, 3_000).unwrap();
    let copies: Vec<PathBuf> = std::fs::read_dir(&backups).unwrap().map(|e| e.unwrap().path()).collect();
    assert_eq!(copies.len(), 1);
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        assert_eq!(std::fs::metadata(&copies[0]).unwrap().permissions().mode() & 0o777, 0o600);
        assert_eq!(std::fs::metadata(&backups).unwrap().permissions().mode() & 0o777, 0o700);
    }
    let kept = Avex::open(&copies[0]).unwrap();
    assert_eq!(kept.body_weights(d("2026-01-06"), d("2026-01-06")).unwrap().len(), 1, "the copy is the store as it was");
    drop(kept);
    // The burst keeps the newest ten and the day's first.
    for i in 0..SNAPSHOTS_KEPT + 2 {
        c.replace_server(&mut server, 4_000 + i as i64).unwrap();
    }
    let mut all: Vec<PathBuf> = std::fs::read_dir(&backups).unwrap().map(|e| e.unwrap().path()).collect();
    all.sort();
    assert_eq!(all.len(), SNAPSHOTS_KEPT + 1);
    assert_eq!(all[0], copies[0]);
    // A copy that cannot be made stops the replace: the store is as it was.
    std::fs::remove_dir_all(&backups).unwrap();
    std::fs::write(&backups, b"in the way").unwrap();
    let before = dump(&server);
    let generation = server.generation().unwrap();
    assert!(matches!(b.replace_server(&mut server, 9_000), Err(AvexError::Invalid(_))));
    assert_eq!(dump(&server), before);
    assert_eq!(server.generation().unwrap(), generation);
    drop(server);
    std::fs::remove_dir_all(&dir).unwrap();
}

#[test]
fn a_derived_row_deleted_here_stays_deleted_through_a_replace() {
    let mut server = Avex::open_in_memory().unwrap();
    let mut a = Copy::new("A");
    a.a.log_body_weight(d("2026-01-05"), 180.0, 1_000).unwrap();
    a.sync(&mut server, 2_000).unwrap();
    a.a.delete_body_weight(d("2026-01-05"), 3_000).unwrap();
    a.sync(&mut server, 4_000).unwrap();
    // A phone pairs again: its replace sends its rows, never its tombstones.
    let mut b = Copy::new("B");
    b.replace_server(&mut server, 5_000).unwrap();
    assert_eq!(count(&server, "SELECT COUNT(*) FROM tombstones WHERE uid = 'bw:2026-01-05'"), 1);
    let whole = server.sync_page("C", false, 0, None, &[], None, 6_000).unwrap();
    assert!(whole.changes.iter().any(|c| c.uid == "bw:2026-01-05" && c.deleted));
}

// ── Local ids that became uids ──

#[test]
fn a_deloads_undo_works_on_the_other_copy_after_syncing() {
    let mut phone = Copy::of(owner(), "P");
    let tz = utc();
    for w in 0..4 {
        phone.a.run_weekly_pass(monday(w) + 8 * HOUR, &tz).unwrap();
        phone.a.conn.execute("UPDATE training_block SET planned_weeks = 5 WHERE planned_weeks <> 5", []).unwrap();
        week_of_training(&mut phone.a, w, &[]);
    }
    let out = phone.a.run_weekly_pass(monday(4) + 8 * HOUR, &tz).unwrap();
    let deload = out.report.changes.iter().find(|c| c.kind == "deload").unwrap().clone();
    let undo = deload.undo_data.clone().unwrap();
    assert!(undo.contains("program_uid") && !undo.contains("\"program\""), "{undo}");
    let before: String = phone.a.conn.query_row("SELECT uid FROM program WHERE id = (SELECT MIN(id) FROM program)", [], |r| r.get(0)).unwrap();
    let from = phone.a.setting(crate::avex::DELOAD_FROM_PROGRAM).unwrap().unwrap();
    assert_eq!(from, before, "the setting names the program by uid");
    let mut server = Avex::open_in_memory().unwrap();
    phone.sync(&mut server, monday(4) + 9 * HOUR).unwrap();
    // Another copy (a second phone) takes it and undoes the deload there.
    let mut other = Copy::new("Q");
    other.take_whole(&mut server, monday(4) + 9 * HOUR);
    let id: i64 = other.a.conn.query_row("SELECT id FROM coach_change WHERE type = 'deload'", [], |r| r.get(0)).unwrap();
    assert!(other.a.deload_running(monday(4) + 9 * HOUR, &tz).unwrap().is_some());
    assert!(other.a.undo_coach_change(id, monday(4) + 10 * HOUR).unwrap());
    assert_eq!(other.a.program().unwrap().unwrap().uid, before, "the program the deload replaced is back");
    // Back to the first phone: the same program is active there too, and the redo goes either way.
    other.sync(&mut server, monday(4) + 11 * HOUR).unwrap();
    phone.sync(&mut server, monday(4) + 11 * HOUR).unwrap();
    assert_eq!(phone.a.program().unwrap().unwrap().uid, before);
    assert_eq!(count(&phone.a, "SELECT COUNT(*) FROM program WHERE active = 1 AND deleted = 0"), 1);
    assert!(phone.a.redo_coach_change(deload.id, monday(4) + 12 * HOUR, &tz).unwrap());
    assert_ne!(phone.a.program().unwrap().unwrap().uid, before);
    phone.sync(&mut server, monday(4) + 13 * HOUR).unwrap();
    assert_same(&phone.a, &server);
}

#[test]
fn a_reverts_reference_resolves_on_the_other_copy() {
    let mut phone = Copy::of(owner(), "P");
    let tz = utc();
    for w in 0..3 { week_of_training(&mut phone.a, w, &[]); }
    let out = phone.a.run_weekly_pass(monday(3) + 8 * HOUR, &tz).unwrap();
    let raise = out.report.changes.iter().find(|c| c.target_key == RAISE).unwrap().clone();
    workout(&mut phone.a, monday(3) + 18 * HOUR, &[RAISE]);
    workout(&mut phone.a, monday(3) + 2 * DAY + 18 * HOUR, &[RAISE]);
    phone.a.watch_outcomes(monday(3) + 3 * DAY, &tz).unwrap();
    let mut server = Avex::open_in_memory().unwrap();
    phone.sync(&mut server, monday(3) + 3 * DAY).unwrap();
    let raise_uid: String = phone.a.conn.query_row("SELECT uid FROM coach_change WHERE id = ?1", [raise.id], |r| r.get(0)).unwrap();
    let payload: String = server.conn.query_row("SELECT payload FROM coach_change WHERE type = 'revert'", [], |r| r.get(0)).unwrap();
    assert_eq!(payload, raise_uid);
    let there: i64 = server.conn.query_row("SELECT id FROM coach_change WHERE uid = ?1", [&payload], |r| r.get(0)).unwrap();
    assert_eq!(server.coach_change(there).unwrap().unwrap().status, "reverted");
    // The coach put it back, so the owner's "Put it back" is not offered on that copy either.
    assert!(!server.can_redo_coach_change(there, monday(3) + 3 * DAY, &tz).unwrap());
}

#[test]
fn the_same_coach_decision_made_on_two_copies_collides() {
    let tz = utc();
    let mut a = owner();
    for w in 0..3 { week_of_training(&mut a, w, &[]); }
    let mut server = Avex::open_in_memory().unwrap();
    let mut pa = Copy::of(a, "A");
    pa.sync(&mut server, monday(3)).unwrap();
    let mut pb = Copy::new("B");
    pb.take_whole(&mut server, monday(3));
    // Both phones run the week's pass (two phones at once: unsupported, but convergent).
    let ra = pa.a.run_weekly_pass(monday(3) + 8 * HOUR, &tz).unwrap();
    let rb = pb.a.run_weekly_pass(monday(3) + 9 * HOUR, &tz).unwrap();
    assert!(!ra.report.changes.is_empty());
    pa.sync(&mut server, monday(3) + 10 * HOUR).unwrap();
    pb.sync(&mut server, monday(3) + 10 * HOUR).unwrap();
    pa.sync(&mut server, monday(3) + 10 * HOUR).unwrap();
    let n = rb.report.changes.len() as i64;
    assert_eq!(count(&pa.a, "SELECT COUNT(*) FROM coach_change WHERE deleted = 0"), n, "the same calls, once");
    assert_same(&pa.a, &pb.a);
}

// ── Natural keys ──

#[test]
fn natural_key_collisions_end_as_one_row() {
    let mut server = Avex::open_in_memory().unwrap();
    let mut a = Copy::new("A");
    let mut b = Copy::new("B");
    // The same date's weigh-in made on two devices, one under an imported uid; the same pair of
    // dumbbells added under two uids; the same week's pass.
    a.a.conn.execute("INSERT INTO bodyweight (uid, date, weight_lb, recorded_at, updated_at) VALUES ('imp:bodyweight_entry:4', '2026-01-05', 180, 1, 1000)", []).unwrap();
    b.a.log_body_weight(d("2026-01-05"), 182.0, 2_000).unwrap();
    a.a.conn.execute("INSERT INTO dumbbell (uid, weight_lb, pairs, updated_at) VALUES ('db-a', 30, 1, 3000)", []).unwrap();
    b.a.conn.execute("INSERT INTO dumbbell (uid, weight_lb, pairs, updated_at) VALUES ('db:30', 30, 2, 2500)", []).unwrap();
    a.a.log_body_metric("waist", d("2026-01-05"), 80.0, 1_000).unwrap();
    b.a.conn.execute("INSERT INTO body_metric (uid, kind, date, value, recorded_at, updated_at) VALUES ('m-b', 'waist', '2026-01-05', 81, 1, 900)", []).unwrap();
    a.sync(&mut server, 5_000).unwrap();
    b.sync(&mut server, 5_000).unwrap();
    a.sync(&mut server, 5_000).unwrap();
    b.sync(&mut server, 5_000).unwrap();
    for s in [&a.a, &b.a, &server] {
        assert_eq!(count(s, "SELECT COUNT(*) FROM bodyweight"), 1);
        assert_eq!(s.body_weights(d("2026-01-05"), d("2026-01-05")).unwrap()[0].weight_lb, 182.0, "the newer, typed one");
        let uid: String = s.conn.query_row("SELECT uid FROM bodyweight", [], |r| r.get(0)).unwrap();
        assert_eq!(uid, "bw:2026-01-05", "and its uid");
        assert_eq!(count(s, "SELECT COUNT(*) FROM dumbbell WHERE weight_lb = 30"), 1);
        assert_eq!(count(s, "SELECT pairs FROM dumbbell WHERE weight_lb = 30"), 1, "the newer pair count");
        assert_eq!(count(s, "SELECT COUNT(*) FROM body_metric"), 1);
    }
    assert_same(&a.a, &b.a);
    assert_same(&a.a, &server);
}

// ── Settings ──

#[test]
fn per_device_settings_never_leave_and_are_never_taken() {
    let mut server = Avex::open_in_memory().unwrap();
    let mut a = Copy::new("A");
    for k in DEVICE_SETTINGS { a.a.set_setting(k, "x", 1_000).unwrap(); }
    a.a.set_setting("sync.replace_pending", "g", 1_000).unwrap();
    a.a.set_setting("user_name", "Antho", 1_000).unwrap();
    let (mine, _) = a.a.changes_since(0, None).unwrap();
    assert!(mine.iter().filter(|c| c.table == "settings").all(|c| is_synced_setting(&c.uid)), "{mine:?}");
    a.sync(&mut server, 2_000).unwrap();
    for k in DEVICE_SETTINGS { assert_eq!(server.setting(k).unwrap(), None, "{k}"); }
    assert_eq!(server.setting("user_name").unwrap().as_deref(), Some("Antho"));
    let sent = change("settings", "time_zone", 3_000, json!({"value": "Europe/Paris"}));
    let out = server.sync_page("X", false, 0, None, &[sent], None, 4_000).unwrap();
    assert_eq!((out.applied, out.skipped), (0, 1));
}

/// Every key the store writes, found in its own source: each is synced or this device's own.
#[test]
fn every_settings_key_the_store_writes_is_in_one_list() {
    fn walk(dir: &std::path::Path, out: &mut Vec<PathBuf>) {
        for e in std::fs::read_dir(dir).unwrap() {
            let p = e.unwrap().path();
            if p.is_dir() { if p.file_name().unwrap() != "tests" { walk(&p, out); } } else if p.extension().is_some_and(|x| x == "rs") { out.push(p); }
        }
    }
    let src = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("src");
    let mut files = Vec::new();
    walk(&src, &mut files);
    // Every `const NAME: &str = "value";` in the crate, to resolve a key written by name.
    let mut consts: BTreeMap<String, String> = BTreeMap::new();
    for f in &files {
        for line in std::fs::read_to_string(f).unwrap().lines() {
            let l = line.trim().trim_start_matches("pub ").trim_start_matches("pub(crate) ");
            if let Some(rest) = l.strip_prefix("const ") {
                if let Some((name, v)) = rest.split_once(": &str = \"") {
                    consts.insert(name.to_string(), v.trim_end_matches("\";").to_string());
                }
            }
        }
    }
    let mut keys: BTreeSet<String> = BTreeSet::new();
    let mut unresolved = Vec::new();
    for f in files.iter().filter(|f| f.file_name().unwrap() != "tests.rs") {
        let text = std::fs::read_to_string(f).unwrap();
        let text = text.split("#[cfg(test)]").next().unwrap();
        for (call, skip) in [("set_setting(", 0), ("set_setting_in(", 1), ("set_in(", 1)] {
            for (i, _) in text.match_indices(call) {
                let args = &text[i + call.len()..];
                let Some(arg) = args.split(',').nth(skip) else { continue };
                let arg = arg.trim();
                // The functions' own definitions (`fn set_setting(&mut self, key: &str, …`).
                if arg.starts_with('&') || arg.contains(':') && !arg.contains("::") { continue; }
                if let Some(lit) = arg.strip_prefix('"') {
                    keys.insert(lit.split('"').next().unwrap().to_string());
                } else {
                    let name = arg.rsplit("::").next().unwrap();
                    match consts.get(name) {
                        Some(v) => { keys.insert(v.clone()); }
                        // A parameter (`key`, `k`): the caller's key, found where it is named.
                        None if name.chars().all(|c| c.is_lowercase() || c == '_') => {}
                        None => unresolved.push(format!("{}: {arg}", f.display())),
                    }
                }
            }
        }
    }
    assert!(unresolved.is_empty(), "{unresolved:?}");
    // What the import writes under the backup's keys.
    keys.extend(crate::avex::KEPT_SETTINGS.iter().map(|k| k.to_string()));
    keys.insert("dumbbell_load_basis".into());
    assert!(keys.len() > 20, "{keys:?}");
    for k in &keys {
        assert!(is_synced_setting(k) != is_device_setting(k), "{k} is in neither list, or in both");
    }
}

/// Clearing a synced key writes `""`; every reader takes it as unset: the store reads the same
/// with the key empty as with no row at all.
#[test]
fn an_empty_synced_setting_reads_as_unset_everywhere() {
    let tz = utc();
    let now = monday(2) + 8 * HOUR;
    let readings = |a: &Avex| -> String {
        format!("{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}|{:?}",
            a.profile_settings(now).unwrap(), a.gear().unwrap(), a.schedule().unwrap(), a.cardio_goal().unwrap(),
            a.conditioning_week(now, &tz).unwrap(), a.deload_running(now, &tz).unwrap(), a.day_phase(now, &tz).unwrap(),
            a.today(now, &tz).unwrap(), a.fatigue_reading(now, &tz).unwrap(), a.standing_gear_advice(now, &tz).unwrap(),
            a.rest_inputs().unwrap(), a.warmup_off(now).unwrap(), a.day_with_targets_at("full", Some(now)).unwrap(),
            a.profile_rows(&tz).unwrap(), a.reminder_prefs().unwrap(), a.history().unwrap(), a.program().unwrap())
    };
    let mut a = owner();
    for w in 0..2 { week_of_training(&mut a, w, &[]); }
    for key in SYNCED_SETTINGS {
        a.conn.execute("DELETE FROM settings WHERE key = ?1", [key]).unwrap();
        let unset = readings(&a);
        a.set_setting(key, "", 1).unwrap();
        assert_eq!(unset, readings(&a), "{key}");
    }
    // The profile's clears write it, and it travels.
    let mut a = Copy::new("A");
    a.a.set_profile(&SettingEdit::MaxHr(Some(190)), 1_000).unwrap();
    let mut server = Avex::open_in_memory().unwrap();
    a.sync(&mut server, 2_000).unwrap();
    a.a.set_profile(&SettingEdit::MaxHr(None), 3_000).unwrap();
    a.sync(&mut server, 4_000).unwrap();
    assert_eq!(server.profile_settings(4_000).unwrap().max_hr, None);
    assert_eq!(server.conn.query_row("SELECT value FROM settings WHERE key = 'max_hr_override'", [], |r| r.get::<_, String>(0)).unwrap(), "");
}

// ── Stamps ──

#[test]
fn a_stamp_far_in_the_future_is_skipped_and_counted() {
    let mut server = Avex::open_in_memory().unwrap();
    let now = 10_000_000;
    let w = |uid: &str, at: i64, day: &str| change("bodyweight", uid, at, json!({"date": day, "weight_lb": 180.0, "recorded_at": 1, "note": "", "source": "manual"}));
    let batch = [w("a", now + 2 * STAMP_AHEAD_MS, "2026-01-01"), w("b", -5, "2026-01-02"), w("c", now + 3 * HOUR, "2026-01-03"), w("d", i64::MAX, "2026-01-04")];
    let out = server.sync_page("Evil", false, 0, None, &batch, None, now).unwrap();
    assert_eq!((out.applied, out.skipped), (1, 3), "only the one a few hours fast");
    let mut phone = Avex::open_in_memory().unwrap();
    let got = phone.apply_changes(&batch, false, true, now).unwrap();
    assert_eq!((got.applied, got.skipped), (1, 3), "the phone's own apply bounds them the same");
}

// ── settle ──

#[test]
fn settle_keeps_one_open_workout_one_program_and_true_records() {
    let mut server = Avex::open_in_memory().unwrap();
    let mut a = Copy::of(owner(), "A");
    a.sync(&mut server, 1_000).unwrap();
    let mut b = Copy::new("B");
    b.take_whole(&mut server, 1_000);
    // Each phone starts a workout and logs a set; B's is the later start.
    let wa = a.a.start_workout("full", 10_000).unwrap();
    a.a.log_set(&LogSet { session: wa, exercise_id: "db-row".into(), slot_key: None, uid: None, load: Load::Lb(20.0), reps: 10, rpe: None,
        to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: 12_000 }).unwrap();
    let wb = b.a.start_workout("full", 20_000).unwrap();
    let _ = wb;
    // Each makes a new program (both active).
    let p = a.a.program().unwrap().unwrap();
    a.a.save_program(&p.params, &p.prefs, 98, &[crate::program::GeneratedDay { key: "full".into(), name: "Full".into(), word: "FULL".into(),
        accent_hex: "#fff".into(), archetype: "full".into(), exercises: vec![] }], 25_000).unwrap();
    b.a.save_program(&p.params, &p.prefs, 99, &[crate::program::GeneratedDay { key: "full".into(), name: "Full".into(), word: "FULL".into(),
        accent_hex: "#fff".into(), archetype: "full".into(), exercises: vec![] }], 30_000).unwrap();
    b.sync(&mut server, 40_000).unwrap();
    let got = a.sync(&mut server, 40_000).unwrap();
    assert_eq!(got.settled.finished.len(), 1, "{:?}", got.settled);
    let (finished_at, open): (Option<i64>, i64) = a.a.conn.query_row("SELECT finished_at, (SELECT COUNT(*) FROM session WHERE finished_at IS NULL AND deleted = 0) FROM session WHERE id = ?1",
        [wa], |r| Ok((r.get(0)?, r.get(1)?))).unwrap();
    assert_eq!((finished_at, open), (Some(12_000), 1), "the older workout finished at its last set; B's stays open");
    assert_eq!(got.settled.deactivated.len(), 1, "{:?}", got.settled);
    assert_eq!(count(&a.a, "SELECT COUNT(*) FROM program WHERE active = 1 AND deleted = 0"), 1);
    // The settled edits flow back. B settled the same programs when A's new one reached it before
    // A's settle did, at its own time: the later stamp wins on the next round.
    b.sync(&mut server, 50_000).unwrap();
    a.sync(&mut server, 50_000).unwrap();
    b.sync(&mut server, 60_000).unwrap();
    a.sync(&mut server, 60_000).unwrap();
    assert_same(&a.a, &b.a);

    // A set that changes a record: A's second bench was a record until B's earlier, heavier one
    // arrives.
    let mut s2 = Avex::open_in_memory().unwrap();
    let mut a = Copy::new("A");
    let mut b = Copy::new("B");
    bench(&mut a.a, 100_000, 10.0);
    let second = bench(&mut a.a, 150_000, 20.0);
    let pr = |x: &Avex, s: SessionId| -> i64 { x.conn.query_row("SELECT pr_count FROM session WHERE id = ?1", [s], |r| r.get(0)).unwrap() };
    assert_eq!(pr(&a.a, second), 1);
    a.sync(&mut s2, 200_000).unwrap();
    b.sync(&mut s2, 200_000).unwrap();
    bench(&mut b.a, 50_000, 20.0);
    b.sync(&mut s2, 400_000).unwrap();
    let got = a.sync(&mut s2, 400_000).unwrap();
    assert!(got.settled.lifts >= 1);
    assert_eq!(pr(&a.a, second), 0, "the 20 lb bench was done before, on the other phone");
    let flag: bool = a.a.conn.query_row("SELECT MAX(ls.is_pr) FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id WHERE le.session_id = ?1",
        [second], |r| r.get(0)).unwrap();
    assert!(!flag);
    // The replayed flags flow back, and every copy agrees.
    a.sync(&mut s2, 500_000).unwrap();
    b.sync(&mut s2, 500_000).unwrap();
    a.sync(&mut s2, 500_000).unwrap();
    assert_same(&a.a, &b.a);
    assert_same(&a.a, &s2);
}

// ── Import, then a replace ──
// (The Kotlin import itself is driven from `tests/avex_sync.rs`, where the Room fixture lives.)

// ── Migration 8 ──

#[test]
fn a_version_7_store_with_a_deload_and_a_revert_upgrades_to_uids() {
    let dir = temp_dir();
    let path = dir.join("avex.db");
    {
        let conn = rusqlite::Connection::open(&path).unwrap();
        for m in &super::super::schema::MIGRATIONS[..7] { conn.execute_batch(m).unwrap(); }
        conn.pragma_update(None, "user_version", 7).unwrap();
        conn.execute_batch(
            "INSERT INTO program (id, uid, created_at, seed, days_per_week, goal, experience, emphasis, params, active, updated_at)
                 VALUES (1, 'p-old', 1, 7, 3, 'build_muscle', 'beginner', '', '{}', 0, 2), (2, 'p-deload', 2, 7, 3, 'build_muscle', 'beginner', '', '{}', 1, 2);
             INSERT INTO coach_change (id, uid, week_id, type, target_key, target_name, summary, reason, status, undo_data, updated_at)
                 VALUES (5, 'c-deload', '2026-W02', 'deload', 'week', 'Week', 's', 'r', 'applied', '{\"program\":1}', 2),
                        (6, 'c-raise', '2026-W02', 'rep_shift', 'db-lateral-raise', 'Raise', 's', 'r', 'reverted', '{\"slots\":[],\"redo\":{\"put\":{\"program\":2}}}', 2),
                        (7, 'c-revert', '2026-W03', 'revert', 'db-lateral-raise', 'Raise', 's', 'r', 'applied', NULL, 2);
             UPDATE coach_change SET payload = '6' WHERE id = 7;
             UPDATE coach_change SET type = 'deload', undo_data = '{\"program\":1,\"redo\":{\"put\":{\"program\":2}}}' WHERE id = 6;
             INSERT INTO settings (key, value, updated_at) VALUES ('deload_from_program', '1', 2), ('deload_applied_at', '1000', 2);",
        ).unwrap();
    }
    let mut a = Avex::open(&path).unwrap();
    assert_eq!(a.conn.pragma_query_value(None, "user_version", |r| r.get::<_, i64>(0)).unwrap(), super::super::SCHEMA_VERSION);
    let undo = |a: &Avex, id: i64| -> Value { serde_json::from_str(&a.conn.query_row("SELECT undo_data FROM coach_change WHERE id = ?1", [id], |r| r.get::<_, String>(0)).unwrap()).unwrap() };
    assert_eq!(undo(&a, 5), json!({"program_uid": "p-old"}));
    assert_eq!(undo(&a, 6), json!({"program_uid": "p-old", "redo": {"put": {"program_uid": "p-deload"}}}));
    let payload: String = a.conn.query_row("SELECT payload FROM coach_change WHERE id = 7", [], |r| r.get(0)).unwrap();
    assert_eq!(payload, "c-raise");
    assert_eq!(a.setting("deload_from_program").unwrap().as_deref(), Some("p-old"));
    // And they read: the deload's week is long over, so the program it replaced comes back.
    assert!(a.restore_deload(10 * DAY, &jiff::tz::TimeZone::UTC).unwrap());
    assert_eq!(a.program().unwrap().unwrap().uid, "p-old");
    // A row still in the old shape (a local id naming nothing is left as it was) is read too.
    a.conn.execute("UPDATE coach_change SET status = 'applied', undo_data = '{\"program\":2}' WHERE id = 5", []).unwrap();
    assert!(a.undo_coach_change(5, 20 * DAY).unwrap());
    assert_eq!(a.program().unwrap().unwrap().uid, "p-deload");
    drop(a);
    std::fs::remove_dir_all(&dir).unwrap();
}

#[test]
fn the_active_program_is_the_newest_by_stamp_then_uid() {
    let a = owner();
    let p = a.program().unwrap().unwrap();
    // A second active program arrives older (lower stamp) but with a higher local id.
    a.conn.execute("INSERT INTO program (uid, created_at, seed, days_per_week, goal, experience, emphasis, params, active, updated_at)
                    SELECT 'zz-older', created_at, seed, days_per_week, goal, experience, emphasis, params, 1, -1 FROM program WHERE id = ?1", [p.id]).unwrap();
    assert_eq!(a.program().unwrap().unwrap().uid, p.uid, "not the highest id: the newest stamp");
    assert!(a.day_with_targets("full").unwrap().is_some());
}

// ── The property ──

/// A tiny deterministic generator: the crate takes no property-testing dependency.
struct Rng(u64);
impl Rng {
    fn next(&mut self) -> u64 { self.0 ^= self.0 << 13; self.0 ^= self.0 >> 7; self.0 ^= self.0 << 17; self.0 }
    fn below(&mut self, n: u64) -> u64 { self.next() % n }
}

fn edit(a: &mut Avex, r: &mut Rng, at: i64) {
    let day = |r: &mut Rng| date(2026, 1, 5 + r.below(4) as i8);
    match r.below(12) {
        0 => { let x = day(r); a.log_body_weight(x, 170.0 + r.below(20) as f64, at).unwrap(); }
        1 => { let x = day(r); let _ = a.delete_body_weight(x, at); }
        2 => { let x = day(r); a.log_body_metric("waist", x, 70.0 + r.below(10) as f64, at).unwrap(); }
        3 => { let k = ["user_name", "plate_weight_lb", "effort_prompt", "stack_plates"][r.below(4) as usize]; let v = r.below(3).to_string(); a.set_setting(k, &v, at).unwrap(); }
        4 => { bench(a, at - 50 * HOUR + r.below(40) as i64 * HOUR, [10.0, 20.0][r.below(2) as usize]); }
        5 => {
            let sets: Vec<i64> = a.conn.prepare("SELECT id FROM logged_set WHERE deleted = 0").unwrap().query_map([], |r| r.get(0)).unwrap().map(|x| x.unwrap()).collect();
            if !sets.is_empty() { let s = sets[r.below(sets.len() as u64) as usize]; let _ = a.delete_set(s, at); }
        }
        6 => { a.log_cardio(&CardioInput { date: at, kind: "walk".into(), duration_min: 10 + r.below(30) as i32, ..Default::default() }, at).unwrap(); }
        7 => {
            let ids: Vec<i64> = a.conn.prepare("SELECT id FROM cardio WHERE deleted = 0").unwrap().query_map([], |r| r.get(0)).unwrap().map(|x| x.unwrap()).collect();
            if !ids.is_empty() { let id = ids[r.below(ids.len() as u64) as usize]; a.delete_cardio(id, at).unwrap(); }
        }
        8 => { let x = day(r); a.set_rest_day(x, ["planned", "sick"][r.below(2) as usize], at).unwrap(); }
        9 => { a.add_dumbbells([25.0, 30.0][r.below(2) as usize], at).unwrap(); }
        10 => { a.set_liking("db-row", [None, Some(crate::avex::Liking::Liked)][r.below(2) as usize], at).unwrap(); }
        _ => { let x = day(r); let _ = a.clear_rest_day(x, at); }
    }
}

#[test]
fn any_two_edit_sequences_converge_after_syncing_both_ways_twice() {
    for seed in 1..=40u64 {
        let mut r = Rng(seed.wrapping_mul(0x9E37_79B9_7F4A_7C15));
        let mut server = Avex::open_in_memory().unwrap();
        let mut a = Copy::new("A");
        let mut b = Copy::new("B");
        let mut at = 1_000_000_000;
        for round in 0..3 {
            for _ in 0..r.below(12) { at += 1_000 + r.below(5_000) as i64; edit(&mut a.a, &mut r, at); }
            for _ in 0..r.below(12) { at += 1_000 + r.below(5_000) as i64; edit(&mut b.a, &mut r, at); }
            // Sometimes a round syncs only one side.
            if round < 2 && r.below(2) == 0 { a.sync(&mut server, at).unwrap(); }
        }
        at += 1_000;
        for _ in 0..2 {
            a.sync(&mut server, at).unwrap();
            b.sync(&mut server, at).unwrap();
        }
        assert_same(&a.a, &b.a);
        assert_same(&a.a, &server);
        let _ = seed;
    }
}

const DAY: i64 = crate::week::DAY_MS;
