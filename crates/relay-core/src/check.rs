//! The check a change has to pass before an agent pushes it (`guardrails.check_on_push`).
//!
//! A project's own `build_cmd` is the check when it has one. Without it, [`detect`] names the
//! test command of the build tool at the checkout's root, the same one for every project of
//! that kind. It is only ever a starting point: a project whose real check is stricter (lints,
//! several modules) says so in `build_cmd`.
//!
//! Two things let a push go without running it. Nothing the check reads changes: the project
//! lists the paths it never reads in [`SKIP_FILE`] ([`unaffected`]). Or it already passed on
//! exactly these files, told of the same changes ([`passed_before`]).

use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

/// What git exports to a hook that points at *its* repository (`git rev-parse
/// --local-env-vars`). A check inheriting them sends every `git` it starts there: a test's
/// `git -C <tempdir> config user.name Fixture` writes the pushing repository's config instead.
/// On 2026-10-19 that left `core.bare = true` and a Fixture user in the shared `.git/config`
/// and broke git in every worktree. [`check_command`] clears them, and so does the runner in
/// `.cargo/config.toml` for every test binary, whatever runs it.
pub const GIT_LOCAL_ENV: &[&str] = &[
    "GIT_ALTERNATE_OBJECT_DIRECTORIES",
    "GIT_CONFIG",
    "GIT_CONFIG_PARAMETERS",
    "GIT_CONFIG_COUNT",
    "GIT_OBJECT_DIRECTORY",
    "GIT_DIR",
    "GIT_WORK_TREE",
    "GIT_IMPLICIT_WORK_TREE",
    "GIT_GRAFT_FILE",
    "GIT_INDEX_FILE",
    "GIT_NO_REPLACE_OBJECTS",
    "GIT_REPLACE_REF_BASE",
    "GIT_PREFIX",
    "GIT_SHALLOW_FILE",
    "GIT_COMMON_DIR",
];

/// The pre-push check `command`, run by `sh` in `worktree` with git's repository variables
/// ([`GIT_LOCAL_ENV`]) cleared and its output on one stream, in the order it was written.
pub fn check_command(command: &str, worktree: &Path) -> Command {
    let mut check = Command::new("sh");
    check.arg("-c").arg(format!("exec 2>&1\n{command}")).current_dir(worktree).stdin(std::process::Stdio::null());
    for name in GIT_LOCAL_ENV {
        check.env_remove(name);
    }
    check
}

/// Names the file that lists what is pushed, for a check that need not run all of itself.
pub const CHANGED_FILES: &str = "RELAY_CHANGED_FILES";

/// [`check_command`] told what this push changes: [`CHANGED_FILES`] names a file with one changed
/// path per line, a renamed or deleted file's old path too. What may be skipped is the project's
/// to say, in its own command: here a `.md` is compiled into the engine, there it is only read.
/// Not set when git cannot say, and then everything has to run.
pub fn check_command_for(command: &str, worktree: &Path, changed: Option<&[String]>) -> Command {
    let mut check = check_command(command, worktree);
    check.env_remove(CHANGED_FILES);
    let list = changed.and_then(|changed| {
        let list = PathBuf::from(git(worktree, &["rev-parse", "--path-format=absolute", "--git-path", "relay-changed-files"])?.trim_end());
        fs::write(&list, changed.iter().map(|path| format!("{path}\n")).collect::<String>()).ok()?;
        Some(list)
    });
    if let Some(list) = list {
        check.env(CHANGED_FILES, list);
    }
    check
}

/// The commits a pre-push hook's stdin sends, each with what the remote branch holds now
/// (`None` for a branch the remote does not have yet). `None` for a line that is not git's.
fn pushed(refs: &str) -> Option<Vec<(&str, Option<&str>)>> {
    let zero = |sha: &str| sha.bytes().all(|byte| byte == b'0');
    let mut sent = Vec::new();
    for line in refs.lines() {
        let [_, local, _, remote] = line.split_whitespace().collect::<Vec<_>>()[..] else { return None };
        if !zero(local) { sent.push((local, (!zero(remote)).then_some(remote))); }
    }
    Some(sent)
}

