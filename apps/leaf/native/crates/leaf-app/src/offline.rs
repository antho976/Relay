//! Downloads: chapters kept on this phone for reading offline. The server's own copies are its
//! business (the autopilot keeps the next chapter, trims old ones); a download here is a phone copy.
//!
//! - **The store** is `offline/<chapter>/` in the data folder, apart from the page cache
//!   (`cache/`, which [`crate::images::prune_cache`] trims): the pages as the server sent them
//!   (`0`, `1`, …), a scanlator's promo page the server skipped as `<n>.skip`, and
//!   `manifest.json` ([`Manifest`]: the series, the chapter, its pages and bytes), written last, so
//!   a folder without one is a download not finished. The reader reads a page from here before
//!   anything else ([`crate::images`]), so a saved chapter needs no network.
//! - **The line** is `offline/queue.json` ([`Item`]), kept on every change and read again at
//!   start, so it survives the app being closed. One worker thread takes one chapter at a time,
//!   its pages one after another, with a pause between chapters. A chapter the server has not
//!   downloaded itself is first put in the server's own line (`POST /v1/downloads`, with the next
//!   few behind it), and its pages are fetched once the server has it: they then come from the
//!   server's disk, never from a site, so the server's budget per source is kept. A folder left
//!   half done is taken up again where it stopped.
//! - Removing a download removes the phone's copy only; nothing is asked of the server.

use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Condvar, Mutex};
use std::time::Duration;

use leaf_proto::{Chapter, DownloadIds, Pages, Series, SeriesDetail};
use serde::{Deserialize, Serialize};

use crate::net::{Client, Fail, Server, write_atomic};

/// A chapter kept on this phone (`offline/<chapter>/manifest.json`).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Manifest {
    pub series: i64,
    /// The series' title, for Downloads with no server.
    pub title: String,
    /// The chapter as the server listed it when it was saved (number, name, read).
    pub chapter: Chapter,
    pub pages: u32,
    /// Pages the server skipped (promo pages), kept as `<n>.skip`.
    #[serde(default)]
    pub skipped: Vec<u32>,
    pub bytes: u64,
    /// When it was saved (ms).
    pub saved_at: i64,
    /// Saved by Auto downloads ([`crate::smart`]): its own to delete once read.
    #[serde(default)]
    pub auto: bool,
}

/// A chapter waiting to be saved (`offline/queue.json`).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Item {
    pub series: i64,
    pub title: String,
    pub chapter: Chapter,
    /// The server was asked to download it into its own line.
    #[serde(default)]
    pub asked: bool,
    /// Why it didn't save, until it is tried again.
    #[serde(default)]
    pub failed: Option<String>,
    /// Put in line by Auto downloads ([`crate::smart`]).
    #[serde(default)]
    pub auto: bool,
}

/// A chapter as this phone holds it.
#[derive(Clone, Debug, PartialEq)]
pub enum Kept {
    None,
    /// In line, or the server is getting it first.
    Waiting,
    /// Pages saved so far, of how many.
    Saving(u32, u32),
    Saved,
    /// Didn't save, and why.
    Failed(String),
}

/// One series in Downloads.
#[derive(Clone, Debug, PartialEq)]
pub struct Group {
    pub series: i64,
    pub title: String,
    pub chapters: usize,
    pub bytes: u64,
    /// The highest chapter number saved, and when the last one was saved (ms).
    pub newest: f64,
    pub saved_at: i64,
}

/// What the line is doing, for a line in Downloads.
#[derive(Clone, Debug, PartialEq)]
pub struct Running {
    /// The chapter being saved: its series' title, number, pages done and in all (0 while the
    /// server gets it).
    pub now: Option<(String, f64, u32, u32)>,
    /// Chapters in line (the one being saved too).
    pub waiting: usize,
    pub failed: usize,
}

/// How long the line waits, between chapters and for the server.
#[derive(Clone, Copy, Debug)]
pub struct Timing {
    /// A pause between two chapters.
    pub between: Duration,
    /// How often the server is asked whether it has a chapter yet.
    pub poll: Duration,
    /// A chapter the server hasn't got after this long didn't save.
    pub give_up: Duration,
    /// The server couldn't be reached: the line rests this long before trying again.
    pub rest: Duration,
}

impl Default for Timing {
    fn default() -> Timing {
        Timing { between: Duration::from_secs(2), poll: Duration::from_secs(15), give_up: Duration::from_secs(20 * 60), rest: Duration::from_secs(60) }
    }
}

/// How many chapters behind the one being saved go to the server's line with it.
const AHEAD: usize = 4;

struct Inner {
    queue: Vec<Item>,
    saved: HashMap<i64, Manifest>,
    /// The folder was read (Downloads shows nothing before).
    scanned: bool,
    /// The chapter being saved: (id, pages done, pages in all).
    now: Option<(i64, u32, u32)>,
    server: Option<Server>,
    /// Promo pages are wanted too (the setting off).
    show_promo: bool,
    /// The line rests until then, the server out of reach.
    rest_until: Option<std::time::Instant>,
    timing: Timing,
    /// Each change to the line, so its writes land in order.
    queue_seq: u64,
    /// Auto downloads' chapters wait: "Only on Wi-Fi", and the phone is on mobile data.
    wifi_wait: bool,
}

struct Shared {
    m: Mutex<Inner>,
    cv: Condvar,
    data: PathBuf,
    /// The line's last write.
    written: Mutex<u64>,
}

