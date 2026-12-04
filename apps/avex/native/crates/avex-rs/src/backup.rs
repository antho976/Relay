//! The Kotlin app's backup on its way in (RS_STORE.md section 5): the ZIP unpacked into a work
//! folder, `import_kotlin` run on its parts, then the progress photos and the avatar copied into the
//! data folder after the commit, and the work folder deleted whatever happened.
//!
//! The ZIP is read as Kotlin's `BackupRepository.restoreFromIncoming` reads it: `database.db`,
//! `settings.preferences_pb`, `progress_photos/<file>` (flat names only; `index.json` among them)
//! and `avatar.jpg`; every other entry is passed over. Its caps are Kotlin's: 512 MiB for the
//! database, 8 MiB for the settings, 64 MiB for a photo or the avatar, 2 GiB and 5,000 photos in
//! all. A password-protected file (`AVEXENC\0` at its head) is refused before anything is
//! unpacked, and so is a ZIP that holds a path out of its folder (zip slip) or is cut short. Every
//! refusal happens before the store is touched; the store's own refusals (the database's version,
//! its schema) come from `import_kotlin` in its words.

use std::fs::File;
use std::io::{Read, Write};
use std::path::{Path, PathBuf};

use relay_gym::avex::{Avex, ENCRYPTED_REFUSAL, ImportOptions, ImportReport, KotlinBackup};

pub const DB_ENTRY: &str = "database.db";
pub const PREFS_ENTRY: &str = "settings.preferences_pb";
pub const PHOTOS_PREFIX: &str = "progress_photos/";
pub const PHOTO_INDEX: &str = "index.json";
pub const AVATAR_ENTRY: &str = "avatar.jpg";
/// Where the photos go in the data folder, as Kotlin keeps them (`filesDir/progress_photos`).
pub const PHOTOS_DIR: &str = "progress_photos";

const MIB: u64 = 1024 * 1024;
const MAX_DB: u64 = 512 * MIB;
const MAX_PREFS: u64 = 8 * MIB;
const MAX_MEDIA: u64 = 64 * MIB;
const MAX_TOTAL: u64 = 2048 * MIB;
const MAX_PHOTOS: usize = 5_000;

/// Where the import has got to, for the page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Step {
    Unpacking,
    Importing,
    /// Copying the photos and the avatar: this many to copy.
    Photos(usize),
}

impl Step {
    pub fn words(self) -> String {
        match self {
            Step::Unpacking => "Unpacking the backup".into(),
            Step::Importing => "Reading your history into Avex RS".into(),
            Step::Photos(n) => format!("Copying {n} photo{}", if n == 1 { "" } else { "s" }),
        }
    }
}

/// The backup's parts, unpacked.
#[derive(Debug)]
pub struct Unpacked {
    pub db: PathBuf,
    pub prefs: Option<Vec<u8>>,
    pub photo_index: Option<Vec<u8>>,
    /// The folder holding the photo files, and their names.
    pub photo_dir: PathBuf,
    pub photos: Vec<String>,
    pub avatar: Option<PathBuf>,
}

/// What the import did: the store's report and the files copied.
#[derive(Clone, Debug, PartialEq)]
pub struct Done {
    pub report: ImportReport,
    pub photos: usize,
    pub avatar: bool,
}

/// Where the backup comes from.
#[derive(Clone, Debug, PartialEq)]
pub enum Picked {
    /// The Kotlin app's ZIP. `delete` when it is the app's own copy (the phone's picker), never
    /// the person's file (the desktop's `--import`).
    Zip { path: PathBuf, delete: bool },
    /// A backup already unzipped (the desktop's `--import <folder>`).
    Folder(PathBuf),
}

fn too_big(what: &str) -> String {
    format!("The backup's {what} is larger than Avex allows. Nothing was imported.")
}

/// Copies at most `cap` bytes of `r` to `to`, refusing more.
fn copy_capped(r: &mut impl Read, to: &Path, cap: u64, what: &str) -> Result<u64, String> {
    let mut f = File::create(to).map_err(|e| format!("{}: {e}", to.display()))?;
    let n = std::io::copy(&mut r.take(cap + 1), &mut f).map_err(|e| unreadable(&e.to_string()))?;
    if n > cap {
        return Err(too_big(what));
    }
    f.flush().map_err(|e| format!("{}: {e}", to.display()))?;
    Ok(n)
}

