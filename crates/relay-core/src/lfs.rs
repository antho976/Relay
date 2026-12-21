//! A new checkout's Git LFS files, taken from the repository's own store instead of written again.
//!
//! Every worktree of a repository already shares one store (`.git/lfs/objects`), and git-lfs still
//! writes each checkout a second copy of every file through a pipe, one after another: 15 s and
//! 3.7 GB for a game of 2,828 assets. Here git checks out the pointers, and each becomes its object
//! by sharing its extents (`FICLONE`: btrfs, XFS), which costs neither time nor room until one side
//! is changed. A filesystem that cannot share gets a copy, made by several threads.
//!
//! What could go wrong, and what stops it:
//! - A status that reads every asset again: git trusts a file whose size and times are the ones in
//!   its index, so the index gets those of the finished file, as git itself writes them, and each
//!   file an older time than the index has (one from the same second is read whole at every status).
//! - A shared file changed in place: extents are shared, never the file. No hard links.
//! - A pointer that is no LFS file (a fixture, a document about LFS): only paths whose `filter`
//!   attribute is `lfs`.
//! - An object that is not here: `git lfs pull` fetches what is missing, as the checkout would have.

use anyhow::{anyhow, Context, Result};
use gix::bstr::{BString, ByteSlice};
use std::collections::HashMap;
use std::os::unix::ffi::OsStrExt;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};
use std::time::{Duration, SystemTime};

/// Git's own LFS filter switched off for one checkout, which then writes pointers.
pub(crate) const POINTERS: &[&str] = &["-c", "filter.lfs.process=", "-c", "filter.lfs.smudge=", "-c", "filter.lfs.required=false"];

/// A pointer file is three short lines; the specification caps it at 1024 bytes.
const POINTER_MAX: u32 = 1024;
const THREADS: usize = 8;
/// Fetching what the store does not hold.
const PULL_TIMEOUT: Duration = Duration::from_secs(600);

/// What [`fill`] did.
#[derive(Debug, Default)]
pub struct Filled {
    pub files: usize,
    pub bytes: u64,
    /// Whether every file shares its extents with the store.
    pub shared: bool,
    /// Files whose object the store does not hold; they are still pointers.
    pub missing: Vec<String>,
}

/// The objects folder of a repository that uses LFS here: its filter is configured and something is
/// stored. `None` leaves the checkout to git.
pub(crate) fn store(repo: &Path) -> Option<PathBuf> {
    let r = gix::open(repo).ok()?;
    let config = r.config_snapshot();
    if ["filter.lfs.process", "filter.lfs.smudge"].iter().all(|key| config.string(*key).is_none_or(|value| value.is_empty())) {
        return None;
    }
    let root = match config.string("lfs.storage") {
        Some(path) if !path.is_empty() => r.common_dir().join(path.to_path().ok()?),
        _ => r.common_dir().join("lfs"),
    };
    Some(root.join("objects")).filter(|dir| dir.is_dir())
}

/// Fill `checkout`, whose LFS files are pointers, from `store`; then fetch what is not there. A
/// checkout that could not be filled is still a checkout: its reason is logged, and the Unreal
/// tools say when an asset is only a placeholder.
pub(crate) fn finish(repo: &Path, checkout: &Path, store: &Path) {
    let started = std::time::Instant::now();
    let missing = match fill(repo, checkout, store) {
        Ok(filled) => {
            tracing::info!(checkout = %checkout.display(), files = filled.files, mb = filled.bytes / 1_000_000, shared = filled.shared,
                missing = filled.missing.len(), ms = started.elapsed().as_millis() as u64, "filled from the LFS store");
            !filled.missing.is_empty()
        }
        Err(error) => {
            tracing::warn!(checkout = %checkout.display(), %error, "filling from the LFS store; git lfs does it");
            true
        }
    };
    if missing {
        let mut command = Command::new("git");
        command.arg("-C").arg(checkout).args(["lfs", "pull"]);
        crate::proc::quiet_network_git(&mut command);
        match crate::proc::output_with_timeout(&mut command, PULL_TIMEOUT) {
            Ok(Some(out)) if out.status.success() => {}
            Ok(Some(out)) => tracing::warn!(checkout = %checkout.display(), error = %String::from_utf8_lossy(&out.stderr).trim(), "git lfs pull"),
            Ok(None) => tracing::warn!(checkout = %checkout.display(), "git lfs pull did not finish in {} s", PULL_TIMEOUT.as_secs()),
            Err(error) => tracing::warn!(checkout = %checkout.display(), %error, "git lfs pull"),
        }
    }
}