impl Shared {
    fn lock(&self) -> std::sync::MutexGuard<'_, Inner> {
        self.m.lock().unwrap_or_else(|e| e.into_inner())
    }
}

/// The downloads and their line. The app holds one; its worker thread does the fetching. One per
/// data folder in a process ([`Saver::shared`]): the night's Auto downloads job runs in the app's
/// process when it is alive, and the two must not save into one folder side by side.
#[derive(Clone)]
pub struct Saver {
    sh: Arc<Shared>,
}

/// The folder a saved chapter's pages are in.
pub fn chapter_dir(data: &Path, chapter: i64) -> PathBuf {
    data.join("offline").join(chapter.to_string())
}

/// A folder let go of: moved out of the way at once (one rename, so nothing reads it or writes
/// into it from now on, and a chapter saved again starts in a folder of its own), then deleted on a
/// thread. What a killed app left in `trash/` goes at the next start ([`empty_trash`]).
pub fn discard(data: &Path, dir: &Path) {
    static N: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
    if !dir.exists() {
        return;
    }
    let trash = data.join("trash");
    let _ = std::fs::create_dir_all(&trash);
    let name = dir.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
    let parent = dir.parent().and_then(|p| p.file_name()).map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
    let to = trash.join(format!("{parent}-{name}-{}-{}", now_ms(), N.fetch_add(1, std::sync::atomic::Ordering::Relaxed)));
    let gone = if std::fs::rename(dir, &to).is_ok() { to } else { dir.to_path_buf() };
    let _ = std::thread::Builder::new().name("leaf-discard".into()).spawn(move || {
        let _ = std::fs::remove_dir_all(gone);
    });
}

/// Deletes what [`discard`] moved aside and a killed app never got to (on a thread).
pub fn empty_trash(data: &Path) {
    let trash = data.join("trash");
    let _ = std::thread::Builder::new().name("leaf-trash".into()).spawn(move || {
        let _ = std::fs::remove_dir_all(trash);
    });
}

fn queue_file(data: &Path) -> PathBuf {
    data.join("offline").join("queue.json")
}

fn now_ms() -> i64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_millis() as i64).unwrap_or(0)
}

impl Saver {
    pub fn new(data: PathBuf) -> Saver {
        Saver::with_timing(data, Timing::default())
    }

    /// The process's saver for `data`, made the first time it is asked for.
    pub fn shared(data: PathBuf) -> Saver {
        // One folder by two spellings (the app's and the night job's) is still one.
        let data = std::fs::canonicalize(&data).unwrap_or(data);
        static ALL: Mutex<Vec<(PathBuf, Saver)>> = Mutex::new(Vec::new());
        let mut all = ALL.lock().unwrap_or_else(|e| e.into_inner());
        if let Some((_, s)) = all.iter().find(|(d, _)| *d == data) {
            return s.clone();
        }
        let s = Saver::new(data.clone());
        all.push((data, s.clone()));
        s
    }

    pub fn with_timing(data: PathBuf, timing: Timing) -> Saver {
        let sh = Arc::new(Shared {
            m: Mutex::new(Inner { queue: Vec::new(), saved: HashMap::new(), scanned: false, now: None, server: None, show_promo: false, rest_until: None, timing, queue_seq: 0, wifi_wait: false }),
            cv: Condvar::new(),
            data,
            written: Mutex::new(0),
        });
        let w = sh.clone();
        std::thread::Builder::new().name("leaf-save".into()).spawn(move || worker(&w)).expect("the download thread starts");
        Saver { sh }
    }

    /// The server to save from (none: the line waits).
    pub fn set_server(&self, s: Option<Server>) {
        let mut g = self.sh.lock();
        if g.server != s {
            g.server = s;
            g.rest_until = None;
            self.sh.cv.notify_all();
        }
    }

    /// Auto downloads' chapters wait in line (they stop at the next page): "Only on Wi-Fi" is on
    /// and the phone is on mobile data. Chapters you asked for go on.
    pub fn set_wifi_wait(&self, on: bool) {
        let mut g = self.sh.lock();
        if g.wifi_wait != on {
            g.wifi_wait = on;
            self.sh.cv.notify_all();
        }
    }

    /// Auto downloads' chapters waiting for Wi-Fi.
    pub fn waiting_for_wifi(&self) -> usize {
        let g = self.sh.lock();
        if g.wifi_wait { g.queue.iter().filter(|i| i.auto && i.failed.is_none()).count() } else { 0 }
    }

    /// Promo pages are saved too (the setting "Skip scanlator promo pages" off).
    pub fn set_show_promo(&self, on: bool) {
        self.sh.lock().show_promo = on;
    }

    /// Put chapters in line: those not saved or waiting already (one that didn't save is tried
    /// again). How many were added.
    pub fn add(&self, series: i64, title: &str, chapters: &[Chapter]) -> usize {
        self.add_as(series, title, chapters, false)
    }

    /// Put chapters in line for Auto downloads: deleted by it once read.
    pub fn add_auto(&self, series: i64, title: &str, chapters: &[Chapter]) -> usize {
        self.add_as(series, title, chapters, true)
    }

