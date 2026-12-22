//! What running every test of a program once taught: which of them run each line of the source.
//! Kept for every checkout of a repository, and as good as the files it was learned from: each is
//! remembered by what it held, so lines are found again after it changed.

use crate::program::Program;
use crate::trace::Ran;
use serde_json::{json, Value};
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::path::{Path, PathBuf};


/// How many lines above and below one count as close to it.
const NEAR: u32 = 3;

#[derive(Debug, Clone, Default, PartialEq)]
pub struct Learned {
    pub tests: Vec<String>,
    /// Those that failed then.
    pub failed: BTreeSet<String>,
    /// Those that started a program of the project, so not all they reach is known.
    pub started: BTreeSet<String>,
    /// What each file held, as git names it.
    pub files: BTreeMap<String, String>,
    /// Groups of tests, by their places in `tests`.
    sets: Vec<Vec<u32>>,
    /// By file: runs of lines, from 0, and the group that runs them.
    lines: BTreeMap<String, Vec<(u32, u32, u32)>>,
}

impl Learned {
    /// `ran` is, by test, which of the program's lines it ran, and whether it passed.
    pub fn of(program: &Program, ran: &[(String, Ran, bool)], files: BTreeMap<String, String>) -> Self {
        let mut by_line: Vec<Vec<u32>> = vec![Vec::new(); program.lines.len()];
        for (test, (_, one, _)) in ran.iter().enumerate() { for line in &one.lines { by_line[*line as usize].push(test as u32); } }
        let named = |which: fn(&(String, Ran, bool)) -> bool| ran.iter().filter(move |one| which(one)).map(|(name, ..)| name.clone());
        let mut out = Self { tests: named(|_| true).collect(), failed: named(|(.., passed)| !passed).collect(), started: named(|(_, one, _)| one.started).collect(), files, ..Self::default() };
        let mut known: HashMap<Vec<u32>, u32> = HashMap::new();
        // By file, then by line.
        for ((file, line), set) in program.lines.iter().zip(by_line) {
            let next = known.len() as u32;
            let set = *known.entry(set).or_insert_with_key(|set| { out.sets.push(set.clone()); next });
            let runs = out.lines.entry(program.files[*file as usize].clone()).or_default();
            let line = line - 1;
            match runs.last_mut().filter(|(_, to, last)| *last == set && line == *to + 1) {
                Some((_, to, _)) => *to = line,
                None => runs.push((line, line, set)),
            }
        }
        out
    }

    /// The tests that run `line` of `file` (from 0, in the file as it was learned), or the nearest to
    /// it that holds code, among those `within`; `None` where the program holds no code from there.
    /// The compiler moves code and drops some, so one line's own is no sure sign of what went
    /// through it: with `close`, those of a few lines around it are added.
    pub fn runs(&self, file: &str, line: usize, within: std::ops::RangeInclusive<usize>, close: bool) -> Option<Vec<&str>> {
        let runs = self.lines.get(file)?;
        let line = line as u32;
        let (first, last) = (*within.start() as u32, *within.end() as u32);
        let near = if close { NEAR } else { 0 };
        let (from, to) = (line.saturating_sub(near).max(first), (line + near).min(last));
        let start = runs.partition_point(|(_, end, _)| *end < from);
        let mut sets: Vec<u32> = runs[start..].iter().take_while(|(begin, ..)| *begin <= to).map(|(_, _, set)| *set).collect();
        if sets.is_empty() {
            let above = start.checked_sub(1).map(|n| &runs[n]).filter(|(_, end, _)| *end >= first);
            sets = above.into_iter().chain(runs.get(start).filter(|(begin, ..)| *begin <= last)).map(|(_, _, set)| *set).collect();
        }
        if sets.is_empty() { return None; }
        // A branch no test takes, or a line that only names a parameter: whatever runs the rest of it.
        if close && sets.iter().all(|set| self.sets[*set as usize].is_empty()) {
            sets = runs[runs.partition_point(|(_, end, _)| *end < first)..].iter().take_while(|(begin, ..)| *begin <= last).map(|(_, _, set)| *set).collect();
        }
        let tests: BTreeSet<u32> = sets.iter().flat_map(|set| &self.sets[*set as usize]).copied().collect();
        Some(tests.into_iter().map(|test| self.tests[test as usize].as_str()).collect())
    }

    /// Whether `line` holds code of its own. A function's first line does where the program has the
    /// function as such; one that was folded into its callers has lines among theirs, or none.
    pub fn has(&self, file: &str, line: usize) -> bool {
        self.lines.get(file).is_some_and(|runs| runs.get(runs.partition_point(|(_, end, _)| (*end as usize) < line)).is_some_and(|(begin, ..)| *begin as usize <= line))
    }

