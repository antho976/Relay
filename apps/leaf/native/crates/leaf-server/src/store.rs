//! leaf-server's own record: the series you follow (each pinned to one Suwayomi manga, which the
//! autopilot may change), what the autopilot did, and a few timestamps. Everything about chapters
//! and reading lives in Suwayomi.

use std::path::Path;

use rusqlite::{Connection, OptionalExtension, params};

pub struct Store {
    db: Connection,
}

/// The store behind its one lock. A thread that asks for it while it holds it already panics
/// rather than waiting for itself for good: `watch::guard` logs that, the watch tells it, and the
/// other threads go on (2026-11-28: one such wait froze every request on the live server).
pub struct Shared {
    m: std::sync::Mutex<Store>,
    /// The thread holding it now (0: none), by [`thread_mark`].
    owner: std::sync::atomic::AtomicU64,
}

/// The store, held. Lets go when dropped.
pub struct Held<'a> {
    owner: &'a std::sync::atomic::AtomicU64,
    g: std::sync::MutexGuard<'a, Store>,
}

/// A number for this thread, never 0 and never another live thread's.
fn thread_mark() -> u64 {
    use std::sync::atomic::{AtomicU64, Ordering};
    static NEXT: AtomicU64 = AtomicU64::new(1);
    thread_local! { static MARK: u64 = NEXT.fetch_add(1, Ordering::Relaxed); }
    MARK.with(|m| *m)
}

/// Page hashes kept (`promo.rs`): about 7 a chapter read, so a few years' reading.
pub const PAGE_HASHES_KEPT: usize = 20_000;

pub const HELD_TWICE: &str = "the store's lock was asked for by the thread already holding it";
/// What `Store::move_work` answers for a series unfollowed meanwhile, and only for that.
pub const NOT_FOLLOWED: &str = "the series is no longer followed";

impl Shared {
    pub fn new(s: Store) -> Shared {
        Shared { m: std::sync::Mutex::new(s), owner: Default::default() }
    }

    pub fn lock(&self) -> Held<'_> {
        use std::sync::atomic::Ordering;
        let me = thread_mark();
        if self.owner.load(Ordering::Acquire) == me {
            panic!("{HELD_TWICE}");
        }
        let g = self.m.lock().unwrap_or_else(|p| p.into_inner());
        self.owner.store(me, Ordering::Release);
        Held { owner: &self.owner, g }
    }
}

impl Drop for Held<'_> {
    fn drop(&mut self) {
        // Before the guard itself lets go (fields drop after this).
        self.owner.store(0, std::sync::atomic::Ordering::Release);
    }
}

impl std::ops::Deref for Held<'_> {
    type Target = Store;
    fn deref(&self) -> &Store {
        &self.g
    }
}

