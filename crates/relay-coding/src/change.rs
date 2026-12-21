//! What an agent has changed: which files, and which of their lines, since its branch left the one
//! it works towards, and not counting what already passed its tests as it is now.

use crate::reach::Change;
use serde_json::{json, Value};
use std::collections::BTreeMap;
use std::ops::Range;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

/// What `relay test` keeps between two runs, in the checkout's own git folder.
const KEPT: &str = "relay-test.json";

fn git(root: &Path, args: &[&str]) -> Option<String> {
    let out = Command::new("git").args(args).current_dir(root).stdin(Stdio::null()).stderr(Stdio::null()).output().ok()?;
    out.status.success().then(|| String::from_utf8_lossy(&out.stdout).into_owned())
}

/// Where the work here started: the nearest commit a branch of the remote's (or the project's own
/// main one) also has. `since` names another.
pub fn base(root: &Path, since: Option<&str>) -> Option<String> {
    let commit = |name: &str| git(root, &["merge-base", "HEAD", name]).map(|sha| sha.trim().to_owned());
    if let Some(since) = since { return commit(since); }
    let own = git(root, &["rev-parse", "--abbrev-ref", "HEAD"]).unwrap_or_default();
    let main = git(root, &["symbolic-ref", "--short", "refs/remotes/origin/HEAD"]).unwrap_or_default();
    let names = ["origin/dev", "origin/main", "origin/master", main.trim(), "dev", "main", "master"];
    let count = |sha: &str| git(root, &["rev-list", "--count", &format!("{sha}..HEAD")]).and_then(|count| count.trim().parse::<u64>().ok()).unwrap_or(u64::MAX);
    names.iter().filter(|name| !name.is_empty() && **name != own.trim()).filter_map(|name| commit(name)).min_by_key(|sha| count(sha)).or_else(|| git(root, &["rev-parse", "HEAD"]).map(|sha| sha.trim().to_owned()))
}

/// Every file that differs from `base`, committed or not, and new ones git does not ignore.
pub fn files(root: &Path, base: &str) -> Option<Vec<String>> {
    let mut out: Vec<String> = Vec::new();
    for list in [git(root, &["diff", "--name-only", "--no-renames", "-z", base, "--"])?, git(root, &["ls-files", "-oz", "--exclude-standard"])?] {
        out.extend(list.split('\0').filter(|path| !path.is_empty()).map(str::to_owned));
    }
    out.sort_unstable();
    out.dedup();
    Some(out)
}

/// The lines of each of `files` that changed since `base`.
pub fn lines(root: &Path, base: &str, files: &[String]) -> Vec<Change> {
    let mut args = vec!["diff", "-U0", "--no-renames", "--no-color", "--no-ext-diff", base, "--"];
    args.extend(files.iter().map(String::as_str));
    let diff = git(root, &args).unwrap_or_default();
    let mut found = hunks(&diff);
    // A new file git was not told of is in no diff, and one that is gone has no lines.
    files.iter().map(|path| match found.remove(path) {
        Some((lines, gone)) if root.join(path).exists() => Change { path: path.clone(), lines: Some(lines), gone },
        Some((_, gone)) => Change { path: path.clone(), lines: None, gone },
        None => Change { path: path.clone(), lines: None, gone: Vec::new() },
    }).collect()
}

type Hunks = BTreeMap<String, (Vec<Range<usize>>, Vec<String>)>;

fn hunks(diff: &str) -> Hunks {
    let mut out = Hunks::new();
    let mut path = String::new();
    let mut header = false;
    for line in diff.lines() {
        if line.starts_with("diff --git ") { header = true; continue; }
        if header {
            // `+++ /dev/null` for a file that is gone: its old name stays.
            for start in ["--- a/", "+++ b/"] { if let Some(name) = line.strip_prefix(start) { path = name.trim_end_matches('\t').to_owned(); out.entry(path.clone()).or_default(); } }
        }
        if let Some(rest) = line.strip_prefix("@@ ") {
            header = false;
            // `@@ -12,3 +14,2 @@`: the lines after `+`, from 1; none for a cut, which touches where it was.
            let Some(new) = rest.split(' ').find_map(|part| part.strip_prefix('+')) else { continue };
            let (from, count) = new.split_once(',').map_or((new, 1), |(from, count)| (from, count.parse().unwrap_or(1)));
            let from: usize = from.parse().unwrap_or(1);
            let from = if count == 0 { from } else { from.saturating_sub(1) };
            out.entry(path.clone()).or_default().0.push(from..from + count);
        } else if let Some(text) = line.strip_prefix('-').filter(|_| !header) {
            if let Some(name) = declared(text) { out.entry(path.clone()).or_default().1.push(name); }
        }
    }
    out
}

