//! What running every test of a program once taught: which of them run each line of the source.
//! Kept beside the repository's objects, for every checkout of it, and as good as the files it was
//! learned from: each is remembered by what it held, so lines are found again after it changed.

use crate::program::Program;
use crate::trace::Ran;
use serde_json::{json, Value};
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::path::{Path, PathBuf};

/// Lines without code of their own that are told with the code around them: a call's later lines.
const GAP: u32 = 6;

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
    /// By file: the lines, from 0, where a function of the program starts.
    starts: BTreeMap<String, Vec<u32>>,
}

impl Learned {
    /// `ran` is, by test, which of the program's functions it ran, and whether it passed.
    pub fn of(program: &Program, ran: &[(String, Ran, bool)], files: BTreeMap<String, String>) -> Self {
        let mut by_function: Vec<Vec<u32>> = vec![Vec::new(); program.functions.len()];
        for (test, (_, one, _)) in ran.iter().enumerate() { for function in &one.functions { by_function[*function as usize].push(test as u32); } }
        // One line can be in several functions: a generic one, one folded into its callers.
        let mut holders: BTreeMap<(u32, u32), Vec<u32>> = BTreeMap::new();
        for (n, function) in program.functions.iter().enumerate() { for place in &function.lines { holders.entry(*place).or_default().push(n as u32); } }
        let named = |which: fn(&(String, Ran, bool)) -> bool| ran.iter().filter(move |one| which(one)).map(|(name, ..)| name.clone());
        let mut out = Self { tests: named(|_| true).collect(), failed: named(|(.., passed)| !passed).collect(), started: named(|(_, one, _)| one.started).collect(), files, ..Self::default() };
        for (file, line) in program.functions.iter().filter_map(|function| function.from) { out.starts.entry(program.files[file as usize].clone()).or_default().push(line - 1); }
        for lines in out.starts.values_mut() { lines.sort_unstable(); lines.dedup(); }
        let mut known: HashMap<Vec<u32>, u32> = HashMap::new();
        for ((file, line), functions) in holders {
            let mut set: Vec<u32> = functions.iter().flat_map(|function| &by_function[*function as usize]).copied().collect();
            set.sort_unstable();
            set.dedup();
            let next = known.len() as u32;
            let set = *known.entry(set).or_insert_with_key(|set| { out.sets.push(set.clone()); next });
            let runs = out.lines.entry(program.files[file as usize].clone()).or_default();
            let line = line - 1;
            match runs.last_mut().filter(|(_, to, last)| *last == set && line - *to <= GAP) {
                Some((_, to, _)) => *to = line,
                None => runs.push((line, line, set)),
            }
        }
        out
    }

    /// The tests that run `line` of `file` (from 0, in the file as it was learned), among those of
    /// its lines `within`; `None` where the program holds no code from there. A line with none of
    /// its own answers for the nearest ones around it.
    pub fn runs(&self, file: &str, line: usize, within: std::ops::RangeInclusive<usize>) -> Option<Vec<&str>> {
        let runs = self.lines.get(file)?;
        let line = line as u32;
        let (first, last) = (*within.start() as u32, *within.end() as u32);
        let after = runs.partition_point(|(from, ..)| *from <= line);
        let above = after.checked_sub(1).map(|n| &runs[n]).filter(|(_, to, _)| *to >= first);
        let sets: Vec<u32> = match above {
            Some((_, to, set)) if *to >= line => vec![*set],
            above => {
                let below = runs.get(after).filter(|(from, ..)| *from <= last);
                above.into_iter().chain(below).map(|(_, _, set)| *set).collect()
            }
        };
        if sets.is_empty() { return None; }
        let tests: BTreeSet<u32> = sets.iter().flat_map(|set| &self.sets[*set as usize]).copied().collect();
        Some(tests.into_iter().map(|test| self.tests[test as usize].as_str()).collect())
    }