impl std::ops::DerefMut for Held<'_> {
    fn deref_mut(&mut self) -> &mut Store {
        &mut self.g
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct Work {
    pub id: i64,
    pub title: String,
    pub manga_id: i64,
    pub source: String,
    pub followed_at: i64,
    /// Failed refreshes in a row on the current source.
    pub fails: u32,
    pub checked_at: i64,
    /// When the autopilot last looked for a better source.
    pub compared_at: i64,
    /// The highest chapter number seen, to tell new chapters apart.
    pub latest: f64,
    pub updated_at: i64,
    pub note: Option<String>,
    /// New chapters are announced.
    pub bell: bool,
    /// The shelf chosen for it ("reading", "plan", "hold", "dropped", "done").
    pub shelf: Option<String>,
}

const SCHEMA: &str = "
CREATE TABLE IF NOT EXISTS work (
    id INTEGER PRIMARY KEY,
    title TEXT NOT NULL,
    manga_id INTEGER NOT NULL UNIQUE,
    source TEXT NOT NULL,
    followed_at INTEGER NOT NULL,
    fails INTEGER NOT NULL DEFAULT 0,
    checked_at INTEGER NOT NULL DEFAULT 0,
    compared_at INTEGER NOT NULL DEFAULT 0,
    latest REAL NOT NULL DEFAULT -1,
    updated_at INTEGER NOT NULL DEFAULT 0,
    note TEXT
);
CREATE TABLE IF NOT EXISTS event (
    id INTEGER PRIMARY KEY,
    at INTEGER NOT NULL,
    work_id INTEGER,
    kind TEXT NOT NULL,
    text TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS kv (k TEXT PRIMARY KEY, v TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS alias (work_id INTEGER NOT NULL, title TEXT NOT NULL, UNIQUE(work_id, title));
CREATE TABLE IF NOT EXISTS link (work_id INTEGER NOT NULL, manga_id INTEGER NOT NULL UNIQUE, source TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS arrival (work_id INTEGER NOT NULL, number REAL NOT NULL, at INTEGER NOT NULL, UNIQUE(work_id, number));
CREATE TABLE IF NOT EXISTS source_health (name TEXT PRIMARY KEY, ok_at INTEGER NOT NULL DEFAULT 0, err_at INTEGER NOT NULL DEFAULT 0, err TEXT);
CREATE TABLE IF NOT EXISTS dl_queue (seq INTEGER PRIMARY KEY, chapter_id INTEGER NOT NULL UNIQUE, source TEXT NOT NULL, at INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS rec_hidden (anilist_id INTEGER PRIMARY KEY, at INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS rec_tag (tag TEXT PRIMARY KEY, less INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS page_hash (chapter_id INTEGER NOT NULL, page INTEGER NOT NULL, hash INTEGER NOT NULL, source TEXT NOT NULL, at INTEGER NOT NULL, PRIMARY KEY (chapter_id, page));
CREATE TABLE IF NOT EXISTS page_hidden (chapter_id INTEGER NOT NULL, page INTEGER NOT NULL, hash INTEGER NOT NULL, at INTEGER NOT NULL, PRIMARY KEY (chapter_id, page));
CREATE TABLE IF NOT EXISTS novel (work_id INTEGER PRIMARY KEY, source TEXT NOT NULL, url TEXT NOT NULL, site_id TEXT NOT NULL DEFAULT '', title TEXT NOT NULL, author TEXT, status TEXT NOT NULL DEFAULT 'unknown', added_at INTEGER NOT NULL, listed_at INTEGER NOT NULL DEFAULT 0, place TEXT);
CREATE TABLE IF NOT EXISTS novel_chapter (work_id INTEGER NOT NULL, n INTEGER NOT NULL, key TEXT NOT NULL, name TEXT NOT NULL, url TEXT NOT NULL, read INTEGER NOT NULL DEFAULT 0, read_at INTEGER NOT NULL DEFAULT 0, kept INTEGER NOT NULL DEFAULT 0, wanted INTEGER NOT NULL DEFAULT 0, tries INTEGER NOT NULL DEFAULT 0, tried_at INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (work_id, n));
";

/// `kv` keys kept per series as `<prefix><id>`, gone with the series.
const PER_WORK: [&str; 12] = ["stars:", "status:", "paid:", "paid_at:", "hiatus:", "wt_new:", "al_sent:", "al_id:", "aliases_at:", "fail_since:", "watch:", "parked:"];

/// Puts a snapshot (`Store::snapshot`) in place of the live store at `live`, keeping the store
/// that was there beside it (`leaf.db.before-<ms>`). Run with leaf-server stopped
/// (`leaf-server restore <file>`). Answers what it put in place.
pub fn restore(snapshot: &Path, live: &Path, now: i64) -> Result<String, String> {
    let staged = live.with_extension("restoring");
    std::fs::copy(snapshot, &staged).map_err(|e| format!("{}: {e}", snapshot.display()))?;
    // Opened as the server opens it: a file that isn't a store (or is from a broken copy) stops here.
    let works = {
        let s = Store::open(&staged)?;
        let n = s.works().len();
        s.db.execute_batch("PRAGMA wal_checkpoint(TRUNCATE); PRAGMA journal_mode=DELETE;").map_err(|e| e.to_string())?;
        n
    };
    let aside = live.with_extension(format!("db.before-{now}"));
    // The server is stopped with no checkpoint (SIGTERM), so the store's last writes are in its
    // WAL, which SQLite reads only beside the file it belongs to: folded in first, and what is
    // left kept under the names that pair with the copy aside.
    if live.exists()
        && let Ok(db) = Connection::open(live)
    {
        let _ = db.execute_batch("PRAGMA wal_checkpoint(TRUNCATE);");
    }
    if live.exists() {
        std::fs::rename(live, &aside).map_err(|e| format!("{}: {e}", live.display()))?;
    }
    for ext in ["wal", "shm"] {
        let side = std::path::PathBuf::from(format!("{}-{ext}", live.display()));
        if side.exists() {
            let _ = std::fs::rename(&side, format!("{}-{ext}", aside.display()));
        }
    }
    let _ = std::fs::remove_file(staged.with_extension("restoring-wal"));
    let _ = std::fs::remove_file(staged.with_extension("restoring-shm"));
    std::fs::rename(&staged, live).map_err(|e| format!("{}: {e}", live.display()))?;
    Ok(format!("restored {works} series from {} (the store before is {})", snapshot.display(), aside.display()))
}

/// The `kv` key of the next work id ([`Store::add_work`]).
const WORK_NEXT_ID: &str = "work_next_id";

const WORK_COLS: &str = "id, title, manga_id, source, followed_at, fails, checked_at, compared_at, latest, updated_at, note, bell, shelf";

/// The first key past every key starting with `prefix` (keys compare byte by byte): its last
/// byte one up. None for an empty prefix, or one that ends past ASCII.
fn prefix_end(prefix: &str) -> Option<String> {
    let mut b = prefix.as_bytes().to_vec();
    let last = b.pop()?;
    if last >= 0x7f {
        return None;
    }
    b.push(last + 1);
    String::from_utf8(b).ok()
}

fn work_of(r: &rusqlite::Row) -> rusqlite::Result<Work> {
    Ok(Work {
        id: r.get(0)?,
        title: r.get(1)?,
        manga_id: r.get(2)?,
        source: r.get(3)?,
        followed_at: r.get(4)?,
        fails: r.get(5)?,
        checked_at: r.get(6)?,
        compared_at: r.get(7)?,
        latest: r.get(8)?,
        updated_at: r.get(9)?,
        note: r.get(10)?,
        bell: r.get::<_, i64>(11)? != 0,
        shelf: r.get(12)?,
    })
}

impl Store {
    pub fn open(path: &Path) -> Result<Store, String> {
        let db = Connection::open(path).map_err(|e| format!("{}: {e}", path.display()))?;
        Store::with(db)
    }

    #[cfg(test)]
    pub fn in_memory() -> Store {
        Store::with(Connection::open_in_memory().expect("sqlite in memory")).expect("the schema")
    }

    fn with(db: Connection) -> Result<Store, String> {
        db.execute_batch("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;").map_err(|e| e.to_string())?;
        db.execute_batch(SCHEMA).map_err(|e| e.to_string())?;
        // Added after the first deploy: a store from before has no bell column yet.
        let has_bell: bool = db.prepare("SELECT 1 FROM pragma_table_info('work') WHERE name = 'bell'").and_then(|mut s| s.exists([])).unwrap_or(false);
        if !has_bell {
            db.execute_batch("ALTER TABLE work ADD COLUMN bell INTEGER NOT NULL DEFAULT 0").map_err(|e| e.to_string())?;
        }
        let has_shelf: bool = db.prepare("SELECT 1 FROM pragma_table_info('work') WHERE name = 'shelf'").and_then(|mut s| s.exists([])).unwrap_or(false);
        if !has_shelf {
            db.execute_batch("ALTER TABLE work ADD COLUMN shelf TEXT").map_err(|e| e.to_string())?;
        }
        Ok(Store { db })
    }

    /// A whole, consistent copy of the store in one file (`VACUUM INTO`), safe to take while
    /// the server runs: the copy to restore from (`restore`).
    pub fn snapshot(&self, to: &Path) -> Result<(), String> {
        let _ = std::fs::remove_file(to);
        self.db.execute("VACUUM INTO ?1", [to.to_string_lossy()]).map(|_| ()).map_err(|e| format!("snapshot: {e}"))
    }

    /// The rows a backup must carry beside the series: everything kept in `kv` that the owner
    /// made (lists, stars, chapters read elsewhere, pairs that are not duplicates, the PC's
    /// settings), and the hidden picks and pages. Caches and timestamps are left out.
    pub fn owned_rows(&self) -> serde_json::Value {
        // Never the AniList token: a backup goes to the share sheet.
        const OWNED: [&str; 6] = ["lists", "stars:", "elsewhere:", "notdup:", "watch:", "disk_cap_gb"];
        let mut kv = serde_json::Map::new();
        if let Ok(mut st) = self.db.prepare_cached("SELECT k, v FROM kv ORDER BY k") {
            let rows = st.query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)));
            for (k, v) in rows.into_iter().flatten().flatten() {
                if OWNED.iter().any(|p| if p.ends_with(':') { k.starts_with(p) } else { k == *p }) {
                    kv.insert(k, serde_json::Value::String(v));
                }
            }
        }
        let ints = |sql: &str| -> Vec<serde_json::Value> {
            let Ok(mut st) = self.db.prepare(sql) else { return Vec::new() };
            let n = st.column_count();
            st.query_map([], |r| Ok((0..n).map(|i| r.get::<_, i64>(i).unwrap_or(0)).collect::<Vec<i64>>()))
                .map(|rows| rows.flatten().map(|v| serde_json::json!(v)).collect())
                .unwrap_or_default()
        };
        serde_json::json!({
            "kv": kv,
            "hidden_picks": ints("SELECT anilist_id, at FROM rec_hidden ORDER BY anilist_id"),
            "hidden_pages": ints("SELECT chapter_id, page, hash, at FROM page_hidden ORDER BY chapter_id, page"),
            "novels": self.novels().iter().map(|n| serde_json::json!({
                "series": n.work_id, "source": n.source, "url": n.url, "title": n.title, "place": n.place,
                "read": self.novel_chapters(n.work_id).iter().filter(|c| c.read).map(|c| c.key.clone()).collect::<Vec<_>>(),
            })).collect::<Vec<_>>(),
        })
    }

    pub fn works(&self) -> Vec<Work> {
        let mut st = self.db.prepare_cached(&format!("SELECT {WORK_COLS} FROM work ORDER BY updated_at DESC, id DESC")).expect("a statement");
        st.query_map([], work_of).expect("works").filter_map(Result::ok).collect()
    }

    pub fn work(&self, id: i64) -> Option<Work> {
        self.db.prepare_cached(&format!("SELECT {WORK_COLS} FROM work WHERE id = ?1")).ok()?.query_row([id], work_of).optional().ok()?
    }

    pub fn work_of_manga(&self, manga_id: i64) -> Option<Work> {
        self.db.prepare_cached(&format!("SELECT {WORK_COLS} FROM work WHERE manga_id = ?1")).ok()?.query_row([manga_id], work_of).optional().ok()?
    }

    /// The id the next work gets: never one a work had before. `work.id` is a plain `INTEGER
    /// PRIMARY KEY`, which SQLite hands out again once the newest work is removed, and the phone
    /// keeps covers and places by id: a reused id showed the old series' cover (2026-11-23). The
    /// high-water mark is kept in `kv` (`work_next_id`) and, for a store from before it, seeded
    /// from every id the store still names (works, events, links, aliases, arrivals).
    fn next_work_id(&self) -> i64 {
        let kept = self.get(WORK_NEXT_ID).and_then(|v| v.parse::<i64>().ok()).unwrap_or(1);
        let seen: i64 = self
            .db
            .query_row(
                "SELECT MAX(m) FROM (SELECT MAX(id) AS m FROM work UNION ALL SELECT MAX(work_id) FROM event UNION ALL SELECT MAX(work_id) FROM link
                 UNION ALL SELECT MAX(work_id) FROM alias UNION ALL SELECT MAX(work_id) FROM arrival)",
                [],
                |r| r.get::<_, Option<i64>>(0),
            )
            .ok()
            .flatten()
            .unwrap_or(0);
        kept.max(seen + 1).max(1)
    }

    pub fn add_work(&self, title: &str, manga_id: i64, source: &str, latest: f64, now: i64) -> Result<i64, String> {
        let id = self.next_work_id();
        self.db
            .execute(
                "INSERT INTO work (id, title, manga_id, source, followed_at, checked_at, compared_at, latest, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, ?5, ?5, ?6, ?5)",
                params![id, title, manga_id, source, now, latest],
            )
            .map_err(|e| e.to_string())?;
        self.set(WORK_NEXT_ID, &(id + 1).to_string());
        Ok(id)
    }

    pub fn remove_work(&self, id: i64) {
        let _ = self.db.execute("DELETE FROM work WHERE id = ?1", [id]);
        // What was kept about it alone goes with it (its id is never given again).
        for prefix in PER_WORK {
            let _ = self.db.execute("DELETE FROM kv WHERE k = ?1", [format!("{prefix}{id}")]);
        }
        let _ = self.db.execute("DELETE FROM alias WHERE work_id = ?1", [id]);
        let _ = self.db.execute("DELETE FROM link WHERE work_id = ?1", [id]);
        self.remove_novel(id);
    }

    /// The same work on another source, kept to fill the chapters the work's own source lacks.
    /// Nothing for a work unfollowed meanwhile, or for another work's own copy.
    pub fn add_link(&self, id: i64, manga_id: i64, source: &str) {
        let _ = self.db.execute(
            "INSERT INTO link (work_id, manga_id, source) SELECT ?1, ?2, ?3 WHERE EXISTS (SELECT 1 FROM work WHERE id = ?1) AND NOT EXISTS (SELECT 1 FROM work WHERE manga_id = ?2 AND id != ?1)
             ON CONFLICT(manga_id) DO UPDATE SET work_id = excluded.work_id, source = excluded.source",
            params![id, manga_id, source],
        );
    }

    pub fn remove_link(&self, manga_id: i64) {
        let _ = self.db.execute("DELETE FROM link WHERE manga_id = ?1", [manga_id]);
    }

    /// The linked copies' Suwayomi manga ids.
    pub fn links(&self, id: i64) -> Vec<i64> {
        let mut st = self.db.prepare_cached("SELECT manga_id FROM link WHERE work_id = ?1 ORDER BY rowid").expect("a statement");
        st.query_map([id], |r| r.get(0)).expect("links").filter_map(Result::ok).collect()
    }

    /// The work a manga belongs to, as its own copy or a linked one.
    pub fn work_of_any(&self, manga_id: i64) -> Option<Work> {
        if let Some(w) = self.work_of_manga(manga_id) {
            return Some(w);
        }
        let id: i64 = self.db.prepare_cached("SELECT work_id FROM link WHERE manga_id = ?1").ok()?.query_row([manga_id], |r| r.get(0)).optional().ok()??;
        self.work(id)
    }

    /// Other titles the work goes by on other sources.
    pub fn add_aliases(&self, id: i64, titles: &[String]) {
        for t in titles {
            let _ = self.db.execute("INSERT OR IGNORE INTO alias (work_id, title) VALUES (?1, ?2)", params![id, t]);
        }
    }

    pub fn aliases(&self, id: i64) -> Vec<String> {
        let mut st = self.db.prepare_cached("SELECT title FROM alias WHERE work_id = ?1 ORDER BY rowid").expect("a statement");
        st.query_map([id], |r| r.get(0)).expect("aliases").filter_map(Result::ok).collect()
    }

    /// Every series off its manga id (to minus its own id) and every linked copy dropped: a
    /// Suwayomi about to be rebuilt hands out ids anew (`rebuild.rs`).
    pub fn park_works(&self) {
        let _ = self.db.execute_batch("BEGIN; UPDATE work SET manga_id = -id; DELETE FROM link; COMMIT;");
    }

    pub fn move_work(&self, id: i64, manga_id: i64, source: &str, now: i64) -> Result<(), String> {
        match self.db.execute("UPDATE work SET manga_id = ?2, source = ?3, fails = 0, compared_at = ?4, note = NULL WHERE id = ?1", params![id, manga_id, source, now]) {
            Ok(0) => Err(NOT_FOLLOWED.into()),
            Ok(_) => Ok(()),
            Err(e) => Err(e.to_string()),
        }
    }

    /// The latest chapter raised without it counting as an update (chapters filled in, not new).
    pub fn raise_latest(&self, id: i64, latest: f64) {
        let _ = self.db.execute("UPDATE work SET latest = ?2 WHERE id = ?1 AND latest < ?2", params![id, latest]);
    }

    pub fn checked(&self, id: i64, ok: bool, latest: Option<f64>, now: i64) {
        let _ = if ok {
            self.db.execute("UPDATE work SET fails = 0, checked_at = ?2 WHERE id = ?1", params![id, now])
        } else {
            self.db.execute("UPDATE work SET fails = fails + 1, checked_at = ?2 WHERE id = ?1", params![id, now])
        };
        if let Some(l) = latest {
            let _ = self.db.execute("UPDATE work SET latest = ?2, updated_at = ?3 WHERE id = ?1 AND latest < ?2", params![id, l, now]);
        }
    }

    pub fn set_shelf(&self, id: i64, shelf: Option<&str>) {
        let _ = self.db.execute("UPDATE work SET shelf = ?2 WHERE id = ?1", params![id, shelf]);
    }

    /// Chapters that arrived for a work (its latest number grew), for the Updates list.
    pub fn add_arrivals(&self, id: i64, numbers: &[f64], at: i64) {
        for n in numbers {
            let _ = self.db.execute("INSERT OR IGNORE INTO arrival (work_id, number, at) VALUES (?1, ?2, ?3)", params![id, n, at]);
        }
        let _ = self.db.execute("DELETE FROM arrival WHERE at < ?1", [at - 60 * 86_400_000]);
    }

    /// (work, number, at) since `since`, newest first.
    pub fn arrivals_since(&self, since: i64) -> Vec<(i64, f64, i64)> {
        let mut st = self.db.prepare_cached("SELECT work_id, number, at FROM arrival WHERE at >= ?1 ORDER BY at DESC, number DESC LIMIT 1000").expect("a statement");
        st.query_map([since], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).expect("arrivals").filter_map(Result::ok).collect()
    }

    pub fn source_ok(&self, name: &str, at: i64) {
        let _ = self.db.execute("INSERT INTO source_health (name, ok_at) VALUES (?1, ?2) ON CONFLICT(name) DO UPDATE SET ok_at = excluded.ok_at", params![name, at]);
    }

    pub fn source_err(&self, name: &str, err: &str, at: i64) {
        let _ = self.db.execute(
            "INSERT INTO source_health (name, err_at, err) VALUES (?1, ?2, ?3) ON CONFLICT(name) DO UPDATE SET err_at = excluded.err_at, err = excluded.err",
            params![name, at, err],
        );
    }

    /// name → (last ok, last error time, last error).
    pub fn health(&self) -> Vec<(String, i64, i64, Option<String>)> {
        let mut st = self.db.prepare_cached("SELECT name, ok_at, err_at, err FROM source_health").expect("a statement");
        st.query_map([], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?))).expect("health").filter_map(Result::ok).collect()
    }

    pub fn set_bell(&self, id: i64, on: bool) {
        let _ = self.db.execute("UPDATE work SET bell = ?2 WHERE id = ?1", params![id, on as i64]);
    }

    /// Events after `since` (ms since the epoch), oldest first: what the phone has not shown yet.
    pub fn events_since(&self, since: i64) -> Vec<leaf_proto::Event> {
        let mut st = self.db.prepare_cached("SELECT at, work_id, kind, text FROM event WHERE at > ?1 ORDER BY id LIMIT 100").expect("a statement");
        st.query_map([since], |r| Ok(leaf_proto::Event { at: r.get(0)?, series: r.get(1)?, kind: r.get(2)?, text: r.get(3)? }))
            .expect("events")
            .filter_map(Result::ok)
            .collect()
    }

    pub fn compared(&self, id: i64, now: i64) {
        let _ = self.db.execute("UPDATE work SET compared_at = ?2 WHERE id = ?1", params![id, now]);
    }

    pub fn set_note(&self, id: i64, note: Option<&str>) {
        let _ = self.db.execute("UPDATE work SET note = ?2 WHERE id = ?1", params![id, note]);
    }

    /// An event, stamped after every one before it: the phone reads `?since=<the last at it saw>`,
    /// so one written late with an earlier moment (a check that took minutes) would be skipped.
    pub fn event(&self, at: i64, work: Option<i64>, kind: &str, text: &str) {
        let _ = self.db.execute(
            "INSERT INTO event (at, work_id, kind, text) VALUES (MAX(?1, ?5, COALESCE((SELECT MAX(at) FROM event), 0) + 1), ?2, ?3, ?4)",
            params![at, work, kind, text, crate::autopilot::now_ms()],
        );
        let _ = self.db.execute("DELETE FROM event WHERE id NOT IN (SELECT id FROM event ORDER BY id DESC LIMIT 500)", []);
    }

    pub fn events(&self, limit: u32) -> Vec<leaf_proto::Event> {
        let mut st = self.db.prepare_cached("SELECT at, work_id, kind, text FROM event ORDER BY id DESC LIMIT ?1").expect("a statement");
        st.query_map([limit], |r| Ok(leaf_proto::Event { at: r.get(0)?, series: r.get(1)?, kind: r.get(2)?, text: r.get(3)? }))
            .expect("events")
            .filter_map(Result::ok)
            .collect()
    }

    pub fn get(&self, k: &str) -> Option<String> {
        self.db.prepare_cached("SELECT v FROM kv WHERE k = ?1").ok()?.query_row([k], |r| r.get(0)).optional().ok()?
    }

    pub fn set(&self, k: &str, v: &str) {
        let _ = self.db.execute("INSERT INTO kv (k, v) VALUES (?1, ?2) ON CONFLICT(k) DO UPDATE SET v = excluded.v", params![k, v]);
    }

    pub fn del(&self, k: &str) {
        let _ = self.db.execute("DELETE FROM kv WHERE k = ?1", [k]);
    }

    /// Forgets every key starting with `prefix` whose rest is not in `keep`; answers how many
    /// went. One transaction.
    pub fn keep_only(&mut self, prefix: &str, keep: &std::collections::HashSet<String>) -> usize {
        let gone: Vec<String> = self.with_prefix(prefix).into_iter().map(|(k, _)| k).filter(|k| !keep.contains(&k[prefix.len()..])).collect();
        if gone.is_empty() {
            return 0;
        }
        let Ok(tx) = self.db.transaction() else { return 0 };
        for k in &gone {
            let _ = tx.execute("DELETE FROM kv WHERE k = ?1", [k]);
        }
        if tx.commit().is_err() {
            return 0;
        }
        gone.len()
    }

    /// Every (key, value) whose key starts with `prefix`: a range of the key's index, not a look
    /// at every row (a scan took 0.6 ms at 20,000 rows, and `/v1/library` asked once per series).
    pub fn with_prefix(&self, prefix: &str) -> Vec<(String, String)> {
        let row = |r: &rusqlite::Row| Ok((r.get(0)?, r.get(1)?));
        let Some(end) = prefix_end(prefix) else {
            let mut st = self.db.prepare_cached("SELECT k, v FROM kv WHERE substr(k, 1, length(?1)) = ?1 ORDER BY k").expect("a statement");
            return st.query_map([prefix], row).expect("kv").filter_map(Result::ok).collect();
        };
        let mut st = self.db.prepare_cached("SELECT k, v FROM kv WHERE k >= ?1 AND k < ?2 ORDER BY k").expect("a statement");
        st.query_map(params![prefix, end], row).expect("kv").filter_map(Result::ok).collect()
    }

    /// The linked copies with their sources.
    pub fn link_sources(&self, id: i64) -> Vec<(i64, String)> {
        let mut st = self.db.prepare_cached("SELECT manga_id, source FROM link WHERE work_id = ?1 ORDER BY rowid").expect("a statement");
        st.query_map([id], |r| Ok((r.get(0)?, r.get(1)?))).expect("links").filter_map(Result::ok).collect()
    }

    /// Chapters to hand to Suwayomi's downloader as their source's budget allows; one asked
    /// again keeps its place in line.
    pub fn queue_downloads(&self, chapters: &[(i64, String)], at: i64) {
        for (id, source) in chapters {
            let _ = self.db.execute("INSERT OR IGNORE INTO dl_queue (chapter_id, source, at) VALUES (?1, ?2, ?3)", params![id, source, at]);
        }
    }

    pub fn unqueue_downloads(&self, ids: &[i64]) {
        for id in ids {
            let _ = self.db.execute("DELETE FROM dl_queue WHERE chapter_id = ?1", [id]);
        }
    }

    /// (chapter, source), first asked first.
    pub fn queued_downloads(&self) -> Vec<(i64, String)> {
        let mut st = self.db.prepare_cached("SELECT chapter_id, source FROM dl_queue ORDER BY seq").expect("a statement");
        st.query_map([], |r| Ok((r.get(0)?, r.get(1)?))).expect("queue").filter_map(Result::ok).collect()
    }

    /// "Not interested": kept for good.
    pub fn hide_rec(&self, anilist_id: i64, at: i64) {
        let _ = self.db.execute("INSERT OR IGNORE INTO rec_hidden (anilist_id, at) VALUES (?1, ?2)", params![anilist_id, at]);
    }

    pub fn hidden_recs(&self) -> std::collections::HashSet<i64> {
        let mut st = self.db.prepare_cached("SELECT anilist_id FROM rec_hidden").expect("a statement");
        st.query_map([], |r| r.get(0)).expect("hidden").filter_map(Result::ok).collect()
    }

    /// Fewer recommendations with this tag (`less`), or as before.
    pub fn set_rec_tag(&self, tag: &str, less: bool) {
        let tag = tag.trim().to_lowercase();
        let _ = if less {
            self.db.execute("INSERT INTO rec_tag (tag, less) VALUES (?1, 1) ON CONFLICT(tag) DO UPDATE SET less = 1", [&tag])
        } else {
            self.db.execute("DELETE FROM rec_tag WHERE tag = ?1", [&tag])
        };
    }

    /// A page near a chapter's start or end, by its picture's hash (`promo.rs`), kept among the
    /// newest [`PAGE_HASHES_KEPT`] ([`Store::trim_page_hashes`]).
    pub fn add_page_hash(&self, chapter_id: i64, page: u32, hash: u64, source: &str, at: i64) {
        let _ = self.db.execute(
            "INSERT OR REPLACE INTO page_hash (chapter_id, page, hash, source, at) VALUES (?1, ?2, ?3, ?4, ?5)",
            params![chapter_id, page, hash as i64, source, at],
        );
    }

    /// Keeps the newest [`PAGE_HASHES_KEPT`] page hashes; answers how many went. A promo page
    /// let go of is learnt again after it shows in a few more chapters.
    pub fn trim_page_hashes(&self) -> usize {
        self.db
            .execute(
                "DELETE FROM page_hash WHERE rowid NOT IN (SELECT rowid FROM page_hash ORDER BY at DESC, rowid DESC LIMIT ?1)",
                [PAGE_HASHES_KEPT as i64],
            )
            .unwrap_or(0)
    }

    /// Every page hash kept: (chapter, page, hash).
    pub fn page_hashes(&self) -> Vec<(i64, u32, u64)> {
        let mut st = self.db.prepare_cached("SELECT chapter_id, page, hash FROM page_hash").expect("a statement");
        st.query_map([], |r| Ok((r.get(0)?, r.get(1)?, r.get::<_, i64>(2)? as u64))).expect("hashes").filter_map(Result::ok).collect()
    }

    /// A page the owner hid by hand, and the ones like it with it.
    pub fn hide_page(&self, chapter_id: i64, page: u32, hash: u64, at: i64) {
        let _ = self.db.execute("INSERT OR REPLACE INTO page_hidden (chapter_id, page, hash, at) VALUES (?1, ?2, ?3, ?4)", params![chapter_id, page, hash as i64, at]);
    }

    /// Undo one page hidden by hand, or (None) every one.
    pub fn unhide_page(&self, which: Option<(i64, u32)>) {
        let _ = match which {
            Some((c, p)) => self.db.execute("DELETE FROM page_hidden WHERE chapter_id = ?1 AND page = ?2", params![c, p]),
            None => self.db.execute("DELETE FROM page_hidden", []),
        };
    }

    /// The pages hidden by hand: (chapter, page, hash).
    pub fn hidden_pages(&self) -> Vec<(i64, u32, u64)> {
        let mut st = self.db.prepare_cached("SELECT chapter_id, page, hash FROM page_hidden").expect("a statement");
        st.query_map([], |r| Ok((r.get(0)?, r.get(1)?, r.get::<_, i64>(2)? as u64))).expect("hidden").filter_map(Result::ok).collect()
    }

    /// The tags marked "fewer like this", lower case.
    pub fn less_tags(&self) -> std::collections::HashSet<String> {
        let mut st = self.db.prepare_cached("SELECT tag FROM rec_tag WHERE less = 1").expect("a statement");
        st.query_map([], |r| r.get(0)).expect("tags").filter_map(Result::ok).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn marks_of_pages_gone_and_the_oldest_page_hashes_are_let_go() {
        let mut s = Store::in_memory();
        for k in ["a", "b", "c"] {
            s.set(&format!("sq:/d/{k}.webp"), "1");
        }
        s.set("stars:1", "4");
        let keep: std::collections::HashSet<String> = ["/d/b.webp".to_string()].into();
        assert_eq!(s.keep_only("sq:", &keep), 2);
        assert_eq!(s.with_prefix("sq:"), vec![("sq:/d/b.webp".to_string(), "1".to_string())]);
        assert_eq!(s.get("stars:1").as_deref(), Some("4"), "other keys stay");
        for i in 0..(PAGE_HASHES_KEPT as i64 + 3) {
            s.add_page_hash(i, 0, 9, "MangaDex", i);
        }
        assert_eq!(s.trim_page_hashes(), 3);
        let left = s.page_hashes();
        assert_eq!(left.len(), PAGE_HASHES_KEPT);
        assert!(!left.iter().any(|(c, _, _)| *c < 3), "the oldest went");
    }

    #[test]
    fn keys_by_prefix_come_from_a_range_of_the_index() {
        let s = Store::in_memory();
        for k in ["elsewhere:1", "elsewhere:22", "elsewhere;", "elsewhere", "elsewherf:1", "else", "pause:Asura", "zz:é"] {
            s.set(k, "v");
        }
        let keys = |p: &str| s.with_prefix(p).into_iter().map(|(k, _)| k).collect::<Vec<_>>();
        assert_eq!(keys("elsewhere:"), ["elsewhere:1", "elsewhere:22"]);
        assert_eq!(keys("elsewhere"), ["elsewhere", "elsewhere:1", "elsewhere:22", "elsewhere;"]);
        assert_eq!(keys("zz:é"), ["zz:é"], "past ASCII: the scan still answers");
        assert_eq!(keys("").len(), 8);
        assert_eq!(prefix_end("sq:").as_deref(), Some("sq;"));
        assert_eq!(prefix_end(""), None);
        let plan: String = s
            .db
            .prepare("EXPLAIN QUERY PLAN SELECT k, v FROM kv WHERE k >= ?1 AND k < ?2 ORDER BY k")
            .unwrap()
            .query_map(params!["sq:", "sq;"], |r| r.get::<_, String>(3))
            .unwrap()
            .filter_map(Result::ok)
            .collect();
        assert!(plan.contains("SEARCH") && plan.contains("(k>? AND k<?)"), "{plan}");
    }

    #[test]
    fn the_lock_asked_for_twice_on_one_thread_panics_and_other_threads_wait_their_turn() {
        let shared = std::sync::Arc::new(Shared::new(Store::in_memory()));
        let held = shared.lock();
        let twice = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
            let _again = shared.lock();
        }));
        let words = twice.expect_err("asked twice: a panic, not a wait for good");
        assert_eq!(words.downcast_ref::<String>().map(String::as_str), Some(HELD_TWICE));
        held.set("k", "1");
        // Another thread waits until it is let go, then has it.
        let (tx, rx) = std::sync::mpsc::channel();
        let other = shared.clone();
        let t = std::thread::spawn(move || {
            let v = other.lock().get("k");
            tx.send(v).unwrap();
        });
        assert!(rx.try_recv().is_err(), "still held here");
        drop(held);
        assert_eq!(rx.recv().unwrap().as_deref(), Some("1"));
        t.join().unwrap();
        // Let go, it can be taken again on this thread, and the panic left it usable.
        assert_eq!(shared.lock().get("k").as_deref(), Some("1"));
    }

    #[test]
    fn a_nightly_store_restores_with_everything_the_owner_made() {
        let dir = std::env::temp_dir().join(format!("leaf-restore-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let live = dir.join("leaf.db");
        let snap = dir.join("leaf-store-1.db");
        {
            let s = Store::open(&live).unwrap();
            let a = s.add_work("Nano Machine", 10, "A", 3.0, 1).unwrap();
            s.add_work("Omniscient Reader", 11, "B", 5.0, 1).unwrap();
            s.set("lists", r#"[{"id":1,"name":"Next","series":[2]}]"#);
            s.set(&format!("stars:{a}"), "5");
            s.set("elsewhere:77", "B");
            s.set("anilist_token", "secret");
            s.set("pass_at", "123");
            s.hide_rec(42, 9);
            s.hide_page(77, 3, 0xABCD, 9);
            let owned = s.owned_rows();
            assert_eq!(owned["kv"]["lists"], r#"[{"id":1,"name":"Next","series":[2]}]"#);
            assert_eq!(owned["kv"][format!("stars:{a}")], "5");
            assert!(owned["kv"].get("anilist_token").is_none(), "a backup is shared: never the token");
            assert!(owned["kv"].get("pass_at").is_none(), "timestamps are not the owner's");
            assert_eq!(owned["hidden_picks"][0][0], 42);
            assert_eq!(owned["hidden_pages"][0], serde_json::json!([77, 3, 0xABCD, 9]));
            s.snapshot(&snap).unwrap();
            // The live store goes on changing after the copy.
            s.remove_work(a);
            assert!(s.get(&format!("stars:{a}")).is_none(), "what was kept about a removed series goes with it");
        }
        let words = restore(&snap, &live, 500).unwrap();
        assert!(words.contains("restored 2 series"), "{words}");
        let s = Store::open(&live).unwrap();
        assert_eq!(s.works().len(), 2);
        assert_eq!(s.get("stars:1").as_deref(), Some("5"));
        assert_eq!(s.get("elsewhere:77").as_deref(), Some("B"));
        assert!(dir.join("leaf.db.before-500").exists(), "the store before is kept beside it");
        assert!(restore(&dir.join("nothing.db"), &live, 600).is_err());
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn the_store_kept_aside_by_a_restore_has_its_last_writes() {
        // A server stopped by SIGTERM never checkpoints: its last writes were in leaf.db-wal,
        // renamed where SQLite never looks, so the copy kept aside lacked them (review 2026-11-28, N5).
        let dir = std::env::temp_dir().join(format!("leaf-restore-wal-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let (live, snap) = (dir.join("leaf.db"), dir.join("leaf-store-1.db"));
        let s = Store::open(&live).unwrap();
        s.snapshot(&snap).unwrap();
        s.add_work("Written last", 10, "A", 3.0, 1).unwrap();
        // The server's connection, never closed.
        std::mem::forget(s);
        restore(&snap, &live, 500).unwrap();
        let before = Store::open(&dir.join("leaf.db.before-500")).unwrap();
        assert_eq!(before.works().iter().map(|w| w.title.as_str()).collect::<Vec<_>>(), ["Written last"]);
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn a_removed_works_id_is_never_given_again() {
        let s = Store::in_memory();
        let a = s.add_work("Invincible Romance", 1, "MangaDex", 10.0, 100).unwrap();
        let b = s.add_work("Solo Leveling", 2, "MangaDex", 10.0, 100).unwrap();
        assert!(b > a);
        // The newest removed: SQLite alone would give its id to the next one.
        s.remove_work(b);
        let c = s.add_work("The Awakening Contract", 3, "MangaDex", 10.0, 100).unwrap();
        assert!(c > b, "{c} after {b}");
        // A store from before the mark: seeded from the ids its events still name.
        let old = Store::in_memory();
        old.event(1, Some(172), "info", "Following Invincible Romance");
        old.del(WORK_NEXT_ID);
        assert_eq!(old.add_work("The Awakening Contract", 4, "MangaDex", 1.0, 2).unwrap(), 173);
        old.remove_work(173);
        old.del(WORK_NEXT_ID);
        old.db.execute("DELETE FROM event", []).unwrap();
        assert_eq!(old.add_work("Next", 5, "MangaDex", 1.0, 2).unwrap(), 1, "nothing named: from 1");
        assert_eq!(old.add_work("After", 6, "MangaDex", 1.0, 2).unwrap(), 2);
    }

    #[test]
    fn a_work_moves_and_keeps_its_id() {
        let s = Store::in_memory();
        let id = s.add_work("Junk to King", 1, "MangaDex", 54.0, 100).unwrap();
        assert!(s.add_work("Junk to King", 1, "MangaDex", 54.0, 100).is_err(), "one work per manga");
        s.checked(id, false, None, 200);
        s.checked(id, false, None, 300);
        assert_eq!(s.work(id).unwrap().fails, 2);
        s.move_work(id, 9, "Asura Scans", 400).unwrap();
        let w = s.work(id).unwrap();
        assert_eq!((w.manga_id, w.source.as_str(), w.fails), (9, "Asura Scans", 0));
        assert!(!w.bell, "adding is not following");
        assert_eq!(w.shelf, None);
        s.set_shelf(id, Some("hold"));
        assert_eq!(s.work(id).unwrap().shelf.as_deref(), Some("hold"));
        s.add_arrivals(id, &[61.0, 62.0], 1000);
        s.add_arrivals(id, &[62.0], 2000);
        assert_eq!(s.arrivals_since(0), vec![(id, 62.0, 1000), (id, 61.0, 1000)], "a chapter arrives once");
        s.source_err("Asura Scans", "Cloudflare bypass currently disabled", 10);
        s.source_ok("Asura Scans", 20);
        assert_eq!(s.health(), vec![("Asura Scans".to_string(), 20, 10, Some("Cloudflare bypass currently disabled".to_string()))]);
        s.set_bell(id, true);
        assert!(s.work(id).unwrap().bell);
        assert_eq!(s.work_of_manga(9).unwrap().id, id);
        s.add_aliases(id, &["Became the King by Scavenging".into(), "Became the King by Scavenging".into()]);
        assert_eq!(s.aliases(id), vec!["Became the King by Scavenging"]);
        s.add_link(id, 12, "Drake Scans");
        s.add_link(id, 12, "Drake Scans");
        assert_eq!(s.links(id), vec![12]);
        assert_eq!(s.work_of_any(12).unwrap().id, id);
        assert_eq!(s.work_of_any(9).unwrap().id, id);
        s.remove_link(12);
        assert!(s.work_of_any(12).is_none());
        assert!(s.work_of_manga(1).is_none());
        s.checked(id, true, Some(60.0), 500);
        s.checked(id, true, Some(58.0), 600);
        let w = s.work(id).unwrap();
        assert_eq!((w.latest, w.updated_at), (60.0, 500), "only a newer chapter moves updated_at");
    }

    #[test]
    fn links_need_a_followed_work_and_moves_a_followed_one() {
        let s = Store::in_memory();
        let id = s.add_work("Junk to King", 1, "MangaDex", 54.0, 100).unwrap();
        let other = s.add_work("Nano Machine", 2, "MangaDex", 10.0, 100).unwrap();
        s.add_link(99, 12, "Drake Scans");
        assert!(s.work_of_any(12).is_none(), "no link for a work that is gone");
        s.add_link(id, 2, "MangaDex");
        assert_eq!(s.links(id), Vec::<i64>::new(), "another work's own copy is not taken as a link");
        assert_eq!(s.work_of_any(2).unwrap().id, other);
        s.remove_work(id);
        assert!(s.move_work(id, 9, "Asura Scans", 400).is_err(), "an unfollowed work does not move");
    }

    #[test]
    fn events_stamped_late_are_not_skipped() {
        let s = Store::in_memory();
        s.event(5_000, None, "info", "a");
        let seen = s.events(10)[0].at;
        // A check that began earlier writes its event now: it still comes after what was seen.
        s.event(1_000, Some(1), "new", "b");
        let after = s.events_since(seen);
        assert_eq!(after.iter().map(|e| e.text.as_str()).collect::<Vec<_>>(), vec!["b"]);
    }

    #[test]
    fn downloads_wait_in_line_and_recs_keep_what_you_said() {
        let s = Store::in_memory();
        s.queue_downloads(&[(7, "Asura Scans".into()), (3, "MangaDex".into())], 10);
        s.queue_downloads(&[(7, "Asura Scans".into()), (9, "Asura Scans".into())], 20);
        assert_eq!(s.queued_downloads(), vec![(7, "Asura Scans".to_string()), (3, "MangaDex".to_string()), (9, "Asura Scans".to_string())], "asked again keeps its place");
        s.unqueue_downloads(&[7, 3]);
        assert_eq!(s.queued_downloads(), vec![(9, "Asura Scans".to_string())]);
        s.hide_rec(30, 1);
        s.hide_rec(30, 2);
        assert_eq!(s.hidden_recs().into_iter().collect::<Vec<_>>(), vec![30]);
        s.set_rec_tag(" Isekai ", true);
        s.set_rec_tag("Murim", true);
        s.set_rec_tag("murim", false);
        assert_eq!(s.less_tags().into_iter().collect::<Vec<_>>(), vec!["isekai".to_string()]);
        s.set("pause:A", "1");
        s.set("pause:B", "2");
        s.set("paused", "3");
        assert_eq!(s.with_prefix("pause:").len(), 2);
        s.del("pause:A");
        assert_eq!(s.get("pause:A"), None);
    }

    #[test]
    fn events_newest_first() {
        let s = Store::in_memory();
        s.event(1, None, "info", "a");
        s.event(2, Some(3), "switched", "b");
        let e = s.events(10);
        assert_eq!(e.len(), 2);
        assert_eq!((e[0].text.as_str(), e[0].series), ("b", Some(3)));
    }
}

/// A series' novel (`novel.rs`): where it comes from and where you are in it.
#[derive(Clone, Debug, PartialEq)]
pub struct NovelRow {
    pub work_id: i64,
    pub source: String,
    /// Its page at the source, as a path ("/the-title.html").
    pub url: String,
    /// The source's own number for it (its chapter list is asked by it).
    pub site_id: String,
    pub title: String,
    pub author: Option<String>,
    /// "completed", "ongoing" or "unknown".
    pub status: String,
    pub added_at: i64,
    /// When its chapter list was last read from the source.
    pub listed_at: i64,
    /// Where you are, as JSON: `{"key":…,"block":…,"byte":…,"at":…}` (by the chapter's key, so
    /// it holds when the list changes).
    pub place: Option<String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct NovelChapterRow {
    pub n: u32,
    pub key: String,
    pub name: String,
    pub url: String,
    pub read: bool,
    pub read_at: i64,
    /// Its text is on the server's disk.
    pub kept: bool,
    /// The phone asked for it: fetched in the background whatever the place.
    pub wanted: bool,
    /// Fetches that failed in a row, and when the last did.
    pub tries: u32,
    pub tried_at: i64,
}

const NOVEL_COLS: &str = "work_id, source, url, site_id, title, author, status, added_at, listed_at, place";
const NOVEL_CHAPTER_COLS: &str = "n, key, name, url, read, read_at, kept, wanted, tries, tried_at";

fn novel_of(r: &rusqlite::Row) -> rusqlite::Result<NovelRow> {
    Ok(NovelRow { work_id: r.get(0)?, source: r.get(1)?, url: r.get(2)?, site_id: r.get(3)?, title: r.get(4)?, author: r.get(5)?, status: r.get(6)?, added_at: r.get(7)?, listed_at: r.get(8)?, place: r.get(9)? })
}

fn novel_chapter_of(r: &rusqlite::Row) -> rusqlite::Result<NovelChapterRow> {
    Ok(NovelChapterRow {
        n: r.get(0)?,
        key: r.get(1)?,
        name: r.get(2)?,
        url: r.get(3)?,
        read: r.get::<_, i64>(4)? != 0,
        read_at: r.get(5)?,
        kept: r.get::<_, i64>(6)? != 0,
        wanted: r.get::<_, i64>(7)? != 0,
        tries: r.get(8)?,
        tried_at: r.get(9)?,
    })
}

impl Store {
    pub fn novel(&self, work_id: i64) -> Option<NovelRow> {
        self.db.prepare_cached(&format!("SELECT {NOVEL_COLS} FROM novel WHERE work_id = ?1")).ok()?.query_row([work_id], novel_of).optional().ok()?
    }

    pub fn novels(&self) -> Vec<NovelRow> {
        let Ok(mut st) = self.db.prepare_cached(&format!("SELECT {NOVEL_COLS} FROM novel ORDER BY work_id")) else { return Vec::new() };
        st.query_map([], novel_of).map(|rows| rows.filter_map(Result::ok).collect()).unwrap_or_default()
    }

    pub fn novel_chapters(&self, work_id: i64) -> Vec<NovelChapterRow> {
        let Ok(mut st) = self.db.prepare_cached(&format!("SELECT {NOVEL_CHAPTER_COLS} FROM novel_chapter WHERE work_id = ?1 ORDER BY n")) else { return Vec::new() };
        st.query_map([work_id], novel_chapter_of).map(|rows| rows.filter_map(Result::ok).collect()).unwrap_or_default()
    }

    pub fn novel_chapter(&self, work_id: i64, n: u32) -> Option<NovelChapterRow> {
        self.db.prepare_cached(&format!("SELECT {NOVEL_CHAPTER_COLS} FROM novel_chapter WHERE work_id = ?1 AND n = ?2")).ok()?.query_row(params![work_id, n], novel_chapter_of).optional().ok()?
    }

    /// (chapters, read) of a series' novel; None when it has none.
    pub fn novel_counts(&self, work_id: i64) -> Option<(u32, u32)> {
        self.novel(work_id)?;
        self.db.prepare_cached("SELECT COUNT(*), COALESCE(SUM(read), 0) FROM novel_chapter WHERE work_id = ?1").ok()?.query_row([work_id], |r| Ok((r.get::<_, u32>(0)?, r.get::<_, u32>(1)?))).ok()
    }

    /// The novel's row and its chapter list as the source gives it now, `(key, name, url)` in
    /// order, in one transaction. What was kept per chapter (read, its text, asked for) is carried
    /// by key, so a list that gained a chapter in its middle loses nothing; a chapter the list no
    /// longer has goes. Another novel than the one there (another `url`) starts afresh.
    pub fn set_novel(&self, row: &NovelRow, chapters: &[(String, String, String)]) -> Result<(), String> {
        let same = self.novel(row.work_id).filter(|old| old.url == row.url && old.source == row.source);
        let old: std::collections::HashMap<String, NovelChapterRow> = if same.is_some() { self.novel_chapters(row.work_id).into_iter().map(|c| (c.key.clone(), c)).collect() } else { Default::default() };
        let tx = self.db.unchecked_transaction().map_err(|e| e.to_string())?;
        tx.execute(
            "INSERT INTO novel (work_id, source, url, site_id, title, author, status, added_at, listed_at, place) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)
             ON CONFLICT(work_id) DO UPDATE SET source = excluded.source, url = excluded.url, site_id = excluded.site_id, title = excluded.title, author = excluded.author,
             status = excluded.status, listed_at = excluded.listed_at, added_at = excluded.added_at, place = excluded.place",
            params![row.work_id, row.source, row.url, row.site_id, row.title, row.author, row.status, same.as_ref().map_or(row.added_at, |o| o.added_at), row.listed_at, same.as_ref().and_then(|o| o.place.clone())],
        )
        .map_err(|e| e.to_string())?;
        tx.execute("DELETE FROM novel_chapter WHERE work_id = ?1", [row.work_id]).map_err(|e| e.to_string())?;
        {
            let mut ins = tx
                .prepare_cached("INSERT INTO novel_chapter (work_id, n, key, name, url, read, read_at, kept, wanted, tries, tried_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)")
                .map_err(|e| e.to_string())?;
            for (n, (key, name, url)) in chapters.iter().enumerate() {
                let o = old.get(key);
                ins.execute(params![
                    row.work_id,
                    n as i64,
                    key,
                    name,
                    url,
                    o.is_some_and(|c| c.read) as i64,
                    o.map_or(0, |c| c.read_at),
                    o.is_some_and(|c| c.kept) as i64,
                    o.is_some_and(|c| c.wanted) as i64,
                    o.map_or(0, |c| c.tries),
                    o.map_or(0, |c| c.tried_at)
                ])
                .map_err(|e| e.to_string())?;
            }
        }
        tx.commit().map_err(|e| e.to_string())
    }

    pub fn remove_novel(&self, work_id: i64) {
        let _ = self.db.execute("DELETE FROM novel WHERE work_id = ?1", [work_id]);
        let _ = self.db.execute("DELETE FROM novel_chapter WHERE work_id = ?1", [work_id]);
    }

    /// A merged series' novel becomes the kept series', unless that one has its own.
    pub fn move_novel(&self, from: i64, to: i64) -> bool {
        if self.novel(from).is_none() || self.novel(to).is_some() {
            return false;
        }
        let _ = self.db.execute("UPDATE novel SET work_id = ?2 WHERE work_id = ?1", params![from, to]);
        let _ = self.db.execute("UPDATE novel_chapter SET work_id = ?2 WHERE work_id = ?1", params![from, to]);
        true
    }

    /// A chapter's text was put on disk (or found gone from it).
    pub fn novel_kept(&self, work_id: i64, n: u32, kept: bool) {
        let _ = self.db.execute("UPDATE novel_chapter SET kept = ?3, wanted = CASE WHEN ?3 THEN 0 ELSE wanted END, tries = 0 WHERE work_id = ?1 AND n = ?2", params![work_id, n, kept as i64]);
    }

    /// A fetch of it failed.
    pub fn novel_tried(&self, work_id: i64, n: u32, at: i64) {
        let _ = self.db.execute("UPDATE novel_chapter SET tries = tries + 1, tried_at = ?3 WHERE work_id = ?1 AND n = ?2", params![work_id, n, at]);
    }

    /// Chapters `from` to `to` not kept yet are asked for; answers how many.
    pub fn novel_want(&self, work_id: i64, from: u32, to: u32, unread_only: bool) -> u32 {
        self.db
            .execute(
                "UPDATE novel_chapter SET wanted = 1, tries = 0 WHERE work_id = ?1 AND n >= ?2 AND n <= ?3 AND kept = 0 AND (?4 = 0 OR read = 0)",
                params![work_id, from, to, unread_only as i64],
            )
            .unwrap_or(0) as u32
    }

    pub fn novel_read(&self, work_id: i64, ns: &[u32], read: bool, at: i64) {
        for n in ns {
            let _ = self.db.execute("UPDATE novel_chapter SET read = ?3, read_at = CASE WHEN ?3 THEN ?4 ELSE 0 END WHERE work_id = ?1 AND n = ?2 AND read != ?3", params![work_id, n, read as i64, at]);
        }
    }

    pub fn novel_place(&self, work_id: i64, place: Option<&str>) {
        let _ = self.db.execute("UPDATE novel SET place = ?2 WHERE work_id = ?1", params![work_id, place]);
    }

    pub fn novel_listed(&self, work_id: i64, at: i64) {
        let _ = self.db.execute("UPDATE novel SET listed_at = ?2 WHERE work_id = ?1", params![work_id, at]);
    }
}

#[cfg(test)]
mod novel_tests {
    use super::*;

    fn row(work_id: i64, url: &str) -> NovelRow {
        NovelRow { work_id, source: "NovelFull".into(), url: url.into(), site_id: "9".into(), title: "A Novel".into(), author: None, status: "ongoing".into(), added_at: 5, listed_at: 5, place: None }
    }

    fn list(keys: &[&str]) -> Vec<(String, String, String)> {
        keys.iter().map(|k| (k.to_string(), format!("Chapter {k}"), format!("/a/{k}.html"))).collect()
    }

    #[test]
    fn a_list_that_changes_keeps_what_was_read_and_kept_by_key() {
        let st = Store::in_memory();
        let id = st.add_work("A Comic", 7, "MangaDex", 3.0, 1).unwrap();
        st.set_novel(&row(id, "/a.html"), &list(&["one", "two", "three"])).unwrap();
        st.novel_read(id, &[0, 1], true, 50);
        st.novel_kept(id, 1, true);
        st.novel_place(id, Some("{\"key\":\"two\"}"));
        assert_eq!(st.novel_counts(id), Some((3, 2)));
        // The source lists a side chapter between the first two, and drops none.
        st.set_novel(&row(id, "/a.html"), &list(&["one", "one-5", "two", "three", "four"])).unwrap();
        let c = st.novel_chapters(id);
        assert_eq!(c.iter().map(|c| (c.n, c.key.as_str(), c.read, c.kept)).collect::<Vec<_>>(), vec![(0, "one", true, false), (1, "one-5", false, false), (2, "two", true, true), (3, "three", false, false), (4, "four", false, false)]);
        assert_eq!(st.novel(id).unwrap().place.as_deref(), Some("{\"key\":\"two\"}"), "the place stays");
        // Another novel put in its place starts afresh.
        st.set_novel(&row(id, "/b.html"), &list(&["one", "two"])).unwrap();
        assert_eq!(st.novel_counts(id), Some((2, 0)));
        assert_eq!(st.novel(id).unwrap().place, None);
    }

    #[test]
    fn a_novel_goes_with_its_series_and_moves_on_a_merge() {
        let st = Store::in_memory();
        let a = st.add_work("A Comic", 7, "MangaDex", 3.0, 1).unwrap();
        let b = st.add_work("A Comic (other)", 8, "Asura Scans", 3.0, 1).unwrap();
        assert_eq!(st.novel_counts(a), None, "no novel is not an empty one");
        st.set_novel(&row(b, "/a.html"), &list(&["one", "two"])).unwrap();
        assert_eq!(st.novel_want(b, 0, 9, true), 2);
        assert!(st.move_novel(b, a));
        assert_eq!((st.novel(b), st.novel_counts(a)), (None, Some((2, 0))));
        assert!(st.novel_chapters(a).iter().all(|c| c.wanted));
        st.remove_work(a);
        assert!(st.novel(a).is_none() && st.novel_chapters(a).is_empty());
    }
}
