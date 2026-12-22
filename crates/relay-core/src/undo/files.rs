//! What a checkout's files were at a moment, and putting them back: the part of [`crate::undo`]
//! that touches the disk. A [`Shot`] is the commit the checkout was on and every file that
//! differed from it, each kept as a copy that shares its blocks with the original where the
//! filesystem can (Btrfs, XFS), so a large asset costs no time and no room.

use serde::{Deserialize, Serialize};
use std::borrow::Cow;
use std::cell::RefCell;
use std::collections::{BTreeMap, BTreeSet};
use std::os::unix::fs::{MetadataExt, PermissionsExt};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::Duration;

const GIT: Duration = Duration::from_secs(60);
/// A file larger than this is kept only where a copy shares its blocks.
const COPY_MAX: u64 = 64 << 20;
/// More changed files than this are not a turn's work but a build's or a download's that nobody
/// told git to ignore: no point is taken.
const FILES_MAX: usize = 20_000;

/// A version of a file, by what the filesystem says of it: the same one is never copied twice.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct Version {
    ino: u64,
    size: u64,
    modified: (i64, i64),
    changed: (i64, i64),
}

impl Version {
    pub(super) fn size(&self) -> u64 {
        self.size
    }
    pub(super) fn of(meta: &std::fs::Metadata) -> Version {
        Version { ino: meta.ino(), size: meta.len(), modified: (meta.mtime(), meta.mtime_nsec()), changed: (meta.ctime(), meta.ctime_nsec()) }
    }
    /// The name its copy is kept under.
    fn name(&self) -> String {
        format!("{:x}-{:x}-{:x}.{:x}-{:x}.{:x}", self.ino, self.size, self.modified.0, self.modified.1, self.changed.0, self.changed.1)
    }
}

/// How a file that differed from its commit was.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Kept {
    Absent,
    File { version: Version, mode: u32 },
    Link(String),
    /// Too large to copy where a copy would take the room.
    TooLarge(Version),
}

impl Kept {
    /// The name of its copy, when it has one.
    pub fn copy(&self) -> Option<String> {
        match self { Kept::File { version, .. } => Some(version.name()), _ => None }
    }
}

/// A checkout at a moment.
#[derive(Debug, Clone, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct Shot {
    /// The commit it was on.
    pub head: String,
    /// How long its record of where HEAD went was: what follows happened since.
    pub log: u64,
    /// Every file that differed from that commit.
    pub files: BTreeMap<String, Kept>,
}

/// The files of `worktree` as they are now, with copies in `kept` of those not kept yet. `None`
/// where there is nothing to go by: no commit, or no repository.
pub fn shoot(worktree: &Path, kept: &Path) -> Result<Option<Shot>, String> {
    let Ok(repo) = gix::open(worktree) else { return Ok(None) };
    let Ok(head) = repo.head_id() else { return Ok(None) };
    let head = head.to_string();
    let log = std::fs::metadata(repo.git_dir().join("logs/HEAD")).map_or(0, |meta| meta.len());
    let changed = crate::handlers::overlap::changed_files(worktree).map_err(|error| error.message)?;
    if changed.len() > FILES_MAX {
        return Err(format!("{} files changed", changed.len()));
    }
    let mut files = BTreeMap::new();
    for path in changed {
        if let Some(was) = keep(&worktree.join(&path), kept).map_err(|error| format!("{path}: {error}"))? {
            files.insert(path, was);
        }
    }
    Ok(Some(Shot { head, log, files }))
}

