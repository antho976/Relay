//! A new checkout's files, sharing their extents with the primary checkout's instead of being
//! written again.
//!
//! Every session gets a checkout of its own, and most of its files are the ones already standing in
//! the project's folder. Git unpacks each from its object all the same: this repository's 4,600
//! files are 249 MB a session, and seconds of it while the machine builds something. Here git makes
//! the branch and the index, each file the primary has unchanged is cloned from there (`FICLONE`:
//! btrfs, XFS), which costs neither the bytes nor the room until one side is changed, and git writes
//! only what is left: files that differ, links, submodules.
//!
//! What could go wrong, and what stops it:
//! - A file edited in the primary: only one whose size, inode and times are the ones its index has,
//!   which is what git itself goes by, looked at before and after the clone; never one git would
//!   read again for having been written in the index's own second.
//! - A file whose bytes depend on where it is checked out: none when the two checkouts differ in any
//!   `.gitattributes`, or the primary's is edited; none written before its newest; none in a sparse, split or per-worktree
//!   configured checkout; none for a repository in Git LFS, which `lfs.rs` fills from its store.
//! - A `post-checkout` hook, which git runs only when it writes the checkout: with one, git does.
//! - A filesystem that cannot share: nothing is copied by hand, and git writes the files as before.
//! - Anything that fails midway: `git checkout-index` finishes the checkout from the index, writing
//!   over whatever is not the file the index names.

use anyhow::{anyhow, Context, Result};
use gix::bstr::{BStr, BString, ByteSlice};
use gix::index::entry::{Flags, Mode, Stat};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};
use std::time::{Duration, SystemTime};

use crate::lfs::on_disk;

/// Fewer files than this and git's own checkout is as quick.
const WORTH: usize = 200;
const THREADS: usize = 8;
const REST_TIMEOUT: Duration = Duration::from_secs(120);

/// The primary's files that can be shared, by path: the object each is and the stat its index has.
pub(crate) struct Primary {
    root: PathBuf,
    files: HashMap<BString, (gix::ObjectId, Mode, Stat)>,
    attributes: Vec<(BString, gix::ObjectId)>,
}

fn read_index(git_dir: &Path) -> Result<gix::index::File> {
    let options = gix::index::decode::Options { thread_limit: None, min_extension_block_in_bytes_for_threading: 0, expected_checksum: None, alloc_limit_bytes: None };
    let index = gix::index::File::at(git_dir.join("index"), gix::hash::Kind::Sha1, false, options).context("reading the index")?;
    anyhow::ensure!(!index.is_sparse() && index.link().is_none(), "a sparse or split index");
    Ok(index)
}

/// Whether `path` is an attributes file, which says how the files beside it are written.
fn is_attributes(path: &BStr) -> bool {
    path == ".gitattributes" || path.ends_with(b"/.gitattributes")
}

fn attributes(index: &gix::index::File) -> Vec<(BString, gix::ObjectId)> {
    index.entries().iter().filter(|entry| is_attributes(entry.path(index))).map(|entry| (entry.path(index).to_owned(), entry.id)).collect()
}

/// Whether the file at `path` is the one `stat` was taken of, by all git itself compares: not its
/// device, whose number a btrfs subvolume gets anew at every mount.
fn same(path: &Path, stat: &Stat) -> bool {
    let options = gix::index::entry::stat::Options { trust_ctime: true, check_stat: true, use_nsec: true, use_stdev: false };
    gix::index::fs::Metadata::from_path_no_follow(path).ok().and_then(|meta| Stat::from_fs(&meta).ok()).is_some_and(|now| now.matches(stat, options))
}

