//! The server watching itself, so the owner hears when it stops working rather than noticing
//! weeks later that nothing new came.
//!
//! - [`guard`] runs one piece of background work and survives its panic: the pass, one series'
//!   check, the download line and each request carry on, and the panic is kept to be told.
//! - [`alarms`] says what is wrong from a few readings (the last pass, Suwayomi's answers, the
//!   room on the disk, the backups, a panic); [`Ctx::watch_pass`] posts each as one "server"
//!   event the phone shows as a notice, and posts it again only after it cleared.
//! - A pass stuck for [`STUCK_MS`] ends the process, so Docker's `restart: unless-stopped` starts
//!   it again (`main.rs`).

use crate::autopilot::{Ctx, log, now_ms};
use std::sync::atomic::Ordering;

const MIN: i64 = 60_000;
const HOUR: i64 = 60 * MIN;
const DAY: i64 = 24 * HOUR;

/// No pass finished for this long (Suwayomi answering): said once.
pub const PASS_LATE_MS: i64 = 3 * HOUR;
/// Suwayomi not answering for this long: said once.
pub const SUWA_DOWN_MS: i64 = 30 * MIN;
/// The autopilot's thread not moving for this long: the process ends and is started again.
pub const STUCK_MS: i64 = 4 * HOUR;
/// Less room than this left on the data's disk.
pub const LOW_ROOM: u64 = 2 << 30;
/// No backup made for this long.
pub const BACKUP_LATE_MS: i64 = 2 * DAY;
/// The PC's copy older than this (only once the PC has copied one).
pub const OFFSITE_LATE_MS: i64 = 3 * DAY;
/// A panic is told for this long after it happened.
pub const PANIC_KEPT_MS: i64 = DAY;

/// What the watch reads, all in ms since the epoch (0: never).
#[derive(Clone, Debug, Default)]
pub struct Readings {
    pub now: i64,
    /// When this process started.
    pub started: i64,
    pub pass_at: i64,
    /// Since when Suwayomi hasn't answered (0: it answers).
    pub suwa_down_since: i64,
    /// Bytes free on the data's disk, when known.
    pub free: Option<u64>,
    /// The room set for chapters is full of chapters it may not delete (`disk.rs`).
    pub disk_stuck: bool,
    pub backup_at: i64,
    pub offsite_at: i64,
    /// The last panic: when, and in what.
    pub panic: Option<(i64, String)>,
}

/// One thing wrong: a key it is remembered by, and the words of the notice.
#[derive(Clone, Debug, PartialEq)]
pub struct Alarm {
    pub key: String,
    pub text: String,
}

fn ago(ms: i64) -> String {
    if ms >= 2 * DAY {
        format!("{} days", ms / DAY)
    } else if ms >= 2 * HOUR {
        format!("{} hours", ms / HOUR)
    } else {
        format!("{} minutes", (ms / MIN).max(1))
    }
}

/// What is wrong now. The words name no source.
pub fn alarms(r: &Readings) -> Vec<Alarm> {
    let mut out = Vec::new();
    let up_for = r.now - r.started;
    let suwa_down = r.suwa_down_since > 0 && r.now - r.suwa_down_since >= SUWA_DOWN_MS;
    if suwa_down {
        out.push(Alarm {
            key: "suwayomi".into(),
            text: format!("Leaf's server can't fetch chapters: Suwayomi hasn't answered for {}", ago(r.now - r.suwa_down_since)),
        });
    } else if up_for >= PASS_LATE_MS && r.now - r.pass_at.max(r.started) >= PASS_LATE_MS {
        // Suwayomi down says it already: the pass waits for it.
        out.push(Alarm { key: "pass".into(), text: format!("Leaf's server hasn't looked for new chapters in {}", ago(r.now - r.pass_at.max(r.started))) });
    }
    if r.disk_stuck {
        out.push(Alarm { key: "disk_stuck".into(), text: "Leaf's server is out of room for chapters: what's left is unread. Give it more room in Settings › Server".into() });
    }
    if let Some(free) = r.free.filter(|f| *f < LOW_ROOM) {
        out.push(Alarm { key: "low_room".into(), text: format!("Leaf's server is nearly out of disk: {} MB left", free >> 20) });
    }
    if up_for >= BACKUP_LATE_MS && r.now - r.backup_at >= BACKUP_LATE_MS {
        let text = if r.backup_at == 0 { "Leaf's server hasn't made a backup yet".to_string() } else { format!("Leaf's server hasn't made a backup in {}", ago(r.now - r.backup_at)) };
        out.push(Alarm { key: "backup".into(), text });
    }
    if r.offsite_at > 0 && r.now - r.offsite_at >= OFFSITE_LATE_MS {
        out.push(Alarm { key: "offsite".into(), text: format!("Your PC hasn't copied Leaf's backup in {}", ago(r.now - r.offsite_at)) });
    }
    if let Some((at, what)) = &r.panic
        && r.now - at < PANIC_KEPT_MS
    {
        out.push(Alarm { key: format!("panic:{at}"), text: format!("Something in Leaf's server broke ({what}); it carried on") });
    }
    out
}

