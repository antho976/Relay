//! Copies of what a call is about to take away in the project's own folder, where the person works
//! too: files git has no copy of (untracked, changed, ignored), put aside before Relay lets the call
//! run. [`crate::risky`] says what a call would write over or delete ([`Loss`]); Relay's hook copies
//! it ([`keep`]) and lets the call run only once every copy is there. Undo points
//! ([`crate::undo`]) do not cover this: they are taken once a turn, beside it, and see no file git
//! ignores.
//!
//! Beside the points, in `undo/aside/<n>/`: one folder a call, its files as `0`, `1`… and
//! `what.json` ([`Copies`]), written last, so a folder without it is a call whose copies were not
//! finished, which did not run. `undo/aside/last/` holds where each file's last copy is, so one that has
//! not changed since is not copied again. The agent's sandbox lets it write none of it.

use super::files::{shares, Version};
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::ffi::OsStr;
use std::fs::File;
use std::io::{Read, Write};
use std::os::fd::AsRawFd;
use std::os::unix::ffi::OsStrExt;
use std::os::unix::fs::{MetadataExt, OpenOptionsExt, PermissionsExt};
use std::path::{Component, Path, PathBuf};
use std::process::Command;
use std::time::{Duration, Instant, SystemTime};

/// The most files one call may take away with copies: past it, it is asked about.
pub const FILES: usize = 2_000;
/// The most bytes of one call's files, where a copy shares its blocks with the file, and where it
/// takes the room and the time of a whole one.
pub const SHARED: u64 = 4 << 30;
pub const WHOLE: u64 = 128 << 20;
/// How long the looking and the copying of one call may take together.
pub const WITHIN: Duration = Duration::from_secs(4);
/// What stays free on the disk the copies are on.
const FREE: u64 = 1 << 30;
/// The most entries walked to see what a folder holds.
const WALK: usize = 50_000;
/// Past this many paths git is asked of the folders they are in.
const SPECS: usize = 64;
/// How long copies are kept, and how much of them (as large as the files were, shared or not) and
/// of how many calls: the oldest go first, never one of the last hour.
pub const DAYS: u64 = 14;
pub const TOTAL: u64 = 20 << 30;
pub const CALLS: usize = 5_000;
const FRESH: Duration = Duration::from_secs(60 * 60);

/// Something a call takes away: a file, a folder, or what a glob in the last part matches.
#[derive(Debug, Clone, PartialEq, Eq, Hash)]
pub struct Loss {
    pub path: PathBuf,
    /// Written over (or unpacked over), where a link leads; else deleted, a link itself.
    pub over: bool,
    pub of: Of,
}

#[derive(Debug, Clone, PartialEq, Eq, Hash)]
pub enum Of {
    /// All that git has no copy of.
    All,
    /// Only files of this name, as `find -name` reads it, and what is in a folder of it.
    Named(String),
    /// What git tracks and was changed: what `git reset --hard` and `git restore` take.
    Changed,
    /// What git does not track, `git clean`'s: with what it ignores, or that alone.
    Untracked { ignored: bool, plain: bool },
}

/// What was looked at for a call, all of it copied where it had to be.
#[derive(Debug, Default)]
pub struct Kept {
    /// Each file as it was seen; `None` for one that was not there.
    seen: BTreeMap<PathBuf, Option<Version>>,
    /// The copies made for it, when any was needed.
    pub copies: Option<u32>,
}

impl Kept {
    /// Whether every file looked at is still as it was.
    pub fn stands(&self) -> bool {
        self.seen.iter().all(|(path, seen)| std::fs::symlink_metadata(path).ok().filter(|meta| !meta.is_dir()).map(|meta| Version::of(&meta)) == *seen)
    }
}

/// One call's copies.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Copies {
    pub n: u32,
    pub at: String,
    pub session: String,
    /// The project's folder the files are in.
    pub root: PathBuf,
    pub files: Vec<Copy>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Copy {
    /// From the project's folder.
    pub path: PathBuf,
    /// The name of its copy, or where it leads for a link.
    pub kept: Is,
}

