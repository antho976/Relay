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
    /// Series a rebuild didn't find again (`rebuild.rs`), waiting for "Wrong series?".
    pub lost: usize,
    /// Sources failing for a day while series still read from them ([`sources_down`]).
    pub sources_down: Vec<SourceDown>,
    /// How many of the sources the server is set to use the extension list lacks.
    pub ext_missing: u32,
    /// Since when installing the sources' extensions has failed (0: it works).
    pub ext_failing_since: i64,
    /// Since when AniList has refused the token (0: it takes it, or there is none).
    pub anilist_bad_since: i64,
    /// The PC's last copy would not restore, and why (`tools/check-backup.sh`, told in
    /// `offsite_check`).
    pub offsite_failed: Option<String>,
}

/// What the PC said of its last copy (`offsite_check`: "ok …" or "failed why"): `Some(why)` when
/// it would not restore, `None` when it would or nothing was said.
pub fn offsite_verdict(said: &str) -> Option<String> {
    let said = said.trim();
    said.strip_prefix("failed").map(|why| why.trim().to_string()).map(|why| if why.is_empty() { "no reason given".into() } else { why })
}

/// A source that stopped answering: since when, and how many series still read from it.
#[derive(Clone, Debug, PartialEq)]
pub struct SourceDown {
    pub name: String,
    pub since: i64,
    pub series: u32,
}

/// A source failing this long, with series still on it, is told as one notice.
pub const SOURCE_DOWN_MS: i64 = DAY;
/// Extensions failing to install this long are told.
pub const EXT_FAILING_MS: i64 = HOUR;