/// Of the alarms now, the ones not told yet (`raised` holds the keys told and not cleared since),
/// and the keys to keep as told.
pub fn to_tell(now: &[Alarm], raised: &[String]) -> (Vec<Alarm>, Vec<String>) {
    let fresh = now.iter().filter(|a| !raised.contains(&a.key)).cloned().collect();
    (fresh, now.iter().map(|a| a.key.clone()).collect())
}

/// Runs `f`; a panic in it is logged and kept for the watch instead of ending the thread.
/// True when it finished.
pub fn guard(ctx: &Ctx, what: &str, f: impl FnOnce()) -> bool {
    match std::panic::catch_unwind(std::panic::AssertUnwindSafe(f)) {
        Ok(()) => true,
        Err(p) => {
            let words = p.downcast_ref::<&str>().map(|s| s.to_string()).or_else(|| p.downcast_ref::<String>().cloned()).unwrap_or_else(|| "panic".into());
            log(&format!("panic in {what}: {words}"));
            ctx.store().set("panic", &format!("{}|{what}", now_ms()));
            false
        }
    }
}

/// Bytes free for this process on the disk holding `path`.
#[cfg(unix)]
pub fn free_bytes(path: &std::path::Path) -> Option<u64> {
    use std::os::unix::ffi::OsStrExt;
    let c = std::ffi::CString::new(path.as_os_str().as_bytes()).ok()?;
    let mut st: libc::statvfs = unsafe { std::mem::zeroed() };
    // SAFETY: `c` is a valid NUL-terminated path and `st` a writable statvfs.
    if unsafe { libc::statvfs(c.as_ptr(), &mut st) } != 0 {
        return None;
    }
    Some(st.f_bavail as u64 * st.f_frsize as u64)
}

#[cfg(not(unix))]
pub fn free_bytes(_path: &std::path::Path) -> Option<u64> {
    None
}

impl Ctx {
    /// The autopilot's thread is alive (called as it goes).
    pub fn beat(&self) {
        self.beat.store(now_ms(), Ordering::Relaxed);
    }

    /// Suwayomi answered (`true`) or didn't: kept for the watch and the pass.
    pub fn suwa_answered(&self, ok: bool) {
        if ok {
            self.suwa_down_since.store(0, Ordering::Relaxed);
        } else {
            let _ = self.suwa_down_since.compare_exchange(0, now_ms(), Ordering::Relaxed, Ordering::Relaxed);
        }
    }

    pub fn suwa_down(&self) -> bool {
        self.suwa_down_since.load(Ordering::Relaxed) > 0
    }

    /// What the watch reads now. With `ping`, asks Suwayomi for its version first (on this
    /// machine, no site); a request the phone waits on never does.
    pub fn readings(&self, now: i64, ping: bool) -> Readings {
        if ping {
            self.suwa_answered(self.suwa.version().is_ok());
        }
        // Read under one lock, let go before the struct is built: a `self.store()` inside the
        // struct's fields would hold the lock while the next field asks for it (2026-11-28: that
        // froze every request on the live server).
        let (pass_at, backup_at, disk_stuck, panic) = {
            let st = self.store();
            let get = |k: &str| st.get(k).and_then(|v| v.parse::<i64>().ok()).unwrap_or(0);
            let panic = st.get("panic").and_then(|v| {
                let (at, what) = v.split_once('|')?;
                Some((at.parse().ok()?, what.to_string()))
            });
            (get("pass_at"), get("backup_at"), st.get("disk_stuck").is_some(), panic)
        };
        Readings {
            now,
            started: self.started,
            pass_at,
            suwa_down_since: self.suwa_down_since.load(Ordering::Relaxed),
            free: free_bytes(&self.data),
            disk_stuck,
            backup_at,
            offsite_at: self.offsite_at(),
            panic,
        }
    }

    /// The alarms standing now, for Settings (`/v1/server`).
    pub fn alarm_words(&self) -> Vec<String> {
        alarms(&self.readings(now_ms(), false)).into_iter().map(|a| a.text).collect()
    }

