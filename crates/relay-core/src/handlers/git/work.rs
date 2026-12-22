//! `git.work`: what a checkout itself committed, and what that and its uncommitted edits change.
//!
//! "What did this chat change" cannot be read off a base branch: once the work is pushed there
//! the two are equal, and after a rebase the branch holds other people's commits too. So the
//! commits come from HEAD's own log in the checkout, which names every commit made or replayed
//! here, and only those its history still holds are kept. That survives an amend, a rebase and
//! a push. All of it is read from files with the store released: no subprocess.

use super::*;
use std::collections::{HashMap, HashSet};

/// How far back history is walked for this checkout's commits.
const WALK: usize = 4000;
/// Commits in a row that are not this checkout's before the walk gives up.
const MISSES: usize = 600;
/// Remote branches ahead of HEAD that are asked whether they hold it.
const AHEAD: usize = 24;

/// Whether a line of HEAD's log records a commit made here: a commit, an amend, a cherry-pick,
/// a revert, or a commit replayed by a rebase, `git pull --rebase`'s too (`pull --rebase (pick):
/// …`). A checkout, a reset, a pull and a rebase's first and last lines only move HEAD to
/// commits made elsewhere. Only the action before `: ` is read, not the commit's subject.
fn made_here(message: &str) -> bool {
    let action = message.split_once(": ").map_or(message, |(action, _)| action);
    let rebase = action.starts_with("rebase") && !["(start)", "(finish)", "(abort)"].iter().any(|step| action.contains(step));
    let replayed = ["(pick)", "(reword)", "(edit)", "(squash)", "(fixup)", "(continue)"].iter().any(|step| action.ends_with(step));
    ["commit", "cherry-pick", "revert", "am:"].iter().any(|kind| message.starts_with(kind)) || rebase || replayed
}

/// The commits HEAD's log says were made here at or after `since` (unix seconds).
fn logged(git_dir: &Path, since: Option<i64>) -> HashSet<gix::ObjectId> {
    let Ok(log) = std::fs::read(git_dir.join("logs").join("HEAD")) else { return HashSet::new() };
    String::from_utf8_lossy(&log).lines().filter_map(|line| {
        // `<old> <new> <name> <<email>> <seconds> <zone>\t<message>`
        let (head, message) = line.split_once('\t')?;
        let at: i64 = head.rsplit('>').next()?.split_whitespace().next()?.parse().ok()?;
        let new = head.split_whitespace().nth(1)?;
        (made_here(message) && since.is_none_or(|since| at >= since)).then(|| gix::ObjectId::from_hex(new.as_bytes()).ok()).flatten()
    }).collect()
}

pub(super) fn work(root: &Path, since: Option<&str>) -> Result<WorkOut, BusError> {
    let since = match since {
        Some(text) => Some(text.parse::<jiff::Timestamp>().map_err(|_| BusError::invalid("git.since", format!("{text} is not a time (RFC 3339)")))?.as_second()),
        None => None,
    };
    let mut repo = gix::open(root).map_err(gix_err("git.open_failed"))?;
    repo.object_cache_size_if_unset(16 * 1024 * 1024);
    let branch = repo.head_name().ok().flatten().map(|name| name.shorten().to_string()).unwrap_or_else(|| "HEAD".into());
    // Git looks at every file of the checkout for this: the history is read meanwhile.
    std::thread::scope(|scope| {
        let statuses = scope.spawn(|| status_files(root));
        read(root, repo, branch, since, || statuses.join().unwrap_or_else(|panic| std::panic::resume_unwind(panic)))
    })
}

/// The commits made here, by their place in HEAD's history, and the remote branch holding the most
/// of it: the same until HEAD, its log or a remote branch moves.
#[derive(Clone)]
struct History {
    own: Vec<(usize, gix::ObjectId)>,
    nearest: Option<(usize, bool, String)>,
}

/// What [`History`] is read from.
#[derive(PartialEq)]
struct Moved {
    git_dir: PathBuf,
    head: gix::ObjectId,
    since: Option<i64>,
    /// HEAD's log: how long, and when last written.
    log: Option<(u64, std::time::SystemTime)>,
    remotes: Vec<(gix::ObjectId, String)>,
}

/// The histories read last. A chat's changes are read after each save of its agent's, and between
/// two commits its history is the same: hundreds of commits to walk where its own were amended or
/// replayed, and a merge base for each remote branch ahead.
static HISTORIES: std::sync::Mutex<Vec<(Moved, History)>> = std::sync::Mutex::new(Vec::new());
const HISTORIES_MOST: usize = 8;