fn read_capped(r: &mut impl Read, cap: u64, what: &str) -> Result<Vec<u8>, String> {
    let mut v = Vec::new();
    r.take(cap + 1).read_to_end(&mut v).map_err(|e| unreadable(&e.to_string()))?;
    if v.len() as u64 > cap {
        return Err(too_big(what));
    }
    Ok(v)
}

fn unreadable(e: &str) -> String {
    format!("The file picked could not be read as a ZIP backup; it may be cut short. Nothing was imported. ({e})")
}

/// True when the file starts with the encrypted backup's magic.
pub fn is_encrypted(path: &Path) -> Result<bool, String> {
    let mut head = [0u8; 8];
    let mut f = File::open(path).map_err(|e| format!("{}: {e}", path.display()))?;
    let mut n = 0;
    while n < head.len() {
        match f.read(&mut head[n..]) {
            Ok(0) => break,
            Ok(k) => n += k,
            Err(e) => return Err(format!("{}: {e}", path.display())),
        }
    }
    Ok(KotlinBackup::is_encrypted(&head[..n]))
}

/// Unpacks the backup ZIP at `zip` into the folder `into` (emptied first).
pub fn unpack(zip: &Path, into: &Path) -> Result<Unpacked, String> {
    if is_encrypted(zip)? {
        return Err(format!("{ENCRYPTED_REFUSAL}."));
    }
    let _ = std::fs::remove_dir_all(into);
    let photo_dir = into.join(PHOTOS_DIR);
    std::fs::create_dir_all(&photo_dir).map_err(|e| format!("{}: {e}", photo_dir.display()))?;
    let file = File::open(zip).map_err(|e| format!("{}: {e}", zip.display()))?;
    let mut archive = zip::ZipArchive::new(file).map_err(|e| unreadable(&e.to_string()))?;
    let mut out = Unpacked {
        db: into.join(DB_ENTRY),
        prefs: None,
        photo_index: None,
        photo_dir,
        photos: Vec::new(),
        avatar: None,
    };
    let mut saw_db = false;
    let mut total = 0u64;
    for i in 0..archive.len() {
        let mut entry = archive.by_index(i).map_err(|e| unreadable(&e.to_string()))?;
        let name = String::from_utf8_lossy(entry.name_raw()).into_owned();
        // Zip slip: a name that leaves the folder (`..`, an absolute path, a drive) refuses the
        // whole file, not just the entry, since a backup Avex made never holds one.
        if entry.enclosed_name().is_none() || name.contains('\\') || name.split('/').any(|c| c == "..") {
            return Err(format!(
                "The backup holds a file named {name:?}, which points outside the backup. Nothing was imported."
            ));
        }
        if entry.is_dir() {
            continue;
        }
        let spent = if name == DB_ENTRY {
            saw_db = true;
            copy_capped(&mut entry, &out.db, MAX_DB, "database")?
        } else if name == PREFS_ENTRY {
            let b = read_capped(&mut entry, MAX_PREFS, "settings file")?;
            let n = b.len() as u64;
            out.prefs = Some(b);
            n
        } else if name == AVATAR_ENTRY {
            let to = into.join(AVATAR_ENTRY);
            let n = copy_capped(&mut entry, &to, MAX_MEDIA, "profile picture")?;
            out.avatar = Some(to);
            n
        } else if let Some(photo) = name.strip_prefix(PHOTOS_PREFIX) {
            // Flat names only, as Kotlin takes them; a nested one is passed over.
            if photo.is_empty() || photo.contains('/') {
                continue;
            }
            if photo == PHOTO_INDEX {
                let b = read_capped(&mut entry, MAX_PREFS, "photo index")?;
                let n = b.len() as u64;
                out.photo_index = Some(b);
                n
            } else {
                if out.photos.len() >= MAX_PHOTOS {
                    return Err(too_big("photo count"));
                }
                let n = copy_capped(&mut entry, &out.photo_dir.join(photo), MAX_MEDIA, "photo")?;
                out.photos.push(photo.to_string());
                n
            }
        } else {
            continue;
        };
        total += spent;
        if total > MAX_TOTAL {
            return Err(too_big("content"));
        }
    }
    if !saw_db {
        return Err("The file picked is not an Avex backup: it holds no database.db. Nothing was imported.".into());
    }
    Ok(out)
}