/// Bring the LFS files of a new clone, where git's LFS filter is not set up for this person: the
/// clone then holds pointers, and nothing says so. Network work.
pub(crate) fn finish_clone(clone: &Path, timeout: Duration) -> Result<()> {
    let uses = std::fs::read_to_string(clone.join(".gitattributes")).is_ok_and(|text| text.contains("filter=lfs"));
    let filtered = gix::open(clone).is_ok_and(|r| {
        let config = r.config_snapshot();
        ["filter.lfs.process", "filter.lfs.smudge"].iter().any(|key| config.string(*key).is_some_and(|value| !value.is_empty()))
    });
    if !uses || filtered {
        return Ok(());
    }
    for args in [["lfs", "install", "--local"].as_slice(), &["lfs", "pull"]] {
        let mut command = Command::new("git");
        command.arg("-C").arg(clone).args(args);
        crate::proc::quiet_network_git(&mut command);
        let out = crate::proc::output_with_timeout(&mut command, timeout)?.ok_or_else(|| anyhow!("git {} did not finish", args.join(" ")))?;
        anyhow::ensure!(out.status.success(), "git {}: {}", args.join(" "), String::from_utf8_lossy(&out.stderr).trim());
    }
    Ok(())
}

struct Pointer {
    /// Its place among the index's entries.
    at: usize,
    path: BString,
    oid: String,
    size: u64,
    mode: u32,
}

/// Put the object behind every LFS pointer of `checkout`, a new one nobody works in yet.
pub fn fill(repo: &Path, checkout: &Path, store: &Path) -> Result<Filled> {
    let git_dir = crate::worktree::checkout_git_dir(checkout).ok_or_else(|| anyhow!("no git dir"))?;
    let options = gix::index::decode::Options { thread_limit: None, min_extension_block_in_bytes_for_threading: 0, expected_checksum: None, alloc_limit_bytes: None };
    let mut index = gix::index::File::at(git_dir.join("index"), gix::hash::Kind::Sha1, false, options).context("reading the index")?;
    anyhow::ensure!(!index.is_sparse() && index.link().is_none(), "a sparse or split index");
    let mut pointers: Vec<Pointer> = index.entries().iter().enumerate()
        .filter(|(_, entry)| (100..=POINTER_MAX).contains(&entry.stat.size) && entry.mode.contains(gix::index::entry::Mode::FILE))
        .filter_map(|(at, entry)| {
            let path = entry.path(&index);
            let text = std::fs::read(on_disk(checkout, path)).ok()?;
            let (oid, size) = parse(&text)?;
            let mode = if entry.mode == gix::index::entry::Mode::FILE_EXECUTABLE { 0o777 } else { 0o666 };
            Some(Pointer { at, path: path.to_owned(), oid, size, mode })
        })
        .collect();
    if pointers.is_empty() {
        return Ok(Filled { shared: true, ..Filled::default() });
    }
    let filtered = through_lfs(checkout, &pointers)?;
    let mut keep = filtered.iter();
    pointers.retain(|_| *keep.next().unwrap_or(&false));

    let times = clean_times(repo, options);
    let copied = AtomicBool::new(false);
    let next = AtomicUsize::new(0);
    let work = || {
        let mut done = Vec::new();
        while let Some(pointer) = pointers.get(next.fetch_add(1, Ordering::Relaxed)) {
            let time = times.get(&pointer.path).filter(|(id, _)| *id == index.entries()[pointer.at].id).map(|(_, time)| *time);
            done.push((pointer, place(checkout, store, pointer, time, &copied)));
        }
        done
    };
    let threads = THREADS.min(std::thread::available_parallelism().map_or(2, |n| n.get()));
    let done: Vec<_> = std::thread::scope(|scope| {
        let helpers: Vec<_> = (1..threads).map(|_| scope.spawn(work)).collect();
        let mut done = work();
        for helper in helpers {
            done.extend(helper.join().unwrap_or_default());
        }
        done
    });
    let mut filled = Filled { shared: !copied.load(Ordering::Relaxed), ..Filled::default() };
    let mut stats = Vec::with_capacity(done.len());
    for (pointer, placed) in done {
        match placed.with_context(|| format!("filling {}", pointer.path))? {
            Some(stat) => {
                filled.files += 1;
                filled.bytes += pointer.size;
                stats.push((pointer.at, stat));
            }
            None => filled.missing.push(pointer.path.to_string()),
        }
    }
    filled.missing.sort();
    // The entries name what they named, so the cached trees beside them stay right.
    for (at, stat) in stats {
        index.entries_mut()[at].stat = stat;
    }
    index.write(gix::index::write::Options::default()).context("writing the index")?;
    Ok(filled)
}

pub(crate) fn on_disk(root: &Path, path: &gix::bstr::BStr) -> PathBuf {
    root.join(std::ffi::OsStr::from_bytes(path))
}

/// The object a pointer file names, and its size.
pub fn parse(text: &[u8]) -> Option<(String, u64)> {
    let text = std::str::from_utf8(text).ok()?;
    let mut lines = text.lines();
    lines.next()?.strip_prefix("version https://git-lfs.github.com/spec/")?;
    let (mut oid, mut size) = (None, None);
    for line in lines {
        match line.strip_prefix("oid sha256:") {
            Some(hash) => oid = (hash.len() == 64 && hash.bytes().all(|b| b.is_ascii_hexdigit())).then(|| hash.to_string()),
            // Another line is an extension's (`ext-0-…`): the object is not the file. Git LFS knows how.
            None => size = line.strip_prefix("size ")?.trim().parse().ok(),
        }
    }
    Some((oid?, size?))
}