impl Copy {
    pub fn size(&self) -> u64 {
        match self.kept { Is::File { size, .. } => size, Is::Link(_) => 0 }
    }
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Is {
    File { name: String, size: u64, mode: u32, version: Version },
    Link(PathBuf),
}

/// `undo/aside/` beside the store.
pub fn dir(store: &Path) -> PathBuf {
    store.with_file_name("undo").join("aside")
}

/// Copy what `losses` take away in `root`, the project's own folder, into `aside`; what is in `made`
/// as the agent left it ([`crate::risky::stamp`]) is its own and is not. `Ok` only once every
/// copy is there, whole; else why not, in a few words. Never longer than [`WITHIN`].
pub fn keep(root: &Path, aside: &Path, session: &str, losses: &[Loss], made: &[(PathBuf, u64)]) -> Result<Kept, String> {
    let (root, aside, session) = (crate::guardrail::resolve(root), aside.to_path_buf(), session.to_string());
    let (losses, made) = (losses.to_vec(), made.to_vec());
    let (say, hear) = std::sync::mpsc::channel();
    // On a thread of its own: a disk that hangs must not keep the hook past its time.
    std::thread::Builder::new().name("aside".into()).spawn(move || {
        let _ = say.send(kept(&root, &aside, &session, &losses, &made, Instant::now() + WITHIN));
    }).map_err(|error| error.to_string())?;
    hear.recv_timeout(WITHIN).unwrap_or_else(|_| Err(slow()))
}

fn slow() -> String {
    format!("it takes more than {} s", WITHIN.as_secs())
}

fn many() -> String {
    format!("it is more than {FILES} files")
}

fn kept(root: &Path, aside: &Path, session: &str, losses: &[Loss], made: &[(PathBuf, u64)], until: Instant) -> Result<Kept, String> {
    let mut seen = BTreeMap::new();
    let files = lost(root, losses, made, &mut seen)?;
    if files.is_empty() {
        return Ok(Kept { seen, copies: None });
    }
    let failed = |error: std::io::Error| match error.raw_os_error() {
        Some(libc::ENOSPC | libc::EDQUOT) => "the disk is full".to_string(),
        _ => error.to_string(),
    };
    std::fs::create_dir_all(aside.join("last")).map_err(failed)?;
    std::fs::set_permissions(aside, std::fs::Permissions::from_mode(0o700)).map_err(failed)?;
    // Held until all is said: the sweep takes nothing meanwhile.
    let lock = File::create(aside.join("lock")).map_err(failed)?;
    lock.lock_shared().map_err(failed)?;
    let (n, dir) = place(aside).map_err(failed)?;
    let made = copy(root, aside, &dir, &files, &mut seen, until).and_then(|(copied, whole)| {
        if copied.is_empty() {
            return Ok(false);
        }
        settle(&dir, &copied, &whole).map_err(failed)?;
        let what = Copies { n, at: crate::time::now(), session: session.to_string(), root: root.to_path_buf(), files: copied };
        let part = dir.join("part");
        let mut out = File::create(&part).map_err(failed)?;
        out.write_all(&serde_json::to_vec(&what).map_err(|error| error.to_string())?).and_then(|()| out.sync_all())
            .and_then(|()| std::fs::rename(&part, dir.join("what.json"))).map_err(failed)?;
        for file in &what.files {
            if let Is::File { name, .. } = &file.kept {
                // Without it the file is only copied once more.
                let _ = point(aside, &root.join(&file.path), n, name);
            }
        }
        Ok(true)
    });
    if !matches!(made, Ok(true)) {
        let _ = std::fs::remove_dir_all(&dir);
    }
    made.map(|made| Kept { seen, copies: made.then_some(n) })
}

/// A new folder for one call's copies, numbered after the last.
fn place(aside: &Path) -> std::io::Result<(u32, PathBuf)> {
    let mut n = numbers(aside).max().unwrap_or(0) + 1;
    loop {
        let dir = aside.join(n.to_string());
        match std::fs::create_dir(&dir) {
            Ok(()) => return Ok((n, dir)),
            Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => n += 1,
            Err(error) => return Err(error),
        }
    }
}

fn numbers(aside: &Path) -> impl Iterator<Item = u32> {
    std::fs::read_dir(aside).into_iter().flatten().flatten().filter_map(|entry| entry.file_name().to_str()?.parse().ok())
}

/// Where the last copy of `path` is said to be.
fn pointer(aside: &Path, path: &Path) -> PathBuf {
    use sha2::Digest;
    aside.join("last").join(&crate::hex(&sha2::Sha256::digest(path.as_os_str().as_bytes()))[..40])
}

fn point(aside: &Path, path: &Path, n: u32, name: &str) -> std::io::Result<()> {
    let to = pointer(aside, path);
    let part = to.with_extension(format!("{}-{n}", std::process::id()));
    std::fs::write(&part, format!("{n}/{name}"))?;
    std::fs::rename(part, to)
}

/// Of each call looked up while one copies: its files, each with its size and version.
type Before = HashMap<String, HashMap<PathBuf, (u64, Version)>>;

/// Whether the last copy of `path` holds what the file `source`, of `version`, does.
fn copied_before(aside: &Path, path: &Path, source: &mut File, version: &Version, before: &mut Before) -> bool {
    let Ok(last) = std::fs::read_to_string(pointer(aside, path)) else { return false };
    let Some((n, name)) = last.split_once('/').filter(|(n, name)| n.parse::<u32>().is_ok() && name.parse::<u32>().is_ok()) else { return false };
    let dir = aside.join(n);
    let mut same = || {
        let files = before.entry(n.to_string()).or_insert_with(|| {
            // Needed again, so its days count from now.
            let what = read(aside, n.parse().unwrap_or(0)).filter(|_| File::open(dir.join("what.json")).and_then(|what| what.set_modified(SystemTime::now())).is_ok());
            what.map(|what| what.files.into_iter().filter_map(|file| match file.kept {
                Is::File { size, version, .. } => Some((what.root.join(file.path), (size, version))),
                Is::Link(_) => None,
            }).collect()).unwrap_or_default()
        });
        let (size, then) = files.get(path)?;
        let mut copy = File::open(dir.join(name)).ok()?;
        if copy.metadata().ok()?.len() != *size {
            return Some(false);
        }
        Some(then == version || version.size() == *size && *size <= WHOLE && same_bytes(source, &mut copy).ok()?)
    };
    same() == Some(true)
}

fn same_bytes(a: &mut File, b: &mut File) -> std::io::Result<bool> {
    use std::io::Seek;
    let (mut left, mut right) = (vec![0; 1 << 16], vec![0; 1 << 16]);
    let same = loop {
        let read = a.read(&mut left)?;
        if read == 0 {
            break b.read(&mut right)? == 0;
        }
        if b.read_exact(&mut right[..read]).is_err() || left[..read] != right[..read] {
            break false;
        }
    };
    a.rewind()?;
    Ok(same)
}

/// Copy `files` into `dir`. Answers what was copied, and which of them took the room of a whole
/// copy; a file its last copy still holds is not copied again.
fn copy(root: &Path, aside: &Path, dir: &Path, files: &BTreeSet<PathBuf>, seen: &mut BTreeMap<PathBuf, Option<Version>>, until: Instant) -> Result<(Vec<Copy>, Vec<String>), String> {
    let (mut copied, mut whole, mut shared_bytes, mut whole_bytes) = (Vec::new(), Vec::new(), 0u64, 0u64);
    let (mut reflinks, mut before) = (true, Before::new());
    for path in files {
        let named = path.strip_prefix(root).map_err(|_| "it is not in the project".to_string())?.to_path_buf();
        let shown = named.display().to_string();
        let failed = |error: std::io::Error| match error.raw_os_error() {
            Some(libc::ENOSPC | libc::EDQUOT) => "the disk is full".to_string(),
            _ => format!("{shown}: {error}"),
        };
        if named.to_str().is_none() {
            return Err(format!("{shown} has a name Relay cannot write down"));
        }
        if named.file_name().and_then(OsStr::to_str).is_some_and(|name| name == ".env" || name.starts_with(".env.")) {
            return Err(format!("{shown} may hold secrets"));
        }
        if Instant::now() > until {
            return Err(slow());
        }
        let meta = std::fs::symlink_metadata(path).map_err(failed)?;
        if meta.is_symlink() {
            let to = std::fs::read_link(path).map_err(failed)?;
            if to.to_str().is_none() {
                return Err(format!("{shown} leads to a name Relay cannot write down"));
            }
            seen.insert(path.clone(), Some(Version::of(&meta)));
            copied.push(Copy { path: named, kept: Is::Link(to) });
            continue;
        }
        // The file that is opened is the one that is copied, whatever takes its name meanwhile; and
        // never through a link put there since.
        let mut source = std::fs::OpenOptions::new().read(true).custom_flags(libc::O_NOFOLLOW | libc::O_NONBLOCK).open(path).map_err(failed)?;
        let meta = source.metadata().map_err(failed)?;
        if !meta.is_file() {
            return Err(format!("{shown} is no plain file"));
        }
        let version = Version::of(&meta);
        seen.insert(path.clone(), Some(version.clone()));
        if copied_before(aside, path, &mut source, &version, &mut before) {
            continue;
        }
        let name = copied.len().to_string();
        let mut target = std::fs::OpenOptions::new().write(true).create_new(true).mode(0o600).open(dir.join(&name)).map_err(failed)?;
        reflinks = reflinks && meta.len() > 0 && shares(&source, &target) || reflinks && meta.len() == 0;
        if reflinks {
            shared_bytes += meta.len();
        } else {
            whole_bytes += meta.len();
            if whole_bytes > WHOLE {
                return Err(format!("it is more than {} MB, which this disk would have to write whole", WHOLE >> 20));
            }
            if free(&target).is_some_and(|free| free < meta.len() + FREE) {
                return Err("the disk is almost full".into());
            }
            std::io::copy(&mut source, &mut target).map_err(failed)?;
            whole.push(name.clone());
        }
        if shared_bytes > SHARED {
            return Err(format!("it is more than {} GB", SHARED >> 30));
        }
        // Whole, and of one version: not one that was being written.
        let now = source.metadata().map_err(failed)?;
        if target.metadata().map_err(failed)?.len() != meta.len() || Version::of(&now) != version {
            return Err(format!("{shown} is being written right now"));
        }
        copied.push(Copy { path: named, kept: Is::File { name, size: meta.len(), mode: meta.permissions().mode() & 0o7777, version } });
    }
    Ok((copied, whole))
}

/// Have the copies on the disk before the files they are of go: a whole copy may still be only in
/// memory. One that shares its blocks is of what the disk has.
fn settle(dir: &Path, copied: &[Copy], whole: &[String]) -> std::io::Result<()> {
    if whole.len() > 32 {
        // SAFETY: the folder is open for the call, which takes its number and nothing else.
        let at = File::open(dir)?;
        if unsafe { libc::syncfs(at.as_raw_fd()) } != 0 {
            return Err(std::io::Error::last_os_error());
        }
    } else {
        for name in whole {
            File::open(dir.join(name))?.sync_all()?;
        }
    }
    for file in copied {
        if let Is::File { name, size, .. } = &file.kept {
            if std::fs::symlink_metadata(dir.join(name))?.len() != *size {
                return Err(std::io::Error::other("a copy came out short"));
            }
        }
    }
    Ok(())
}

fn free(file: &File) -> Option<u64> {
    // SAFETY: plain data the call fills in, of a file that is open.
    let mut stat: libc::statvfs = unsafe { std::mem::zeroed() };
    (unsafe { libc::fstatvfs(file.as_raw_fd(), &mut stat) } == 0).then(|| stat.f_bavail as u64 * stat.f_frsize as u64)
}

/// One thing a call takes away as it is on disk.
struct Top<'l> {
    path: PathBuf,
    loss: &'l Loss,
}