/// What a line that is gone declared.
fn declared(line: &str) -> Option<String> {
    let mut words = line.split(|c: char| !(c.is_alphanumeric() || c == '_')).filter(|word| !word.is_empty());
    while let Some(word) = words.next() {
        match word {
            "pub" | "crate" | "super" | "async" | "unsafe" => {}
            "fn" | "struct" | "enum" | "trait" | "type" | "const" | "static" => return words.next().filter(|name| *name != "fn").map(str::to_owned),
            _ => return None,
        }
    }
    None
}

/// What passed and what failed the last time tests ran here.
#[derive(Debug, Default, Clone)]
pub struct Kept {
    /// Files whose tests passed, each with what it held.
    passed: BTreeMap<String, String>,
    /// Tests that failed: package, target, name.
    pub failed: Vec<(String, Option<String>, String)>,
}

fn kept_at(root: &Path) -> Option<PathBuf> {
    Some(PathBuf::from(git(root, &["rev-parse", "--path-format=absolute", "--git-dir"])?.trim()).join(KEPT))
}

/// What each file holds, as git names it; a file that is gone has none.
pub fn hold(root: &Path, files: &[String]) -> BTreeMap<String, String> {
    named(root, files, &["hash-object", "--stdin-paths"])
}

/// [`hold`], with git keeping each file as it is now, so it can be read again by that name.
pub fn keep(root: &Path, files: &[String]) -> BTreeMap<String, String> {
    named(root, files, &["hash-object", "-w", "--stdin-paths"])
}

/// What every file git knows holds now, by the name git gives that; `changed` are known already.
pub fn now(root: &Path, changed: &BTreeMap<String, String>) -> BTreeMap<String, String> {
    let mut out = BTreeMap::new();
    for line in git(root, &["ls-files", "-sz"]).unwrap_or_default().split('\0') {
        // `100644 <name> 0<tab>path`
        if let Some((sha, path)) = line.split_once('\t').and_then(|(told, path)| Some((told.split(' ').nth(1)?, path))) { out.insert(path.to_owned(), sha.to_owned()); }
    }
    for path in git(root, &["diff-files", "--name-only", "-z"]).unwrap_or_default().split('\0') { out.remove(path); }
    out.extend(changed.iter().map(|(path, sha)| (path.clone(), sha.clone())));
    out
}

fn named(root: &Path, files: &[String], ask: &[&str]) -> BTreeMap<String, String> {
    use std::io::Write;
    let here: Vec<&String> = files.iter().filter(|path| root.join(path).is_file()).collect();
    let mut out: BTreeMap<String, String> = files.iter().map(|path| (path.clone(), "gone".to_owned())).collect();
    let Ok(mut child) = Command::new("git").args(ask).current_dir(root).stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::null()).spawn() else { return BTreeMap::new() };
    let names: String = here.iter().map(|path| format!("{path}\n")).collect();
    let mut stdin = child.stdin.take();
    // Written beside the read: git answers as it goes, and a full pipe each way would stop both.
    let writes = std::thread::spawn(move || { if let Some(stdin) = stdin.as_mut() { let _ = stdin.write_all(names.as_bytes()); } });
    let read = child.wait_with_output();
    let _ = writes.join();
    let Ok(read) = read else { return BTreeMap::new() };
    for (path, sha) in here.into_iter().zip(String::from_utf8_lossy(&read.stdout).lines()) { out.insert(path.clone(), sha.to_owned()); }
    out
}