/// A backup already unzipped into `dir` (the desktop): `database.db`, and `settings.preferences_pb`,
/// `progress_photos/` (or a bare `index.json`) and `avatar.jpg` when there.
pub fn folder(dir: &Path) -> Result<Unpacked, String> {
    let db = dir.join(DB_ENTRY);
    if is_encrypted(&db)? {
        return Err(format!("{ENCRYPTED_REFUSAL}."));
    }
    let photo_dir = dir.join(PHOTOS_DIR);
    let mut photos: Vec<String> = std::fs::read_dir(&photo_dir)
        .into_iter()
        .flatten()
        .flatten()
        .filter(|e| e.file_type().is_ok_and(|t| t.is_file()))
        .filter_map(|e| e.file_name().into_string().ok())
        .filter(|n| n != PHOTO_INDEX && n != "albums.json")
        .collect();
    photos.sort();
    let avatar = Some(dir.join(AVATAR_ENTRY)).filter(|p| p.is_file());
    Ok(Unpacked {
        db,
        prefs: std::fs::read(dir.join(PREFS_ENTRY)).ok(),
        photo_index: std::fs::read(photo_dir.join(PHOTO_INDEX))
            .or_else(|_| std::fs::read(dir.join(PHOTO_INDEX)))
            .ok(),
        photo_dir,
        photos,
        avatar,
    })
}

/// The photos and the avatar into the data folder, after the commit: each to a `.part` file, then
/// renamed over any earlier one. Returns the photos copied and whether the avatar was.
pub fn place_media(u: &Unpacked, data: &Path) -> Result<(usize, bool), String> {
    let dir = data.join(PHOTOS_DIR);
    std::fs::create_dir_all(&dir).map_err(|e| format!("{}: {e}", dir.display()))?;
    let put = |from: &Path, to: &Path| -> Result<(), String> {
        let part = to.with_extension("part");
        std::fs::copy(from, &part).map_err(|e| format!("{}: {e}", to.display()))?;
        std::fs::rename(&part, to).map_err(|e| format!("{}: {e}", to.display()))
    };
    let mut n = 0;
    for p in &u.photos {
        put(&u.photo_dir.join(p), &dir.join(p))?;
        n += 1;
    }
    let avatar = match &u.avatar {
        Some(a) => {
            put(a, &data.join(AVATAR_ENTRY))?;
            true
        }
        None => false,
    };
    Ok((n, avatar))
}

/// The whole import: unpack (a ZIP) into `work`, `import_kotlin` (which replaces the store, or
/// leaves it as it was), the photos and avatar into `data` when there is one, `work` (and the
/// app's own copy of the ZIP) deleted on every path. `step` is told where it has got to.
pub fn run(
    a: &mut Avex,
    from: &Picked,
    work: &Path,
    data: Option<&Path>,
    opts: &ImportOptions,
    step: &mut dyn FnMut(Step),
) -> Result<Done, String> {
    let out = (|| {
        let u = match from {
            Picked::Zip { path, .. } => {
                step(Step::Unpacking);
                unpack(path, work)?
            }
            Picked::Folder(dir) => folder(dir)?,
        };
        step(Step::Importing);
        let report = a
            .import_kotlin(
                &KotlinBackup {
                    db: &u.db,
                    prefs: u.prefs.as_deref(),
                    photo_index: u.photo_index.as_deref(),
                },
                opts,
            )
            .map_err(|e| match e {
                relay_gym::avex::AvexError::Invalid(m) => format!("{m}. Nothing was imported."),
                e => format!("The import failed and the store is as it was: {e}"),
            })?;
        let (photos, avatar) = match data {
            Some(d) => {
                step(Step::Photos(u.photos.len()));
                place_media(&u, d).map_err(|e| {
                    format!("Your history was imported, but the photos were not copied: {e}")
                })?
            }
            None => (0, false),
        };
        Ok(Done {
            report,
            photos,
            avatar,
        })
    })();
    if let Picked::Zip { path, .. } = from {
        let _ = std::fs::remove_dir_all(work);
        if let Picked::Zip { delete: true, .. } = from {
            let _ = std::fs::remove_file(path);
        }
    }
    out
}

/// "Mar 2026": the month of the first workout imported.
fn month(ms: i64) -> Option<String> {
    let t = jiff::Timestamp::from_millisecond(ms).ok()?;
    Some(t.strftime("%b %Y").to_string())
}