/// The files `losses` take away that neither git nor the agent has, each where it is. What was
/// looked at and is no copy's (the agent's own, what is not there) goes in `seen`.
fn lost(root: &Path, losses: &[Loss], made: &[(PathBuf, u64)], seen: &mut BTreeMap<PathBuf, Option<Version>>) -> Result<BTreeSet<PathBuf>, String> {
    let mut tops: Vec<Top<'_>> = Vec::new();
    for loss in losses {
        for path in matched(root, &loss.path)? {
            match std::fs::symlink_metadata(&path) {
                Ok(meta) => {
                    if loss.over && meta.is_dir() {
                        links(root, &path, &mut tops, loss)?;
                    }
                    tops.push(Top { path, loss });
                }
                Err(error) if matches!(error.kind(), std::io::ErrorKind::NotFound | std::io::ErrorKind::NotADirectory) => { seen.insert(path, None); }
                Err(error) => return Err(format!("{}: {error}", path.display())),
            }
            if tops.len() > FILES {
                return Err(many());
            }
        }
    }
    let mut files = BTreeSet::new();
    let mut walked = 0;
    // What is in a repository of its own inside the project, git says nothing of: all of it counts.
    let (nested, tops): (Vec<_>, Vec<_>) = tops.into_iter().partition(|top| top.path.ancestors().skip(1).take_while(|dir| dir.starts_with(root) && *dir != root).any(|dir| std::fs::symlink_metadata(dir.join(".git")).is_ok()));
    for top in &nested {
        if matches!(top.loss.of, Of::Changed | Of::Untracked { .. }) {
            return Err("it is in a repository of its own".into());
        }
        walk(&top.path, &mut walked, &mut |path| { files.insert(path.to_path_buf()); Ok(()) })?;
    }
    if !tops.is_empty() {
        let mut at: HashMap<&Path, Vec<&Top<'_>>> = HashMap::new();
        tops.iter().for_each(|top| at.entry(&top.path).or_default().push(top));
        for (path, status) in unsaved(root, &tops)? {
            let mut over: Vec<&Top<'_>> = path.ancestors().take_while(|dir| dir.starts_with(root)).filter_map(|dir| at.get(dir)).flatten().copied().collect();
            if path.is_dir() {
                over.extend(tops.iter().filter(|top| top.path != path && top.path.starts_with(&path)));
            }
            for top in over {
                let wanted = match &top.loss.of {
                    Of::All | Of::Named(_) => true,
                    Of::Changed => {
                        if !matches!(status, Status::Changed { .. }) { continue }
                        if status == (Status::Changed { twice: true }) {
                            return Err(format!("{} is staged and changed again since", path.strip_prefix(root).unwrap_or(&path).display()));
                        }
                        true
                    }
                    Of::Untracked { ignored, plain } => status == Status::Untracked && *plain || status == Status::Ignored && *ignored,
                };
                if !wanted {
                    continue;
                }
                let fits = |path: &Path| match &top.loss.of {
                    // Its own name too: `find Saved/* -name Old` takes `Saved/Old`.
                    Of::Named(name) => path.strip_prefix(top.path.parent().unwrap_or(root)).is_ok_and(|rest| has(rest, name)),
                    _ => true,
                };
                match std::fs::symlink_metadata(&path) {
                    // A repository inside the project, which git names whole.
                    Ok(meta) if meta.is_dir() => {
                        if matches!(top.loss.of, Of::Untracked { .. }) {
                            // `git clean` leaves it.
                            continue;
                        }
                        if top.loss.of == Of::Changed {
                            return Err("it holds a repository of its own".into());
                        }
                        let from = if top.path.starts_with(&path) { &top.path } else { &path };
                        walk(from, &mut walked, &mut |path| { if fits(path) { files.insert(path.to_path_buf()); } Ok(()) })?;
                    }
                    Ok(_) if path.starts_with(&top.path) && fits(&path) => { files.insert(path.clone()); }
                    // Gone already: nothing there to lose.
                    _ => {}
                }
            }
        }
    }
    files.retain(|file| {
        let Ok(meta) = std::fs::symlink_metadata(file) else { return true };
        let own = made.iter().any(|(made, stamp)| made == file && *stamp == crate::risky::stamp(&meta));
        if own {
            seen.insert(file.clone(), Some(Version::of(&meta)));
        }
        !own
    });
    if files.len() > FILES {
        return Err(many());
    }
    // All of the project at once is asked about, whatever is copied; written over, only where it
    // holds something of the person's.
    if losses.iter().any(|loss| loss.of == Of::All && whole(root, &loss.path) && (!loss.over || !files.is_empty())) {
        return Err("it is your whole project".into());
    }
    if files.iter().any(|file| file.strip_prefix(root).is_ok_and(crate::risky::guarded)) {
        return Err("it holds what sets up the agent's tools".into());
    }
    for loss in losses {
        if let Of::Named(name) = &loss.of {
            // `find .` goes into git's own folder too.
            if loss.path == root || loss.path.parent() == Some(root) && loss.path.file_name().is_some_and(globs) {
                walk(&root.join(".git"), &mut walked, &mut |path| match has(path.strip_prefix(root).unwrap_or(path), name) {
                    true => Err("it reaches into git's own folder".into()),
                    false => Ok(()),
                })?;
            }
        }
    }
    Ok(files)
}

