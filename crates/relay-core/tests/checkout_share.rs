//! A new worktree of a repository whose files already stand in the project's folder: they share its
//! extents where the filesystem can (`RELAY_SHARE_DIR` names a folder on one that does; the default
//! is the machine's temp folder, where git writes them), and either way it is the checkout git
//! would have made.

use relay_core::worktree::{self, Start};
use std::os::unix::fs::PermissionsExt;
use std::path::{Path, PathBuf};
use std::process::Command;

fn git(dir: &Path, args: &[&str]) -> String {
    let out = Command::new("git").arg("-C").arg(dir).args(args).output().unwrap();
    assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
    String::from_utf8_lossy(&out.stdout).into_owned()
}

struct Project {
    _dir: tempfile::TempDir,
    root: PathBuf,
}

/// 300 files in folders, one that runs, one empty, a link; then a second commit that changes one.
fn project() -> Project {
    let dir = match std::env::var_os("RELAY_SHARE_DIR") {
        Some(dir) => tempfile::tempdir_in(dir).unwrap(),
        None => tempfile::tempdir().unwrap(),
    };
    let root = std::fs::canonicalize(dir.path()).unwrap().join("project");
    std::fs::create_dir_all(&root).unwrap();
    git(&root, &["init", "-q", "-b", "main"]);
    git(&root, &["config", "user.name", "F"]);
    git(&root, &["config", "user.email", "f@f.invalid"]);
    for nth in 0..300 {
        let folder = root.join(format!("src/{}/deep", nth % 7));
        std::fs::create_dir_all(&folder).unwrap();
        std::fs::write(folder.join(format!("{nth}.txt")), format!("file {nth}\n").repeat(nth + 1)).unwrap();
    }
    std::fs::write(root.join("run.sh"), "#!/bin/sh\n").unwrap();
    std::fs::set_permissions(root.join("run.sh"), std::fs::Permissions::from_mode(0o755)).unwrap();
    std::fs::write(root.join("empty"), "").unwrap();
    std::fs::write(root.join(".gitattributes"), "*.txt text\n").unwrap();
    std::os::unix::fs::symlink("run.sh", root.join("link")).unwrap();
    git(&root, &["add", "."]);
    git(&root, &["commit", "-qm", "first"]);
    std::fs::write(root.join("src/0/deep/0.txt"), "second\n").unwrap();
    git(&root, &["commit", "-qam", "second"]);
    // Git trusts no file as new as its index, and neither does what shares them.
    std::thread::sleep(std::time::Duration::from_millis(1_100));
    git(&root, &["update-index", "--refresh", "-q"]);
    std::fs::write(root.join("notes.txt"), "not tracked").unwrap();
    Project { _dir: dir, root }
}

fn made(root: &Path, name: &str, from: &str) -> PathBuf {
    let path = root.join(".relay/worktrees").join(name);
    worktree::create_at(root, &path, &format!("relay/{name}"), &Start::New(Some(from.into()))).unwrap();
    path
}

/// What git says the commit holds is what the checkout holds, and git sees no change in it.
fn is_whole(checkout: &Path) {
    assert_eq!(git(checkout, &["status", "--porcelain"]), "");
    // Read again whatever the index says of them.
    git(checkout, &["read-tree", "HEAD"]);
    assert_eq!(git(checkout, &["status", "--porcelain"]), "", "a file is not what the commit has");
}

#[test]
fn a_new_checkout_is_the_commits_whatever_the_projects_folder_holds() {
    let project = project();
    let edited = project.root.join("src/3/deep/3.txt");
    std::fs::write(&edited, "being written by the person\n").unwrap();
    std::fs::remove_file(project.root.join("src/4/deep/4.txt")).unwrap();

    let same = made(&project.root, "same", "main");
    is_whole(&same);
    assert_eq!(std::fs::read_to_string(same.join("src/3/deep/3.txt")).unwrap(), "file 3\n".repeat(4));
    assert!(same.join("src/4/deep/4.txt").exists() && !same.join("notes.txt").exists());
    assert_eq!(std::fs::read_link(same.join("link")).unwrap(), Path::new("run.sh"));
    assert_eq!(std::fs::metadata(same.join("run.sh")).unwrap().permissions().mode() & 0o111, 0o111);

    let before = made(&project.root, "before", "main~1");
    is_whole(&before);
    assert_eq!(std::fs::read_to_string(before.join("src/0/deep/0.txt")).unwrap(), "file 0\n");

    // Its own copy: what is written in one is not in the other.
    std::fs::write(same.join("src/5/deep/5.txt"), "changed here\n").unwrap();
    assert_eq!(std::fs::read_to_string(project.root.join("src/5/deep/5.txt")).unwrap(), "file 5\n".repeat(6));
}

#[test]
fn files_written_another_way_are_not_shared() {
    let project = project();
    // Where the checkout's own attributes say otherwise, git writes it.
    std::fs::write(project.root.join(".gitattributes"), "*.txt text eol=crlf\n").unwrap();
    git(&project.root, &["commit", "-qam", "crlf"]);
    let crlf = made(&project.root, "crlf", "main");
    assert_eq!(std::fs::read_to_string(crlf.join("src/0/deep/0.txt")).unwrap(), "second\r\n");
    assert_eq!(git(&crlf, &["status", "--porcelain"]), "");
}

#[test]
fn a_post_checkout_hook_runs_as_git_runs_it() {
    let project = project();
    let hook = project.root.join(".git/hooks/post-checkout");
    std::fs::create_dir_all(hook.parent().unwrap()).unwrap();
    std::fs::write(&hook, "#!/bin/sh\ntouch hooked\n").unwrap();
    std::fs::set_permissions(&hook, std::fs::Permissions::from_mode(0o755)).unwrap();
    assert!(made(&project.root, "hooked", "main").join("hooked").exists());
}

/// How long a worktree of a real repository takes: `RELAY_SHARE_REPO` names one.
#[test]
#[ignore = "a measurement"]
fn the_time_a_worktree_takes() {
    let root = PathBuf::from(std::env::var_os("RELAY_SHARE_REPO").expect("RELAY_SHARE_REPO"));
    for nth in 0..5 {
        let name = format!("share-{nth}");
        let from = std::time::Instant::now();
        let path = made(&root, &name, "HEAD");
        let took = from.elapsed();
        let from = std::time::Instant::now();
        assert_eq!(git(&path, &["status", "--porcelain"]), "");
        println!("worktree {:.0} ms, its first status {:.0} ms", took.as_secs_f64() * 1000., from.elapsed().as_secs_f64() * 1000.);
        git(&root, &["worktree", "remove", "--force", path.to_str().unwrap()]);
        git(&root, &["branch", "-D", &format!("relay/{name}")]);
    }
}
