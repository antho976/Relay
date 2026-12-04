//! Avex's training history on the PC (docs/GYM.md): `gym.db` beside the store, opened on first
//! use (in memory when the store is, as in tests), and the history it holds, loaded once and kept.
//!
//! Nothing here touches the store or its lock. Reads take the shelf's mutex only to clone the
//! history's `Arc`, then read without it; an import holds it for the one transaction that
//! replaces the file.
//!
//! Avex RS's own store (`avex.db`, apps/avex/docs/RS_SYNC.md) sits beside it in `engine.avex`,
//! which `gym.sync` applies. Once it holds a finished workout and a device has synced it, the
//! readings serve it instead of `gym.db` ([`live`] decides), its history built once and kept until
//! the next sync.

use crate::engine::Engine;
use relay_bus::BusError;
use relay_gym::avex::{Avex, AvexError};
use relay_gym::model::History;
use relay_gym::store::Gym;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, MutexGuard};

#[derive(Default)]
pub struct Shelf {
    opened: Mutex<Option<Opened>>,
    /// Which history the readings serve, decided on first read and again after each `gym.sync`:
    /// `None` undecided, `Some(None)` `gym.db`'s, `Some(Some(h))` `avex.db`'s.
    live: Mutex<Option<Option<Arc<History>>>>,
}

struct Opened {
    gym: Gym,
    history: Arc<History>,
    imported: bool,
    /// Where the text of the last `gym.upload` is kept, beside `gym.db`; `None` in memory.
    raw_path: Option<PathBuf>,
    /// That text when the store is in memory (tests), where there is no file to keep it in.
    raw_memory: Option<String>,
}

fn bus(e: rusqlite::Error) -> BusError {
    BusError::internal(format!("gym.db: {e}"))
}

fn opened(engine: &Engine) -> Result<MutexGuard<'_, Option<Opened>>, BusError> {
    let mut slot = engine.gym.opened.lock().unwrap_or_else(|p| p.into_inner());
    if slot.is_none() {
        let store = engine.store.path();
        let in_memory = store == Path::new(":memory:");
        let gym = if in_memory { Gym::open_in_memory() } else {
            let path = store.with_file_name("gym.db");
            Gym::open(&path).inspect(|_| crate::private::private_db(&path))
        }.map_err(bus)?;
        let history = Arc::new(gym.load().map_err(bus)?);
        let imported = gym.imported().map_err(bus)?;
        let raw_path = (!in_memory).then(|| store.with_file_name("gym-upload.json"));
        *slot = Some(Opened { gym, history, imported, raw_path, raw_memory: None });
    }
    Ok(slot)
}

fn avex_bus(e: AvexError) -> BusError {
    match e {
        AvexError::Invalid(m) | AvexError::NotFound(m) | AvexError::NotOwned(m) => BusError::invalid("gym.invalid", m),
        AvexError::Stale(m) => BusError::conflict("gym.sync_stale", m),
        AvexError::Sql(e) => BusError::internal(format!("avex.db: {e}")),
    }
}

/// Runs `f` on Avex RS's store, opening `avex.db` beside the store on first use (in memory when
/// the store is, as in tests), as money's `ledger()`. Its own mutex; never the store's.
pub fn avex<T>(engine: &Engine, f: impl FnOnce(&mut Avex) -> Result<T, AvexError>) -> Result<T, BusError> {
    let mut slot = engine.avex.lock().unwrap_or_else(|p| p.into_inner());
    if slot.is_none() {
        let store = engine.store.path();
        let opened = if store == Path::new(":memory:") { Avex::open_in_memory() } else { Avex::open(&store.with_file_name("avex.db")) };
        *slot = Some(opened.map_err(avex_bus)?);
    }
    f(slot.as_mut().expect("opened above")).map_err(avex_bus)
}

