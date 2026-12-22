//! `relay test` on a small project, with a real cargo: what it learns, picks, runs and says.
#![cfg(all(target_os = "linux", target_arch = "x86_64"))]

use std::path::Path;
use std::process::Command;

const LIB: &str = "pub fn one() -> u32 {\n    let n = 1;\n    n\n}\n\npub fn two() -> u32 {\n    let n = 2;\n    n\n}\n\n#[cfg(test)]\nmod tests {\n    #[test]\n    fn it_is_one() { assert_eq!(super::one(), 1); }\n    #[test]\n    fn it_is_two() { assert_eq!(super::two(), 2); }\n}\n";

fn git(root: &Path, args: &[&str]) {
    let out = Command::new("git").args(["-c", "user.name=T", "-c", "user.email=t@example.test", "-c", "commit.gpgsign=false"]).args(args).current_dir(root).output().unwrap();
    assert!(out.status.success(), "{args:?}: {}", String::from_utf8_lossy(&out.stderr));
}

fn relay(root: &Path, args: &[&str]) -> (i32, String) {
    let out = Command::new(env!("CARGO_BIN_EXE_relay")).arg("test").args(args).current_dir(root)
        .env("XDG_CACHE_HOME", root.join(".cache")).env("CARGO_TARGET_DIR", root.join("target")).env("TMPDIR", root).output().unwrap();
    (out.status.code().unwrap(), format!("{}{}", String::from_utf8_lossy(&out.stdout), String::from_utf8_lossy(&out.stderr)))
}

#[test]
fn a_change_runs_the_tests_that_reach_it_and_a_failure_runs_again() {
    let dir = tempfile::tempdir().unwrap();
    let root = std::fs::canonicalize(dir.path()).unwrap();
    std::fs::create_dir(root.join("src")).unwrap();
    std::fs::write(root.join("Cargo.toml"), "[package]\nname = \"small\"\nversion = \"0.1.0\"\nedition = \"2021\"\n\n[workspace]\n").unwrap();
    std::fs::write(root.join(".gitignore"), "/target\n/.cache\n/build-log-*\n").unwrap();
    let write = |text: String| std::fs::write(root.join("src/lib.rs"), text).unwrap();
    write(LIB.into());
    git(&root, &["init", "-q", "-b", "main"]);
    assert!(Command::new("cargo").args(["generate-lockfile", "--offline"]).current_dir(&root).status().unwrap().success());
    git(&root, &["add", "-A"]);
    git(&root, &["commit", "-qm", "one"]);

    assert_eq!(relay(&root, &[]), (0, "Nothing changed here, so there is nothing to test.\n".into()));
    // The first change: nothing is known yet, so all of them run, and are learned from.
    write(LIB.replace("let n = 1", "let n = 0 + 1"));
    let (code, said) = relay(&root, &[]);
    assert!(code == 0 && said.starts_with("All of small: what each of its tests runs is not known yet.\nPassed: 2 tests passed.\n"), "{code} {said}");
    assert!(relay(&root, &[]).1.starts_with("Nothing changed since its tests last ran, and they passed."));

    write(LIB.replace("let n = 1", "let n = 0 + 1").replace("let n = 2", "let n = 3"));
    let (code, said) = relay(&root, &["--dry"]);
    assert!(code == 0 && said == "1 test runs what changed.\nsmall: tests::it_is_two\n", "{code} {said}");
    let (code, said) = relay(&root, &[]);
    assert!(code == 101 && said.starts_with("1 test runs what changed.\n") && said.contains("tests::it_is_two") && said.contains("left: 3") && !said.contains("it_is_one"), "{code} {said}");
    // Nothing changed since, but it still fails.
    assert_eq!(relay(&root, &[]).0, 101);

    write(LIB.replace("let n = 1", "let n = 0 + 1").replace("let n = 2", "let n = 1 + 1"));
    let (code, said) = relay(&root, &[]);
    assert!(code == 0 && said.starts_with("1 test runs what changed.\nPassed: 1 test passed.\n"), "{code} {said}");

    // What does not build says so, and is no pass.
    write(LIB.replace("let n = 2", "let n: &str = 2"));
    let (code, said) = relay(&root, &[]);
    assert!(code == 101 && said.contains("E0308"), "{code} {said}");
    assert_eq!(relay(&root, &[]).0, 101);
}