    /// Whether a function of the program starts at one of these lines. One that does not was
    /// folded into its callers, and only some of what runs it may be known by its lines.
    pub fn starts(&self, file: &str, lines: std::ops::RangeInclusive<usize>) -> bool {
        self.starts.get(file).is_some_and(|starts| { let n = starts.partition_point(|line| (*line as usize) < *lines.start()); starts.get(n).is_some_and(|line| *line as usize <= *lines.end()) })
    }

    /// The file it is kept in, under the repository's own git folder.
    pub fn place(kept: &Path, package: &str, target: &str) -> PathBuf {
        kept.join(format!("{package}~{}.json", if target.is_empty() { "unit" } else { target }))
    }

    pub fn read(path: &Path) -> Option<Self> {
        let all: Value = serde_json::from_slice(&std::fs::read(path).ok()?).ok()?;
        if all["v"] != 3 { return None; }
        let numbers = |value: &Value| -> Option<Vec<u32>> { value.as_array()?.iter().map(|n| n.as_u64().map(|n| n as u32)).collect() };
        let words = |value: &Value| -> Option<Vec<String>> { value.as_array()?.iter().map(|word| word.as_str().map(str::to_owned)).collect() };
        let out = Self {
            tests: words(&all["tests"])?,
            failed: words(&all["failed"])?.into_iter().collect(),
            started: words(&all["started"])?.into_iter().collect(),
            files: all["files"].as_object()?.iter().filter_map(|(path, sha)| Some((path.clone(), sha.as_str()?.to_owned()))).collect(),
            sets: all["sets"].as_array()?.iter().map(numbers).collect::<Option<_>>()?,
            lines: all["lines"].as_object()?.iter().map(|(path, runs)| Some((path.clone(), numbers(runs)?.chunks_exact(3).map(|run| (run[0], run[0] + run[1], run[2])).collect()))).collect::<Option<_>>()?,
            starts: all["starts"].as_object()?.iter().map(|(path, lines)| Some((path.clone(), numbers(lines)?))).collect::<Option<_>>()?,
        };
        // A file cut short, or another's: nothing in it may point past its end.
        let fits = out.sets.iter().flatten().all(|test| (*test as usize) < out.tests.len()) && out.lines.values().flatten().all(|(_, _, set)| (*set as usize) < out.sets.len());
        fits.then_some(out)
    }

    pub fn save(&self, path: &Path) -> std::io::Result<()> {
        let all = json!({
            "v": 3, "tests": self.tests, "failed": self.failed, "started": self.started, "files": self.files, "sets": self.sets, "starts": self.starts,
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
        let lines = BTreeMap::from([("a.rs".to_owned(), vec![(3, 5, 0), (9, 9, 1), (12, 14, 0)])]);
        let learned = Learned { tests: vec!["x".into(), "y".into()], failed: BTreeSet::from(["y".into()]), started: BTreeSet::new(), files: BTreeMap::from([("a.rs".into(), "abc".into())]), sets: vec![vec![0], vec![1]], lines, starts: BTreeMap::from([("a.rs".into(), vec![3])]) };
        assert_eq!(learned.runs("a.rs", 4, 0..=20), Some(vec!["x"]));
        assert_eq!(learned.runs("a.rs", 7, 0..=20), Some(vec!["x", "y"]), "between two, either may be the one");
        assert_eq!(learned.runs("a.rs", 7, 7..=20), Some(vec!["y"]), "what stands outside the function is not asked");
        assert_eq!(learned.runs("a.rs", 7, 6..=8), None);
        assert_eq!(learned.runs("b.rs", 4, 0..=20), None);
        assert!(learned.starts("a.rs", 2..=3) && !learned.starts("a.rs", 4..=20) && !learned.starts("b.rs", 0..=9));
        let dir = tempfile::tempdir().unwrap();
        let path = Learned::place(&dir.path().join("kept"), "a", "");
        learned.save(&path).unwrap();
        assert_eq!(Learned::read(&path), Some(learned));
        std::fs::write(&path, "{\"v\":3,\"tests\":[],\"failed\":[],\"started\":[],\"files\":{},\"sets\":[[4]],\"lines\":{},\"starts\":{}}").unwrap();
        assert_eq!(Learned::read(&path), None);
    }
}