/// The one rule for where the readings come from: `avex.db`'s history once it holds a finished
/// workout and at least one device has synced it, else `None` and `gym.db` as before. Its
/// `Imported` fields name the last sync: `exported_at` and `imported_at` its time (RFC 3339),
/// `file` `avex.db`, no `app_version`. Kept until [`synced`] drops it.
pub fn live(engine: &Engine) -> Result<Option<Arc<History>>, BusError> {
    let mut cached = engine.gym.live.lock().unwrap_or_else(|p| p.into_inner());
    if let Some(decided) = cached.as_ref() {
        return Ok(decided.clone());
    }
    let decided = avex(engine, |a| {
        let Some((_, last)) = a.synced_devices()?.into_iter().next() else { return Ok(None) };
        let mut h = a.history()?;
        if h.sessions.is_empty() {
            return Ok(None);
        }
        let at = last.parse::<i64>().ok().and_then(|ms| jiff::Timestamp::from_millisecond(ms).ok()).map(|t| t.to_string()).unwrap_or_default();
        h.meta.exported_at = at.clone();
        h.meta.imported_at = at;
        h.meta.file = "avex.db".into();
        h.meta.app_version = String::new();
        Ok(Some(Arc::new(h)))
    })?;
    *cached = Some(decided.clone());
    Ok(decided)
}

/// `avex.db` changed under a `gym.sync`: the next read decides the source and builds the history
/// again.
pub fn synced(engine: &Engine) {
    *engine.gym.live.lock().unwrap_or_else(|p| p.into_inner()) = None;
}

/// The history, and whether there is one to show: `avex.db`'s once it is live ([`live`]), else
/// `gym.db`'s and whether an export was ever imported.
pub fn history(engine: &Engine) -> Result<(Arc<History>, bool), BusError> {
    if let Some(h) = live(engine)? {
        return Ok((h, true));
    }
    let slot = opened(engine)?;
    let o = slot.as_ref().expect("opened above");
    Ok((o.history.clone(), o.imported))
}

/// Replaces the PC's copy with `h`. An upload kept from before no longer describes the copy, so
/// it goes.
pub fn replace(engine: &Engine, h: History) -> Result<(), BusError> {
    let mut slot = opened(engine)?;
    let o = slot.as_mut().expect("opened above");
    o.raw_memory = None;
    if let Some(path) = &o.raw_path {
        let _ = std::fs::remove_file(path);
    }
    o.gym.replace(&h).map_err(bus)?;
    o.history = Arc::new(h);
    o.imported = true;
    Ok(())
}

/// Replaces the PC's copy with `h`, read from `text`, and keeps `text` for `gym.raw`: what a
/// cloud copy (docs/CLOUD.md) hands the PC's link, which imports it as it came.
pub fn replace_uploaded(engine: &Engine, h: History, text: &str) -> Result<(), BusError> {
    let mut slot = opened(engine)?;
    let o = slot.as_mut().expect("opened above");
    match &o.raw_path {
        Some(path) => {
            // Renamed in, so a reader never finds half a file; the user's alone, like gym.db.
            crate::private::write_private_replace(path, text.as_bytes())
                .map_err(|e| BusError::internal(format!("{}: {e}", path.display())))?;
        }
        None => o.raw_memory = Some(text.to_string()),
    }
    o.gym.replace(&h).map_err(bus)?;
    o.history = Arc::new(h);
    o.imported = true;
    Ok(())
}

/// The text of the last upload, if one was kept.
pub fn uploaded(engine: &Engine) -> Result<Option<String>, BusError> {
    let slot = opened(engine)?;
    let o = slot.as_ref().expect("opened above");
    match &o.raw_path {
        Some(path) => match std::fs::read_to_string(path) {
            Ok(text) => Ok(Some(text)),
            Err(e) if e.kind() == std::io::ErrorKind::NotFound => Ok(None),
            Err(e) => Err(BusError::internal(format!("{}: {e}", path.display()))),
        },
        None => Ok(o.raw_memory.clone()),
    }
}

/// Forgets the copy, and the upload it came from.
pub fn clear(engine: &Engine) -> Result<(), BusError> {
    let mut slot = opened(engine)?;
    let o = slot.as_mut().expect("opened above");
    o.gym.clear().map_err(bus)?;
    o.history = Arc::new(History::default());
    o.imported = false;
    o.raw_memory = None;
    if let Some(path) = &o.raw_path {
        match std::fs::remove_file(path) {
            Ok(()) => {}
            Err(e) if e.kind() == std::io::ErrorKind::NotFound => {}
            Err(e) => return Err(BusError::internal(format!("{}: {e}", path.display()))),
        }
    }
    Ok(())
}