/// Every path a push changes on the remote, from a pre-push hook's stdin, or `None` when that
/// cannot be told. Against a branch the remote has, it is the difference between what is there and
/// what is sent, whatever a rebase brought along. For a new branch it is the difference from
/// each commit some remote branch already holds that the new ones start from.
pub fn changed_files(refs: &str, worktree: &Path) -> Option<Vec<String>> {
    let mut paths = std::collections::BTreeSet::new();
    let mut diff = |from: &str, to: &str| -> Option<()> {
        let names = git(worktree, &["diff", "--name-only", "--no-renames", "-z", from, to, "--"])?;
        paths.extend(names.split('\0').filter(|name| !name.is_empty()).map(str::to_owned));
        Some(())
    };
    for (local, remote) in pushed(refs)? {
        let known = remote.filter(|sha| git(worktree, &["cat-file", "-e", &format!("{sha}^{{commit}}")]).is_some());
        if let Some(remote) = known {
            diff(remote, local)?;
            continue;
        }
        let walk = git(worktree, &["rev-list", "--boundary", local, "--not", "--remotes"])?;
        if walk.trim().is_empty() {
            continue; // every commit sent is on some remote branch already
        }
        let starts: Vec<&str> = walk.lines().filter_map(|line| line.strip_prefix('-')).collect();
        if starts.is_empty() {
            return None; // a history no remote branch holds any of
        }
        for start in starts {
            diff(start, local)?;
        }
    }
    Some(paths.into_iter().collect())
}

fn git(worktree: &Path, args: &[&str]) -> Option<String> {
    let out = Command::new("git").args(args).current_dir(worktree).stdin(std::process::Stdio::null()).output().ok()?;
    out.status.success().then(|| String::from_utf8_lossy(&out.stdout).into_owned())
}

/// The test command for the build tool at `root`, or `None` when nothing there names one.
/// Reads a handful of files at the root and never walks the tree, so it is cheap enough to
/// run inside `project.add`'s transaction.
pub fn detect(root: &Path) -> Option<String> {
    if root.join("Cargo.toml").is_file() {
        return Some("cargo test".into());
    }
    if root.join("go.mod").is_file() {
        return Some("go test ./...".into());
    }
    if root.join("gradlew").is_file() {
        return Some("./gradlew test".into());
    }
    if root.join("package.json").is_file() && has_test_script(&root.join("package.json")) {
        let runner = if root.join("pnpm-lock.yaml").is_file() {
            "pnpm"
        } else if root.join("yarn.lock").is_file() {
            "yarn"
        } else if root.join("bun.lockb").is_file() || root.join("bun.lock").is_file() {
            "bun run"
        } else {
            "npm"
        };
        return Some(format!("{runner} test"));
    }
    unreal(root)
}

/// An Unreal project builds with the engine, wherever that is: the scripts it keeps in `Tools/`
/// know, and nothing generic does.
fn unreal(root: &Path) -> Option<String> {
    let project = fs::read_dir(root).ok()?.flatten().any(|file| Path::new(&file.file_name()).extension().is_some_and(|ext| ext == "uproject"));
    let scripts: Vec<&str> = ["Tools/build.sh", "Tools/check.sh"].into_iter().filter(|script| project && root.join(script).is_file()).collect();
    (!scripts.is_empty()).then(|| scripts.iter().map(|script| format!("bash {script}")).collect::<Vec<_>>().join(" && "))
}

/// npm writes `echo "Error: no test specified" && exit 1` into every new package.json; a
/// project that never replaced it has no tests, and running it would refuse every push.
fn has_test_script(package: &Path) -> bool {
    let Ok(text) = fs::read_to_string(package) else { return false };
    let Ok(value) = serde_json::from_str::<serde_json::Value>(&text) else { return false };
    value["scripts"]["test"].as_str().is_some_and(|script| !script.trim().is_empty() && !script.contains("no test specified"))
}