/// Keep one file as it is. `None` for a folder: a repository inside this one, which is its own.
fn keep(path: &Path, kept: &Path) -> std::io::Result<Option<Kept>> {
    // One written while it is copied is copied again: a copy is of one version or of none.
    for _ in 0..3 {
        let meta = match std::fs::symlink_metadata(path) {
            Ok(meta) => meta,
            Err(error) if matches!(error.kind(), std::io::ErrorKind::NotFound | std::io::ErrorKind::NotADirectory) => return Ok(Some(Kept::Absent)),
            Err(error) => return Err(error),
        };
        if meta.is_symlink() {
            return Ok(Some(Kept::Link(std::fs::read_link(path)?.to_string_lossy().into_owned())));
        }
        if !meta.is_file() {
            return Ok(None);
        }
        let version = Version::of(&meta);
        let copy = kept.join(version.name());
        if !copy.exists() {
            std::fs::create_dir_all(kept)?;
            let part = kept.join(format!("{}.part", version.name()));
            if !copied(path, &part, meta.len())? {
                return Ok(Some(Kept::TooLarge(version)));
            }
            std::fs::rename(&part, &copy)?;
            if std::fs::symlink_metadata(path).map(|now| Version::of(&now)).ok().as_ref() != Some(&version) {
                let _ = std::fs::remove_file(&copy);
                continue;
            }
        }
        return Ok(Some(Kept::File { version, mode: meta.permissions().mode() }));
    }
    // Written without a pause (a log): nobody's work to go back to.
    Ok(None)
}

/// Have the empty file `target` hold what `source` does by sharing its blocks; false, and still
/// empty, where the filesystem cannot.
pub(super) fn shares(source: &std::fs::File, target: &std::fs::File) -> bool {
    use std::os::fd::AsRawFd;
    // SAFETY: both files are open; the call takes their numbers and nothing else.
    unsafe { libc::ioctl(target.as_raw_fd(), libc::FICLONE as _, source.as_raw_fd()) == 0 }
}

/// Copy `from` to `to`, sharing its blocks where the filesystem can; false when it cannot and the
/// file is too large to copy whole.
fn copied(from: &Path, to: &Path, size: u64) -> std::io::Result<bool> {
    let source = std::fs::File::open(from)?;
    let target = std::fs::File::create(to)?;
    if shares(&source, &target) {
        return Ok(true);
    }
    if size > COPY_MAX {
        drop(target);
        let _ = std::fs::remove_file(to);
        return Ok(false);
    }
    let (mut source, mut target) = (source, target);
    std::io::copy(&mut source, &mut target)?;
    Ok(true)
}

fn hash(path: &Path) -> Option<String> {
    use {sha2::Digest, std::io::Read};
    let (mut hash, mut file, mut piece) = (sha2::Sha256::new(), std::fs::File::open(path).ok()?, vec![0; 1 << 20]);
    loop {
        match file.read(&mut piece).ok()? {
            0 => return Some(crate::hex(&hash.finalize())),
            read => hash.update(&piece[..read]),
        }
    }
}

/// Where HEAD went between two shots: the files the checkout's own commits changed, and the
/// commits of others it took in (`base` to `tip`), by a rebase, a merge, a pull or a switch.
#[derive(Debug, Clone, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct Moved {
    pub own: BTreeSet<String>,
    pub taken: Vec<(String, String)>,
}

/// Read from git's own record of HEAD in this checkout (`logs/HEAD`).
pub fn moved(worktree: &Path, from: &Shot, to: &Shot) -> Moved {
    let mut moved = Moved::default();
    if from.head == to.head {
        return moved;
    }
    let mut own = |a: &str, b: &str| moved.own.extend(names(worktree, a, b));
    let steps = gix::open(worktree).ok().and_then(|repo| std::fs::read(repo.git_dir().join("logs/HEAD")).ok())
        .and_then(|log| log.get(from.log as usize..to.log as usize).map(steps))
        .filter(|steps| steps.first().is_some_and(|step| step.0 == from.head) && steps.last().is_some_and(|step| step.1 == to.head));
    // Without the record (switched off, or cut short) all of it reads as the checkout's own.
    let Some(steps) = steps else {
        own(&from.head, &to.head);
        return moved;
    };
    let mut run: Option<(String, String)> = None;
    let mut taken = Vec::new();
    for (old, new, own_step) in steps {
        match (&mut run, own_step) {
            (Some(run), true) => run.1 = new,
            (None, true) => run = Some((old, new)),
            (_, false) => {
                if let Some((a, b)) = run.take() {
                    own(&a, &b);
                }
                if let Some(base) = git(worktree, &["merge-base", &old, &new], None).map(|base| String::from_utf8_lossy(&base).trim().to_string()).filter(|base| *base != new) {
                    taken.push((base, new));
                }
            }
        }
    }
    if let Some((a, b)) = run {
        own(&a, &b);
    }
    moved.taken = taken;
    moved
}