/// Whether some part of `path` is of the name `name`, a glob.
fn has(path: &Path, name: &str) -> bool {
    path.components().any(|part| crate::plain_work::fits(name, &part.as_os_str().to_string_lossy()))
}

fn globs(text: &OsStr) -> bool {
    text.as_bytes().iter().any(|c| b"*?[".contains(c))
}

/// Whether `path` is the project, or a glob in it that spares nothing by name.
fn whole(root: &Path, path: &Path) -> bool {
    path == root || path.parent() == Some(root) && path.file_name().is_some_and(|name| globs(name) && !name.as_bytes().iter().any(u8::is_ascii_alphanumeric))
}

/// What `path` stands for: itself, or what the glob in its last part matches there. One in an
/// earlier part (`**`) stands for all of the folder before it.
fn matched(root: &Path, path: &Path) -> Result<Vec<PathBuf>, String> {
    let parts: Vec<Component<'_>> = path.components().collect();
    let Some(first) = parts.iter().position(|part| globs(part.as_os_str())) else { return Ok(vec![path.to_path_buf()]) };
    // A name that holds such a letter and is there is that file.
    let mut found: Vec<PathBuf> = std::fs::symlink_metadata(path).is_ok().then(|| path.to_path_buf()).into_iter().collect();
    let dir: PathBuf = parts[..first].iter().collect();
    // More than the usual letters of a glob (zsh's own, `{a,b}`): all of the folder.
    let pattern = parts[first].as_os_str().to_string_lossy();
    if first + 1 < parts.len() || pattern.contains(['(', ')', '{', '}', '#', '^', '~', '<', '>', '|', '\\']) {
        found.push(dir);
        return Ok(found);
    }
    let entries = match std::fs::read_dir(&dir) {
        Ok(entries) => entries,
        Err(error) if matches!(error.kind(), std::io::ErrorKind::NotFound | std::io::ErrorKind::NotADirectory) => return Ok(found),
        Err(error) => return Err(error.to_string()),
    };
    for (at, entry) in entries.enumerate() {
        if at > WALK {
            return Err(many());
        }
        let name = entry.map_err(|error| error.to_string())?.file_name();
        if (dir != root || name != ".git") && crate::plain_work::fits(&pattern, &name.to_string_lossy()) {
            found.push(dir.join(name));
        }
    }
    Ok(found)
}