/// Whether a pre-push hook's stdin (`<local ref> <local sha> <remote ref> <remote sha>` per
/// line) sends any commits: a push that only deletes remote branches, as the merged-branch
/// sweep does, has nothing to check.
pub fn pushes_commits(refs: &str) -> bool {
    refs.lines().any(|line| {
        line.split_whitespace().nth(1).is_some_and(|sha| !sha.bytes().all(|byte| byte == b'0'))
    })
}

/// Where a project lists the paths its check never reads, at the checkout's root.
pub const SKIP_FILE: &str = ".relay-check-skip";

/// How long a tree that passed stays passed. The check also reads what git does not hold (the
/// toolchain, the caches), and that drifts.
const PASS_KEPT_SECS: u64 = 7 * 24 * 3600;
/// How many passes the repository remembers.
const PASSES_KEPT: usize = 400;

/// The paths a project's check never reads ([`SKIP_FILE`]): a monorepo's other apps, with their
/// own builds and their own CI. One path a line, a folder or a file, from the checkout's root;
/// `!` brings one inside a skipped folder back, and the last line that matches a path decides.
/// No file, or an empty one, skips nothing.
#[derive(Debug, Default)]
pub struct Skip(Vec<(bool, String)>);

impl Skip {
    pub fn parse(text: &str) -> Self {
        Self(text.lines().map(str::trim).filter(|line| !line.is_empty() && !line.starts_with('#')).filter_map(|line| {
            let (skip, path) = line.strip_prefix('!').map_or((true, line), |rest| (false, rest.trim()));
            let path = path.trim_matches('/');
            (!path.is_empty()).then(|| (skip, path.to_owned()))
        }).collect())
    }

    pub fn read(worktree: &Path) -> Self {
        fs::read_to_string(worktree.join(SKIP_FILE)).map(|text| Self::parse(&text)).unwrap_or_default()
    }

    /// Whether the check never reads `path`. The list itself is always read: a push that
    /// changes it is checked.
    pub fn skips(&self, path: &str) -> bool {
        let path = path.trim_matches('/');
        if path == SKIP_FILE {
            return false;
        }
        self.0.iter().rev()
            .find(|(_, rule)| path.strip_prefix(rule.as_str()).is_some_and(|rest| rest.is_empty() || rest.starts_with('/')))
            .is_some_and(|(skip, _)| *skip)
    }
}

/// Why this push needs no check, when nothing it changes ([`changed_files`]) is read by the check
/// ([`Skip`]).
pub fn unaffected(worktree: &Path, changed: Option<&[String]>) -> Option<String> {
    let skip = Skip::read(worktree);
    if skip.0.is_empty() {
        return None;
    }
    let paths = changed?;
    if paths.iter().any(|path| !skip.skips(path)) {
        return None;
    }
    let mut folders: Vec<&str> = skip.0.iter().filter(|(skipped, rule)| *skipped && paths.iter().any(|path| path.starts_with(rule.as_str()))).map(|(_, rule)| rule.as_str()).collect();
    folders.dedup();
    Some(match paths.len() {
        0 => "it changes no file".to_owned(),
        n => format!("its {n} changed file{} are all under {}, which the check never reads ({SKIP_FILE})", if n == 1 { "" } else { "s" }, folders.join(", ")),
    })
}

fn passes_file(worktree: &Path) -> Option<PathBuf> {
    let dir = git(worktree, &["rev-parse", "--path-format=absolute", "--git-common-dir"])?;
    Some(Path::new(dir.trim()).join("relay-check-passed"))
}

