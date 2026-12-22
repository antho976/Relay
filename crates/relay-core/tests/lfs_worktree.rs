//! A new worktree of a repository in Git LFS: its files come from the store the repository already
//! has, git sees nothing changed and reads none of them again. git-lfs itself is not needed: the
//! filter here is a script that notes each file it is asked to read.

use relay_core::worktree;
use sha2::Digest;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Duration, SystemTime};

fn git(dir: &Path, args: &[&str]) -> String {
    let out = Command::new("git").arg("-C").arg(dir).args(args).output().unwrap();
    assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
    String::from_utf8_lossy(&out.stdout).into_owned()
}

fn pointer(content: &[u8]) -> (String, String) {
    let oid: String = sha2::Sha256::digest(content).iter().map(|b| format!("{b:02x}")).collect();
    (format!("version https://git-lfs.github.com/spec/v1\noid sha256:{oid}\nsize {}\n", content.len()), oid)
}

struct Game {
    _dir: tempfile::TempDir,
    root: PathBuf,
}

const BIG: &[(&str, &[u8])] = &[("Content/A.uasset", b"the first asset"), ("Content/B.uasset", b"the first asset"), ("Content/Maps/Home.umap", b"a map"), ("Content/run.uasset", b"a program")];

/// Its own files are the real ones, as in a checkout git-lfs filled; its commit holds pointers.
fn game() -> Game {
    use std::os::unix::fs::PermissionsExt;
    let dir = tempfile::tempdir().unwrap();
    let root = std::fs::canonicalize(dir.path()).unwrap().join("game");
    std::fs::create_dir_all(root.join("Content/Maps")).unwrap();
    git(&root, &["init", "-q", "-b", "main"]);
    git(&root, &["config", "user.name", "F"]);
    git(&root, &["config", "user.email", "f@f.invalid"]);
    std::fs::write(root.join(".gitattributes"), "*.uasset filter=lfs -text\n*.umap filter=lfs -text\n").unwrap();
    std::fs::write(root.join("notes.txt"), pointer(b"not in LFS").0).unwrap();
    for (path, content) in BIG {
        let (text, oid) = pointer(content);
        std::fs::write(root.join(path), text).unwrap();
        let object = root.join(".git/lfs/objects").join(&oid[..2]).join(&oid[2..4]);
        std::fs::create_dir_all(&object).unwrap();
        std::fs::write(object.join(&oid), content).unwrap();
    }
    std::fs::write(root.join("Content/Gone.uasset"), pointer(b"never fetched").0).unwrap();
    std::fs::set_permissions(root.join("Content/run.uasset"), std::fs::Permissions::from_mode(0o755)).unwrap();
    git(&root, &["add", "."]);
    git(&root, &["commit", "-qm", "game"]);
    std::fs::write(root.join(".git/filter.sh"), "#!/bin/sh\necho \"$1\" >> \"$(git rev-parse --git-common-dir)/filter-calls\"\ncat\n").unwrap();
    let filter = format!("sh {} %f", root.join(".git/filter.sh").display());
    git(&root, &["config", "filter.lfs.clean", &filter]);
    git(&root, &["config", "filter.lfs.smudge", &filter]);
    git(&root, &["config", "filter.lfs.required", "true"]);
    Game { _dir: dir, root }
}

fn calls(root: &Path) -> String {
    std::fs::read_to_string(root.join(".git/filter-calls")).unwrap_or_default()
}