/// Each step of a piece of `logs/HEAD`: from, to, and whether it is a commit made here.
fn steps(log: &[u8]) -> Vec<(String, String, bool)> {
    String::from_utf8_lossy(log).lines().filter_map(|line| {
        let (who, what) = line.split_once('\t').unwrap_or((line, ""));
        let mut ids = who.split(' ');
        let (old, new) = (ids.next()?, ids.next()?);
        // `commit: …`, `commit (amend): …`, `rebase (pick): …`, `cherry-pick: …`, `revert: …`.
        let own = what.starts_with("commit") && !what.starts_with("commit (merge)") || what.starts_with("cherry-pick") || what.starts_with("revert")
            || what.starts_with("rebase") && !["(start)", "(finish)", "(abort)", ": checkout"].iter().any(|step| what.contains(step));
        (old != new).then(|| (old.to_string(), new.to_string(), own))
    }).collect()
}

/// The files commit `to` has differently from `from`.
pub(crate) fn names(worktree: &Path, from: &str, to: &str) -> Vec<String> {
    git(worktree, &["diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", from, to, "--"], None)
        .map(|out| out.split(|byte| *byte == 0).filter(|name| !name.is_empty()).map(|name| String::from_utf8_lossy(name).into_owned()).collect()).unwrap_or_default()
}

pub(crate) fn git(worktree: &Path, args: &[&str], input: Option<&[u8]>) -> Option<Vec<u8>> {
    let mut command = Command::new("git");
    command.arg("-C").arg(worktree).args(["-c", "core.quotePath=false", "-c", "color.ui=never"]).args(args).env("GIT_OPTIONAL_LOCKS", "0").env("GIT_LITERAL_PATHSPECS", "1");
    let out = match input {
        Some(input) => crate::proc::output_with_input(&mut command, input, GIT),
        None => crate::proc::output_with_timeout(&mut command, GIT),
    };
    let out = out.ok()??;
    if !out.status.success() {
        tracing::debug!(worktree = %worktree.display(), ?args, error = %String::from_utf8_lossy(&out.stderr).trim(), "git for an undo point");
        return None;
    }
    Some(out.stdout)
}

/// A file as it was, wherever that is kept.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Was {
    Absent,
    /// As commit `rev` has it: blob `oid`.
    Committed { rev: String, oid: String, mode: u32 },
    Copy { from: PathBuf, mode: u32 },
    Link(String),
    /// Two versions brought together.
    Text { bytes: Vec<u8>, mode: u32 },
    Lost,
}

impl Was {
    fn mode(&self) -> u32 {
        match self {
            Was::Committed { mode, .. } | Was::Copy { mode, .. } | Was::Text { mode, .. } => mode & 0o111,
            _ => 0,
        }
    }
}

/// Reads the files of one checkout as they were.
pub struct Reader<'a> {
    worktree: &'a Path,
    kept: &'a Path,
    repo: gix::Repository,
    /// What makes a committed file as a checkout writes it, from the first one asked for on.
    filters: RefCell<Option<(gix::filter::plumbing::Pipeline, gix::worktree::Stack)>>,
}