/// What a pass is remembered by: the tree, the command and the changes it was told of
/// ([`CHANGED_FILES`]), since any of them changing makes it another check. A command that leaves
/// out what the changes do not need has passed for those changes only.
fn pass_key(tree: &str, command: &str, changed: Option<&[String]>) -> String {
    use sha2::{Digest, Sha256};
    let mut digest = Sha256::new();
    digest.update(command.as_bytes());
    for path in changed.into_iter().flatten() {
        digest.update([0]);
        digest.update(path.as_bytes());
    }
    digest.update([u8::from(changed.is_some())]);
    format!("{tree} {}", digest.finalize().iter().take(8).map(|byte| format!("{byte:02x}")).collect::<String>())
}

fn now() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |since| since.as_secs())
}

/// The trees a push sends, one per commit sent.
fn pushed_trees(worktree: &Path, refs: &str) -> Option<Vec<String>> {
    pushed(refs)?.into_iter().map(|(local, _)| git(worktree, &["rev-parse", "--verify", "--quiet", &format!("{local}^{{tree}}")]).map(|tree| tree.trim().to_owned())).collect()
}

/// How long ago `command` passed on exactly the files this push sends, told of the same
/// changes, in any checkout of the repository: the same commits going to a second branch, or a
/// push tried again.
pub fn passed_before(worktree: &Path, refs: &str, command: &str, changed: Option<&[String]>) -> Option<String> {
    let trees = pushed_trees(worktree, refs).filter(|trees| !trees.is_empty())?;
    let passes = fs::read_to_string(passes_file(worktree)?).ok()?;
    let now = now();
    let mut oldest = 0;
    for tree in &trees {
        let key = pass_key(tree, command, changed);
        let at = passes.lines().rev().find_map(|line| line.strip_prefix(key.as_str())?.trim().parse::<u64>().ok())?;
        let age = now.saturating_sub(at);
        if age > PASS_KEPT_SECS {
            return None;
        }
        oldest = oldest.max(age);
    }
    Some(match oldest {
        0..=119 => "just now".to_owned(),
        120..=7199 => format!("{} minutes ago", oldest / 60),
        7200..=172_799 => format!("{} hours ago", oldest / 3600),
        _ => format!("{} days ago", oldest / 86400),
    })
}

/// Remember that `command` passed on what this push sends. Only when the checkout holds exactly
/// that: the check ran on the files here, and with a change not committed, or another commit
/// checked out, those are not the ones sent.
pub fn remember_pass(worktree: &Path, refs: &str, command: &str, changed: Option<&[String]>) {
    let record = || -> Option<()> {
        if !git(worktree, &["status", "--porcelain", "--untracked-files=no"])?.trim().is_empty() {
            return None;
        }
        let here = git(worktree, &["rev-parse", "--verify", "--quiet", "HEAD^{tree}"])?;
        let trees = pushed_trees(worktree, refs)?;
        if trees.is_empty() || trees.iter().any(|tree| tree != here.trim()) {
            return None;
        }
        let file = passes_file(worktree)?;
        let mut lines: Vec<String> = fs::read_to_string(&file).unwrap_or_default().lines().map(str::to_owned).collect();
        lines.push(format!("{} {}", pass_key(here.trim(), command, changed), now()));
        let keep = lines.len().saturating_sub(PASSES_KEPT);
        // Written beside it and moved over it, so two pushes ending together leave a whole file.
        let beside = file.with_extension(format!("{}.tmp", std::process::id()));
        fs::write(&beside, lines[keep..].join("\n") + "\n").ok()?;
        fs::rename(&beside, &file).ok()
    };
    let _ = record();
}

#[cfg(test)]
mod tests {
    use super::{changed_files, check_command, check_command_for, detect, passed_before, pushes_commits, remember_pass, unaffected, Skip, CHANGED_FILES, GIT_LOCAL_ENV, SKIP_FILE};
    use std::path::Path;

