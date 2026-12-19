//! What a chat keeps in its temporary folder while it is open (`Engine::chat_tmp`;
//! `docs/perf/V5-BASELINE-2026-12-15.md`, section 14). Closing the chat deletes the folder
//! (`disk_sweep::remove_tmp`); this is the limit until then, and the figure Monitor shows.
//!
//! Each time a chat's turn ends its folder is measured, off every lock: its own folder alone, the
//! others' taken from the last measurement of all of them, walked again only once that is
//! [`OTHERS_FRESH`] old. Over the limit, files nobody used for a day go first, oldest first; if
//! that is not enough the agent is told once, with its largest files, and clears what it is done
//! with. All of it is a walk of the disk: never call it from a handler that holds the store.

use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant, SystemTime};

use crate::engine::Engine;
use relay_bus::types::Id;

/// What one chat may keep, and all chats together. To be tuned.
pub const CHAT_LIMIT: u64 = 5 << 30;
pub const ALL_LIMIT: u64 = 20 << 30;
/// A file nobody read or wrote for this long is cleared before the agent is asked to.
const UNUSED: Duration = Duration::from_secs(24 * 3600);
/// How long a measurement answers Monitor before the folders are walked again.
const FRESH: Duration = Duration::from_secs(30);
/// How long the other chats' measurement serves a turn's end. Each chat's own figure is new at
/// each of its turns' ends: this only bounds what a chat that ran no turn added meanwhile.
const OTHERS_FRESH: Duration = Duration::from_secs(5 * 60);
/// A folder with more entries than this is counted this far and no further.
const MOST_ENTRIES: usize = 400_000;

/// The last measurement, and the limits (0: the constants above).
#[derive(Default)]
pub struct Held {
    measured: Mutex<Option<(Instant, HashMap<String, u64>)>>,
    measuring: AtomicBool,
    chat_limit: AtomicU64,
    all_limit: AtomicU64,
}

impl Held {
    /// Other limits than the constants, for a test.
    #[doc(hidden)]
    pub fn limit(&self, chat: u64, all: u64) {
        self.chat_limit.store(chat, Ordering::Relaxed);
        self.all_limit.store(all, Ordering::Relaxed);
    }
    fn limits(&self) -> (u64, u64) {
        let or = |set: &AtomicU64, default| match set.load(Ordering::Relaxed) { 0 => default, set => set };
        (or(&self.chat_limit, CHAT_LIMIT), or(&self.all_limit, ALL_LIMIT))
    }

    /// What `chat`'s folder holds and what every other chat's does, in bytes, from a
    /// measurement at most `fresh` old. Walks every folder under `root` when it is older, unless
    /// another caller is walking them: then the older figures, or none.
    fn measured(&self, root: &Path, chat: &str, fresh: Duration) -> (u64, u64) {
        let read = || self.measured.lock().unwrap_or_else(|p| p.into_inner()).as_ref()
            .map(|(at, by_chat)| (at.elapsed(), by_chat.get(chat).copied().unwrap_or(0), by_chat.iter().filter(|(name, _)| *name != chat).map(|(_, bytes)| bytes).sum::<u64>()));
        match read() {
            Some((age, mine, others)) if age < fresh => return (mine, others),
            _ => {}
        }
        if !self.measuring.swap(true, Ordering::AcqRel) {
            let by_chat = measure(root);
            *self.measured.lock().unwrap_or_else(|p| p.into_inner()) = Some((Instant::now(), by_chat));
            self.measuring.store(false, Ordering::Release);
        }
        read().map_or((0, 0), |(_, mine, others)| (mine, others))
    }

    /// `chat`'s folder holds `bytes` now: its figure in the last measurement, the others' as
    /// they were.
    fn keep(&self, chat: &str, bytes: u64) {
        if let Some((_, by_chat)) = self.measured.lock().unwrap_or_else(|p| p.into_inner()).as_mut() {
            by_chat.insert(chat.to_string(), bytes);
        }
    }
}

struct File {
    path: PathBuf,
    bytes: u64,
    used: SystemTime,
}

/// Every file under `dir`, links not followed, with when it was last read or written.
fn files(dir: &Path) -> Vec<File> {
    let (mut out, mut left) = (Vec::new(), vec![dir.to_path_buf()]);
    while let Some(dir) = left.pop() {
        for entry in std::fs::read_dir(&dir).into_iter().flatten().flatten() {
            let Ok(meta) = entry.metadata() else { continue };
            if meta.is_dir() {
                left.push(entry.path());
            } else {
                let used = meta.accessed().into_iter().chain(meta.modified()).max().unwrap_or(SystemTime::UNIX_EPOCH);
                out.push(File { path: entry.path(), bytes: meta.len(), used });
            }
            if out.len() + left.len() > MOST_ENTRIES {
                return out;
            }
        }
    }
    out
}