    fn add_as(&self, series: i64, title: &str, chapters: &[Chapter], auto: bool) -> usize {
        let mut g = self.sh.lock();
        let mut n = 0;
        // Asked for by hand, one Auto downloads holds becomes the owner's: it only deletes its own.
        let mut owned = Vec::new();
        let mut line = false;
        for c in chapters {
            if let Some(m) = g.saved.get_mut(&c.id) {
                if !auto && m.auto {
                    m.auto = false;
                    owned.push(m.clone());
                }
                continue;
            }
            match g.queue.iter_mut().find(|i| i.chapter.id == c.id) {
                Some(i) => {
                    if !auto && i.auto {
                        i.auto = false;
                        line = true;
                    }
                    if i.failed.take().is_some() {
                        n += 1;
                    }
                }
                None => {
                    g.queue.push(Item { series, title: title.to_string(), chapter: c.clone(), asked: false, failed: None, auto });
                    n += 1;
                }
            }
        }
        if n > 0 {
            g.rest_until = None;
        }
        drop(g);
        if !owned.is_empty() {
            let data = self.sh.data.clone();
            let _ = std::thread::Builder::new().name("leaf-owned".into()).spawn(move || {
                for m in owned {
                    let file = chapter_dir(&data, m.chapter.id).join("manifest.json");
                    if file.is_file() {
                        let _ = write_atomic(&file, &serde_json::to_vec(&m).unwrap_or_default());
                    }
                }
            });
        }
        if n > 0 || line {
            self.changed();
        }
        n
    }

    /// Try again the chapters that didn't save (all of them when `ids` is empty).
    pub fn retry(&self, ids: &[i64]) {
        let mut g = self.sh.lock();
        for i in g.queue.iter_mut().filter(|i| ids.is_empty() || ids.contains(&i.chapter.id)) {
            i.failed = None;
        }
        g.rest_until = None;
        drop(g);
        self.changed();
    }

    /// Remove these chapters from this phone (and from the line): (how many, bytes freed). The
    /// folders go on a thread.
    pub fn delete(&self, ids: &[i64]) -> (usize, u64) {
        let mut g = self.sh.lock();
        let (mut n, mut bytes) = (0, 0);
        for id in ids {
            if let Some(m) = g.saved.remove(id) {
                n += 1;
                bytes += m.bytes;
            } else if g.queue.iter().any(|i| i.chapter.id == *id) {
                n += 1;
            }
        }
        g.queue.retain(|i| !ids.contains(&i.chapter.id));
        drop(g);
        // Moved aside now (a rename each), deleted on a thread: one saved again meanwhile starts
        // afresh rather than in a folder being emptied.
        for id in ids {
            discard(&self.sh.data, &chapter_dir(&self.sh.data, *id));
        }
        crate::wake::wake();
        self.changed();
        (n, bytes)
    }

    /// Stop every download not finished yet: the line emptied, half-saved folders removed (the
    /// worker drops the chapter it is on at its next page). How many were stopped.
    pub fn cancel_all(&self) -> usize {
        let ids: Vec<i64> = self.sh.lock().queue.iter().map(|i| i.chapter.id).collect();
        self.delete(&ids).0
    }

    /// The line changed: kept on disk, the worker told.
    fn changed(&self) {
        persist(&self.sh);
        self.sh.cv.notify_all();
        crate::wake::wake();
    }

    /// The folder was read: Downloads can show what it holds.
    pub fn scanned(&self) -> bool {
        self.sh.lock().scanned
    }

    pub fn state(&self, chapter: i64) -> Kept {
        let g = self.sh.lock();
        if g.saved.contains_key(&chapter) {
            return Kept::Saved;
        }
        match g.queue.iter().find(|i| i.chapter.id == chapter) {
            None => Kept::None,
            Some(i) => match (&i.failed, g.now) {
                (Some(why), _) => Kept::Failed(why.clone()),
                (None, Some((id, done, all))) if id == chapter && all > 0 => Kept::Saving(done, all),
                _ => Kept::Waiting,
            },
        }
    }

    /// Auto downloads' chapters: saved, and in line (not failed).
    pub fn autos(&self) -> (Vec<Manifest>, Vec<Item>) {
        let g = self.sh.lock();
        (g.saved.values().filter(|m| m.auto).cloned().collect(), g.queue.iter().filter(|i| i.auto).cloned().collect())
    }

    /// Every chapter saved, for the size of one ([`crate::smart::chapter_bytes`]).
    pub fn all_saved(&self) -> Vec<Manifest> {
        self.sh.lock().saved.values().cloned().collect()
    }

    pub fn is_saved(&self, chapter: i64) -> bool {
        self.sh.lock().saved.contains_key(&chapter)
    }

    pub fn manifest(&self, chapter: i64) -> Option<Manifest> {
        self.sh.lock().saved.get(&chapter).cloned()
    }

    /// A series' saved chapters, oldest first.
    /// How many of a series' chapters are on this phone (no copies made: drawn every frame).
    pub fn saved_count(&self, series: i64) -> usize {
        self.sh.lock().saved.values().filter(|m| m.series == series).count()
    }

    pub fn saved_of(&self, series: i64) -> Vec<Manifest> {
        let mut out: Vec<Manifest> = self.sh.lock().saved.values().filter(|m| m.series == series).cloned().collect();
        out.sort_by(|a, b| a.chapter.number.total_cmp(&b.chapter.number));
        out
    }