/// The page's figures and lines, from the report's own fields.
#[derive(Clone, Debug, PartialEq)]
pub struct Summary {
    pub workouts: usize,
    pub sets: usize,
    pub records: i64,
    pub volume: String,
    /// "Since Jun 2026", when the report names a first workout.
    pub since: Option<String>,
    /// What came with it, what was left out, and where the totals part from Kotlin's.
    pub lines: Vec<String>,
}

/// After an import: a store with a program and workouts but no weekdays takes the week its history
/// shows (`Avex::schedule_from_history`), kept as its schedule. Returns the week it set, if any.
pub fn week_from_history(a: &mut Avex, tz: &jiff::tz::TimeZone, now: i64) -> Result<Option<[String; 7]>, String> {
    if a.schedule().map_err(|e| e.to_string())?.is_some() {
        return Ok(None);
    }
    let Some(w) = a.schedule_from_history(tz).map_err(|e| e.to_string())? else { return Ok(None) };
    a.set_schedule(&w, now).map_err(|e| e.to_string())?;
    Ok(Some(w))
}

/// The summary's line for a week read from the history: "Your week: Mon, Wed and Fri, read from
/// when you trained. Settings changes it."
pub fn week_line(week: &[String; 7]) -> String {
    let days: Vec<&str> = week.iter().enumerate().filter(|(_, k)| !k.is_empty()).map(|(i, _)| crate::today::SHORT[i]).collect();
    let said = match days.as_slice() {
        [] => String::new(),
        [one] => one.to_string(),
        [rest @ .., last] => format!("{} and {last}", rest.join(", ")),
    };
    format!("Your week: {said}, read from when you trained. Settings changes it.")
}

pub fn summary(d: &Done, first_ms: Option<i64>) -> Summary {
    let r = &d.report;
    let mut lines = vec![format!(
        "Program: {} days, {} lifts. {} body weights, {} cardio sessions, {} check-ins.",
        r.program_days, r.program_slots, r.bodyweights, r.cardio, r.checkins
    )];
    lines.push(format!(
        "{} of {} photos copied{}.",
        d.photos,
        r.photos.max(d.photos),
        if d.avatar { ", and the profile picture" } else { "" }
    ));
    let mut left = Vec::new();
    if !r.unfinished_dropped.is_empty() {
        let n = r.unfinished_dropped.len();
        left.push(format!("{n} unfinished workout{}", if n == 1 { "" } else { "s" }));
    }
    if !r.custom_dropped.is_empty() {
        let n = r.custom_dropped.len();
        left.push(format!("{n} lift{} you added by hand", if n == 1 { "" } else { "s" }));
    }
    if r.orphans_dropped > 0 {
        let n = r.orphans_dropped;
        left.push(if n == 1 { "1 row that named no workout".to_string() } else { format!("{n} rows that named no workout") });
    }
    if !r.settings_dropped.is_empty() {
        let n = r.settings_dropped.len();
        left.push(if n == 1 { "1 setting Avex RS has no use for".to_string() } else { format!("{n} settings Avex RS has no use for") });
    }
    if !left.is_empty() {
        lines.push(format!("Left out: {}.", left.join(", ")));
    }
    if !r.plates_not_whole.is_empty() {
        let n = r.plates_not_whole.len();
        lines.push(format!(
            "{} a whole number of plates at {} lb a plate.",
            if n == 1 { "1 stack set is not".to_string() } else { format!("{n} stack sets are not") },
            relay_gym::units::trim_decimal(r.plate_lb)
        ));
    }
    if r.mismatches.is_empty() {
        lines.push("Sessions, sets, volume and records match what Avex stored.".into());
    } else {
        lines.push(format!(
            "{} from what Avex stored. Avex: {} sessions, {} sets, {} records; Avex RS: {} sessions, {} sets, {} records.",
            if r.mismatches.len() == 1 { "1 figure differs".to_string() } else { format!("{} figures differ", r.mismatches.len()) },
            r.kotlin.sessions,
            r.kotlin.sets,
            r.kotlin.prs,
            r.ported.sessions,
            r.ported.sets,
            r.ported.prs
        ));
    }
    Summary {
        workouts: r.sessions,
        sets: r.sets,
        records: r.ported.prs,
        volume: format!("{} lb", relay_gym::units::trim_decimal(r.ported.volume_lb.round())),
        since: first_ms.and_then(month).map(|m| format!("Since {m}")),
        lines,
    }
}
