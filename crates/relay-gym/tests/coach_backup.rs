//! The owner's real backup, by hand: for each week the Kotlin app ran its pass, the Rust pass's calls
//! beside the ones Kotlin stored (the imported `coach_change` rows), agreements counted and
//! differences listed. `AVEX_BACKUP` names the unzipped backup folder, as `avex_import.rs`'s
//! `real_backup`. Nothing from it is committed.
#![cfg(feature = "avex")]

use relay_gym::avex::{Avex, ImportOptions, KotlinBackup};
use relay_gym::week;
use std::path::PathBuf;

#[test]
#[ignore = "reads the owner's backup from AVEX_BACKUP; run by hand"]
fn real_backup_weeks_side_by_side() {
    let dir = PathBuf::from(std::env::var("AVEX_BACKUP").expect("set AVEX_BACKUP to the unzipped backup folder"));
    let prefs = std::fs::read(dir.join("settings.preferences_pb")).ok();
    let tmp = std::env::temp_dir().join(format!("relay-gym-coach-backup-{}", std::process::id()));
    std::fs::create_dir_all(&tmp).unwrap();
    let mut a = Avex::open(&tmp.join("avex.db")).unwrap();
    let backup = KotlinBackup { db: &dir.join("database.db"), prefs: prefs.as_deref(), photo_index: None };
    let now = jiff::Timestamp::now().as_millisecond();
    a.import_kotlin(&backup, &ImportOptions { now, ..Default::default() }).unwrap();
    let tz = a.time_zone().unwrap();
    let weeks = a.coach_record(None, 520).unwrap();
    let (mut agree, mut total) = (0, 0);
    for w in weeks.iter().rev() {
        let Some(monday) = week::week_start(&w.week_id) else { continue };
        let at = w.ran_at.max(week::start_of_day_ms(monday, &tz));
        let kotlin: Vec<String> = w.changes.iter().map(|c| format!("{}:{}", c.kind, c.target_key)).collect();
        for (label, k) in [("kotlin rules", true), ("gear rules", false)] {
            let r = a.coach_calls_at(at, &tz, None, k).unwrap();
            let rust: Vec<String> = r.decisions.iter().map(|d| format!("{}:{}", d.kind, d.target_key)).collect();
            if k {
                total += 1;
                if rust == kotlin && r.hold_reason.as_deref().map(|h| h.chars().take(20).collect::<String>()) == w.hold_reason.as_deref().map(|h| h.chars().take(20).collect()) { agree += 1; }
            }
            println!("{} [{label}] stored {:?} {:?} | rust {:?} {:?}", w.week_id, kotlin, w.hold_reason, rust, r.hold_reason);
        }
    }
    println!("{agree} of {total} weeks agree (Kotlin rules, same calls and hold)");
    let _ = std::fs::remove_dir_all(&tmp);
}