/// Which of `pointers` have `filter=lfs`.
fn through_lfs(checkout: &Path, pointers: &[Pointer]) -> Result<Vec<bool>> {
    let mut input = Vec::new();
    for pointer in pointers {
        input.extend_from_slice(&pointer.path);
        input.push(0);
    }
    let mut command = Command::new("git");
    command.arg("-C").arg(checkout).args(["check-attr", "-z", "--stdin", "filter"]);
    let out = crate::proc::output_with_input(&mut command, &input, Duration::from_secs(60))?.ok_or_else(|| anyhow!("git check-attr timed out"))?;
    anyhow::ensure!(out.status.success(), "git check-attr failed: {}", String::from_utf8_lossy(&out.stderr).trim());
    // path NUL attribute NUL value NUL, in the order asked.
    let said: Vec<bool> = out.stdout.split(|b| *b == 0).collect::<Vec<_>>().as_chunks::<3>().0.iter().map(|told| told[2] == b"lfs").collect();
    anyhow::ensure!(said.len() == pointers.len(), "git check-attr answered for {} of {} files", said.len(), pointers.len());
    Ok(said)
}

/// When each unchanged file of the primary checkout was written. A file that is the same there gets
/// the same time here: Unreal's cache of what is in the assets goes by it, and that cache comes
/// along with the build (`relay ue_build`, unreal_seed.rs).
fn clean_times(repo: &Path, options: gix::index::decode::Options) -> HashMap<BString, (gix::ObjectId, SystemTime)> {
    let read = || -> Option<_> {
        let index = gix::index::File::at(crate::worktree::checkout_git_dir(repo)?.join("index"), gix::hash::Kind::Sha1, false, options).ok()?;
        Some(index.entries().iter().filter_map(|entry| {
            let path = entry.path(&index);
            let meta = std::fs::symlink_metadata(on_disk(repo, path)).ok()?;
            let time = meta.modified().ok()?;
            let since = time.duration_since(SystemTime::UNIX_EPOCH).ok()?;
            let same = meta.len() as u32 == entry.stat.size && since.as_secs() as u32 == entry.stat.mtime.secs && since.subsec_nanos() == entry.stat.mtime.nsecs;
            same.then(|| (path.to_owned(), (entry.id, time)))
        }).collect())
    };
    read().unwrap_or_default()
}

/// One file: its object in place of its pointer. `None` when the store does not hold it whole.
fn place(checkout: &Path, store: &Path, pointer: &Pointer, time: Option<SystemTime>, copied: &AtomicBool) -> Result<Option<gix::index::entry::Stat>> {
    use std::os::unix::fs::OpenOptionsExt;
    let Ok(object) = std::fs::File::open(store.join(&pointer.oid[..2]).join(&pointer.oid[2..4]).join(&pointer.oid)) else { return Ok(None) };
    let meta = object.metadata()?;
    if meta.len() != pointer.size {
        return Ok(None);
    }
    let path = on_disk(checkout, pointer.path.as_bstr());
    // A new file, not the pointer's written over: what was there comes back whole if this fails.
    let staged = path.with_file_name(format!(".{}.relay-lfs", pointer.at));
    let write = || -> Result<()> {
        let mut file = std::fs::OpenOptions::new().write(true).create_new(true).mode(pointer.mode).open(&staged)?;
        if !share(&object, &file) {
            copied.store(true, Ordering::Relaxed);
            std::io::copy(&mut &object, &mut file)?;
        }
        // Older than the index about to be written, whatever the clock says.
        let latest = SystemTime::now() - Duration::from_secs(3);
        file.set_modified(time.or(meta.modified().ok()).unwrap_or(latest).min(latest))?;
        Ok(std::fs::rename(&staged, &path)?)
    };
    if let Err(error) = write() {
        let _ = std::fs::remove_file(&staged);
        return Err(error);
    }
    let meta = gix::index::fs::Metadata::from_path_no_follow(&path)?;
    Ok(Some(gix::index::entry::Stat::from_fs(&meta)?))
}

/// Have `to` share all of `from`'s extents.
#[cfg(target_os = "linux")]
pub(crate) fn share(from: &std::fs::File, to: &std::fs::File) -> bool {
    use std::os::fd::AsRawFd;
    // SAFETY: both descriptors are open for the length of the call.
    unsafe { libc::ioctl(to.as_raw_fd(), libc::FICLONE as _, from.as_raw_fd()) == 0 }
}

#[cfg(not(target_os = "linux"))]
pub(crate) fn share(_: &std::fs::File, _: &std::fs::File) -> bool {
    false
}