/// What the primary checkout of `repo` can share with a new one made in the folder `beside`, or why
/// git should make the whole checkout itself.
pub(crate) fn primary(repo: &Path, beside: &Path) -> Result<Primary> {
    let r = gix::open(repo).context("opening the repository")?;
    let root = r.workdir().ok_or_else(|| anyhow!("a bare repository"))?.to_path_buf();
    let config = r.config_snapshot();
    anyhow::ensure!(!config.boolean("core.sparseCheckout").unwrap_or(false) && !config.boolean("extensions.worktreeConfig").unwrap_or(false), "a sparse or per-worktree configuration");
    let hooks = match config.trusted_path("core.hooksPath").context("core.hooksPath")? {
        Some(path) => root.join(path),
        None => r.common_dir().join("hooks"),
    };
    anyhow::ensure!(!hooks.join("post-checkout").exists(), "a post-checkout hook");
    let index = read_index(r.git_dir())?;
    anyhow::ensure!(index.entries().len() >= WORTH, "too few files");
    let written = index.timestamp();
    let written = (written.unix_seconds() as u32, written.nanoseconds() as u32);
    let mut files = HashMap::with_capacity(index.entries().len());
    for entry in index.entries() {
        let plain = entry.stage_raw() == 0 && (entry.mode == Mode::FILE || entry.mode == Mode::FILE_EXECUTABLE)
            && !entry.flags.intersects(Flags::ASSUME_VALID | Flags::SKIP_WORKTREE | Flags::INTENT_TO_ADD);
        // One written as the index was may have changed since: git reads it to know.
        if plain && (entry.stat.mtime.secs, entry.stat.mtime.nsecs) < written {
            files.insert(entry.path(&index).to_owned(), (entry.id, entry.mode, entry.stat));
        }
    }
    let attributes = attributes(&index);
    let mut ruled = (0, 0);
    for (path, _) in &attributes {
        let stat = files.get(path).map(|(_, _, stat)| *stat).filter(|stat| same(&on_disk(&root, path.as_bstr()), stat)).ok_or_else(|| anyhow!("{path} is edited"))?;
        ruled = ruled.max((stat.mtime.secs, stat.mtime.nsecs));
    }
    // Git writes no file again when its attributes change: one from before is as they were then.
    files.retain(|_, (_, _, stat)| (stat.mtime.secs, stat.mtime.nsecs) >= ruled);
    let probe = files.iter().find(|(_, (_, _, stat))| stat.size > 0).ok_or_else(|| anyhow!("no file to share"))?;
    anyhow::ensure!(can_share(&on_disk(&root, probe.0.as_bstr()), beside)?, "this filesystem shares no extents");
    Ok(Primary { root, files, attributes })
}

/// Whether a file in `beside` can share the extents of `from`.
fn can_share(from: &Path, beside: &Path) -> Result<bool> {
    let probe = beside.join(format!(".relay-share-{}-{:?}", std::process::id(), std::thread::current().id()));
    let file = std::fs::OpenOptions::new().write(true).create_new(true).open(&probe)?;
    let shares = std::fs::File::open(from).is_ok_and(|from| crate::lfs::share(&from, &file));
    std::fs::remove_file(&probe)?;
    Ok(shares)
}

/// Fill `checkout`, made with `--no-checkout`: its index, what the primary shares, then the rest.
/// How many files are shared.
pub(crate) fn fill(primary: &Primary, checkout: &Path) -> Result<usize> {
    let git = |args: &[&str]| -> Result<()> {
        let mut command = Command::new("git");
        command.arg("-C").arg(checkout).args(["-c", "checkout.workers=8"]).args(args).env("GIT_TERMINAL_PROMPT", "0");
        let out = crate::proc::output_with_timeout(&mut command, REST_TIMEOUT)?.ok_or_else(|| anyhow!("git {} timed out", args[0]))?;
        anyhow::ensure!(out.status.success(), "git {}: {}", args[0], String::from_utf8_lossy(&out.stderr).trim());
        Ok(())
    };
    git(&["read-tree", "HEAD"])?;
    let shared = share_files(primary, checkout).unwrap_or_else(|error| {
        tracing::info!(checkout = %checkout.display(), %error, "git writes the whole checkout");
        (0, false)
    });
    // Everything is there: links, submodules and files that differ are what is ever left.
    if !shared.1 {
        git(&["checkout-index", "--all", "--force", "--index", "--quiet"])?;
    }
    Ok(shared.0)
}