    /// Downloads kept under series `old` are kept under `new` from now on (an id the server gave
    /// to another series: [`crate::known`]), in memory now and in their manifests on a thread.
    pub fn rekey(&self, old: i64, new: i64) {
        let mut g = self.sh.lock();
        let mut moved = 0;
        for m in g.saved.values_mut().filter(|m| m.series == old) {
            m.series = new;
            moved += 1;
        }
        for i in g.queue.iter_mut().filter(|i| i.series == old) {
            i.series = new;
            moved += 1;
        }
        drop(g);
        let data = self.sh.data.clone();
        let _ = std::thread::Builder::new().name("leaf-rekey".into()).spawn(move || {
            for d in std::fs::read_dir(data.join("offline")).into_iter().flatten().flatten() {
                let file = d.path().join("manifest.json");
                if let Some(mut m) = std::fs::read(&file).ok().and_then(|b| serde_json::from_slice::<Manifest>(&b).ok())
                    && m.series == old
                {
                    m.series = new;
                    let _ = write_atomic(&file, &serde_json::to_vec(&m).unwrap_or_default());
                }
            }
        });
        if moved > 0 {
            self.changed();
        }
    }

    /// The series' chapters as the server lists them now. After a move to another source its
    /// chapters have new ids: a download or a chapter in line whose id the list no longer has is
    /// kept under the chapter of the same number (in memory now, its folder and manifest on a
    /// thread), so the series page finds it and the line can still save it. How many moved.
    pub fn follow(&self, d: &SeriesDetail) -> usize {
        let series = d.series.id;
        let listed: std::collections::HashSet<i64> = d.chapters.iter().map(|c| c.id).collect();
        let mut g = self.sh.lock();
        if g.now.is_some_and(|(id, _, _)| !listed.contains(&id) && g.queue.iter().any(|i| i.chapter.id == id && i.series == series)) {
            // The worker is on one of them: next time.
            return 0;
        }
        let mut taken: std::collections::HashSet<i64> = g.saved.keys().copied().chain(g.queue.iter().map(|i| i.chapter.id)).collect();
        let to = |old: &Chapter, taken: &mut std::collections::HashSet<i64>| {
            let c = d.chapters.iter().find(|c| c.number == old.number && !taken.contains(&c.id))?;
            taken.insert(c.id);
            Some(c.clone())
        };
        let mut moved = Vec::new();
        let stale: Vec<i64> = g.saved.values().filter(|m| m.series == series && !listed.contains(&m.chapter.id)).map(|m| m.chapter.id).collect();
        for old in stale {
            let Some(mut m) = g.saved.remove(&old) else { continue };
            match to(&m.chapter, &mut taken) {
                Some(c) => {
                    m.chapter = Chapter { pages: m.pages, downloaded: false, read: m.chapter.read || c.read, ..c };
                    moved.push((old, m.clone()));
                    g.saved.insert(m.chapter.id, m);
                }
                None => {
                    g.saved.insert(old, m);
                }
            }
        }
        let mut half = Vec::new();
        for i in g.queue.iter_mut().filter(|i| i.series == series && !listed.contains(&i.chapter.id)) {
            if let Some(c) = to(&i.chapter, &mut taken) {
                half.push(i.chapter.id);
                *i = Item { chapter: c, asked: false, failed: None, ..i.clone() };
            }
        }
        drop(g);
        // A half-saved folder starts afresh under the new id (another scan's pages).
        for old in &half {
            discard(&self.sh.data, &chapter_dir(&self.sh.data, *old));
        }
        let n = moved.len() + half.len();
        if !moved.is_empty() {
            let sh = self.sh.clone();
            let _ = std::thread::Builder::new().name("leaf-follow".into()).spawn(move || {
                for (old, m) in moved {
                    let (from, to) = (chapter_dir(&sh.data, old), chapter_dir(&sh.data, m.chapter.id));
                    discard(&sh.data, &to);
                    if std::fs::rename(&from, &to).is_ok() {
                        let _ = write_atomic(&to.join("manifest.json"), &serde_json::to_vec(&m).unwrap_or_default());
                    }
                    // Deleted meanwhile: gone.
                    if !sh.lock().saved.contains_key(&m.chapter.id) {
                        discard(&sh.data, &to);
                    }
                }
            });
        }
        if n > 0 {
            self.changed();
        }
        n
    }

    /// Every series with a chapter on this phone or in the line.
    pub fn series_ids(&self) -> std::collections::HashSet<i64> {
        let g = self.sh.lock();
        g.saved.values().map(|m| m.series).chain(g.queue.iter().map(|i| i.series)).collect()
    }

    /// Every saved chapter's (id, series), for choosing what to delete.
    pub fn saved_ids(&self) -> Vec<(i64, i64)> {
        self.sh.lock().saved.values().map(|m| (m.chapter.id, m.series)).collect()
    }

    /// Downloads, per series: the one saved to last first.
    pub fn groups(&self) -> Vec<Group> {
        let g = self.sh.lock();
        let mut by: HashMap<i64, Group> = HashMap::new();
        for m in g.saved.values() {
            let e = by.entry(m.series).or_insert_with(|| Group { series: m.series, title: m.title.clone(), chapters: 0, bytes: 0, newest: f64::MIN, saved_at: 0 });
            e.chapters += 1;
            e.bytes += m.bytes;
            e.newest = e.newest.max(m.chapter.number);
            if m.saved_at >= e.saved_at {
                e.saved_at = m.saved_at;
                e.title = m.title.clone();
            }
        }
        let mut out: Vec<Group> = by.into_values().collect();
        out.sort_by_key(|g| (std::cmp::Reverse(g.saved_at), g.series));
        out
    }