fn read(root: &Path, repo: gix::Repository, branch: String, since: Option<i64>, statuses: impl FnOnce() -> Result<Vec<FileStatus>, BusError>) -> Result<WorkOut, BusError> {
    let paths = |statuses: &[FileStatus]| statuses.iter().map(|file| file.path.clone()).collect::<Vec<String>>();
    let Ok(head) = repo.head_id().map(|id| id.detach()) else {
        let statuses = statuses()?;
        let dirty = paths(&statuses);
        // Before the first commit: everything is an uncommitted edit.
        return Ok(WorkOut { branch, base: None, commits: Vec::new(), files: diff_files_of(root, None, false, statuses)?, dirty, remote: None, unpushed: 0 });
    };

    let mut remotes = Vec::new();
    let platform = repo.references().map_err(gix_err("git.branches_failed"))?;
    for reference in platform.remote_branches().map_err(gix_err("git.branches_failed"))?.flatten() {
        let Some(tip) = reference.try_id().map(|id| id.detach()) else { continue };
        let Some(name) = reference.name().as_bstr().to_string().strip_prefix("refs/remotes/").map(str::to_owned) else { continue };
        remotes.push((tip, name));
    }
    let log = std::fs::metadata(repo.git_dir().join("logs").join("HEAD")).ok().and_then(|meta| Some((meta.len(), meta.modified().ok()?)));
    let moved = Moved { git_dir: repo.git_dir().to_path_buf(), head, since, log, remotes };
    let kept = || HISTORIES.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    let known = kept().iter().find(|(of, _)| *of == moved).map(|(_, history)| history.clone());
    let History { own, nearest } = match known {
        Some(history) => history,
        None => {
            let history = history(&repo, &branch, &moved)?;
            let mut kept = kept();
            kept.retain(|(of, _)| of.git_dir != moved.git_dir);
            if kept.len() >= HISTORIES_MOST {
                kept.remove(0);
            }
            kept.push((moved, history.clone()));
            history
        }
    };
    let unpushed = own.iter().filter(|(at, _)| nearest.as_ref().is_none_or(|best| *at < best.0)).count() as u64;

    // Compared with the commit before the oldest one made here. When commits made elsewhere
    // sit between this checkout's own (a rebase after a first push), only the paths its own
    // commits and its edits touch are listed.
    let base = match own.last() {
        Some((_, oldest)) => repo.find_commit(*oldest).map_err(gix_err("git.object"))?.parent_ids().next().map_or(*oldest, |parent| parent.detach()),
        None => head,
    };
    let statuses = statuses()?;
    let dirty = paths(&statuses);
    let mut files = diff_files_of(root, Some(&base.to_string()), false, statuses)?;
    if own.iter().enumerate().any(|(nth, (at, _))| nth != *at) {
        let mut touched: HashSet<String> = dirty.iter().cloned().collect();
        for (_, id) in &own {
            let commit = repo.find_commit(*id).map_err(gix_err("git.object"))?;
            touched.extend(commit_diff_files(&repo, &commit)?.into_iter().flat_map(|file| [Some(file.path), file.old_path]).flatten());
        }
        files.retain(|file| touched.contains(&file.path));
    }
    // An edit that puts a file back as it was at the base is no change.
    files.retain(|file| file.binary || file.added + file.removed > 0 || file.status != "M");
    let commits = own.iter().map(|(_, id)| commit_from_gix(repo.find_commit(*id).map_err(gix_err("git.object"))?)).collect::<Result<Vec<_>, _>>()?;
    let listed: HashSet<&String> = files.iter().map(|file| &file.path).collect();
    let dirty = dirty.into_iter().filter(|path| listed.contains(path)).collect();
    Ok(WorkOut { branch, base: Some(base.to_string()), commits, files, dirty, remote: nearest.map(|best| best.2), unpushed })
}

