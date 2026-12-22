//! Stage 8, slice A (apps/avex/docs/RS_SYNC.md): an import on the phone, then the owner's replace
//! of the server, and the PC, which synced before, taking the server's store whole. Here rather
//! than beside `avex/sync.rs` because the Kotlin backup is the Room fixture under `tests/support`.
#![cfg(feature = "avex")]

use relay_gym::avex::{Avex, AvexError, DumbbellLoad, ImportOptions, KotlinBackup};
use relay_gym::sync_wire::Change;
use std::collections::BTreeMap;
use std::path::PathBuf;

#[path = "support/room_fixture.rs"]
mod room_fixture;
use room_fixture::{fixture, prefs};

const NOW: i64 = 1_790_000_000_000;
const PAGE: usize = 50;

fn temp() -> PathBuf {
    let n = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos();
    let dir = std::env::temp_dir().join(format!("relay-gym-avex-sync-{}-{n}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    dir
}

/// Every page of one answer, concatenated, with the last cursor and generation.
fn pages(s: &mut Avex, device: &str, since: i64, generation: Option<&str>, first: &[Change], now: i64) -> Result<(Vec<Change>, i64, String), AvexError> {
    let mut out = s.sync_page(device, false, since, generation, first, Some(PAGE), now)?;
    let mut all = out.changes.clone();
    while out.more {
        let g = out.generation.clone();
        out = s.sync_page(device, false, out.cursor, Some(&g), &[], Some(PAGE), now)?;
        all.extend(out.changes.clone());
    }
    Ok((all, out.cursor, out.generation))
}

type Rows = BTreeMap<(String, String), (i64, serde_json::Map<String, serde_json::Value>)>;

fn live(a: &Avex) -> Rows {
    a.changes_since(0, None).unwrap().0.into_iter().filter(|c| !c.deleted).map(|c| ((c.table, c.uid), (c.updated_at, c.row))).collect()
}

#[test]
fn an_import_then_a_replace_makes_the_other_copies_take_it() {
    let dir = temp();
    let room = dir.join("database.db");
    fixture(&room);
    let prefs = prefs();
    std::fs::create_dir_all(dir.join("phone")).unwrap();
    std::fs::create_dir_all(dir.join("server")).unwrap();
    let mut phone = Avex::open(&dir.join("phone/avex.db")).unwrap();
    let mut server = Avex::open(&dir.join("server/avex.db")).unwrap();
    let mut pc = Avex::open_in_memory().unwrap();

    // The phone has a weigh-in typed before the import; it syncs, and so does the PC.
    phone.log_body_weight("2026-09-01".parse().unwrap(), 181.0, NOW - 1_000).unwrap();
    let (mine, _) = phone.changes_since(0, None).unwrap();
    let (got, _, _) = pages(&mut server, "Avex (Pixel)", 0, None, &mine, NOW).unwrap();
    phone.apply_changes(&got, false, true, NOW).unwrap();
    let (got, pc_cursor, pc_generation) = pages(&mut server, "PC", 0, None, &[], NOW).unwrap();
    pc.apply_changes(&got, false, false, NOW).unwrap();
    assert_eq!(live(&pc), live(&server));

    // The import on the phone replaces its store and renews its generation.
    let before = phone.generation().unwrap();
    phone.import_kotlin(&KotlinBackup { db: &room, prefs: Some(&prefs), photo_index: None },
        &ImportOptions { dumbbell_load: DumbbellLoad::PerDumbbell, now: NOW + 1_000, ..Default::default() }).unwrap();
    assert_ne!(phone.generation().unwrap(), before);
    assert_eq!(std::fs::read_dir(dir.join("phone/avex-backups")).unwrap().count(), 1, "the import kept the store it erased");
    // No local id is left in a revert's payload or a deload's undo.
    let ids: i64 = phone.changes_since(0, None).unwrap().0.iter()
        .filter(|c| c.table == "coach_change" && c.row["type"] == "revert" && c.row["payload"].as_str().is_some_and(|p| p.parse::<i64>().is_ok())).count() as i64;
    assert_eq!(ids, 0);

    // The owner chooses "Keep this phone's": the replace, after a copy on the server.
    let (mine, _) = phone.changes_since(0, None).unwrap();
    let out = server.sync_page("Avex (Pixel)", true, 0, None, &mine, Some(PAGE), NOW + 2_000).unwrap();
    assert!(out.replaced && out.changes.is_empty());
    assert_eq!(out.skipped, 0, "every row placed");
    assert_eq!(std::fs::read_dir(dir.join("server/avex-backups")).unwrap().count(), 1, "the server's store was kept first");
    assert_eq!(live(&server), live(&phone));

    // The PC's next merge is stale; it takes the server whole.
    assert!(matches!(server.sync_page("PC", false, pc_cursor, Some(&pc_generation), &[], Some(PAGE), NOW + 3_000), Err(AvexError::Stale(_))));
    let (got, _, generation) = pages(&mut server, "PC", 0, None, &[], NOW + 3_000).unwrap();
    assert_eq!(generation, out.generation);
    let taken = pc.apply_changes(&got, true, false, NOW + 3_000).unwrap();
    assert_eq!(taken.skipped, 0);
    assert_eq!(live(&pc), live(&phone));
    assert!(pc.history().unwrap().sessions.len() > 10, "the PC reads the imported history");
    drop((phone, server));
    let _ = std::fs::remove_dir_all(&dir);
}