/// Bytes held by each chat's folder under `root`, by the chat's name.
fn measure(root: &Path) -> HashMap<String, u64> {
    std::fs::read_dir(root).into_iter().flatten().flatten()
        .filter(|entry| entry.file_type().is_ok_and(|kind| kind.is_dir()))
        .map(|entry| (entry.file_name().to_string_lossy().into_owned(), files(&entry.path()).iter().map(|file| file.bytes).sum()))
        .collect()
}

/// What `chat`'s folder holds and what every chat's holds together, in bytes, at most
/// [`FRESH`] old. Walks the folders when it is older, unless another caller is walking them.
pub fn held(engine: &Engine, chat: &str) -> (u64, u64) {
    let (mine, others) = engine.chat_tmp_held.measured(&engine.chat_tmp(), chat, FRESH);
    (mine, mine + others)
}

/// A size as the agent and the person read it.
pub fn size(bytes: u64) -> String {
    match bytes {
        b if b >= 1 << 30 => format!("{:.1} GB", b as f64 / (1u64 << 30) as f64),
        b if b >= 1 << 20 => format!("{} MB", b >> 20),
        b => format!("{} KB", b.div_ceil(1024)),
    }
}

/// What was done about a folder over its limit.
#[derive(Debug, Default, PartialEq)]
pub struct Cleared {
    /// Files nobody used for a day, removed: how many and their bytes.
    pub removed: usize,
    pub freed: u64,
    /// Still over: what to tell the agent.
    pub tell: Option<String>,
}

/// Removes `path`, a file `files` listed under `dir`, without following a link anywhere below
/// `dir`: each folder is opened from the one above it with `O_NOFOLLOW`, and the file is unlinked
/// from its own folder. The agent writes in `dir` and the engine deletes as the person, outside
/// the sandbox: by its path, a folder the agent swapped for a link to elsewhere between the
/// listing and this would have the engine delete there. False when anything on the way is not
/// the folder it was.
fn remove_under(dir: &Path, path: &Path) -> bool {
    use std::ffi::{CStr, CString};
    use std::os::fd::{AsRawFd, FromRawFd, OwnedFd};
    use std::os::unix::ffi::OsStrExt;
    let Ok(rest) = path.strip_prefix(dir) else { return false };
    let mut names = Vec::new();
    for part in rest.components() {
        let std::path::Component::Normal(name) = part else { return false };
        let Ok(name) = CString::new(name.as_bytes()) else { return false };
        names.push(name);
    }
    let (Some(last), Ok(dir)) = (names.pop(), CString::new(dir.as_os_str().as_bytes())) else { return false };
    let open = |at: Option<&OwnedFd>, name: &CStr| -> Option<OwnedFd> {
        let flags = libc::O_RDONLY | libc::O_DIRECTORY | libc::O_NOFOLLOW | libc::O_CLOEXEC;
        // SAFETY: `name` ends in a NUL and `at` is a folder held open here.
        let fd = unsafe {
            match at {
                Some(at) => libc::openat(at.as_raw_fd(), name.as_ptr(), flags),
                None => libc::open(name.as_ptr(), flags),
            }
        };
        // SAFETY: a descriptor just opened, which nothing else holds.
        (fd >= 0).then(|| unsafe { OwnedFd::from_raw_fd(fd) })
    };
    let Some(mut folder) = open(None, &dir) else { return false };
    for name in &names {
        let Some(next) = open(Some(&folder), name) else { return false };
        folder = next;
    }
    // SAFETY: `folder` is held open and `last` ends in a NUL; without AT_REMOVEDIR this removes
    // a file or a link itself, never what a link points at, and never a folder.
    unsafe { libc::unlinkat(folder.as_raw_fd(), last.as_ptr(), 0) == 0 }
}