/// Walks HEAD's history for the commits made here, and finds where the most of it was pushed.
fn history(repo: &gix::Repository, branch: &str, moved: &Moved) -> Result<History, BusError> {
    let (head, since) = (moved.head, moved.since);
    // History from HEAD, children before parents, with each commit's place in it.
    let made = logged(repo.git_dir(), since);
    let walk = gix::traverse::commit::topo::Builder::from_iters(&repo.objects, [head], None::<Vec<gix::ObjectId>>)
        .sorting(gix::traverse::commit::topo::Sorting::TopoOrder)
        .with_commit_graph(repo.commit_graph_if_enabled().ok().flatten())
        .build()
        .map_err(gix_err("git.log_failed"))?;
    let mut place: HashMap<gix::ObjectId, usize> = HashMap::new();
    let (mut own, mut misses) = (Vec::new(), 0);
    for (at, info) in walk.take(WALK).enumerate() {
        let id = match info {
            Ok(info) => info.id,
            // A shallow clone's history ends here.
            Err(_) if repo.is_shallow() => break,
            Err(error) => return Err(gix_err("git.log_failed")(error)),
        };
        place.insert(id, at);
        if made.contains(&id) {
            own.push((at, id));
            misses = 0;
        } else {
            misses += 1;
            if misses > MISSES || own.len() == made.len() && at > own.len() + AHEAD {
                break;
            }
        }
    }

    // The remote branch holding the most of this: one whose tip is in the history walked holds
    // everything from that tip down; one ahead of HEAD holds all of it.
    let ours = format!("/{branch}");
    let mut nearest: Option<(usize, bool, String)> = None;
    let mut ahead: Vec<(i64, gix::ObjectId, String)> = Vec::new();
    let head_time = repo.find_commit(head).ok().and_then(|commit| commit.time().ok()).map_or(0, |time| time.seconds);
    for (tip, name) in &moved.remotes {
        match place.get(tip) {
            // A branch others share is named before this branch's own copy on the remote.
            Some(&at) => {
                let found = (at, name.ends_with(&ours), name.clone());
                if nearest.as_ref().is_none_or(|best| (found.0, found.1) < (best.0, best.1)) {
                    nearest = Some(found);
                }
            }
            None => {
                let time = repo.find_commit(*tip).ok().and_then(|commit| commit.time().ok()).map_or(0, |time| time.seconds);
                if time >= head_time {
                    ahead.push((time, *tip, name.clone()));
                }
            }
        }
    }
    if nearest.as_ref().is_none_or(|best| best.0 > 0) {
        ahead.sort_by_key(|a| std::cmp::Reverse(a.0));
        for (_, tip, name) in ahead.into_iter().take(AHEAD) {
            if repo.merge_base(head, tip).ok().map(|id| id.detach()) == Some(head) {
                nearest = Some((0, false, name));
                break;
            }
        }
    }
    Ok(History { own, nearest })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn git(root: &Path, args: &[&str]) -> String {
        let out = std::process::Command::new("git").args(args).current_dir(root)
            .env("GIT_CONFIG_GLOBAL", "/dev/null").env("GIT_CONFIG_SYSTEM", "/dev/null")
            .env("GIT_AUTHOR_NAME", "t").env("GIT_AUTHOR_EMAIL", "t@t").env("GIT_COMMITTER_NAME", "t").env("GIT_COMMITTER_EMAIL", "t@t")
            .output().expect("git runs");
        assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
        String::from_utf8_lossy(&out.stdout).trim().to_string()
    }

    fn write(root: &Path, path: &str, text: &str) {
        std::fs::write(root.join(path), text).expect("write");
    }

    fn commit(root: &Path, path: &str, text: &str, subject: &str) {
        write(root, path, text);
        git(root, &["add", "-A"]);
        git(root, &["commit", "-q", "-m", subject]);
    }

    /// A shared repository (`origin`) with one commit on `dev`, someone else's clone of it, and
    /// a checkout on its own branch, as a session's worktree is.
    fn checkout() -> (tempfile::TempDir, PathBuf, PathBuf) {
        let dir = tempfile::tempdir().expect("temp dir");
        let (theirs, mine) = (dir.path().join("theirs"), dir.path().join("mine"));
        git(dir.path(), &["init", "-q", "--bare", "-b", "dev", "origin.git"]);
        git(dir.path(), &["clone", "-q", "origin.git", "theirs"]);
        git(&theirs, &["checkout", "-q", "-B", "dev"]);
        land(&theirs, "shared.txt", "one\n", "start");
        git(dir.path(), &["clone", "-q", "origin.git", "mine"]);
        git(&mine, &["checkout", "-q", "-b", "relay/mine"]);
        (dir, theirs, mine)
    }

    /// Someone else's commit, pushed to `dev`.
    fn land(theirs: &Path, path: &str, text: &str, subject: &str) {
        commit(theirs, path, text, subject);
        git(theirs, &["push", "-q", "origin", "HEAD:dev"]);
    }

    fn subjects(out: &WorkOut) -> Vec<&str> {
        out.commits.iter().map(|commit| commit.subject.as_str()).collect()
    }

    fn paths(out: &WorkOut) -> Vec<&str> {
        out.files.iter().map(|file| file.path.as_str()).collect()
    }

    #[test]
    fn a_fresh_checkout_has_done_nothing_and_its_edits_are_its_work() {
        let (_dir, _theirs, mine) = checkout();
        let out = work(&mine, None).expect("work");
        assert!(out.commits.is_empty() && out.files.is_empty() && out.dirty.is_empty(), "{out:?}");
        assert_eq!((out.branch.as_str(), out.remote.as_deref(), out.unpushed), ("relay/mine", Some("origin/dev"), 0));

        write(&mine, "new.txt", "hello\n");
        let out = work(&mine, None).expect("work");
        assert_eq!((paths(&out), out.dirty.clone()), (vec!["new.txt"], vec!["new.txt".to_string()]));
        assert_eq!(out.base.as_deref(), Some(git(&mine, &["rev-parse", "HEAD"]).as_str()));
    }

    #[test]
    fn its_commits_stay_its_work_through_an_amend_a_rebase_and_a_push() {
        let (_dir, theirs, mine) = checkout();
        let start = git(&mine, &["rev-parse", "HEAD"]);
        commit(&mine, "a.txt", "a\n", "first");
        commit(&mine, "b.txt", "b\n", "second draft");
        git(&mine, &["commit", "-q", "--amend", "-m", "second"]);
        write(&mine, "a.txt", "a\nmore\n");
        let out = work(&mine, None).expect("work");
        assert_eq!(subjects(&out), ["second", "first"], "the amended commit once, newest first");
        assert_eq!((paths(&out), out.base.as_deref(), out.unpushed), (vec!["a.txt", "b.txt"], Some(start.as_str()), 2));
        assert_eq!(out.dirty, ["a.txt"]);
        assert_eq!(out.files[0].added, 2, "committed and uncommitted lines of a file count together");

        // Someone else lands on dev; this checkout rebases onto it and pushes there.
        land(&theirs, "theirs.txt", "theirs\n", "someone else's");
        git(&mine, &["stash", "-q"]);
        git(&mine, &["fetch", "-q", "origin"]);
        git(&mine, &["rebase", "-q", "origin/dev"]);
        let out = work(&mine, None).expect("work");
        assert_eq!(subjects(&out), ["second", "first"], "replayed commits are still this checkout's");
        assert_eq!(paths(&out), ["a.txt", "b.txt"], "what the rebase brought in is not");
        assert_eq!(out.unpushed, 2);

        git(&mine, &["push", "-q", "origin", "HEAD:dev"]);
        let out = work(&mine, None).expect("work");
        assert_eq!((subjects(&out), paths(&out)), (vec!["second", "first"], vec!["a.txt", "b.txt"]), "pushed work is still shown");
        assert_eq!((out.remote.as_deref(), out.unpushed), (Some("origin/dev"), 0));

        // More work after the push, with another commit of theirs in between.
        git(&theirs, &["pull", "-q", "--rebase", "origin", "dev"]);
        land(&theirs, "theirs.txt", "theirs\nagain\n", "theirs again");
        commit(&mine, "c.txt", "c\n", "third");
        git(&mine, &["fetch", "-q", "origin"]);
        git(&mine, &["rebase", "-q", "origin/dev"]);
        let out = work(&mine, None).expect("work");
        assert_eq!(subjects(&out), ["third", "second", "first"]);
        assert_eq!(paths(&out), ["a.txt", "b.txt", "c.txt"], "their file between this checkout's commits is left out");
        assert_eq!((out.remote.as_deref(), out.unpushed), (Some("origin/dev"), 1));
    }

    /// `git pull --rebase` logs what it replays as `pull --rebase (pick): …`, not `rebase …`.
    #[test]
    fn commits_a_pull_rebase_replays_stay_its_work() {
        let (_dir, theirs, mine) = checkout();
        commit(&mine, "a.txt", "a\n", "mine");
        land(&theirs, "theirs.txt", "theirs\n", "someone else's");
        git(&mine, &["pull", "-q", "--rebase", "origin", "dev"]);
        let out = work(&mine, None).expect("work");
        assert_eq!((subjects(&out), paths(&out)), (vec!["mine"], vec!["a.txt"]));
    }

    #[test]
    fn only_commits_since_the_moment_asked_count() {
        let (_dir, _theirs, mine) = checkout();
        commit(&mine, "a.txt", "a\n", "before");
        let out = work(&mine, Some("2999-01-01T00:00:00Z")).expect("work");
        assert!(out.commits.is_empty() && out.files.is_empty(), "{out:?}");
        assert!(work(&mine, Some("soon")).is_err());
    }

    #[test]
    fn a_line_of_the_log_is_a_commit_made_here_or_not() {
        for made in [
            "commit: x", "commit (amend): x", "commit (initial): x", "cherry-pick: x", "revert: x", "rebase (pick): x", "rebase (continue): x", "am: x",
            "pull --rebase (pick): x", "pull (pick): x", "pull --rebase (continue): x", "rebase -i (squash): x", "rebase -i (fixup): x",
            "rebase (pick): keep the (start) step",
        ] {
            assert!(made_here(made), "{made}");
        }
        for moved in [
            "checkout: moving from a to b", "rebase (start): checkout origin/dev", "rebase (finish): returning to refs/heads/x", "reset: moving to HEAD~1",
            "pull: Fast-forward", "clone: from x", "branch: Created from HEAD", "pull --rebase (start): checkout 1234abc", "pull --rebase (finish): returning to refs/heads/x",
        ] {
            assert!(!made_here(moved), "{moved}");
        }
    }
}
