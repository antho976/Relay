//! The check a change has to pass before an agent pushes it (`guardrails.check_on_push`).
//!
//! A project's own `build_cmd` is the check when it has one. Without it, [`detect`] names the
//! test command of the build tool at the checkout's root, the same one for every project of
//! that kind. It is only ever a starting point: a project whose real check is stricter (lints,
//! several modules) says so in `build_cmd`.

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

/// What a push changes on the remote, from a pre-push hook's stdin: against what each branch held
/// there, or, for a branch that is new there, against where it left the default branch. `None`
/// when one of them cannot be told.
pub fn changed_files(refs: &str, worktree: &Path) -> Option<Vec<String>> {
    let gone = |sha: &str| sha.bytes().all(|byte| byte == b'0');
    let mut all = Vec::new();
    for line in refs.lines() {
        let [_, local, _, remote] = line.split_whitespace().collect::<Vec<_>>()[..] else { return None };
        if gone(local) { continue }
        let from = if gone(remote) { git(worktree, &["merge-base", "refs/remotes/origin/HEAD", local])?.trim().to_string() } else { remote.to_string() };
        all.extend(changed_between(&from, local, worktree)?);
    }
    all.sort();
    all.dedup();
    Some(all)
}

pub fn changed_between(from: &str, to: &str, worktree: &Path) -> Option<Vec<String>> {
    let paths = git(worktree, &["-c", "core.quotepath=false", "diff", "--name-only", "--no-renames", from, to, "--"])?;
    Some(paths.lines().map(str::to_string).collect())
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

#[cfg(test)]
mod tests {
    use super::{changed_files, check_command, check_command_for, detect, pushes_commits, CHANGED_FILES, GIT_LOCAL_ENV};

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
}