    /// What the line is doing.
    pub fn running(&self) -> Running {
        let g = self.sh.lock();
        let now = g.now.and_then(|(id, done, all)| g.queue.iter().find(|i| i.chapter.id == id).map(|i| (i.title.clone(), i.chapter.number, done, all)));
        Running { now, waiting: g.queue.iter().filter(|i| i.failed.is_none()).count(), failed: g.queue.iter().filter(|i| i.failed.is_some()).count() }
    }

    /// Chapters that didn't save, for Retry.
    pub fn failed_ids(&self) -> Vec<i64> {
        self.sh.lock().queue.iter().filter(|i| i.failed.is_some()).map(|i| i.chapter.id).collect()
    }

    /// Screenshots: chapters shown as saved, without a page.
    pub fn shot_saved(&self, list: Vec<Manifest>) {
        let mut g = self.sh.lock();
        g.scanned = true;
        for m in list {
            g.saved.insert(m.chapter.id, m);
        }
    }

    /// Screenshots: chapters shown in line, the first being saved (`done` of `all` pages).
    pub fn shot_line(&self, items: Vec<Item>, done: u32, all: u32) {
        let mut g = self.sh.lock();
        g.now = items.first().map(|i| (i.chapter.id, done, all));
        g.queue = items;
    }

    /// Wait until the line has nothing left it can do (all saved, or failed), at most `secs`:
    /// whether it got there. The night job holds its time open for it.
    pub fn wait_idle(&self, secs: f32) -> bool {
        let until = std::time::Instant::now() + Duration::from_secs_f32(secs);
        let nap = Duration::from_millis(if secs > 10.0 { 250 } else { 5 });
        while std::time::Instant::now() < until {
            {
                let g = self.sh.lock();
                if g.scanned && g.now.is_none() && g.queue.iter().all(|i| i.failed.is_some() || (g.wifi_wait && i.auto)) {
                    return true;
                }
            }
            std::thread::sleep(nap);
        }
        false
    }
}

/// A series' page from what is saved alone (no server): its saved chapters, oldest first, under
/// `series` when the library knows it.
pub fn saved_detail(series: Option<Series>, saved: &[Manifest]) -> Option<SeriesDetail> {
    let first = saved.first()?;
    let latest = saved.iter().map(|m| m.chapter.number).fold(f64::MIN, f64::max);
    let series = series.unwrap_or_else(|| Series {
        id: first.series,
        title: first.title.clone(),
        author: None,
        source: String::new(),
        status: "unknown".into(),
        chapters: saved.len() as u32,
        read_upto: None,
        unread: saved.iter().filter(|m| !m.chapter.read).count() as u32,
        latest: Some(latest),
        gaps: Vec::new(),
        updated_at: 0,
        note: None,
        bell: false,
        added_at: 0,
        last_read_at: 0,
        shelf: None,
    });
    let chapters = saved.iter().map(|m| Chapter { pages: m.pages, ..m.chapter.clone() }).collect();
    Some(SeriesDetail { series: Series { gaps: Vec::new(), ..series }, description: None, chapters })
}

/// Keep the line on disk, on a thread: writes land in the order they were asked.
fn persist(sh: &Arc<Shared>) {
    let (list, seq) = {
        let mut g = sh.lock();
        g.queue_seq += 1;
        (g.queue.clone(), g.queue_seq)
    };
    let sh = sh.clone();
    let _ = std::thread::Builder::new().name("leaf-line".into()).spawn(move || {
        let mut written = sh.written.lock().unwrap_or_else(|e| e.into_inner());
        if *written > seq {
            return;
        }
        let file = queue_file(&sh.data);
        let _ = if list.is_empty() { std::fs::remove_file(&file).or(Ok(())) } else { write_atomic(&file, &serde_json::to_vec(&list).unwrap_or_default()) };
        *written = seq;
    });
}

/// What `offline/` holds: the finished chapters, and the line. Folders neither finished nor in
/// line (a download removed while it was being saved) are removed.
fn scan(data: &Path) -> (HashMap<i64, Manifest>, Vec<Item>) {
    let queue: Vec<Item> = std::fs::read(queue_file(data)).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
    let mut saved = HashMap::new();
    for d in std::fs::read_dir(data.join("offline")).into_iter().flatten().flatten() {
        let Some(id) = d.file_name().to_str().and_then(|n| n.parse::<i64>().ok()) else { continue };
        match std::fs::read(d.path().join("manifest.json")).ok().and_then(|b| serde_json::from_slice::<Manifest>(&b).ok()) {
            Some(m) => {
                saved.insert(id, m);
            }
            None if !queue.iter().any(|i| i.chapter.id == id) => {
                let _ = std::fs::remove_dir_all(d.path());
            }
            None => {}
        }
    }
    (saved, queue)
}

/// How a chapter's save ended.
enum End {
    Saved(Manifest),
    /// The server couldn't be reached: the chapter stays in line.
    Offline,
    Failed(String),
    /// Removed from the line meanwhile.
    Gone,
    /// An Auto downloads chapter, and the phone went onto mobile data: it waits in line.
    Held,
}