    /// The file it is kept in.
    pub fn place(kept: &Path, package: &str, target: &str) -> PathBuf {
        kept.join(format!("{package}~{}.json", if target.is_empty() { "unit" } else { target }))
    }

    pub fn read(path: &Path) -> Option<Self> {
        let all: Value = serde_json::from_slice(&std::fs::read(path).ok()?).ok()?;
        if all["v"] != 4 { return None; }
        let numbers = |value: &Value| -> Option<Vec<u32>> { value.as_array()?.iter().map(|n| n.as_u64().map(|n| n as u32)).collect() };
        let words = |value: &Value| -> Option<Vec<String>> { value.as_array()?.iter().map(|word| word.as_str().map(str::to_owned)).collect() };
        let out = Self {
            tests: words(&all["tests"])?,
            failed: words(&all["failed"])?.into_iter().collect(),
            started: words(&all["started"])?.into_iter().collect(),
            files: all["files"].as_object()?.iter().filter_map(|(path, sha)| Some((path.clone(), sha.as_str()?.to_owned()))).collect(),
            sets: all["sets"].as_array()?.iter().map(numbers).collect::<Option<_>>()?,
            lines: all["lines"].as_object()?.iter().map(|(path, runs)| Some((path.clone(), numbers(runs)?.as_chunks::<3>().0.iter().map(|[from, long, set]| (*from, from + long, *set)).collect()))).collect::<Option<_>>()?,
        };
        // A file cut short, or another's: nothing in it may point past its end.
        let fits = out.sets.iter().flatten().all(|test| (*test as usize) < out.tests.len()) && out.lines.values().flatten().all(|(_, _, set)| (*set as usize) < out.sets.len());
        fits.then_some(out)
    }

    pub fn save(&self, path: &Path) -> std::io::Result<()> {
        let all = json!({
            "v": 4, "tests": self.tests, "failed": self.failed, "started": self.started, "files": self.files, "sets": self.sets,
            "lines": self.lines.iter().map(|(path, runs)| (path.clone(), runs.iter().flat_map(|(from, to, set)| [*from, to - from, *set]).collect::<Vec<_>>().into())).collect::<serde_json::Map<String, Value>>(),
        });
        if let Some(folder) = path.parent() { std::fs::create_dir_all(folder)?; }
        // Written beside it and moved over it: another checkout may be reading.
        let beside = path.with_extension(format!("{}.tmp", std::process::id()));
        std::fs::write(&beside, all.to_string())?;
        std::fs::rename(&beside, path)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_line_answers_the_tests_that_run_it() {
        let lines = BTreeMap::from([("a.rs".to_owned(), vec![(3, 5, 0), (9, 9, 1), (12, 14, 0), (30, 30, 2)])]);
        let learned = Learned { tests: vec!["x".into(), "y".into()], failed: BTreeSet::from(["y".into()]), started: BTreeSet::new(), files: BTreeMap::from([("a.rs".into(), "abc".into())]), sets: vec![vec![0], vec![1], Vec::new()], lines };
        assert_eq!(learned.runs("a.rs", 4, 0..=20, true), Some(vec!["x"]));
        assert_eq!(learned.runs("a.rs", 7, 0..=20, true), Some(vec!["x", "y"]), "between two, either may be the one");
        assert_eq!(learned.runs("a.rs", 11, 0..=20, true), Some(vec!["x", "y"]));
        assert_eq!(learned.runs("a.rs", 12, 0..=20, false), Some(vec!["x"]));
        assert_eq!(learned.runs("a.rs", 7, 7..=20, true), Some(vec!["y"]), "what stands outside the function is not asked");
        assert_eq!(learned.runs("a.rs", 19, 6..=20, true), Some(vec!["x"]), "none close: the nearest");
        assert_eq!(learned.runs("a.rs", 7, 6..=8, true), None);
        assert_eq!(learned.runs("a.rs", 30, 9..=31, true), Some(vec!["x", "y"]), "no test takes it: those of the rest of it");
        assert_eq!(learned.runs("a.rs", 30, 9..=31, false), Some(Vec::new()));
        assert!(learned.has("a.rs", 5) && learned.has("a.rs", 9) && !learned.has("a.rs", 6) && !learned.has("b.rs", 5));
        assert_eq!(learned.runs("b.rs", 4, 0..=20, true), None);
        let dir = tempfile::tempdir().unwrap();
        let path = Learned::place(&dir.path().join("kept"), "a", "");
        learned.save(&path).unwrap();
        assert_eq!(Learned::read(&path), Some(learned));
        std::fs::write(&path, "{\"v\":4,\"tests\":[],\"failed\":[],\"started\":[],\"files\":{},\"sets\":[[4]],\"lines\":{}}").unwrap();
        assert_eq!(Learned::read(&path), None);
    }
}