    /// Looks at the server; posts what went wrong since last time. True when the autopilot's
    /// thread is stuck and the process should end.
    pub fn watch_pass(&self) -> bool {
        let now = now_ms();
        let r = self.readings(now, true);
        let raised: Vec<String> = self.store().get("alarms").map(|v| v.split('\n').filter(|k| !k.is_empty()).map(str::to_string).collect()).unwrap_or_default();
        let (fresh, keep) = to_tell(&alarms(&r), &raised);
        for a in &fresh {
            log(&format!("alarm: {}", a.text));
            self.store().event(now, None, "server", &a.text);
        }
        if keep != raised {
            self.store().set("alarms", &keep.join("\n"));
        }
        let beat = self.beat.load(Ordering::Relaxed);
        beat > 0 && now - beat >= STUCK_MS
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A whole `Ctx` on an in-memory store, its Suwayomi an address nothing answers.
    fn ctx(data: std::path::PathBuf) -> Ctx {
        Ctx {
            suwa: crate::suwa::Suwa::new("http://127.0.0.1:9"),
            store: std::sync::Mutex::new(crate::store::Store::in_memory()),
            lang: "en".into(),
            prefs: Vec::new(),
            ahead: 1,
            pages: Default::default(),
            tagart: data.join("tagart"),
            data,
            budget: crate::budget::Budget::new(None),
            downloads: None,
            thumbs: Default::default(),
            thumbs_wanted: Default::default(),
            kick: Default::default(),
            rec_source_names: Vec::new(),
            rec_searches: 0,
            search_sources: Vec::new(),
            search_cache: Default::default(),
            promo: Default::default(),
            preview_cache: Default::default(),
            suggest_cache: Default::default(),
            started: 0,
            beat: Default::default(),
            suwa_down_since: Default::default(),
        }
    }

    #[test]
    fn the_watch_and_the_server_page_read_the_store_without_holding_it_twice() {
        // Each call takes the store's lock: one that held it while asking again would never
        // answer, and every request after it would wait for good.
        let dir = std::env::temp_dir().join(format!("leaf-watch-{}", std::process::id()));
        let c = std::sync::Arc::new(ctx(dir));
        c.store().set("disk_stuck", "1");
        c.store().set("panic", "5|the pass");
        let (tx, rx) = std::sync::mpsc::channel();
        let c2 = c.clone();
        std::thread::spawn(move || {
            let words = c2.alarm_words();
            let server = c2.server_json();
            c2.watch_pass();
            let backup = c2.backup_now();
            let _ = tx.send((words, server, backup));
        });
        let (words, server, backup) = rx.recv_timeout(std::time::Duration::from_secs(20)).expect("answered: no lock held twice");
        assert!(!words.is_empty());
        assert_eq!(server["alarms"].as_array().map(Vec::len), Some(words.len()));
        let backup = backup.expect("a backup with no series needs no Suwayomi");
        assert!(backup.with_file_name(backup.file_name().unwrap().to_string_lossy().replace("leaf-backup-", "leaf-store-").replace(".json", ".db")).is_file());
        let _ = std::fs::remove_dir_all(backup.parent().unwrap().parent().unwrap());
    }

    fn well(now: i64) -> Readings {
        Readings { now, started: now - 10 * DAY, pass_at: now - HOUR, free: Some(50 << 30), backup_at: now - HOUR, offsite_at: now - HOUR, ..Default::default() }
    }

    fn keys(r: &Readings) -> Vec<String> {
        alarms(r).into_iter().map(|a| a.key).collect()
    }

    #[test]
    fn a_server_that_works_says_nothing() {
        assert!(alarms(&well(100 * DAY)).is_empty());
    }

    #[test]
    fn a_late_pass_is_told_but_not_while_suwayomi_is_down() {
        let now = 100 * DAY;
        let late = Readings { pass_at: now - 4 * HOUR, ..well(now) };
        assert_eq!(keys(&late), ["pass"]);
        assert!(alarms(&late)[0].text.contains("4 hours"));
        let down = Readings { suwa_down_since: now - 40 * MIN, ..late.clone() };
        assert_eq!(keys(&down), ["suwayomi"], "one notice for one cause");
        let blip = Readings { suwa_down_since: now - 5 * MIN, pass_at: now - HOUR, ..well(now) };
        assert!(keys(&blip).is_empty(), "a restart of a few minutes is no alarm");
    }

    #[test]
    fn a_server_just_started_has_no_late_pass_or_backup() {
        let now = 100 * DAY;
        let r = Readings { started: now - 10 * MIN, pass_at: 0, backup_at: 0, ..well(now) };
        assert!(keys(&r).is_empty());
    }

    #[test]
    fn room_backups_and_panics() {
        let now = 100 * DAY;
        let r = Readings { free: Some(1 << 30), disk_stuck: true, backup_at: now - 3 * DAY, offsite_at: now - 4 * DAY, panic: Some((now - HOUR, "the pass".into())), ..well(now) };
        assert_eq!(keys(&r), ["disk_stuck", "low_room", "backup", "offsite", format!("panic:{}", now - HOUR).as_str()]);
        let never_copied = Readings { offsite_at: 0, ..well(now) };
        assert!(keys(&never_copied).is_empty(), "no PC copy set up is no alarm");
        let old_panic = Readings { panic: Some((now - 2 * DAY, "x".into())), ..well(now) };
        assert!(keys(&old_panic).is_empty());
    }

    #[test]
    fn each_alarm_is_told_once_until_it_clears() {
        let a = |k: &str| Alarm { key: k.into(), text: k.into() };
        let (fresh, keep) = to_tell(&[a("pass")], &[]);
        assert_eq!(fresh.len(), 1);
        let (fresh, keep) = to_tell(&[a("pass"), a("backup")], &keep);
        assert_eq!(fresh, [a("backup")]);
        let (_, keep) = to_tell(&[], &keep);
        assert!(keep.is_empty(), "cleared");
        let (fresh, _) = to_tell(&[a("pass")], &keep);
        assert_eq!(fresh.len(), 1, "told again after it cleared");
    }

    #[test]
    fn free_bytes_reads_this_disk() {
        assert!(free_bytes(std::path::Path::new(".")).is_some_and(|b| b > 0));
    }
}