/// Bring `dir` (holding `mine` of all chats' `all` bytes) back under the limits: remove files
/// unused for a day, oldest first, until it is; and word what the agent is told if it is not.
/// `files` are `dir`'s, as [`files`] lists them.
fn clear(dir: &Path, mut files: Vec<File>, others: u64, limits: (u64, u64), now: SystemTime) -> Cleared {
    let mine: u64 = files.iter().map(|file| file.bytes).sum();
    let over = |mine: u64| mine.saturating_sub(limits.0).max((mine + others).saturating_sub(limits.1)).min(mine);
    let mut out = Cleared::default();
    if over(mine) == 0 {
        return out;
    }
    files.sort_by_key(|file| file.used);
    let mut kept = Vec::new();
    for file in files {
        let stale = now.duration_since(file.used).is_ok_and(|unused| unused >= UNUSED);
        if stale && over(mine - out.freed) > 0 && remove_under(dir, &file.path) {
            out.removed += 1;
            out.freed += file.bytes;
        } else {
            kept.push(file);
        }
    }
    let left = mine - out.freed;
    if over(left) > 0 {
        kept.sort_by_key(|file| std::cmp::Reverse(file.bytes));
        let largest: Vec<String> = kept.iter().take(5)
            .map(|file| format!("{} ({})", file.path.strip_prefix(dir).unwrap_or(&file.path).display(), size(file.bytes))).collect();
        let why = if left > limits.0 {
            format!("a chat may keep {}", size(limits.0))
        } else {
            format!("all chats together hold {}, and may keep {}", size(left + others), size(limits.1))
        };
        out.tell = Some(format!(
            "Your temporary folder ($TMPDIR) holds {}: {why}. Its largest files: {}. Delete what you are done with now. What is worth keeping goes in the repository or the project's shared folder.",
            size(left), largest.join(", ")));
    }
    out
}

/// A turn of the chat `name` ended: its folder under `root` measured, walked alone, against the
/// others' last measurement ([`OTHERS_FRESH`]), and brought back under the limits ([`clear`]).
/// What was done, `None` when it is under both.
fn turn_ended(held: &Held, root: &Path, name: &str, now: SystemTime) -> Option<Cleared> {
    let dir = root.join(name);
    let listed = files(&dir);
    let mine: u64 = listed.iter().map(|file| file.bytes).sum();
    let (_, others) = held.measured(root, name, OTHERS_FRESH);
    held.keep(name, mine);
    let limits = held.limits();
    if mine <= limits.0 && mine + others <= limits.1 {
        return None;
    }
    let cleared = clear(&dir, listed, others, limits, now);
    held.keep(name, mine - cleared.freed);
    Some(cleared)
}

/// A chat's turn ended: measure its folder on a thread of its own and keep it under its limit.
pub(crate) fn after_turn(engine: &Arc<Engine>, session_id: Id, name: &str) {
    let (engine, name) = (Arc::downgrade(engine), name.to_string());
    let _ = std::thread::Builder::new().name("chat-tmp".into()).spawn(move || {
        let Some(engine) = engine.upgrade() else { return };
        let root = engine.chat_tmp();
        if !root.join(&name).is_dir() {
            return;
        }
        let Some(cleared) = turn_ended(&engine.chat_tmp_held, &root, &name, SystemTime::now()) else {
            crate::chat::over_tmp(&engine, session_id, false);
            return;
        };
        if cleared.removed > 0 {
            let files = if cleared.removed == 1 { "one temporary file".to_string() } else { format!("{} temporary files", cleared.removed) };
            crate::chat::note(&engine, session_id, "tmp", &format!("Relay removed {files} nobody used for a day ({}).", size(cleared.freed)));
        }
        match cleared.tell {
            // Told once each time it goes over, not at every turn's end while it stays there. A
            // turn the person began meanwhile takes it in, as it takes mail; only an agent that
            // is gone is not told, and is told at a later turn's end.
            Some(text) => {
                if !crate::chat::over_tmp(&engine, session_id, true) && !crate::chat::tell(&engine, session_id, &text, true, true) {
                    crate::chat::over_tmp(&engine, session_id, false);
                }
            }
            None => {
                crate::chat::over_tmp(&engine, session_id, false);
            }
        }
    });
}

#[cfg(test)]
mod tests {
    use super::*;

    fn write(dir: &Path, name: &str, bytes: usize, days_old: u64) {
        let path = dir.join(name);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(&path, vec![0u8; bytes]).unwrap();
        let at = SystemTime::now() - Duration::from_secs(days_old * 24 * 3600 + 60);
        let file = std::fs::File::options().write(true).open(&path).unwrap();
        file.set_times(std::fs::FileTimes::new().set_accessed(at).set_modified(at)).unwrap();
    }