/// Every file under `path`, itself when it is one; links are files. Fails past [`WALK`].
fn walk(path: &Path, walked: &mut usize, each: &mut dyn FnMut(&Path) -> Result<(), String>) -> Result<(), String> {
    *walked += 1;
    if *walked > WALK {
        return Err(many());
    }
    let shown = |error: std::io::Error| format!("{}: {error}", path.display());
    let meta = std::fs::symlink_metadata(path).map_err(shown)?;
    if meta.is_dir() {
        for entry in std::fs::read_dir(path).map_err(shown)? {
            walk(&entry.map_err(shown)?.path(), walked, each)?;
        }
    } else if meta.is_file() || meta.is_symlink() {
        each(path)?;
    }
    Ok(())
}

/// What is written over a folder goes where its links lead: a file of the project's is written
/// over there too, and a folder is one Relay does not follow.
fn links<'l>(root: &Path, dir: &Path, tops: &mut Vec<Top<'l>>, loss: &'l Loss) -> Result<(), String> {
    let mut found = Vec::new();
    walk(dir, &mut 0, &mut |path| {
        if std::fs::symlink_metadata(path).is_ok_and(|meta| meta.is_symlink()) {
            let to = crate::guardrail::resolve(path);
            if to.starts_with(root) {
                if to.is_dir() {
                    return Err(format!("{} leads to another folder of the project", path.display()));
                }
                found.push(to);
            }
        }
        Ok(())
    })?;
    tops.extend(found.into_iter().filter(|path| path.exists()).map(|path| Top { path, loss }));
    Ok(())
}

#[derive(Debug, Clone, Copy, PartialEq)]
enum Status {
    Untracked,
    Ignored,
    /// `twice`: what is staged is neither what is committed nor what the file holds.
    Changed { twice: bool },
}