impl<'a> Reader<'a> {
    pub fn new(worktree: &'a Path, kept: &'a Path) -> Option<Reader<'a>> {
        Some(Reader { worktree, kept, repo: gix::open(worktree).ok()?, filters: RefCell::default() })
    }

    /// `path` as commit `rev` has it.
    pub fn committed(&self, rev: &str, path: &str) -> Was {
        let entry = || {
            let tree = self.repo.find_commit(gix::ObjectId::from_hex(rev.as_bytes()).ok()?).ok()?.tree().ok()?;
            let entry = tree.lookup_entry_by_path(path).ok()??;
            let mode = entry.mode();
            if mode.is_link() {
                return Some(Was::Link(String::from_utf8_lossy(&entry.object().ok()?.data).into_owned()));
            }
            mode.is_blob().then(|| Was::Committed { rev: rev.to_string(), oid: entry.object_id().to_string(), mode: if mode.is_executable() { 0o755 } else { 0o644 } })
        };
        entry().unwrap_or(Was::Absent)
    }

    /// `path` as it was at `shot`.
    pub fn at(&self, shot: &Shot, path: &str) -> Was {
        match shot.files.get(path) {
            None => self.committed(&shot.head, path),
            Some(Kept::Absent) => Was::Absent,
            Some(Kept::Link(to)) => Was::Link(to.clone()),
            Some(Kept::File { version, mode }) => {
                let from = self.kept.join(version.name());
                if from.exists() { Was::Copy { from, mode: *mode } } else { Was::Lost }
            }
            Some(Kept::TooLarge(_)) => Was::Lost,
        }
    }

    /// `path` as it is on disk now.
    pub fn now(&self, path: &str) -> Was {
        let at = self.worktree.join(path);
        match std::fs::symlink_metadata(&at) {
            Ok(meta) if meta.is_symlink() => std::fs::read_link(&at).map_or(Was::Lost, |to| Was::Link(to.to_string_lossy().into_owned())),
            Ok(meta) if meta.is_file() => Was::Copy { from: at, mode: meta.permissions().mode() },
            Ok(_) => Was::Lost,
            Err(_) => Was::Absent,
        }
    }

    /// Whether a version of `path` is text, which two versions can be brought together of.
    pub fn is_text(&self, was: &Was, path: &str) -> bool {
        match was {
            Was::Committed { oid, .. } if self.large(oid).is_some() => false,
            _ => self.bytes(was, path).is_some_and(|bytes| !bytes[..bytes.len().min(8000)].contains(&0)),
        }
    }

    fn bytes<'b>(&self, was: &'b Was, path: &str) -> Option<Cow<'b, [u8]>> {
        match was {
            Was::Committed { rev, oid, .. } => self.written(oid, path)
                .or_else(|| git(self.worktree, &["cat-file", "--filters", &format!("{rev}:{path}")], None)).map(Cow::Owned),
            Was::Copy { from, .. } => std::fs::read(from).ok().map(Cow::Owned),
            Was::Text { bytes, .. } => Some(Cow::Borrowed(bytes)),
            _ => None,
        }
    }

    /// Blob `oid` as a checkout writes it at `path`: its line endings, and a Git LFS file and not
    /// its pointer. Without a git process for each, which is most of what comparing costs.
    fn written(&self, oid: &str, path: &str) -> Option<Vec<u8>> {
        let blob = self.repo.find_object(gix::ObjectId::from_hex(oid.as_bytes()).ok()?).ok()?;
        let mut filters = self.filters.borrow_mut();
        if filters.is_none() {
            *filters = Some(self.repo.filter_pipeline(None).ok()?.0.into_parts());
        }
        let (pipeline, attributes) = filters.as_mut()?;
        let entry = attributes.at_entry(path, None, &self.repo.objects).ok()?;
        let mut out = pipeline.convert_to_worktree(&blob.data, path.into(), &mut |_, found| { entry.matching_attributes(found); }, Default::default()).ok()?;
        let mut bytes = Vec::new();
        match out.as_bytes() {
            Some(whole) => bytes.extend_from_slice(whole),
            None => { std::io::Read::read_to_end(out.as_read()?, &mut bytes).ok()?; }
        }
        Some(bytes)
    }

    /// Whether two versions of `path` hold the same.
    pub fn same(&self, a: &Was, b: &Was, path: &str) -> bool {
        match (a, b) {
            (Was::Lost, _) | (_, Was::Lost) => return false,
            (Was::Absent | Was::Link(_), _) | (_, Was::Absent | Was::Link(_)) => return a == b,
            _ if a.mode() != b.mode() => return false,
            (Was::Committed { oid: a, .. }, Was::Committed { oid: b, .. }) => return a == b,
            (Was::Copy { from: a, .. }, Was::Copy { from: b, .. }) if a == b => return true,
            (Was::Copy { from: a, .. }, Was::Copy { from: b, .. }) if std::fs::metadata(a).map(|m| m.len()).ok() != std::fs::metadata(b).map(|m| m.len()).ok() => return false,
            // A Git LFS file is told by its pointer: writing it out only to compare would read it
            // twice, and fetch one this PC does not hold.
            (Was::Committed { oid, .. }, Was::Copy { from, .. }) | (Was::Copy { from, .. }, Was::Committed { oid, .. }) => if let Some(large) = self.large(oid) {
                return std::fs::metadata(from).is_ok_and(|meta| meta.len() == large.1) && hash(from).as_ref() == Some(&large.0);
            },
            _ => {}
        }
        matches!((self.bytes(a, path), self.bytes(b, path)), (Some(a), Some(b)) if a == b)
    }

    /// The hash and the size of the Git LFS file blob `oid` points at, if that is what it is.
    pub fn large(&self, oid: &str) -> Option<(String, u64)> {
        let id = gix::ObjectId::from_hex(oid.as_bytes()).ok()?;
        if self.repo.find_header(id).ok()?.size() > 1024 {
            return None;
        }
        let blob = self.repo.find_object(id).ok()?;
        let text = std::str::from_utf8(&blob.data).ok()?.strip_prefix("version https://git-lfs.github.com/spec/v1\n")?;
        let field = |name: &str| text.lines().find_map(|line| line.strip_prefix(name));
        Some((field("oid sha256:")?.to_string(), field("size ")?.parse().ok()?))
    }

    /// `now` with what happened between `from` and `to` taken into it, where the two meet nowhere:
    /// `None` when they do, or when any of them is not text.
    pub fn with(&self, now: &Was, from: &Was, to: &Was, path: &str) -> Option<Was> {
        let text = |was: &Was| self.bytes(was, path).filter(|bytes| !bytes[..bytes.len().min(8000)].contains(&0)).map(Cow::into_owned);
        let (now_text, from, to) = (text(now)?, text(from)?, text(to)?);
        let dir = tempfile::tempdir_in(self.kept).or_else(|_| tempfile::tempdir()).ok()?;
        for (name, bytes) in [("now", &now_text), ("from", &from), ("to", &to)] {
            std::fs::write(dir.path().join(name), bytes).ok()?;
        }
        // Its exit code counts the places where the two meet.
        let bytes = git(dir.path(), &["merge-file", "-p", "-q", "now", "from", "to"], None)?;
        Some(Was::Text { bytes, mode: match now { Was::Committed { mode, .. } | Was::Copy { mode, .. } | Was::Text { mode, .. } => *mode, _ => 0o644 } })
    }

    /// Put each file in `files` in its place. Each is written beside it and moved over it, so a
    /// reader sees the old one or the new one. Answers those that could not be, with why.
    pub fn put(&self, files: &[(String, Was)]) -> Vec<(String, String)> {
        let mut failed = Vec::new();
        // What a commit holds is git's to write, many at once: it knows the filters.
        let mut by_commit: BTreeMap<&str, Vec<&str>> = BTreeMap::new();
        for (path, was) in files {
            if let Was::Committed { rev, .. } = was {
                by_commit.entry(rev).or_default().push(path);
                continue;
            }
            if let Err(error) = self.put_one(path, was) {
                failed.push((path.clone(), error.to_string()));
            }
        }
        for (rev, paths) in by_commit {
            let list = paths.join("\0");
            if git(self.worktree, &["restore", "--source", rev, "--worktree", "--pathspec-from-file=-", "--pathspec-file-nul"], Some(list.as_bytes())).is_none() {
                failed.extend(paths.into_iter().map(|path| (path.to_string(), "git could not restore it".to_string())));
            }
        }
        // What was staged of them was the turn's too: a commit made next must not bring it back.
        let list = files.iter().map(|(path, _)| path.as_str()).collect::<Vec<_>>().join("\0");
        if git(self.worktree, &["reset", "-q", "--pathspec-from-file=-", "--pathspec-file-nul"], Some(list.as_bytes())).is_none() {
            tracing::debug!(worktree = %self.worktree.display(), "files taken back stay staged");
        }
        failed
    }

    fn put_one(&self, path: &str, was: &Was) -> std::io::Result<()> {
        let target = self.worktree.join(path);
        if *was == Was::Absent {
            match std::fs::remove_file(&target) {
                Err(error) if error.kind() != std::io::ErrorKind::NotFound => return Err(error),
                _ => {}
            }
            // The folders made for it, as git leaves none empty. One that holds anything stays.
            let mut dir = target.parent();
            while let Some(at) = dir.filter(|at| *at != self.worktree && at.starts_with(self.worktree)) {
                if std::fs::remove_dir(at).is_err() {
                    break;
                }
                dir = at.parent();
            }
            return Ok(());
        }
        let folder = target.parent().unwrap_or(self.worktree);
        std::fs::create_dir_all(folder)?;
        let part = folder.join(format!(".relay-undo-{}", std::process::id()));
        let _ = std::fs::remove_file(&part);
        let written = match was {
            Was::Link(to) => std::os::unix::fs::symlink(to, &part),
            Was::Copy { from, mode } => copied(from, &part, 0).and_then(|_| std::fs::set_permissions(&part, std::fs::Permissions::from_mode(*mode))),
            Was::Text { bytes, mode } => std::fs::write(&part, bytes).and_then(|()| std::fs::set_permissions(&part, std::fs::Permissions::from_mode(*mode))),
            Was::Absent | Was::Committed { .. } | Was::Lost => Err(std::io::Error::other("it was not kept")),
        }.and_then(|()| std::fs::rename(&part, &target));
        if written.is_err() {
            let _ = std::fs::remove_file(&part);
        }
        written
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// No git-lfs here, as on a PC that lacks it: the pointer alone says it.
    #[test]
    fn a_large_file_is_told_by_its_pointer() {
        let root = tempfile::tempdir().unwrap();
        let at = root.path();
        let run = |args: &[&str]| assert!(git(at, args, None).is_some(), "git {args:?}");
        run(&["init", "-q", "-b", "main"]);
        std::fs::write(at.join(".gitattributes"), "*.txt eol=crlf\n").unwrap();
        std::fs::write(at.join("lines.txt"), "one\ntwo\n").unwrap();
        std::fs::write(at.join("asset"), "the asset's own bytes").unwrap();
        let sha = hash(&at.join("asset")).unwrap();
        std::fs::write(at.join("Rock.uasset"), format!("version https://git-lfs.github.com/spec/v1\noid sha256:{sha}\nsize 21\n")).unwrap();
        run(&["add", "-A"]);
        run(&["-c", "user.name=T", "-c", "user.email=t@example.test", "-c", "core.hooksPath=/dev/null", "commit", "-qm", "One"]);
        let kept = at.join("kept");
        let reader = Reader::new(at, &kept).unwrap();
        let committed = reader.committed("HEAD", "Rock.uasset");
        assert_eq!(committed, Was::Absent, "a commit is named by its id");
        let head = String::from_utf8(git(at, &["rev-parse", "HEAD"], None).unwrap()).unwrap();
        let committed = reader.committed(head.trim(), "Rock.uasset");
        let copy = |name: &str| Was::Copy { from: at.join(name), mode: 0o644 };
        assert!(reader.same(&committed, &copy("asset"), "Rock.uasset"));
        std::fs::write(at.join("lines.txt"), "one\r\ntwo\r\n").unwrap();
        assert!(reader.same(&reader.committed(head.trim(), "lines.txt"), &copy("lines.txt"), "lines.txt"), "a checkout's line endings are no change");
        std::fs::write(at.join("asset"), "the asset's 0wn bytes").unwrap();
        assert!(!reader.same(&committed, &copy("asset"), "Rock.uasset"));
    }
}