    #[test]
    fn a_folder_over_its_limit_loses_what_nobody_used_for_a_day_and_then_asks_its_agent() {
        let tmp = tempfile::tempdir().unwrap();
        let dir = tmp.path().join("calm-otter");
        write(&dir, "old/a.bin", 4000, 3);
        write(&dir, "old/b.bin", 3000, 2);
        write(&dir, "render/frame.png", 5000, 0);
        write(&dir, "notes.txt", 100, 0);
        assert_eq!(measure(tmp.path()), HashMap::from([("calm-otter".to_string(), 12100)]));

        // Under both limits: nothing is touched.
        assert_eq!(clear(&dir, files(&dir), 0, (20_000, 50_000), SystemTime::now()), Cleared::default());
        // Over by a little: the oldest unused file goes, and that is enough.
        assert_eq!(clear(&dir, files(&dir), 0, (9000, 50_000), SystemTime::now()), Cleared { removed: 1, freed: 4000, tell: None });
        assert!(!dir.join("old/a.bin").exists() && dir.join("old/b.bin").exists());
        // Over by more than the unused files hold: they go, and the agent is told its largest.
        let cleared = clear(&dir, files(&dir), 0, (4096, 50_000), SystemTime::now());
        assert_eq!((cleared.removed, cleared.freed), (1, 3000));
        assert_eq!(cleared.tell.as_deref(), Some("Your temporary folder ($TMPDIR) holds 5 KB: a chat may keep 4 KB. Its largest files: render/frame.png (5 KB), notes.txt (1 KB). Delete what you are done with now. What is worth keeping goes in the repository or the project's shared folder."));
        assert!(dir.join("render/frame.png").exists(), "a file in use is never removed");
        // Under its own limit, over with the others': told why.
        let told = clear(&dir, files(&dir), 60_000, (1 << 20, 61_000), SystemTime::now()).tell.unwrap();
        assert!(told.contains("all chats together hold 64 KB, and may keep 60 KB"), "{told}");
    }

    /// A turn's end walks its own chat's folder alone: the others' figures come from the last
    /// measurement of all of them while it is fresh, and the folders are walked again once not.
    #[test]
    fn a_turns_end_walks_its_own_folder_and_takes_the_others_from_the_last_measurement() {
        let tmp = tempfile::tempdir().unwrap();
        write(&tmp.path().join("mine"), "a.bin", 3000, 0);
        write(&tmp.path().join("theirs"), "b.bin", 2000, 0);
        let held = Held::default();
        held.limit(1 << 20, 1 << 20);
        // Nothing measured yet: every folder is.
        assert_eq!(turn_ended(&held, tmp.path(), "mine", SystemTime::now()), None);
        assert_eq!(held.measured(tmp.path(), "mine", FRESH), (3000, 2000));
        // Another chat's folder grows, and this one's: only this one's is walked again.
        write(&tmp.path().join("theirs"), "c.bin", 50_000, 0);
        write(&tmp.path().join("mine"), "d.bin", 1000, 0);
        assert_eq!(turn_ended(&held, tmp.path(), "mine", SystemTime::now()), None);
        assert_eq!(held.measured(tmp.path(), "mine", FRESH), (4000, 2000), "the other folder was not walked");
        // Over the limit with the others' figure as it was: the agent is told why.
        held.limit(1 << 20, 5000);
        let told = turn_ended(&held, tmp.path(), "mine", SystemTime::now()).unwrap().tell.unwrap();
        assert!(told.contains("all chats together hold 6 KB"), "{told}");
        // Once the measurement is old, a turn's end walks them all again.
        assert_eq!(held.measured(tmp.path(), "mine", Duration::ZERO), (4000, 52_000));
    }

    /// A folder the agent swaps for a link after the listing: the engine deletes nothing through
    /// it, and what the link points at is left alone.
    #[test]
    fn a_folder_swapped_for_a_link_after_the_listing_is_not_deleted_through() {
        let tmp = tempfile::tempdir().unwrap();
        let (dir, elsewhere) = (tmp.path().join("calm-otter"), tmp.path().join("home"));
        write(&dir, "d/.bashrc", 4000, 3);
        write(&elsewhere, ".bashrc", 10, 0);
        let listed = files(&dir);
        std::fs::remove_dir_all(dir.join("d")).unwrap();
        std::os::unix::fs::symlink(&elsewhere, dir.join("d")).unwrap();
        let cleared = clear(&dir, listed, 0, (1000, 50_000), SystemTime::now());
        assert_eq!((cleared.removed, cleared.freed), (0, 0));
        assert!(elsewhere.join(".bashrc").exists(), "deleted through the link");
        // Put back as a folder, the same file goes as it should.
        std::fs::remove_file(dir.join("d")).unwrap();
        write(&dir, "d/.bashrc", 4000, 3);
        assert_eq!(clear(&dir, files(&dir), 0, (1000, 50_000), SystemTime::now()).removed, 1);
        assert!(!dir.join("d/.bashrc").exists());
    }

    #[test]
    fn sizes_read_in_the_unit_that_fits() {
        assert_eq!((size(900).as_str(), size(5 << 20).as_str(), size((6 << 30) + (1 << 29)).as_str()), ("1 KB", "5 MB", "6.5 GB"));
    }
}