/// What git has no copy of among `tops`: files, and repositories inside the project as folders.
fn unsaved(root: &Path, tops: &[Top<'_>]) -> Result<Vec<(PathBuf, Status)>, String> {
    let mut specs: BTreeSet<&Path> = tops.iter().map(|top| if tops.len() > SPECS { top.path.parent().unwrap_or(root) } else { &top.path }).collect();
    if specs.iter().any(|spec| !spec.starts_with(root)) {
        return Err("it is not in the project".into());
    }
    if specs.len() > SPECS || specs.contains(root) {
        specs = [root].into();
    }
    let git = |args: &[&str]| {
        let mut git = Command::new("git");
        for name in ["GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE"] {
            git.env_remove(name);
        }
        git.env("LC_ALL", "C").args(["--no-optional-locks", "--literal-pathspecs", "-c", "core.fsmonitor=false", "-C"]).arg(root).args(args).arg("--")
            .args(specs.iter().map(|spec| spec.strip_prefix(root).ok().filter(|spec| !spec.as_os_str().is_empty()).unwrap_or(Path::new("."))));
        match crate::proc::output_with_timeout(&mut git, WITHIN) {
            // A folder git could not look in is one it says nothing of.
            Ok(Some(out)) if out.status.success() && !String::from_utf8_lossy(&out.stderr).contains("could not open directory") => Ok(out.stdout),
            _ => Err("git could not say what it holds".to_string()),
        }
    };
    // What git was told not to look at (`assume-unchanged`, `skip-worktree`) may have changed, and a
    // submodule's own files are not this repository's.
    let (status, tracked) = std::thread::scope(|scope| {
        let tracked = scope.spawn(|| git(&["ls-files", "-z", "-v", "-s"]));
        let changed = tops.iter().all(|top| top.loss.of == Of::Changed);
        let (ignored, untracked) = if changed { ("--ignored=no", "--untracked-files=no") } else { ("--ignored=traditional", "--untracked-files=all") };
        (git(&["status", "--porcelain=v1", "-z", "--no-renames", ignored, untracked, "--ignore-submodules=none"]), tracked.join())
    });
    let tracked = tracked.map_err(|_| "git could not say what it tracks".to_string())??;
    let mut found = Vec::new();
    let mut known = HashSet::new();
    for entry in status?.split(|c| *c == 0).filter(|entry| entry.len() > 3) {
        let path = root.join(OsStr::from_bytes(&entry[3..]));
        // Without a last `/`, which marks a repository of its own.
        let path: PathBuf = path.components().collect();
        let status = match &entry[..2] {
            b"??" => Status::Untracked,
            b"!!" => Status::Ignored,
            xy => Status::Changed { twice: xy[0] != b' ' && xy[1] != b' ' },
        };
        if known.insert(path.clone()) {
            found.push((path, status));
        }
    }
    for entry in tracked.split(|c| *c == 0) {
        // `H 100644 <sha> 0\t<path>`.
        let Some(tab) = entry.iter().position(|c| *c == b'\t') else { continue };
        if entry[0].is_ascii_lowercase() || entry[0] == b'S' || entry[2..].starts_with(b"160000") {
            let path = root.join(OsStr::from_bytes(&entry[tab + 1..]));
            if known.insert(path.clone()) {
                found.push((path, Status::Changed { twice: false }));
            }
        }
    }
    Ok(found)
}

/// The copies in `aside` of files in `root`, newest first.
pub fn list(aside: &Path, root: &Path) -> Vec<Copies> {
    let root = crate::guardrail::resolve(root);
    let mut numbers: Vec<u32> = numbers(aside).collect();
    numbers.sort_unstable_by(|a, b| b.cmp(a));
    numbers.into_iter().filter_map(|n| read(aside, n)).filter(|copies| copies.root == root).collect()
}

fn read(aside: &Path, n: u32) -> Option<Copies> {
    serde_json::from_slice(&std::fs::read(aside.join(n.to_string()).join("what.json")).ok()?).ok()
}

/// What [`restore`] did.
#[derive(Debug, Default)]
pub struct Restored {
    pub files: Vec<PathBuf>,
    /// Those left as they are, and why.
    pub left: Vec<(PathBuf, String)>,
    /// The copies of what was there, to take this back.
    pub undo: Option<u32>,
}

/// Put the copies `n` back in `root`, only those under `only` when it names any. What is there now
/// and git does not have is put aside first; when it cannot be, nothing is put back.
pub fn restore(aside: &Path, root: &Path, session: &str, n: u32, only: &[PathBuf]) -> Result<Restored, String> {
    let root = crate::guardrail::resolve(root);
    let held = File::open(aside.join("lock")).and_then(|lock| lock.lock_shared().map(|()| lock));
    let copies = read(aside, n).filter(|copies| copies.root == root).ok_or_else(|| format!("there are no copies {n} of this folder's files"))?;
    let dir = aside.join(n.to_string());
    let mut out = Restored::default();
    let mut files: Vec<(&Copy, PathBuf)> = Vec::new();
    for copy in copies.files.iter().filter(|copy| only.is_empty() || only.iter().any(|only| copy.path.starts_with(only))) {
        let plain = copy.path.components().all(|part| matches!(part, Component::Normal(_)));
        let at = root.join(&copy.path);
        let place = at.parent().map(crate::guardrail::resolve).filter(|dir| plain && dir.starts_with(&root)).zip(at.file_name()).map(|(dir, name)| dir.join(name));
        match place {
            Some(place) if !std::fs::symlink_metadata(&place).is_ok_and(|meta| meta.is_dir()) => files.push((copy, place)),
            Some(_) => out.left.push((copy.path.clone(), "a folder is there now".into())),
            None => out.left.push((copy.path.clone(), "its folder leads out of the project now".into())),
        }
    }
    let losses: Vec<Loss> = files.iter().map(|(_, path)| Loss { path: path.clone(), over: false, of: Of::All }).collect();
    // Not under the glob letters a name may hold: `keep` takes such a name for itself too.
    let kept = keep(&root, aside, session, &losses, &[]).map_err(|why| format!("what is there now could not be put aside first: {why}"))?;
    out.undo = kept.copies;
    if !kept.stands() {
        return Err("the files are being written right now".into());
    }
    for (copy, path) in files {
        match put(&dir, &copy.kept, &path, n) {
            Ok(()) => out.files.push(copy.path.clone()),
            Err(error) => out.left.push((copy.path.clone(), error.to_string())),
        }
    }
    drop(held);
    Ok(out)
}

/// Written beside its place and moved over it, so a reader sees the old one or the new one.
fn put(dir: &Path, kept: &Is, path: &Path, n: u32) -> std::io::Result<()> {
    let parent = path.parent().ok_or_else(|| std::io::Error::other("it has no folder"))?;
    std::fs::create_dir_all(parent)?;
    let part = parent.join(format!(".relay-{n}-{}.part", std::process::id()));
    let _ = std::fs::remove_file(&part);
    let written = match kept {
        Is::Link(to) => std::os::unix::fs::symlink(to, &part),
        Is::File { name, size, mode, .. } => File::open(dir.join(name)).and_then(|mut source| {
            let mut target = std::fs::OpenOptions::new().write(true).create_new(true).open(&part)?;
            if !shares(&source, &target) {
                std::io::copy(&mut source, &mut target)?;
            }
            if target.metadata()?.len() != *size {
                return Err(std::io::Error::other("its copy is not whole"));
            }
            target.set_permissions(std::fs::Permissions::from_mode(*mode))
        }),
    };
    written.and_then(|()| std::fs::rename(&part, path)).inspect_err(|_| { let _ = std::fs::remove_file(&part); })
}

/// Let go of copies past [`DAYS`], [`TOTAL`] and [`CALLS`], the oldest first, and of what a hook that
/// stopped left. Answers how many calls' went. Not while a hook copies.
pub fn sweep(aside: &Path, now: SystemTime) -> usize {
    let Ok(lock) = File::open(aside.join("lock")) else { return 0 };
    if lock.try_lock().is_err() {
        return 0;
    }
    let mut all: Vec<(SystemTime, u64, PathBuf)> = numbers(aside).filter_map(|n| {
        let dir = aside.join(n.to_string());
        let at = std::fs::metadata(dir.join("what.json")).or_else(|_| std::fs::metadata(&dir)).and_then(|meta| meta.modified()).ok()?;
        let size = if dir.join("what.json").exists() {
            std::fs::read_dir(&dir).into_iter().flatten().flatten().filter_map(|entry| Some(entry.metadata().ok()?.size())).sum()
        } else {
            u64::MAX
        };
        Some((at, size, dir))
    }).collect();
    all.sort_by_key(|one| std::cmp::Reverse(one.0));
    let (mut bytes, mut gone) = (0u64, Vec::new());
    for (at, (when, size, dir)) in all.into_iter().enumerate() {
        let age = now.duration_since(when).unwrap_or_default();
        bytes = if size == u64::MAX { bytes } else { bytes.saturating_add(size) };
        let past = size == u64::MAX || age > Duration::from_secs(DAYS * 24 * 60 * 60) || bytes > TOTAL || at >= CALLS;
        if past && age > FRESH {
            // Out of the way under the lock, removed after it.
            let away = aside.join(format!("gone-{}", dir.file_name().unwrap_or_default().to_string_lossy()));
            if std::fs::rename(&dir, &away).is_ok() {
                gone.push(away);
            }
        }
    }
    for entry in std::fs::read_dir(aside.join("last")).into_iter().flatten().flatten() {
        let there = std::fs::read_to_string(entry.path()).is_ok_and(|to| aside.join(to).is_file());
        if !there {
            let _ = std::fs::remove_file(entry.path());
        }
    }
    drop(lock);
    // Those an earlier sweep did not finish with, too.
    let left = std::fs::read_dir(aside).into_iter().flatten().flatten().filter(|entry| entry.file_name().to_string_lossy().starts_with("gone-")).map(|entry| entry.path());
    left.for_each(|dir| { let _ = std::fs::remove_dir_all(dir); });
    gone.len()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::ffi::OsStringExt;

    struct Place {
        _dir: tempfile::TempDir,
        root: PathBuf,
        aside: PathBuf,
    }

    impl Place {
        fn new() -> Place {
            let dir = tempfile::tempdir().unwrap();
            let base = std::fs::canonicalize(dir.path()).unwrap();
            let place = Place { _dir: dir, root: base.join("game"), aside: base.join("store/undo/aside") };
            std::fs::create_dir_all(&place.root).unwrap();
            assert!(Command::new("git").args(["init", "-q"]).current_dir(&place.root).status().unwrap().success());
            place
        }
        fn write(&self, path: &str, text: &str) -> PathBuf {
            let path = self.root.join(path);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(&path, text).unwrap();
            path
        }
        fn keep(&self, path: &str, over: bool) -> Result<Kept, String> {
            keep(&self.root, &self.aside, "calm-otter", &[Loss { path: self.root.join(path), over, of: Of::All }], &[])
        }
        fn copies(&self) -> Vec<(PathBuf, Is)> {
            list(&self.aside, &self.root).into_iter().flat_map(|copies| copies.files).map(|file| (file.path, file.kept)).collect()
        }
        fn text(&self, n: u32, path: &str) -> Option<String> {
            let copies = read(&self.aside, n)?;
            let file = copies.files.iter().find(|file| file.path == Path::new(path))?;
            let Is::File { name, .. } = &file.kept else { return None };
            std::fs::read_to_string(self.aside.join(n.to_string()).join(name)).ok()
        }
    }

    #[test]
    fn links_are_kept_as_links_and_what_is_written_through_them_is_kept_too() {
        let place = Place::new();
        let outside = place.root.with_file_name("outside");
        std::fs::create_dir_all(&outside).unwrap();
        std::fs::write(outside.join("theirs.txt"), "theirs").unwrap();
        place.write("Real/a.txt", "a");
        place.write("Saved/b.txt", "b");
        std::os::unix::fs::symlink(&outside, place.root.join("Saved/out")).unwrap();
        std::os::unix::fs::symlink("../Real/a.txt", place.root.join("Saved/to-a")).unwrap();
        // Deleted, a link goes and what it leads to stays: neither is followed.
        let kept = place.keep("Saved", false).unwrap();
        let copies = place.copies();
        assert_eq!(copies.len(), 3, "{copies:?}");
        assert!(copies.contains(&("Saved/out".into(), Is::Link(outside.clone()))) && copies.contains(&("Saved/to-a".into(), Is::Link("../Real/a.txt".into()))));
        std::fs::remove_dir_all(place.root.join("Saved")).unwrap();
        let back = restore(&place.aside, &place.root, "user", kept.copies.unwrap(), &[]).unwrap();
        assert_eq!(back.files.len(), 3);
        assert_eq!(std::fs::read_link(place.root.join("Saved/out")).unwrap(), outside);
        // Written over, what a link in it leads to is written over as well.
        let kept = place.keep("Saved", true).unwrap();
        assert_eq!(place.text(kept.copies.unwrap(), "Real/a.txt").as_deref(), Some("a"));
        std::os::unix::fs::symlink("../Real", place.root.join("Saved/dir")).unwrap();
        assert!(place.keep("Saved", true).unwrap_err().contains("another folder"));
        // A copy is not put back through a folder that leads out of the project now.
        std::fs::remove_dir_all(place.root.join("Saved")).unwrap();
        std::os::unix::fs::symlink(&outside, place.root.join("Saved")).unwrap();
        let back = restore(&place.aside, &place.root, "user", 1, &[PathBuf::from("Saved/b.txt")]).unwrap();
        assert!(back.files.is_empty() && back.left.len() == 1 && !outside.join("b.txt").exists(), "{back:?}");
    }

    #[test]
    fn a_file_changed_since_its_copy_does_not_stand() {
        let place = Place::new();
        let file = place.write("a.txt", "one");
        let kept = place.keep("a.txt", true).unwrap();
        assert!(kept.stands());
        // Another takes its name, of the same size.
        let other = place.write("b.txt", "two");
        std::fs::rename(other, &file).unwrap();
        assert!(!kept.stands());
        let again = place.keep("a.txt", true).unwrap();
        assert_eq!(place.text(again.copies.unwrap(), "a.txt").as_deref(), Some("two"));
        assert_eq!(place.text(kept.copies.unwrap(), "a.txt").as_deref(), Some("one"));
        // Unchanged, or the same again, it is not copied twice.
        assert_eq!(place.keep("a.txt", true).unwrap().copies, None);
        std::fs::write(&file, "two").unwrap();
        assert_eq!(place.keep("a.txt", true).unwrap().copies, None);
        // What was not there and is now does not stand either.
        let none = place.keep("new.txt", true).unwrap();
        assert!(none.stands() && none.copies.is_none());
        place.write("new.txt", "the person's");
        assert!(!none.stands());
        // A last copy that is gone, or cut short, is none.
        std::fs::write(place.aside.join("2/0"), "t").unwrap();
        assert!(place.keep("a.txt", true).unwrap().copies.is_some());
    }

    #[test]
    fn odd_names_are_kept_or_said() {
        let place = Place::new();
        let odd = ["a\nb.txt", " c ", "d\te\"f", "g[1].png", "-rf", "é.txt", ":(top)x", "h -> i"];
        for name in odd {
            place.write(&format!("Saved/{name}"), name);
        }
        let n = place.keep("Saved", false).unwrap().copies.unwrap();
        for name in odd {
            assert_eq!(place.text(n, &format!("Saved/{name}")).as_deref(), Some(name));
        }
        for name in odd {
            assert!(place.keep(&format!("Saved/{name}"), true).unwrap().copies.is_none(), "{name:?} is found by its name, and kept already");
            place.write(&format!("Saved/{name}"), "changed");
            assert!(place.keep(&format!("Saved/{name}"), true).unwrap().copies.is_some(), "{name:?}");
        }
        // One that is no text cannot be written down: not passed over.
        let bad = place.root.join("Saved").join(std::ffi::OsString::from_vec(b"x\xff.txt".to_vec()));
        if std::fs::write(bad, "x").is_ok() {
            assert!(place.keep("Saved", false).unwrap_err().contains("write down"));
        }
    }

    #[test]
    fn what_cannot_be_kept_whole_is_not_let_go() {
        let place = Place::new();
        place.write("Saved/a.txt", "a");
        // No room, or no place to write.
        std::fs::create_dir_all(place.aside.parent().unwrap()).unwrap();
        std::fs::write(&place.aside, "a file is here").unwrap();
        assert!(place.keep("Saved", false).is_err());
        std::fs::remove_file(&place.aside).unwrap();
        // One it may not read (root reads all).
        let closed = place.write("Saved/closed.txt", "x");
        std::fs::set_permissions(&closed, std::fs::Permissions::from_mode(0o000)).unwrap();
        if File::open(&closed).is_err() {
            assert!(place.keep("Saved", false).unwrap_err().contains("closed.txt"));
            assert!(numbers(&place.aside).next().is_none() && place.copies().is_empty(), "nothing half done is left");
        }
        std::fs::remove_file(&closed).unwrap();
        // Secrets, the whole project, too many, too much.
        place.write("Saved/.env", "KEY=1");
        assert!(place.keep("Saved", false).unwrap_err().contains("secrets"));
        std::fs::remove_file(place.root.join("Saved/.env")).unwrap();
        assert!(place.keep("", false).unwrap_err().contains("whole project") && place.keep("*", false).unwrap_err().contains("whole project"));
        File::create(place.root.join("Saved/large.bin")).unwrap().set_len(SHARED + 1).unwrap();
        assert!(place.keep("Saved", false).unwrap_err().contains("more than"));
        std::fs::remove_file(place.root.join("Saved/large.bin")).unwrap();
        for n in 0..=FILES {
            place.write(&format!("Saved/many/{n}"), "x");
        }
        assert!(place.keep("Saved", false).unwrap_err().contains("files"));
        assert!(place.keep("Saved/many/1*", false).is_ok());
    }

    #[test]
    fn calls_at_once_each_have_their_copies() {
        let place = Place::new();
        for n in 0..8 {
            place.write(&format!("Saved/{n}/a.txt"), &n.to_string());
            place.write("Saved/shared.txt", "shared");
        }
        let ns: Vec<u32> = std::thread::scope(|scope| {
            let all: Vec<_> = (0..8).map(|n| { let place = &place; scope.spawn(move || {
                let of = |path: String| Loss { path: place.root.join(path), over: false, of: Of::All };
                keep(&place.root, &place.aside, "calm-otter", &[of(format!("Saved/{n}")), of("Saved/shared.txt".into())], &[]).unwrap().copies.unwrap()
            }) }).collect();
            all.into_iter().map(|one| one.join().unwrap()).collect()
        });
        assert_eq!(ns.iter().collect::<HashSet<_>>().len(), 8);
        for (at, n) in ns.iter().enumerate() {
            assert_eq!(place.text(*n, &format!("Saved/{at}/a.txt")), Some(at.to_string()));
        }
        assert!(ns.iter().any(|n| place.text(*n, "Saved/shared.txt").as_deref() == Some("shared")));
    }

    #[test]
    fn old_copies_go_and_new_ones_stay() {
        let place = Place::new();
        for n in 1..=3 {
            place.write("a.txt", &n.to_string());
            place.keep("a.txt", true).unwrap();
        }
        std::fs::create_dir(place.aside.join("9")).unwrap();
        let days = |n: u64| SystemTime::now() + Duration::from_secs(n * 24 * 60 * 60);
        assert_eq!(sweep(&place.aside, SystemTime::now()), 0, "a hook may be at it");
        // A child another test starts holds the lock too, from its fork to its exec.
        let swept = |now| (0..500).map(|_| { std::thread::sleep(Duration::from_millis(2)); sweep(&place.aside, now) }).find(|gone| *gone > 0).unwrap_or(0);
        assert_eq!(swept(days(1)), 1, "what a hook left half done");
        File::open(place.aside.join("2/what.json")).unwrap().set_modified(days(10)).unwrap();
        let held = File::open(place.aside.join("lock")).unwrap();
        held.lock_shared().unwrap();
        assert_eq!(sweep(&place.aside, days(DAYS + 1)), 0, "not while a hook copies");
        drop(held);
        assert_eq!(swept(days(DAYS + 1)), 2);
        assert_eq!(list(&place.aside, &place.root).iter().map(|copies| copies.n).collect::<Vec<_>>(), [2]);
        assert!(place.keep("a.txt", true).unwrap().copies.is_some(), "its last copy went, so it is copied again");
    }

    #[test]
    fn what_is_put_back_can_be_taken_back() {
        let place = Place::new();
        place.write("a.txt", "one");
        let n = place.keep("a.txt", true).unwrap().copies.unwrap();
        place.write("a.txt", "two");
        let back = restore(&place.aside, &place.root, "user", n, &[]).unwrap();
        assert_eq!(std::fs::read_to_string(place.root.join("a.txt")).unwrap(), "one");
        restore(&place.aside, &place.root, "user", back.undo.unwrap(), &[]).unwrap();
        assert_eq!(std::fs::read_to_string(place.root.join("a.txt")).unwrap(), "two");
        assert!(restore(&place.aside, &place.aside, "user", n, &[]).is_err(), "another folder's");
    }
}