impl Kept {
    pub fn read(root: &Path) -> Self {
        let read = || -> Option<Self> {
            let kept: Value = serde_json::from_str(&std::fs::read_to_string(kept_at(root)?).ok()?).ok()?;
            let text = |value: &Value| value.as_str().map(str::to_owned);
            Some(Self {
                passed: kept["passed"].as_object()?.iter().filter_map(|(path, sha)| Some((path.clone(), text(sha)?))).collect(),
                failed: kept["failed"].as_array()?.iter().filter_map(|one| Some((text(&one[0])?, text(&one[1]), text(&one[2])?))).collect(),
            })
        };
        read().unwrap_or_default()
    }

    /// Those of `files` that do not hold what they held when their tests passed.
    pub fn left(&self, holds: &BTreeMap<String, String>) -> Vec<String> {
        holds.iter().filter(|(path, sha)| self.passed.get(*path) != Some(sha)).map(|(path, _)| path.clone()).collect()
    }

    /// Tests of what `holds` says ran: remembered as passed unless something `failed`.
    pub fn save(mut self, root: &Path, holds: BTreeMap<String, String>, failed: Vec<(String, Option<String>, String)>) {
        if failed.is_empty() { self.passed = holds; }
        let kept = json!({"passed": self.passed, "failed": failed.iter().map(|(package, target, name)| json!([package, target, name])).collect::<Vec<_>>()});
        if let Some(path) = kept_at(root) { let _ = std::fs::write(path, kept.to_string()); }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn run(root: &Path, args: &[&str]) {
        let out = Command::new("git").args(["-c", "user.name=T", "-c", "user.email=t@example.test", "-c", "commit.gpgsign=false"]).args(args).current_dir(root).output().unwrap();
        assert!(out.status.success(), "{args:?}: {}", String::from_utf8_lossy(&out.stderr));
    }

    #[test]
    fn what_changed_is_the_branch_s_own_lines_and_what_passed_is_left_out() {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        let write = |path: &str, text: &str| std::fs::write(root.join(path), text).unwrap();
        run(root, &["init", "-q", "-b", "main"]);
        write("a.rs", "fn a() {}\nfn b() {}\nfn c() {}\n");
        write("old.rs", "pub fn old() {}\n");
        run(root, &["add", "-A"]);
        run(root, &["commit", "-qm", "one"]);
        run(root, &["checkout", "-qb", "work"]);
        write("a.rs", "fn a() {}\nfn c() { 1; }\nfn d() {}\n");
        std::fs::remove_file(root.join("old.rs")).unwrap();
        run(root, &["commit", "-qam", "two"]);
        write("né w.rs", "fn n() {}\n");

        let base = base(root, None).unwrap();
        let files = files(root, &base).unwrap();
        assert_eq!(files, ["a.rs", "né w.rs", "old.rs"]);
        let lines = lines(root, &base, &files);
        assert_eq!(lines[0].lines, Some(vec![1..3]), "{lines:?}");
        assert_eq!(lines[0].gone, ["b", "c"]);
        assert_eq!((&lines[1].lines, lines[2].lines.is_none(), &lines[2].gone[..]), (&None, true, &["old".to_owned()][..]));

        let holds = hold(root, &files);
        Kept::default().save(root, holds, Vec::new());
        assert!(Kept::read(root).left(&hold(root, &files)).is_empty());
        write("a.rs", "fn a() {}\n");
        assert_eq!(Kept::read(root).left(&hold(root, &files)), ["a.rs"]);
        let failed = vec![("a".to_owned(), None, "tests::x".to_owned())];
        Kept::read(root).save(root, hold(root, &files), failed.clone());
        let kept = Kept::read(root);
        assert_eq!((kept.left(&hold(root, &files)), kept.failed), (vec!["a.rs".to_owned()], failed), "a failure is no pass");
    }

    #[test]
    fn a_cut_touches_the_line_it_was_at() {
        let found = hunks("diff --git a/x.rs b/x.rs\n--- a/x.rs\n+++ b/x.rs\n@@ -4,2 +3,0 @@ fn a\n-    let x = 1;\n--- no header\n@@ -9 +7 @@\n-a\n+b\n");
        assert_eq!(found["x.rs"].0, [3..3, 6..7]);
    }
}