fn worker(sh: &Arc<Shared>) {
    let (saved, disk) = scan(&sh.data);
    {
        let mut g = sh.lock();
        // Chapters added before the folder was read go behind the ones from before.
        let mine = std::mem::take(&mut g.queue);
        g.queue = disk.into_iter().filter(|i| !saved.contains_key(&i.chapter.id)).collect();
        for i in mine {
            if !saved.contains_key(&i.chapter.id) && !g.queue.iter().any(|q| q.chapter.id == i.chapter.id) {
                g.queue.push(i);
            }
        }
        // Deleted before the folder was read: none here yet, so only those found are kept.
        g.saved = saved;
        g.scanned = true;
    }
    crate::wake::wake();
    let client = Client::new();
    loop {
        let (item, server, promo, timing) = {
            let mut g = sh.lock();
            loop {
                let resting = g.rest_until.is_some_and(|t| std::time::Instant::now() < t);
                if let (Some(s), false) = (&g.server, resting)
                    && let Some(i) = g.queue.iter().find(|i| i.failed.is_none() && !(g.wifi_wait && i.auto))
                {
                    break (i.clone(), s.clone(), g.show_promo, g.timing);
                }
                g = match g.rest_until.filter(|_| resting) {
                    Some(t) => sh.cv.wait_timeout(g, t.saturating_duration_since(std::time::Instant::now())).unwrap_or_else(|e| e.into_inner()).0,
                    None => sh.cv.wait(g).unwrap_or_else(|e| e.into_inner()),
                };
            }
        };
        let id = item.chapter.id;
        sh.lock().now = Some((id, 0, 0));
        crate::wake::wake();
        let end = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| save(sh, &client, &server, &item, promo, &timing))).unwrap_or_else(|_| End::Failed("Something went wrong saving it".into()));
        let mut owned = None;
        {
            let mut g = sh.lock();
            g.now = None;
            match end {
                End::Saved(mut m) => {
                    if let Some(i) = g.queue.iter().find(|i| i.chapter.id == id) {
                        // Asked for by hand while Auto downloads was saving it: the owner's now.
                        if m.auto && !i.auto {
                            m.auto = false;
                            owned = Some(m.clone());
                        }
                        g.queue.retain(|i| i.chapter.id != id);
                        g.saved.insert(id, m);
                    } else {
                        discard(&sh.data, &chapter_dir(&sh.data, id));
                    }
                }
                End::Offline => g.rest_until = Some(std::time::Instant::now() + timing.rest),
                End::Failed(why) => {
                    if let Some(i) = g.queue.iter_mut().find(|i| i.chapter.id == id) {
                        i.failed = Some(why);
                    }
                }
                End::Gone => discard(&sh.data, &chapter_dir(&sh.data, id)),
                // Taken up where it stopped once on Wi-Fi.
                End::Held => {}
            }
        }
        if let Some(m) = owned {
            let _ = write_atomic(&chapter_dir(&sh.data, id).join("manifest.json"), &serde_json::to_vec(&m).unwrap_or_default());
        }
        persist(sh);
        crate::wake::wake();
        // A breath between chapters; a change to the line ends it early only by its own notify.
        let g = sh.lock();
        drop(sh.cv.wait_timeout(g, timing.between));
    }
}

fn in_line(sh: &Shared, id: i64) -> bool {
    sh.lock().queue.iter().any(|i| i.chapter.id == id)
}

/// An Auto downloads chapter while only Wi-Fi will do and the phone is on mobile data.
fn held(sh: &Shared, id: i64) -> bool {
    let g = sh.lock();
    g.wifi_wait && g.queue.iter().any(|i| i.chapter.id == id && i.auto)
}

fn words(f: Fail) -> String {
    match f {
        Fail::Answer(404, _) => "Your server doesn't have this chapter any more".into(),
        f => f.words("your server"),
    }
}

/// Put the chapter, and the next few in line, in the server's own download line.
fn ask_server(sh: &Arc<Shared>, client: &Client, s: &Server, id: i64) -> Result<(), Fail> {
    let ids: Vec<i64> = {
        let g = sh.lock();
        let mut ids = vec![id];
        ids.extend(g.queue.iter().filter(|i| i.chapter.id != id && !i.asked && i.failed.is_none()).take(AHEAD).map(|i| i.chapter.id));
        ids
    };
    let body = serde_json::to_string(&DownloadIds { ids: ids.clone() }).map_err(|_| Fail::Garbled)?;
    client.post(s, "/v1/downloads", body)?;
    let mut g = sh.lock();
    for i in g.queue.iter_mut().filter(|i| ids.contains(&i.chapter.id)) {
        i.asked = true;
    }
    drop(g);
    persist(sh);
    Ok(())
}

fn progress(sh: &Shared, id: i64, done: u32, all: u32) {
    sh.lock().now = Some((id, done, all));
    crate::wake::wake();
}