/// The files shared, and whether they are all there is.
fn share_files(primary: &Primary, checkout: &Path) -> Result<(usize, bool)> {
    let git_dir = crate::worktree::checkout_git_dir(checkout).ok_or_else(|| anyhow!("no git dir"))?;
    let mut index = read_index(&git_dir)?;
    anyhow::ensure!(attributes(&index) == primary.attributes, "other .gitattributes than the project's folder has");
    let files: Vec<(usize, BString, Mode, Stat)> = index.entries().iter().enumerate().filter_map(|(at, entry)| {
        let path = entry.path(&index);
        let (id, mode, stat) = primary.files.get(path)?;
        (*id == entry.id && *mode == entry.mode).then(|| (at, path.to_owned(), *mode, *stat))
    }).collect();
    // The folders first, each made once: the index is in path order, so a folder's files follow
    // one another.
    let mut last: Option<PathBuf> = None;
    for (_, path, ..) in &files {
        let dir = on_disk(checkout, path.as_bstr()).parent().map(Path::to_path_buf);
        if dir != last {
            if let Some(dir) = &dir {
                std::fs::create_dir_all(dir)?;
            }
            last = dir;
        }
    }
    // Older than the index about to be written, so that git need not read each once more.
    let time = SystemTime::now() - Duration::from_secs(3);
    let (next, unable) = (AtomicUsize::new(0), AtomicBool::new(false));
    let work = || {
        let mut done = Vec::new();
        while !unable.load(Ordering::Relaxed) {
            let Some((at, path, mode, stat)) = files.get(next.fetch_add(1, Ordering::Relaxed)) else { break };
            match share_one(&on_disk(&primary.root, path.as_bstr()), &on_disk(checkout, path.as_bstr()), *mode, stat, time) {
                Ok(Some(stat)) => done.push((*at, stat)),
                Ok(None) => {}
                // This filesystem shares nothing, or no more: git writes what is left.
                Err(_) => unable.store(true, Ordering::Relaxed),
            }
        }
        done
    };
    let threads = THREADS.min(std::thread::available_parallelism().map_or(2, |n| n.get()));
    let done: Vec<(usize, Stat)> = std::thread::scope(|scope| {
        let helpers: Vec<_> = (1..threads).map(|_| scope.spawn(work)).collect();
        let mut done = work();
        for helper in helpers {
            done.extend(helper.join().unwrap_or_default());
        }
        done
    });
    let (shared, all) = (done.len(), done.len() == index.entries().len());
    if shared > 0 {
        for (at, stat) in done {
            index.entries_mut()[at].stat = stat;
        }
        index.write(gix::index::write::Options::default()).context("writing the index")?;
    }
    Ok((shared, all))
}

/// `to` as a new file with the extents of `from`, and its stat; none when `from` is no longer the
/// file `stat` was taken of. An error when it cannot be shared.
fn share_one(from: &Path, to: &Path, mode: Mode, stat: &Stat, time: SystemTime) -> Result<Option<Stat>> {
    use std::os::unix::fs::OpenOptionsExt;
    if !same(from, stat) {
        return Ok(None);
    }
    let write = || -> Result<Option<Stat>> {
        let source = std::fs::OpenOptions::new().read(true).custom_flags(libc::O_NOFOLLOW).open(from)?;
        let file = std::fs::OpenOptions::new().write(true).create_new(true).mode(if mode == Mode::FILE_EXECUTABLE { 0o777 } else { 0o666 }).open(to)?;
        // Nothing to share in an empty file, which is made all the same.
        anyhow::ensure!(stat.size == 0 || crate::lfs::share(&source, &file), "cannot share");
        file.set_modified(time)?;
        drop(file);
        // Written meanwhile: what was cloned may be half of it.
        if !same(from, stat) {
            std::fs::remove_file(to)?;
            return Ok(None);
        }
        let meta = gix::index::fs::Metadata::from_path_no_follow(to)?;
        Ok(Some(Stat::from_fs(&meta)?))
    };
    write().inspect_err(|_| { let _ = std::fs::remove_file(to); })
}