/// The sources that stopped answering: their last answer was an error, their last success is
/// [`SOURCE_DOWN_MS`] old or more, series still read from them, and they are not merely paused
/// for asking too much. `health` is the store's (name, last ok, last error time, last error);
/// `series` counts the series on each source.
pub fn sources_down(health: &[(String, i64, i64, Option<String>)], series: &std::collections::HashMap<String, u32>, paused: impl Fn(&str) -> bool, now: i64) -> Vec<SourceDown> {
    let mut out: Vec<SourceDown> = health
        .iter()
        .filter(|(name, ok_at, err_at, _)| *ok_at > 0 && err_at > ok_at && now - ok_at >= SOURCE_DOWN_MS && !paused(name))
        .filter_map(|(name, ok_at, _, _)| series.get(name).copied().filter(|n| *n > 0).map(|n| SourceDown { name: name.clone(), since: *ok_at, series: n }))
        .collect();
    out.sort_by(|a, b| a.name.cmp(&b.name));
    out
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
    if r.lost > 0 {
        let (n, s) = if r.lost == 1 { ("1 series".to_string(), "it") } else { (format!("{} series", r.lost), "each") };
        out.push(Alarm { key: "lost".into(), text: format!("{n} weren't found again after Leaf's server was rebuilt: open {s} and use Wrong series?") });
    }
    // Not while Suwayomi is down: then every source looks down, and that alarm says it already.
    if !suwa_down {
        for d in &r.sources_down {
            let n = if d.series == 1 { "1 series still reads".to_string() } else { format!("{} series still read", d.series) };
            out.push(Alarm {
                key: format!("source:{}", d.name),
                text: format!("A source stopped answering {} ago: {n} from it. Leaf moves each one another source has; Settings › Sources says which", ago(r.now - d.since)),
            });
        }
    }
    if r.ext_missing > 0 {
        let (n, verb) = if r.ext_missing == 1 { ("1 of the sources".to_string(), "isn't") } else { (format!("{} of the sources", r.ext_missing), "aren't") };
        out.push(Alarm { key: "ext_missing".into(), text: format!("{n} your server is set to use {verb} in the extension list: Settings › Sources") });
    }
    if r.ext_failing_since > 0 && r.now - r.ext_failing_since >= EXT_FAILING_MS {
        out.push(Alarm { key: "ext_failing".into(), text: format!("Leaf's server hasn't been able to install its sources for {}", ago(r.now - r.ext_failing_since)) });
    }
    if let Some(why) = &r.offsite_failed {
        out.push(Alarm { key: "offsite_check".into(), text: format!("Your PC's copy of Leaf's backup wouldn't restore: {why}") });
    }
    if r.anilist_bad_since > 0 {
        out.push(Alarm { key: "anilist".into(), text: "AniList stopped taking your server's updates: connect it again in Settings › AniList".into() });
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
        let (pass_at, backup_at, disk_stuck, panic, lost, health, on, ext_missing, ext_failing_since, anilist_bad_since) = {
            let st = self.store();
            let get = |k: &str| st.get(k).and_then(|v| v.parse::<i64>().ok()).unwrap_or(0);
            let panic = st.get("panic").and_then(|v| {
                let (at, what) = v.split_once('|')?;
                Some((at.parse().ok()?, what.to_string()))
            });
            let lost = st.works().iter().filter(|w| w.manga_id < 0).count();
            let mut on: std::collections::HashMap<String, u32> = std::collections::HashMap::new();
            for w in st.works() {
                *on.entry(w.source).or_default() += 1;
            }
            let ext_missing = st.get("ext_missing").map_or(0, |v| v.split('\n').filter(|n| !n.is_empty()).count() as u32);
            (get("pass_at"), get("backup_at"), st.get("disk_stuck").is_some(), panic, lost, st.health(), on, ext_missing, get("ext_failing"), get("anilist_bad"))
        };
        let sources_down = sources_down(&health, &on, |name| self.budget.paused(name, now).is_some(), now);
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
            lost,
            sources_down,
            ext_missing,
            ext_failing_since,
            anilist_bad_since,
            offsite_failed: self.offsite_failed(),
        }
    }

    /// The PC's last copy would not restore, and why (`offsite_check`, written by
    /// `tools/pull-backup.sh`).
    pub fn offsite_failed(&self) -> Option<String> {
        std::fs::read_to_string(self.data.join("offsite_check")).ok().and_then(|s| offsite_verdict(&s))
    }

    /// The PC's last copy was checked and would restore.
    pub fn offsite_checked(&self) -> bool {
        std::fs::read_to_string(self.data.join("offsite_check")).is_ok_and(|s| s.trim_start().starts_with("ok"))
    }

    /// Whether `source` stopped answering for every series on it ([`sources_down`]): its series'
    /// "blocked" notices are left to that one alarm.
    pub fn source_down_now(&self, source: &str, now: i64) -> bool {
        let health = self.store().health();
        let n = self.store().works().iter().filter(|w| w.source == source).count() as u32;
        let on = std::collections::HashMap::from([(source.to_string(), n)]);
        let paused = |name: &str| self.budget.paused(name, now).is_some();
        sources_down(&health.into_iter().filter(|h| h.0 == source).collect::<Vec<_>>(), &on, paused, now).iter().any(|d| d.name == source)
    }

    /// The extensions `LEAF_SOURCES` names that the list lacks (`missing`), kept for the watch;
    /// `failed` when installing them didn't work at all this time.
    pub fn note_extensions(&self, missing: Option<&[String]>, failed: bool) {
        let st = self.store();
        if let Some(m) = missing {
            if m.is_empty() { st.del("ext_missing") } else { st.set("ext_missing", &m.join("\n")) }
        }
        if !failed {
            st.del("ext_failing");
        } else if st.get("ext_failing").is_none() {
            st.set("ext_failing", &now_ms().to_string());
        }
    }

    /// AniList refused the token (`true`), or took an update (`false`).
    pub fn note_anilist(&self, refused: bool) {
        let st = self.store();
        if !refused {
            st.del("anilist_bad");
        } else if st.get("anilist_bad").is_none() {
            st.set("anilist_bad", &now_ms().to_string());
        }
    }

    /// AniList refused the token kept now: Settings says Reconnect, not Connected.
    pub fn anilist_refused(&self) -> bool {
        self.store().get("anilist_bad").is_some()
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

    #[test]
    fn the_watch_and_the_server_page_read_the_store_without_holding_it_twice() {
        // Each call takes the store's lock: one that held it while asking again would never
        // answer, and every request after it would wait for good.
        let dir = std::env::temp_dir().join(format!("leaf-watch-{}", std::process::id()));
        let c = std::sync::Arc::new(Ctx::for_test(dir));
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
    fn a_source_down_for_a_day_with_series_on_it_is_one_alarm() {
        let now = 100 * DAY;
        let h = |name: &str, ok_ago: i64, err_ago: i64| (name.to_string(), now - ok_ago, now - err_ago, Some("no answer".to_string()));
        let health = vec![h("Dead", 30 * HOUR, MIN), h("Blip", 3 * HOUR, MIN), h("Back", 30 * HOUR, 31 * HOUR), h("Empty", 30 * HOUR, MIN), h("Slowed", 30 * HOUR, MIN)];
        let series = std::collections::HashMap::from([("Dead".to_string(), 4), ("Blip".to_string(), 9), ("Back".to_string(), 2), ("Slowed".to_string(), 3)]);
        let down = sources_down(&health, &series, |n| n == "Slowed", now);
        assert_eq!(down, [SourceDown { name: "Dead".into(), since: now - 30 * HOUR, series: 4 }], "an afternoon's failure, an answer since, no series left or a pause is not a dead source");
        let r = Readings { sources_down: down.clone(), ..well(now) };
        let a = alarms(&r);
        assert_eq!(a.len(), 1);
        assert_eq!(a[0].key, "source:Dead");
        assert!(a[0].text.contains("30 hours ago: 4 series still read from it"), "{}", a[0].text);
        assert!(!a[0].text.contains("Dead"), "the words name no source");
        let suwa = Readings { suwa_down_since: now - HOUR, sources_down: down, ..well(now) };
        assert_eq!(keys(&suwa), ["suwayomi"], "Suwayomi down makes every source look down: one alarm for it");
    }

    #[test]
    fn missing_extensions_failed_installs_and_a_refused_anilist_token_are_told() {
        let now = 100 * DAY;
        let r = Readings { ext_missing: 2, ext_failing_since: now - 2 * HOUR, anilist_bad_since: now - MIN, ..well(now) };
        assert_eq!(keys(&r), ["ext_missing", "ext_failing", "anilist"]);
        assert!(alarms(&r)[0].text.starts_with("2 of the sources your server is set to use aren't"));
        let brief = Readings { ext_failing_since: now - 10 * MIN, ..well(now) };
        assert!(keys(&brief).is_empty(), "an install retried a few minutes is no alarm");
    }

    #[test]
    fn the_extensions_and_anilist_notes_keep_when_they_began() {
        let dir = std::env::temp_dir().join(format!("leaf-watch-notes-{}", std::process::id()));
        let c = Ctx::for_test(dir.clone());
        c.note_extensions(Some(&["Gone".to_string()]), true);
        let first = c.store().get("ext_failing");
        c.note_extensions(None, true);
        assert_eq!(c.store().get("ext_failing"), first, "kept from the first failure");
        assert_eq!(c.readings(now_ms(), false).ext_missing, 1);
        c.note_extensions(Some(&[]), false);
        assert!(c.store().get("ext_failing").is_none() && c.store().get("ext_missing").is_none());
        c.note_anilist(true);
        assert!(c.anilist_refused());
        c.note_anilist(false);
        assert!(!c.anilist_refused());
        let _ = std::fs::remove_dir_all(dir);
    }

    #[test]
    fn a_pc_copy_that_would_not_restore_is_told_with_why() {
        assert_eq!(offsite_verdict("ok 165 series\n"), None);
        assert_eq!(offsite_verdict("failed the store holds 2 series, the JSON 1\n").as_deref(), Some("the store holds 2 series, the JSON 1"));
        assert_eq!(offsite_verdict("failed").as_deref(), Some("no reason given"));
        assert_eq!(offsite_verdict(""), None);
        let now = 100 * DAY;
        let r = Readings { offsite_failed: Some("the archive holds no backups".into()), ..well(now) };
        assert_eq!(keys(&r), ["offsite_check"]);
        assert!(alarms(&r)[0].text.ends_with("wouldn't restore: the archive holds no backups"));
    }

    #[test]
    fn free_bytes_reads_this_disk() {
        assert!(free_bytes(std::path::Path::new(".")).is_some_and(|b| b > 0));
    }
}