/// Save one chapter: once the server has it, its length, then each page not saved yet.
fn save(sh: &Arc<Shared>, client: &Client, s: &Server, item: &Item, promo: bool, timing: &Timing) -> End {
    let id = item.chapter.id;
    let dir = chapter_dir(&sh.data, id);
    // The server keeps it first, so its pages come from the server's disk.
    let since = std::time::Instant::now();
    let mut asked = item.asked;
    // The last answer: while nothing changed the server says only that.
    let mut kept: Option<Vec<u8>> = None;
    let chapter = loop {
        if !in_line(sh, id) {
            return End::Gone;
        }
        let d = match client.get_since(s, &format!("/v1/series/{}", item.series), kept.as_deref()).and_then(|b| {
            let d = serde_json::from_slice::<SeriesDetail>(&b).map_err(|_| Fail::Garbled);
            kept = Some(b);
            d
        }) {
            Ok(d) => d,
            Err(Fail::Unreachable) => return End::Offline,
            Err(f) => return End::Failed(words(f)),
        };
        let Some(c) = d.chapters.into_iter().find(|c| c.id == id) else { return End::Failed("Your server doesn't list this chapter any more".into()) };
        if c.downloaded {
            break c;
        }
        if !asked {
            match ask_server(sh, client, s, id) {
                Ok(()) => asked = true,
                Err(Fail::Unreachable) => return End::Offline,
                Err(f) => return End::Failed(words(f)),
            }
        }
        if since.elapsed() >= timing.give_up {
            return End::Failed("Your server couldn't get this chapter yet".into());
        }
        let g = sh.lock();
        drop(sh.cv.wait_timeout(g, timing.poll));
    };
    let all = match client.json::<Pages>(s, &format!("/v1/chapters/{id}/pages")) {
        Ok(p) => p.count,
        Err(Fail::Unreachable) => return End::Offline,
        Err(f) => return End::Failed(words(f)),
    };
    if std::fs::create_dir_all(&dir).is_err() {
        return End::Failed("This phone couldn't keep it".into());
    }
    let cache = crate::images::chapter_dir(&sh.data, id);
    let mut skipped = Vec::new();
    for n in 0..all {
        if !in_line(sh, id) {
            return End::Gone;
        }
        if held(sh, id) {
            return End::Held;
        }
        progress(sh, id, n, all);
        let (file, mark) = (dir.join(n.to_string()), dir.join(format!("{n}.skip")));
        // Left out already, or hidden by hand on this phone while reading (`cache/<chapter>/<n>.skip`).
        if mark.is_file() || (!promo && cache.join(format!("{n}.skip")).is_file() && std::fs::write(&mark, b"").is_ok()) {
            skipped.push(n);
            continue;
        }
        if std::fs::metadata(&file).is_ok_and(|m| m.len() > 0) {
            continue;
        }
        // Read lately: the page cache has it already.
        if let Ok(b) = std::fs::read(cache.join(n.to_string()))
            && !b.is_empty()
            && !crate::images::blank(&b)
        {
            if write_atomic(&file, &b).is_err() {
                return End::Failed("This phone couldn't keep it".into());
            }
            continue;
        }
        let path = format!("/v1/chapters/{id}/pages/{n}{}", if promo { "?promo=1" } else { "" });
        let mut tries = 0;
        loop {
            match client.get_page(s, &path) {
                // A page sent blank (zeros) is not a page: nothing saved, the chapter failed.
                Ok(Some(b)) if crate::images::blank(&b) => return End::Failed(format!("Page {} came blank from its source", n + 1)),
                Ok(Some(b)) => {
                    if write_atomic(&file, &b).is_err() {
                        return End::Failed("This phone couldn't keep it".into());
                    }
                    break;
                }
                // A scanlator's promo page: left out, as the reader leaves it out.
                Ok(None) => {
                    let _ = std::fs::write(&mark, b"");
                    skipped.push(n);
                    break;
                }
                Err(Fail::Unreachable) => return End::Offline,
                Err(_) if tries < 2 => {
                    tries += 1;
                    let g = sh.lock();
                    drop(sh.cv.wait_timeout(g, timing.between));
                }
                Err(f) => return End::Failed(words(f)),
            }
        }
    }
    progress(sh, id, all, all);
    // Every page is there: a folder deleted while the chapter was saving (and the chapter asked
    // for again) must not be called whole.
    if !(0..all).all(|n| skipped.contains(&n) || std::fs::metadata(dir.join(n.to_string())).is_ok_and(|m| m.len() > 0)) {
        return End::Failed("Some pages went missing while saving".into());
    }
    let bytes = std::fs::read_dir(&dir).into_iter().flatten().flatten().filter_map(|f| f.metadata().ok()).map(|m| m.len()).sum();
    let m = Manifest { series: item.series, title: item.title.clone(), chapter: Chapter { pages: all, downloaded: false, ..chapter }, pages: all, skipped, bytes, saved_at: now_ms(), auto: item.auto };
    match write_atomic(&dir.join("manifest.json"), &serde_json::to_vec(&m).unwrap_or_default()) {
        Ok(()) => End::Saved(m),
        Err(_) => End::Failed("This phone couldn't keep it".into()),
    }
}