    #[test]
    fn each_build_tool_names_its_tests() {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        assert_eq!(detect(root), None, "an empty checkout has no check");

        std::fs::write(root.join("package.json"), r#"{"scripts":{"test":"echo \"Error: no test specified\" && exit 1"}}"#).unwrap();
        assert_eq!(detect(root), None, "npm's placeholder is not a test suite");
        std::fs::write(root.join("package.json"), r#"{"scripts":{"test":"vitest run"}}"#).unwrap();
        assert_eq!(detect(root).as_deref(), Some("npm test"));
        std::fs::write(root.join("pnpm-lock.yaml"), "").unwrap();
        assert_eq!(detect(root).as_deref(), Some("pnpm test"));

        std::fs::write(root.join("gradlew"), "").unwrap();
        assert_eq!(detect(root).as_deref(), Some("./gradlew test"));
        std::fs::write(root.join("go.mod"), "").unwrap();
        assert_eq!(detect(root).as_deref(), Some("go test ./..."));
        std::fs::write(root.join("Cargo.toml"), "").unwrap();
        assert_eq!(detect(root).as_deref(), Some("cargo test"), "a Cargo workspace wins over the tools beside it");
    }

    #[test]
    fn an_unreal_project_is_checked_by_its_own_scripts() {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        std::fs::create_dir(root.join("Tools")).unwrap();
        std::fs::write(root.join("Tools/check.sh"), "").unwrap();
        assert_eq!(detect(root), None, "a Tools folder alone says nothing");
        std::fs::write(root.join("Game.uproject"), "{}").unwrap();
        assert_eq!(detect(root).as_deref(), Some("bash Tools/check.sh"));
        std::fs::write(root.join("Tools/build.sh"), "").unwrap();
        assert_eq!(detect(root).as_deref(), Some("bash Tools/build.sh && bash Tools/check.sh"));
    }

    #[test]
    fn a_push_that_only_deletes_sends_nothing_to_check() {
        let zero = "0".repeat(40);
        let sha = "a".repeat(40);
        assert!(!pushes_commits(""));
        assert!(!pushes_commits(&format!("(delete) {zero} refs/heads/old {sha}\n")));
        assert!(pushes_commits(&format!("refs/heads/main {sha} refs/heads/main {zero}\n")));
    }

    #[test]
    fn a_check_is_told_what_the_push_changes() {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        let git = |args: &[&str]| {
            let out = std::process::Command::new("git").args(["-c", "user.name=T", "-c", "user.email=t@example.test", "-c", "commit.gpgsign=false"])
                .args(args).current_dir(root).output().unwrap();
            assert!(out.status.success(), "{args:?}: {}", String::from_utf8_lossy(&out.stderr));
            String::from_utf8(out.stdout).unwrap().trim().to_string()
        };
        git(&["init", "-q", "-b", "main"]);
        std::fs::write(root.join("old.txt"), "the same words in both").unwrap();
        git(&["add", "-A"]);
        git(&["commit", "-qm", "one"]);
        let first = git(&["rev-parse", "HEAD"]);
        std::fs::rename(root.join("old.txt"), root.join("né.md")).unwrap();
        git(&["add", "-A"]);
        git(&["commit", "-qm", "two"]);
        let second = git(&["rev-parse", "HEAD"]);
        let zero = "0".repeat(40);

        let moved = Some(vec!["né.md".to_string(), "old.txt".to_string()]);
        assert_eq!(changed_files(&format!("refs/heads/main {second} refs/heads/main {first}\n"), root), moved);
        let new = format!("refs/heads/x {second} refs/heads/x {zero}\n(delete) {zero} refs/heads/y {first}\n");
        assert_eq!(changed_files(&new, root), None, "without a default branch to compare with, nobody knows");
        git(&["update-ref", "refs/remotes/origin/main", &first]);
        git(&["symbolic-ref", "refs/remotes/origin/HEAD", "refs/remotes/origin/main"]);
        assert_eq!(changed_files(&new, root), moved);

        let told = |changed: Option<&[String]>| {
            let out = check_command_for(&format!("cat \"${{{CHANGED_FILES}:-/dev/null}}\""), root, changed).output().unwrap();
            String::from_utf8(out.stdout).unwrap()
        };
        assert_eq!(told(moved.as_deref()), "né.md\nold.txt\n");
        assert_eq!(told(None), "", "a list from an earlier push is not this one's");
    }

    /// Every variable this git says points at a repository is cleared, by the push check and by
    /// the test runner alike. A git that adds one fails here, not in someone's `.git/config`.
    #[test]
    fn the_check_and_the_test_runner_clear_every_repository_variable() {
        let listed = std::process::Command::new("git").args(["rev-parse", "--local-env-vars"]).output().unwrap();
        assert!(listed.status.success());
        let listed = String::from_utf8(listed.stdout).unwrap();
        for name in listed.lines().map(str::trim).filter(|name| !name.is_empty()) {
            assert!(GIT_LOCAL_ENV.contains(&name), "git points {name} at the pushing repository, and nothing clears it");
        }

        let check = check_command("true", std::path::Path::new("."));
        let cleared: Vec<_> = check.get_envs().filter(|(_, value)| value.is_none()).map(|(name, _)| name.to_str().unwrap().to_owned()).collect();
        let runner = std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/../../.cargo/config.toml")).unwrap();
        for name in GIT_LOCAL_ENV {
            assert!(cleared.iter().any(|c| c == name), "the push check keeps {name}");
            assert!(runner.contains(&format!("\"-u\", \"{name}\"")), "the test runner keeps {name}");
        }
        // And the runner applies: this test binary was started without them.
        for name in GIT_LOCAL_ENV {
            assert!(std::env::var_os(name).is_none(), "{name} reached a test binary");
        }
    }

    #[test]
    fn the_last_matching_line_decides_what_is_skipped() {
        let skip = Skip::parse("# other apps\napps/gym/\n!apps/gym/schemas\n/apps/reader\n\n");
        assert!(skip.skips("apps/gym/app/Main.kt"));
        assert!(skip.skips("apps/reader/src/lib.rs"));
        assert!(!skip.skips("apps/gym/schemas/40.json"), "`!` brings a path back");
        assert!(!skip.skips("apps/gymnasium/a.kt"), "a folder is not a prefix of its neighbour's name");
        assert!(!skip.skips("crates/core/src/lib.rs"));
        assert!(!Skip::parse(&format!("{SKIP_FILE}\n")).skips(SKIP_FILE), "a push that changes the list is checked");
        assert!(!Skip::default().skips("apps/gym/app/Main.kt"), "no list skips nothing");
    }

    fn git(dir: &Path, args: &[&str]) -> String {
        let out = std::process::Command::new("git")
            .args(["-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid", "-c", "core.hooksPath=/dev/null", "-c", "commit.gpgsign=false"])
            .args(args).current_dir(dir).output().unwrap();
        assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
        String::from_utf8_lossy(&out.stdout).trim().to_owned()
    }

    fn commit(work: &Path, file: &str, text: &str) -> String {
        std::fs::create_dir_all(work.join(file).parent().unwrap()).unwrap();
        std::fs::write(work.join(file), text).unwrap();
        git(work, &["add", "-A"]);
        git(work, &["commit", "-q", "-m", file]);
        git(work, &["rev-parse", "HEAD"])
    }

    /// A checkout with one pushed commit: the skip list and a crate.
    fn pushed_checkout(dir: &Path) -> (std::path::PathBuf, String) {
        let work = dir.join("work");
        std::fs::create_dir(&work).unwrap();
        git(dir, &["init", "-q", "--bare", "origin.git"]);
        git(&work, &["init", "-q", "-b", "main"]);
        git(&work, &["remote", "add", "origin", "../origin.git"]);
        std::fs::write(work.join(SKIP_FILE), "apps/other\n").unwrap();
        let base = commit(&work, "crates/a/src/lib.rs", "pub fn a() {}\n");
        git(&work, &["push", "-q", "origin", "main"]);
        (work, base)
    }

    #[test]
    fn a_push_that_changes_only_skipped_paths_is_not_checked() {
        let dir = tempfile::tempdir().unwrap();
        let (work, base) = pushed_checkout(dir.path());
        let zero = "0".repeat(40);
        let to = |sha: &str, remote: &str| format!("refs/heads/main {sha} refs/heads/main {remote}\n");

        let unaffected = |work: &Path, refs: &str| unaffected(work, changed_files(refs, work).as_deref());

        let other = commit(&work, "apps/other/app/Main.kt", "fun main() {}\n");
        assert_eq!(changed_files(&to(&other, &base), &work).unwrap(), ["apps/other/app/Main.kt"]);
        let why = unaffected(&work, &to(&other, &base)).expect("only the other app changed");
        assert!(why.contains("apps/other") && why.contains("1 changed file "), "{why}");
        // A branch the remote does not have, and one whose tip this checkout never fetched: what
        // is new is told from the commits no remote branch holds.
        assert!(unaffected(&work, &to(&other, &zero)).is_some());
        assert!(unaffected(&work, &to(&other, &"1".repeat(40))).is_some());
        // Nothing new at all: the commit sent is on the remote already.
        assert_eq!(changed_files(&to(&base, &zero), &work).unwrap(), Vec::<String>::new());

        let both = commit(&work, "crates/a/src/lib.rs", "pub fn a() -> u8 { 1 }\n");
        assert_eq!(changed_files(&to(&both, &base), &work).unwrap(), ["apps/other/app/Main.kt", "crates/a/src/lib.rs"]);
        assert_eq!(unaffected(&work, &to(&both, &base)), None, "one path the check reads is enough");
        assert!(unaffected(&work, &to(&both, &other)).is_none());

        // Skipping more is itself a change the check sees.
        git(&work, &["push", "-q", "origin", "main"]);
        let listed = commit(&work, SKIP_FILE, "apps/other\ncrates\n");
        assert_eq!(unaffected(&work, &to(&listed, &both)), None);

        // Without a list every push is checked.
        git(&work, &["push", "-q", "origin", "main"]);
        git(&work, &["rm", "-q", SKIP_FILE]);
        git(&work, &["commit", "-q", "-m", "no list"]);
        git(&work, &["push", "-q", "origin", "main"]);
        let unlisted = commit(&work, "apps/other/app/Main.kt", "fun main() { }\n");
        assert_eq!(unaffected(&work, &to(&unlisted, &git(&work, &["rev-parse", "HEAD~1"]))), None);
    }

    #[test]
    fn a_tree_that_passed_is_not_checked_again() {
        let dir = tempfile::tempdir().unwrap();
        let (work, base) = pushed_checkout(dir.path());
        let head = commit(&work, "crates/a/src/lib.rs", "pub fn a() -> u8 { 2 }\n");
        let refs = format!("refs/heads/main {head} refs/heads/main {base}\n");
        let told = changed_files(&refs, &work);
        let passed_before = |work: &Path, refs: &str, command: &str| passed_before(work, refs, command, told.as_deref());
        let remember_pass = |work: &Path, refs: &str, command: &str| remember_pass(work, refs, command, told.as_deref());
        assert_eq!(passed_before(&work, &refs, "cargo test"), None);

        // What is here is not what is sent: a pass says nothing about the commit.
        std::fs::write(work.join("crates/a/src/lib.rs"), "pub fn a() -> u8 { 3 }\n").unwrap();
        remember_pass(&work, &refs, "cargo test");
        assert_eq!(passed_before(&work, &refs, "cargo test"), None, "a change not committed was checked, not the commit");
        git(&work, &["checkout", "-q", "--", "."]);
        remember_pass(&work, &format!("refs/heads/main {base} refs/heads/main {}\n", "0".repeat(40)), "cargo test");
        assert_eq!(passed_before(&work, &refs, "cargo test"), None, "another commit is checked out than the one sent");

        remember_pass(&work, &refs, "cargo test");
        assert_eq!(passed_before(&work, &refs, "cargo test").as_deref(), Some("just now"));
        assert_eq!(passed_before(&work, &refs, "cargo test && cargo clippy"), None, "another command is another check");
        // A command may leave out what the changes it is told of do not need.
        let more = ["apps/other/app/Main.kt".to_owned(), "crates/a/src/lib.rs".to_owned()];
        assert_eq!(super::passed_before(&work, &refs, "cargo test", Some(&more)), None, "it passed for other changes than these");
        assert_eq!(super::passed_before(&work, &refs, "cargo test", None), None, "nor for all of it");
        // The same files under another commit (a message reworded, a second branch) passed too.
        git(&work, &["commit", "-q", "--amend", "-m", "reworded"]);
        let reworded = git(&work, &["rev-parse", "HEAD"]);
        assert_ne!(reworded, head);
        assert!(passed_before(&work, &format!("refs/heads/topic {reworded} refs/heads/topic {}\n", "0".repeat(40)), "cargo test").is_some());
        // And in every checkout of the repository: the pass is kept beside its objects.
        git(&work, &["worktree", "add", "-q", "../second", "HEAD"]);
        assert!(passed_before(&dir.path().join("second"), &refs, "cargo test").is_some());

        let next = commit(&work, "crates/a/src/lib.rs", "pub fn a() -> u8 { 4 }\n");
        assert_eq!(passed_before(&work, &format!("refs/heads/main {next} refs/heads/main {head}\n"), "cargo test"), None);
    }

    /// This repository's own list: a root-workspace crate that names a file under a skipped path
    /// reads something a push could change without being checked.
    #[test]
    fn the_skip_list_names_nothing_the_workspace_reads() {
        let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../..");
        let skip = Skip::read(&root);
        let rules: Vec<&str> = skip.0.iter().filter(|(skipped, _)| *skipped).map(|(_, rule)| rule.as_str()).collect();
        assert!(!rules.is_empty(), "{SKIP_FILE} is missing or empty");
        fn sources(dir: &Path, found: &mut Vec<std::path::PathBuf>) {
            for entry in std::fs::read_dir(dir).into_iter().flatten().flatten() {
                let path = entry.path();
                if path.is_dir() {
                    if entry.file_name() != "target" { sources(&path, found); }
                } else if path.extension().is_some_and(|ext| ext == "rs" || ext == "toml") {
                    found.push(path);
                }
            }
        }
        let mut files = Vec::new();
        sources(&root.join("crates"), &mut files);
        sources(&root.join("apps/relay-native"), &mut files);
        assert!(files.len() > 100, "the workspace's sources were not found");
        for file in files {
            // A skipped crate with a workspace of its own (crates/relay-art) is no reader the
            // root check runs: what it names under itself is its own CI's business.
            let own = file.strip_prefix(&root).ok().and_then(|rel| rel.to_str()).is_some_and(|rel| skip.skips(rel));
            if own { continue; }
            let text = std::fs::read_to_string(&file).unwrap();
            for line in text.lines().filter(|line| !line.trim_start().starts_with("//") && !line.trim_start().starts_with('#')) {
                for rule in &rules {
                    for (at, _) in line.match_indices(rule) {
                        // A path a program opens starts its string or follows `../`; one in the
                        // middle of a sentence is prose.
                        if !line[..at].ends_with(['"', '/']) { continue; }
                        let named: String = line[at..].chars().take_while(|c| c.is_ascii_alphanumeric() || "_./-".contains(*c)).collect();
                        let named = named.trim_end_matches(['.', '/']);
                        // Only a path that is there can be read.
                        if root.join(named).exists() && named != *rule {
                            assert!(!skip.skips(named), "{} reads {named}, which {SKIP_FILE} says the check never reads", file.display());
                        }
                    }
                }
            }
        }
    }
}