#[test]
fn a_worktree_has_its_big_files_and_git_reads_none_of_them() {
    use std::os::unix::fs::{MetadataExt, PermissionsExt};
    let game = game();
    let at = game.root.join(".relay/worktrees/a");
    worktree::create(&game.root, &at, "relay/a", None).unwrap();
    for (path, content) in BIG {
        assert_eq!(std::fs::read(at.join(path)).unwrap(), *content, "{path}");
    }
    assert_eq!(std::fs::metadata(at.join("Content/run.uasset")).unwrap().permissions().mode() & 0o111, 0o111);
    assert_eq!(std::fs::metadata(at.join("Content/A.uasset")).unwrap().permissions().mode() & 0o111, 0);
    assert_eq!(std::fs::read_to_string(at.join("notes.txt")).unwrap(), pointer(b"not in LFS").0, "only what LFS holds");
    assert_eq!(std::fs::read_to_string(at.join("Content/Gone.uasset")).unwrap(), pointer(b"never fetched").0);
    // Nothing is changed, and git knew it without reading a file through the filter, though the
    // index is as new as it gets.
    assert_eq!(git(&at, &["status", "--porcelain"]), "");
    assert!(!calls(&game.root).contains("Content/A") && !calls(&game.root).contains("Home"), "{}", calls(&game.root));
    // Its own file, not the store's: what is written here stays here.
    let (_, oid) = pointer(BIG[0].1);
    let object = game.root.join(".git/lfs/objects").join(&oid[..2]).join(&oid[2..4]).join(&oid);
    assert_eq!(std::fs::metadata(&object).unwrap().nlink(), 1);
    std::fs::write(at.join("Content/A.uasset"), "changed").unwrap();
    assert_eq!(std::fs::read(&object).unwrap(), BIG[0].1);
    assert_eq!(git(&at, &["status", "--porcelain"]), " M Content/A.uasset\n");
    assert!(std::fs::read_dir(at.join("Content")).unwrap().flatten().all(|e| !e.file_name().to_string_lossy().ends_with(".relay-lfs")));
}

#[test]
fn a_file_unchanged_in_the_primary_keeps_its_time() {
    let game = game();
    let written = SystemTime::now() - Duration::from_secs(86_400);
    // As git-lfs left it: the file itself, and an index that knows it.
    std::fs::write(game.root.join("Content/A.uasset"), BIG[0].1).unwrap();
    std::fs::File::options().write(true).open(game.root.join("Content/A.uasset")).unwrap().set_modified(written).unwrap();
    std::fs::write(game.root.join(".git/clean.sh"), format!("#!/bin/sh\ncat > /dev/null\nprintf '%s' '{}'\necho\n", pointer(BIG[0].1).0.trim_end())).unwrap();
    git(&game.root, &["-c", &format!("filter.lfs.clean=sh {}", game.root.join(".git/clean.sh").display()), "update-index", "Content/A.uasset"]);
    // Changed there since: its time says nothing about the one in the commit.
    std::fs::write(game.root.join("Content/Maps/Home.umap"), "another map").unwrap();
    std::fs::File::options().write(true).open(game.root.join("Content/Maps/Home.umap")).unwrap().set_modified(written).unwrap();
    let at = game.root.join(".relay/worktrees/a");
    worktree::create(&game.root, &at, "relay/a", None).unwrap();
    let time = |path: &str| std::fs::metadata(at.join(path)).unwrap().modified().unwrap();
    assert_eq!(time("Content/A.uasset"), std::fs::metadata(game.root.join("Content/A.uasset")).unwrap().modified().unwrap());
    assert_ne!(time("Content/Maps/Home.umap"), written);
    assert_eq!(std::fs::read(at.join("Content/Maps/Home.umap")).unwrap(), b"a map");
}

/// `RELAY_LFS_REPO=<a repository in LFS> cargo test --release -p relay-core --test all -- lfs_worktree:: --ignored --nocapture`
/// makes and removes a worktree of it five times: the readings of docs/perf/UNREAL-2026-12-21.md.
#[test]
#[ignore = "a measurement, on a repository you name"]
fn time_a_worktree() {
    let repo = PathBuf::from(std::env::var("RELAY_LFS_REPO").expect("RELAY_LFS_REPO"));
    for n in 0..5 {
        let at = repo.join(format!(".relay/worktrees/timed-{n}"));
        let started = std::time::Instant::now();
        worktree::create(&repo, &at, &format!("relay/timed-{n}"), None).unwrap();
        let made = started.elapsed();
        let started = std::time::Instant::now();
        assert_eq!(git(&at, &["status", "--porcelain"]), "");
        println!("worktree {:.0} ms, first status {:.0} ms", made.as_secs_f64() * 1e3, started.elapsed().as_secs_f64() * 1e3);
        git(&repo, &["worktree", "remove", "--force", at.to_str().unwrap()]);
        git(&repo, &["branch", "-qD", &format!("relay/timed-{n}")]);
    }
}