#[cfg(test)]
pub fn quick() -> Timing {
    Timing { between: Duration::from_millis(5), poll: Duration::from_millis(20), give_up: Duration::from_secs(5), rest: Duration::from_millis(200) }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn chapter(id: i64) -> Chapter {
        Chapter { id, number: id as f64, name: String::new(), group: None, pages: 2, read: false, last_page: 0, downloaded: true, uploaded_at: 0, from: None }
    }

    fn scanned(data: &Path) -> Saver {
        let s = Saver::with_timing(data.to_path_buf(), quick());
        for _ in 0..1000 {
            if s.scanned() {
                return s;
            }
            std::thread::sleep(Duration::from_millis(5));
        }
        panic!("the folder was never read");
    }

    /// Auto downloads only ever delete their own. A chapter it holds, in line or saved, that the
    /// owner downloads by hand (Select → Download, Download all unread, the row's key) is the
    /// owner's from then on: the night run never deletes it.
    #[test]
    fn a_chapter_you_download_yourself_is_not_auto_downloads_to_delete() {
        let data = std::env::temp_dir().join(format!("leaf-offline-own-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&data);
        // Chapter 7 saved by Auto downloads, on disk.
        let dir = chapter_dir(&data, 7);
        std::fs::create_dir_all(&dir).unwrap();
        let m = Manifest { series: 1, title: "S".into(), chapter: chapter(7), pages: 2, skipped: vec![], bytes: 2, saved_at: 1, auto: true };
        std::fs::write(dir.join("manifest.json"), serde_json::to_vec(&m).unwrap()).unwrap();
        let saver = scanned(&data);
        // Chapter 8 put in line by Auto downloads, with no server to save it yet.
        assert_eq!(saver.add_auto(1, "S", &[chapter(8)]), 1);
        assert_eq!(saver.autos().0.len(), 1);
        assert_eq!(saver.autos().1.len(), 1);
        // The owner downloads both.
        assert_eq!(saver.add(1, "S", &[chapter(7), chapter(8)]), 0, "both on this phone or in line already");
        let (saved, queued) = saver.autos();
        assert!(saved.is_empty() && queued.is_empty(), "still Auto downloads' to delete: {saved:?} {queued:?}");
        // Kept so after a restart (the line and the manifest written on threads: once both landed).
        drop(saver);
        let mut again = None;
        for _ in 0..1000 {
            let q = std::fs::read_to_string(queue_file(&data)).unwrap_or_default();
            let m = std::fs::read(dir.join("manifest.json")).ok().and_then(|b| serde_json::from_slice::<Manifest>(&b).ok());
            if q.contains("\"auto\":false") && m.is_some_and(|m| !m.auto) {
                again = Some(scanned(&data));
                break;
            }
            std::thread::sleep(Duration::from_millis(5));
        }
        let s = again.expect("the owner's on disk");
        assert!(s.autos().0.is_empty() && s.autos().1.is_empty(), "Auto downloads' again after a restart");
        assert_eq!(s.state(8), Kept::Waiting);
        // Auto downloads asking again doesn't take them back.
        s.add_auto(1, "S", &[chapter(7), chapter(8)]);
        assert!(s.autos().0.is_empty() && s.autos().1.is_empty());
        let _ = std::fs::remove_dir_all(data);
    }

    /// After a move to another source the series' chapters have new ids. A download, and a chapter
    /// in line, whose id the server no longer lists follows the chapter of the same number: the
    /// series page finds it downloaded (no second copy offered), Read opens the phone's copy, and
    /// the line saves the new one rather than fail for good with "doesn't list this chapter".
    #[test]
    fn downloads_follow_their_chapters_to_new_ids_after_a_source_move() {
        let data = std::env::temp_dir().join(format!("leaf-offline-follow-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&data);
        let old = |id: i64, number: f64| Chapter { number, ..chapter(id) };
        for (id, number) in [(905, 5.0), (907, 7.0)] {
            let dir = chapter_dir(&data, id);
            std::fs::create_dir_all(&dir).unwrap();
            std::fs::write(dir.join("0"), b"page").unwrap();
            let m = Manifest { series: 1, title: "S".into(), chapter: old(id, number), pages: 1, skipped: vec![], bytes: 4, saved_at: 1, auto: false };
            std::fs::write(dir.join("manifest.json"), serde_json::to_vec(&m).unwrap()).unwrap();
        }
        let saver = scanned(&data);
        // Chapter 6 in line under its old id (no server yet).
        saver.add(1, "S", &[old(906, 6.0)]);
        // The new source lists 5 and 6 under new ids; chapter 7's old copy still fills its place.
        let new = |id: i64, number: f64| Chapter { number, ..chapter(id) };
        let d = SeriesDetail {
            series: Series { id: 1, title: "S".into(), author: None, source: "New".into(), status: "ongoing".into(), chapters: 3, read_upto: None, unread: 3, latest: Some(7.0), gaps: vec![], updated_at: 0, note: None, bell: false, added_at: 0, last_read_at: 0, shelf: None },
            description: None,
            chapters: vec![new(1005, 5.0), new(1006, 6.0), old(907, 7.0)],
        };
        assert_eq!(saver.follow(&d), 2);
        assert_eq!((saver.state(1005), saver.state(905)), (Kept::Saved, Kept::None), "the download is under the new id");
        assert_eq!((saver.state(1006), saver.state(906)), (Kept::Waiting, Kept::None), "in line under the new id");
        assert_eq!(saver.state(907), Kept::Saved, "a chapter still listed stays");
        assert_eq!(saver.follow(&d), 0, "once");
        // On disk too: after a restart it is still the new chapter's.
        let mut found = false;
        for _ in 0..1000 {
            if std::fs::read(chapter_dir(&data, 1005).join("manifest.json")).ok().and_then(|b| serde_json::from_slice::<Manifest>(&b).ok()).is_some_and(|m| m.chapter.id == 1005) {
                found = true;
                break;
            }
            std::thread::sleep(Duration::from_millis(5));
        }
        assert!(found, "the folder and its manifest moved");
        assert!(chapter_dir(&data, 1005).join("0").is_file() && !chapter_dir(&data, 905).exists());
        let _ = std::fs::remove_dir_all(data);
    }

}
