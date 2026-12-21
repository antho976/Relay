//! A long build or test log as what an agent needs of it: which errors, where, and how it ended.
//! The whole log stays in a file; this is what is read instead of it.
//!
//! A failure is never hidden. What a tool this knows calls an error is told in full; lines that
//! only sound like one are told when nothing better was found, and counted when something was; a
//! failed command always shows its last lines too; and a log with nothing recognisable in it says
//! so and shows its end.

use std::collections::{BTreeMap, HashSet};

/// Below this a log is told as it is: shortening it would save nothing.
pub const SHORT: usize = 1_500;
/// The most errors told whole. More are usually one mistake seen from many places, and are named
/// a line each.
const WHOLE: usize = 8;
/// The most errors named in a line each, past [`WHOLE`].
const NAMED: usize = 25;
/// The most lines of one error.
const LINES: usize = 16;
/// The most characters of one line.
const WIDE: usize = 300;
/// The last lines shown of a failed command, and of one with nothing recognisable in it.
const END: usize = 4;
const END_UNKNOWN: usize = 25;
/// Warnings told when nothing failed.
const WARNINGS: usize = 6;

/// One thing the log says went wrong.
#[derive(Debug, Clone, PartialEq)]
struct Found {
    /// The line it starts at, from 1.
    line: usize,
    text: Vec<String>,
}

/// What a log came to.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct Digest {
    errors: Vec<Found>,
    warnings: Vec<Found>,
    /// Lines that only sound like an error, outside everything told.
    maybe: Vec<Found>,
    passed: u64,
    failed: u64,
    ignored: u64,
    /// Test programs that ran.
    programs: u64,
    /// The last lines of it, trimmed.
    end: Vec<(usize, String)>,
    /// The same without what is told elsewhere: what came after the last error.
    after: Vec<String>,
    /// How cargo says to run what failed again (`-p relay-core --test all`).
    again: Vec<String>,
    lines: usize,
    bytes: usize,
}

/// `text` as a terminal would leave it: no colours, and of a line rewritten with `\r` the last.
fn plain(line: &str) -> String {
    let line = line.trim_end_matches(['\r', '\n']);
    let line = line.rsplit('\r').next().unwrap_or(line);
    if !line.contains('\u{1b}') {
        return line.trim_end().to_owned();
    }
    let mut out = String::with_capacity(line.len());
    let mut chars = line.chars().peekable();
    while let Some(c) = chars.next() {
        if c != '\u{1b}' {
            out.push(c);
            continue;
        }
        match chars.next() {
            // A control sequence ends at its first letter (`ESC [ 3 1 m`).
            Some('[') => while chars.next().is_some_and(|c| !('@'..='~').contains(&c)) {},
            // An operating system command ends at BEL or `ESC \`.
            Some(']') => while let Some(c) = chars.next() {
                if c == '\u{7}' { break; }
                if c == '\u{1b}' { chars.next(); break; }
            },
            _ => {}
        }
    }
    out.trim_end().to_owned()
}

/// GitHub's log puts the time in front of every line: `2026-12-21T19:17:44.1234567Z `.
fn untimed(line: &str) -> &str {
    let b = line.as_bytes();
    if b.len() >= 28 && b[4] == b'-' && b[10] == b'T' && b[19] == b'.' && b[27] == b'Z' { line.get(29..).unwrap_or("") } else { line }
}

pub(crate) fn cut(line: &str) -> String {
    if line.len() <= WIDE {
        return line.to_owned();
    }
    let end = (0..=WIDE).rev().find(|at| line.is_char_boundary(*at)).unwrap_or(0);
    format!("{}… ({} characters)", &line[..end], line.chars().count())
}

/// Where a compiler's `error` sits in a line that starts with a place: `a.cpp:12:3: error: …`,
/// `a.cpp(12): error C2065: …`, `a.ts(1,2): error TS2322: …`, `Foo.java:12: error: …`. Answers what the
/// line calls it, in small letters, and where that word starts.
fn placed(line: &str) -> Option<(&'static str, usize)> {
    for (word, kind) in [("fatal error", "error"), ("error", "error"), ("Error", "error"), ("warning", "warning")] {
        let Some(at) = [": ", ":"].iter().find_map(|gap| line.find(&format!("{gap}{word}")).map(|at| at + gap.len())) else { continue };
        let after = &line[at + word.len()..];
        // `error:`, `error C2065:`, `error[E0425]:`; never `errors` or `error handling`.
        let named = after.starts_with(':') || after.starts_with('[') || after.strip_prefix(' ').is_some_and(|rest| {
            rest.split_once(':').is_some_and(|(code, _)| (2..=8).contains(&code.len()) && code.chars().all(|c| c.is_ascii_alphanumeric()) && code.chars().any(|c| c.is_ascii_digit()))
        });
        let place = line[..at].trim_end().trim_end_matches(':').trim_end();
        let numbered = place.trim_end_matches(')').rsplit(|c: char| !c.is_ascii_digit()).next().is_some_and(|n| !n.is_empty());
        let file = place.split(['(', ':']).next().unwrap_or("");
        let file = if file.len() == 1 { place } else { file }; // `C:\…`
        if named && numbered && file.contains('.') && !file.contains(' ') {
            return Some((kind, at));
        }
    }
    None
}

fn starts_any(line: &str, starts: &[&str]) -> bool {
    starts.iter().any(|start| line.starts_with(start))
}

/// A line that only sounds like an error: the word itself, not part of a name or a path.
fn sounds(line: &str) -> bool {
    // A passed test may be called `a_failed_merge_…`, and a build compiles `thiserror`.
    if line.ends_with("... ok") || line.contains("... ignored") || starts_any(line.trim_start(), &["Compiling ", "Checking ", "Downloaded ", "Downloading ", "Running ", "Fresh "]) {
        return false;
    }
    let low = line.to_ascii_lowercase();
    if ["0 errors", "0 failed", "no errors", "errors: 0", "failed: 0", "0 failures", "0 error(s)"].iter().any(|none| low.contains(none)) {
        return false;
    }
    let bytes = low.as_bytes();
    ["error", "errors", "failed", "failure", "fatal", "exception", "panicked", "traceback", "cannot", "undefined", "denied", "segfault", "abort", "aborted", "killed", "timed out", "not found", "no such"].iter().any(|word| {
        low.match_indices(word).any(|(at, _)| {
            let edge = |b: Option<&u8>| b.is_none_or(|b| !(b.is_ascii_alphanumeric() || matches!(b, b'_' | b'-' | b'/' | b'.')));
            let after = bytes.get(at + word.len());
            edge(at.checked_sub(1).and_then(|at| bytes.get(at))) && (edge(after) || after == Some(&b'.'))
        })
    })
}

/// `test result: FAILED. 860 passed; 1 failed; 15 ignored; …`
fn counted(line: &str, what: &str) -> u64 {
    line.find(what).and_then(|at| line[..at].trim_end().rsplit(|c: char| !c.is_ascii_digit()).next()?.parse().ok()).unwrap_or(0)
}

/// What makes two errors one: a crate's library and its tests report the same line twice.
fn key(text: &[String]) -> String {
    text.iter().map(|line| line.trim()).filter(|line| !line.is_empty()).take(3).collect::<Vec<_>>().join("\n")
}

impl Digest {
    pub fn of(text: &str) -> Self {
        let mut lines: Vec<String> = text.lines().map(|line| untimed(&plain(line)).to_owned()).collect();
        // GitHub tidies up after a job that failed; the end of the job is what counts.
        if let Some(at) = lines.iter().rposition(|line| line.starts_with("##[error]Process completed with exit code")) {
            lines.truncate(at);
        }
        let mut out = Self { lines: lines.len(), bytes: text.len(), ..Self::default() };
        let mut told = vec![false; lines.len()];
        let mut seen = HashSet::new();
        // Tests called FAILED where they ran. Each is told by its block, further down; one whose
        // program died before it printed any is told by its name.
        let named: Vec<(usize, &str)> = lines.iter().enumerate().filter_map(|(at, line)| Some((at, line.strip_prefix("test ")?.strip_suffix(" ... FAILED")?))).collect();
        let mut at = 0;
        while at < lines.len() {
            let (kind, end) = out.read(&lines, at);
            let end = end.clamp(at + 1, lines.len());
            let into = match kind {
                Kind::Error => Some(&mut out.errors),
                Kind::Warning => Some(&mut out.warnings),
                Kind::Known => { told[at..end].fill(true); None }
                Kind::Nothing => None,
            };
            if let Some(into) = into {
                told[at..end].fill(true);
                let text: Vec<String> = lines[at..end].iter().map(|line| cut(line)).collect();
                if seen.insert(key(&text)) {
                    into.push(Found { line: at + 1, text });
                }
            }
            at = end;
        }
        for (at, name) in named {
            let block = format!("---- {name} ");
            if !out.errors.iter().any(|found| found.text[0].starts_with(&block)) {
                out.errors.push(Found { line: at + 1, text: vec![lines[at].clone()] });
            }
        }
        out.maybe = lines.iter().enumerate().filter(|(at, line)| !told[*at] && sounds(line)).map(|(at, line)| Found { line: at + 1, text: vec![cut(line.trim())] }).collect();
        out.end = lines.iter().enumerate().rev().filter(|(_, line)| !line.trim().is_empty() && !well(line)).take(END_UNKNOWN).map(|(at, line)| (at + 1, cut(line))).collect();
        out.end.reverse();
        let last = out.errors.iter().map(|found| found.line + found.text.len()).max().unwrap_or(0);
        out.after = (last.min(lines.len())..lines.len()).rev().filter(|at| !told[*at] && !padding(&lines[*at]) && !well(&lines[*at])).take(END).map(|at| cut(&lines[at])).collect();
        out.after.reverse();
        out
    }

    /// What starts at `at`, and the line after its last.
    fn read(&mut self, lines: &[String], at: usize) -> (Kind, usize) {
        let line = lines[at].as_str();
        let bare = line.trim_start();
        let next = |test: &dyn Fn(&str) -> bool, most: usize| (at + 1..lines.len().min(at + 1 + most)).find(|n| test(&lines[*n])).unwrap_or(lines.len().min(at + 1 + most));

        // Rust. `error: 1 target failed:` and the like only repeat what stands above them.
        if starts_any(line, &["error: could not compile", "error: test failed, to rerun", "error: aborting due to", "error: build failed", "warning: build failed", "error: doctest failed"]) {
            if let Some(how) = line.split_once("to rerun pass `").and_then(|(_, rest)| rest.strip_suffix('`')) { self.again.push(how.to_owned()); }
            return (Kind::Known, at + 1);
        }
        if line.starts_with("error: ") && (line.ends_with("target failed:") || line.ends_with("targets failed:")) {
            return (Kind::Known, next(&|line| !line.starts_with("    `"), 200));
        }
        if starts_any(line, &["error[", "error: "]) || starts_any(line, &["warning: ", "warning["]) {
            // rustc's own block goes on with `  --> file` and ends at an empty line. A bare
            // `error: …` is any program's one line, a test's `git push` that is meant to fail
            // among them.
            let block = lines.get(at + 1..).into_iter().flatten().take(6).position(|line| line.trim_start().starts_with("--> ") || line.trim_start().starts_with("┌─"));
            let kind = if line.starts_with("warning") { Kind::Warning } else { Kind::Error };
            if block.is_some() {
                return (kind, next(&|line| line.trim().is_empty(), 200));
            }
            return if line.starts_with("error[") { (kind, at + 1) } else { (Kind::Nothing, at + 1) };
        }
        if line.starts_with("test result: ") {
            self.programs += 1;
            self.passed += counted(line, " passed");
            self.failed += counted(line, " failed");
            self.ignored += counted(line, " ignored");
            return (Kind::Known, at + 1);
        }
        if line.starts_with("test ") && line.ends_with("... FAILED") {
            return (Kind::Known, at + 1); // its `---- name stdout ----` says why
        }
        if line == "failures:" {
            // The list of names after the blocks; the blocks themselves start with `----`.
            let names = lines.get(at + 1).is_some_and(|line| line.starts_with("    "));
            return (Kind::Known, if names { next(&|line| !line.starts_with("    "), 5_000) } else { at + 1 });
        }
        if line.starts_with("---- ") && line.ends_with(" ----") {
            return (Kind::Error, next(&|line| line.starts_with("---- ") || line == "failures:" || line.starts_with("test result: "), 5_000));
        }
        // A panic outside a test's own block (`--nocapture`, a program that died).
        if line.starts_with("thread '") && line.contains("panicked at ") {
            return (Kind::Error, next(&|line| line.trim().is_empty() || line.starts_with("note: run with") || line.starts_with("test "), 12));
        }

        // Kotlin and Gradle.
        if starts_any(line, &["e: ", "w: "]) && line.contains(".kt") {
            return (if line.starts_with('e') { Kind::Error } else { Kind::Warning }, at + 1);
        }
        if line.ends_with(" FAILED") && line.contains(" > ") && !line.starts_with("> Task") {
            return (Kind::Error, next(&|line| !line.starts_with("    "), 60));
        }
        if line == "* What went wrong:" {
            return (Kind::Error, next(&|line| line.starts_with("* ") || line.starts_with("BUILD FAILED"), 60));
        }

        // Python: a traceback to its last line, pytest's and unittest's failures.
        if line.starts_with("Traceback (most recent call last):") {
            let end = next(&|line| !line.starts_with(' ') && !line.is_empty(), 200);
            return (Kind::Error, end + 1);
        }
        if starts_any(line, &["FAIL: ", "ERROR: "]) && lines.get(at + 1).is_some_and(|line| line.starts_with("-----")) {
            return (Kind::Error, next(&|line| line.starts_with("====="), 60));
        }
        if starts_any(line, &["FAILED ", "ERROR "]) && line.contains(".py") {
            return (Kind::Error, at + 1);
        }
        if line.starts_with("E   ") {
            return (Kind::Error, next(&|line| !line.starts_with("E   "), 12));
        }
        if starts_any(line, &["SyntaxError:", "IndentationError:"]) {
            return (Kind::Error, at + 1);
        }

        // Go, JavaScript.
        if bare.starts_with("--- FAIL: ") {
            return (Kind::Error, next(&|line| !line.starts_with("    ") , 30));
        }
        if starts_any(bare, &["● ", "npm ERR! ", "npm error ", "✗ ", "× "]) {
            return (Kind::Error, if bare.starts_with("npm") { next(&|line| !line.starts_with("npm "), 20) } else { next(&|line| line.trim_start().starts_with("● "), 20) });
        }

        // C and C++, TypeScript, Java: the place first. The lines of code under it go with it.
        if let Some((kind, _)) = placed(line) {
            let code = |line: &str| line.starts_with(' ') && (line.contains('|') || line.trim_start().starts_with('^') || line.trim_start().starts_with('~'));
            let end = next(&|line| !code(line) && !line.contains(": note: "), 8);
            return (if kind == "error" { Kind::Error } else { Kind::Warning }, end);
        }
        // The linker, make, CMake, Unreal and the shell.
        if ["undefined reference to ", "undefined symbol: ", "unresolved external symbol "].iter().any(|say| line.contains(say))
            || starts_any(bare, &["ld: ", "ld.lld: error", "collect2: error", "ninja: build stopped", "CMake Error", "Fatal error:", "fatal: ", "Segmentation fault", "Assertion failed:", "UnrealBuildTool: ERROR", "UnrealBuildTool: Error"])
            || line.starts_with("make") && line.contains("*** ")
            || line.contains("]Log") && line.contains(": Error: ") || line.starts_with("Log") && (line.contains(": Error: ") || line.contains(": Fatal: "))
            || line.contains("Result={Fail") || line.contains("Ensure condition failed")
            || line.ends_with(": command not found") || line.ends_with("Segmentation fault (core dumped)") || line.ends_with("Killed")
        {
            return (Kind::Error, at + 1);
        }
        (Kind::Nothing, at + 1)
    }

    /// Whether the log itself says something failed, whatever its command's exit code was.
    pub fn failed(&self) -> bool {
        !self.errors.is_empty() || self.failed > 0
    }

    /// What an agent reads. `code` is the command's exit code, when it is known; `log` is where
    /// the whole of it is, unless that was said already.
    pub fn told(&self, code: Option<i32>, log: Option<&str>) -> String {
        let wrong = code.is_some_and(|code| code != 0) || self.failed();
        let mut out = String::new();
        let mut head = match code {
            Some(0) if self.failed() => "The command ended well, but its output says something failed".to_owned(),
            Some(0) => "Passed".to_owned(),
            Some(code) => format!("Failed (exit {code})"),
            None if wrong => "Failed".to_owned(),
            None => "No error found".to_owned(),
        };
        let mut parts = Vec::new();
        if self.programs > 0 {
            if self.failed > 0 { parts.push(format!("{} of {} tests failed", self.failed, self.failed + self.passed)); }
            else { parts.push(format!("{} test{} passed", self.passed, if self.passed == 1 { "" } else { "s" })); }
            if self.ignored > 0 { parts.push(format!("{} ignored", self.ignored)); }
        }
        let others = self.errors.len();
        if others > 0 && self.failed == 0 { parts.push(format!("{others} error{}", if others == 1 { "" } else { "s" })); }
        if !self.warnings.is_empty() { parts.push(format!("{} warning{}", self.warnings.len(), if self.warnings.len() == 1 { "" } else { "s" })); }
        if !parts.is_empty() { head.push_str(&format!(": {}", parts.join(", "))); }
        out.push_str(&format!("{head}.\n"));

        for found in self.errors.iter().take(WHOLE) {
            out.push('\n');
            whole(&found.text, &mut out);
        }
        if self.errors.len() > WHOLE {
            out.push_str("\nAlso:\n");
            for found in self.errors.iter().skip(WHOLE).take(NAMED) {
                out.push_str(&format!("- {}\n", named(&found.text)));
            }
            let left = self.errors.len().saturating_sub(WHOLE + NAMED);
            if left > 0 { out.push_str(&format!("- and {left} more, in the log\n")); }
        }
        if wrong && self.errors.is_empty() {
            if self.maybe.is_empty() {
                out.push_str("\nNothing in it reads as an error Relay knows. ");
            } else {
                out.push_str("\nNo error in a form Relay knows. Lines that sound like one:\n");
                self.maybes(&mut out, 12);
                out.push('\n');
            }
            out.push_str("Its end:\n");
            for (_, line) in &self.end { out.push_str(&format!("{line}\n")); }
        } else if wrong {
            if !self.maybe.is_empty() {
                // Told apart, so an agent knows they are there: what stopped a script after a
                // test that failed is not always the test.
                let last = self.errors.last().map_or(0, |found| found.line);
                let after: Vec<&Found> = self.maybe.iter().filter(|found| found.line > last).collect();
                out.push_str(&format!("\n{} other line{} may be about an error (first: line {})", self.maybe.len(), if self.maybe.len() == 1 { "" } else { "s" }, self.maybe[0].line));
                match after.first() {
                    Some(found) => out.push_str(&format!("; after the last one above, line {}: {}\n", found.line, found.text[0])),
                    None => out.push_str(".\n"),
                }
            }
            if !self.after.is_empty() {
                out.push_str("\nIts end:\n");
                for line in &self.after { out.push_str(&format!("{line}\n")); }
            }
            if !self.again.is_empty() { out.push_str(&format!("\nAgain: {}\n", self.again.iter().map(|how| format!("cargo test {how}")).collect::<Vec<_>>().join("; "))); }
        } else {
            for found in self.warnings.iter().take(WARNINGS) { out.push_str(&format!("- {}\n", named(&found.text))); }
            if self.warnings.len() > WARNINGS { out.push_str(&format!("- and {} more warnings, in the log\n", self.warnings.len() - WARNINGS)); }
            if !self.maybe.is_empty() {
                out.push_str("Lines that sound like an error, though it ended well:\n");
                self.maybes(&mut out, 5);
            }
            if self.programs == 0 {
                for (_, line) in self.end.iter().rev().take(END).rev() { out.push_str(&format!("{line}\n")); }
            }
        }
        match log {
            Some(log) => out.push_str(&format!("\nWhole log ({} lines, {}): {log}\n", self.lines, size(self.bytes))),
            None => out.push_str(&format!("\nThe whole log is {} lines, {}.\n", self.lines, size(self.bytes))),
        }
        out
    }

    /// The lines that sound like an error, each kind once: a retry's fifty equal lines are one.
    fn maybes(&self, out: &mut String, most: usize) {
        let mut kinds: BTreeMap<String, (usize, usize)> = BTreeMap::new();
        for (at, found) in self.maybe.iter().enumerate() {
            let kind: String = found.text[0].chars().filter(|c| !c.is_ascii_digit()).collect();
            kinds.entry(kind).or_insert((at, 0)).1 += 1;
        }
        let mut kinds: Vec<(usize, usize)> = kinds.into_values().collect();
        kinds.sort_unstable();
        // The last ones are nearest the failure.
        let left = kinds.len().saturating_sub(most);
        for (at, times) in kinds.into_iter().skip(left) {
            let found = &self.maybe[at];
            out.push_str(&format!("{}: {}{}\n", found.line, found.text[0], if times > 1 { format!(" ({times} times)") } else { String::new() }));
        }
        if left > 0 { out.push_str(&format!("({left} kinds of line before these)\n")); }
    }
}

enum Kind {
    Error,
    Warning,
    /// Read, and only repeats what is told elsewhere.
    Known,
    Nothing,
}

/// A line that only says something went as it should: nothing to show for the end of a failure.
fn well(line: &str) -> bool {
    line.starts_with("test ") && (line.ends_with("... ok") || line.contains("... ignored")) || starts_any(line, &["test result: ok.", "running "]) && line.ends_with(|c: char| c == 's')
        || starts_any(line.trim_start(), &["Compiling ", "Checking ", "Doc-tests ", "Running ", "Downloaded ", "Fresh "]) || line == "running 1 test"
}

/// Lines a tool prints with every error that say nothing of this one.
fn padding(line: &str) -> bool {
    let bare = line.trim_start();
    bare.chars().all(|c| matches!(c, '|' | ' ' | '^' | '-' | '~')) || starts_any(bare, &["= help: for further information visit", "= note: `-D ", "= help: to override `-D", "= note: `#[warn(", "= note: `#[deny(", "note: run with `RUST_BACKTRACE", "[Incubating]", "You can use '--warning-mode", "Deprecated Gradle features"])
}

fn whole(text: &[String], out: &mut String) {
    // `---- name stdout ----` and `thread 'name' (22375) panicked at` say the name twice.
    let own = text[0].strip_prefix("---- ").and_then(|rest| rest.split_once(' ')).map(|(name, _)| format!("thread '{name}'"));
    let text: Vec<String> = text.iter().filter(|line| !padding(line)).map(|line| match (&own, line.find("panicked at ")) {
        (Some(own), Some(at)) if line.starts_with(own.as_str()) => line[at..].to_owned(),
        _ => line.replace(" stdout ----", ""),
    }).collect();
    let mut lines: Vec<&String> = text.iter().collect();
    let more = lines.len().saturating_sub(LINES);
    if more > 0 && lines[0].starts_with("---- ") {
        // What a test printed can be long, and why it failed stands where it panicked.
        let why = lines.iter().position(|line| line.contains("panicked at ")).unwrap_or(1);
        let from = why.saturating_sub(4).max(1);
        let to = lines.len().min(from + LINES - 1);
        let (before, after) = (from - 1, lines.len() - to);
        let kept: Vec<&String> = std::iter::once(lines[0]).chain(lines[from..to].iter().copied()).collect();
        for (n, line) in kept.iter().enumerate() {
            out.push_str(line);
            out.push('\n');
            if n == 0 && before > 0 { out.push_str(&format!("({before} lines it printed first)\n")); }
        }
        if after > 0 { out.push_str(&format!("({after} more lines)\n")); }
        return;
    }
    lines.truncate(LINES);
    for line in lines { out.push_str(line); out.push('\n'); }
    if more > 0 { out.push_str(&format!("({more} more lines)\n")); }
}

/// One error or warning in a line: what it says and where.
fn named(text: &[String]) -> String {
    let first = text[0].trim();
    if let Some(name) = first.strip_prefix("---- ") {
        return name.trim_end_matches(" ----").trim_end_matches(" stdout").to_owned();
    }
    match text.iter().find_map(|line| line.trim_start().strip_prefix("--> ")) {
        Some(place) => format!("{place}: {first}"),
        None => first.to_owned(),
    }
}

fn size(bytes: usize) -> String {
    match bytes {
        0..=1023 => format!("{bytes} bytes"),
        1024..=1_048_575 => format!("{} KB", bytes.div_ceil(1024)),
        _ => format!("{:.1} MB", bytes as f64 / 1_048_576.0),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn told(text: &str, code: i32) -> String {
        Digest::of(text).told(Some(code), Some("/tmp/x.log"))
    }

    #[test]
    fn a_failed_test_is_told_with_why_and_how_to_run_it_again() {
        let mut log = String::from("   Compiling thiserror v1.0.69\nerror: failed to push some refs to '/tmp/origin.git'\n\nrunning 900 tests\n");
        for n in 0..899 { log.push_str(&format!("test a::a_failed_merge_{n} ... ok\n")); }
        log.push_str("test a::it_adds ... FAILED\n\nfailures:\n\n---- a::it_adds stdout ----\nset up\n\nthread 'a::it_adds' (41) panicked at crates/a/src/lib.rs:7:9:\nassertion `left == right` failed: sum\n  left: 3\n right: 4\nnote: run with `RUST_BACKTRACE=1` environment variable to display a backtrace\n\n\nfailures:\n    a::it_adds\n\ntest result: FAILED. 899 passed; 1 failed; 2 ignored; 0 measured; 0 filtered out; finished in 41.33s\n\nerror: test failed, to rerun pass `-p a --lib`\n");
        let said = told(&log, 101);
        assert_eq!(said, "Failed (exit 101): 1 of 900 tests failed, 2 ignored.\n\n---- a::it_adds\nset up\npanicked at crates/a/src/lib.rs:7:9:\nassertion `left == right` failed: sum\n  left: 3\n right: 4\n\n1 other line may be about an error (first: line 2).\n\nAgain: cargo test -p a --lib\n\nWhole log (923 lines, 31 KB): /tmp/x.log\n");
    }

    #[test]
    fn a_test_whose_program_died_is_told_by_name() {
        let said = told("running 2 tests\ntest a ... ok\ntest b ... FAILED\nerror: test failed, to rerun pass `-p a --lib`\n\nCaused by:\n  process didn't exit successfully: `/t/a` (signal: 11, SIGSEGV: invalid memory reference)\n", 101);
        assert!(said.contains("test b ... FAILED") && said.contains("SIGSEGV"), "{said}");
    }

    #[test]
    fn a_compile_error_seen_twice_is_told_once() {
        let block = "error[E0308]: mismatched types\n  --> src/a.rs:3:5\n   |\n 3 |     x\n   |     ^ expected `u8`, found `&str`\n   |\n   = help: for further information visit https://x\n\n";
        let said = told(&format!("{block}error: could not compile `a` (lib) due to 1 previous error\n{block}error: could not compile `a` (lib test) due to 1 previous error\n"), 101);
        assert_eq!(said.matches("mismatched types").count(), 1, "{said}");
        assert!(said.contains("expected `u8`") && said.contains("1 error.") && !said.contains("https://x"), "{said}");
    }

    #[test]
    fn each_tool_s_errors_are_known() {
        for (log, says) in [
            ("[3/9] Compile GTGun.cpp\n/w/Source/GTGun.cpp:12:3: error: use of undeclared identifier 'Foo'\n   12 |   Foo();\n      |   ^\n1 error generated.\n", "undeclared identifier 'Foo'"),
            ("C:\\w\\GTGun.cpp(12): error C2065: 'Foo': undeclared identifier\n", "error C2065"),
            ("/w/GTGun.cpp(12,3): fatal error: 'GTGone.h' file not found\n", "GTGone.h"),
            ("src/a.ts(4,7): error TS2322: Type 'string' is not assignable\n", "TS2322"),
            ("Foo.java:12: error: cannot find symbol\n", "cannot find symbol"),
            ("ld.lld: error: undefined symbol: AFoo::Bar()\n", "AFoo::Bar"),
            ("e: file:///w/A.kt:3:5 Unresolved reference 'b'.\n", "Unresolved reference"),
            ("ScreensTest > launchShell FAILED\n    java.lang.AssertionError: Open shell\n\n9 tests completed, 1 failed\n", "AssertionError: Open shell"),
            ("Traceback (most recent call last):\n  File \"a.py\", line 1, in <module>\n    b()\nNameError: name 'b' is not defined\n", "NameError"),
            ("E   assert 1 == 2\nFAILED tests/a.py::test_b - assert 1 == 2\n", "tests/a.py::test_b"),
            ("--- FAIL: TestA (0.00s)\n    a_test.go:4: want 1\nFAIL\n", "want 1"),
            ("[2026.12.21-10.00.00:123][  0]LogBlueprint: Error: BP_Door cannot compile\n", "BP_Door"),
            ("make: *** [Makefile:3: all] Error 2\n", "Makefile:3"),
            ("sh: line 1: carg: command not found\n", "carg"),
        ] {
            let digest = Digest::of(log);
            assert!(!digest.errors.is_empty(), "nothing found in {log}");
            assert!(digest.told(Some(1), None).contains(says), "{}", digest.told(Some(1), None));
        }
    }

    #[test]
    fn a_failure_in_no_known_form_shows_what_it_has() {
        let mut log = "working\n".repeat(400);
        log.push_str("the largest is over its budget\n");
        let said = told(&log, 1);
        assert!(said.contains("Nothing in it reads as an error Relay knows") && said.contains("over its budget"), "{said}");
        let said = told(&format!("Could not find it: no such asset\n{log}"), 1);
        assert!(said.contains("1: Could not find it: no such asset") && said.contains("over its budget"), "{said}");
        assert!(told("", 1).starts_with("Failed (exit 1)."));
    }

    #[test]
    fn a_pass_is_a_line_and_a_failure_behind_exit_0_is_not_one() {
        let ok = "   Compiling a v1\n    Finished `test` profile in 4s\n     Running unittests src/lib.rs\n\nrunning 1 test\ntest a ... ok\n\ntest result: ok. 1 passed; 0 failed; 0 ignored; 0 measured; 0 filtered out; finished in 0.00s\n\n";
        assert!(told(ok, 0).starts_with("Passed: 1 test passed.\n"), "{}", told(ok, 0));
        let said = told("test result: FAILED. 1 passed; 1 failed; 0 ignored; finished in 0.1s\nexit: 101\n", 0);
        assert!(said.starts_with("The command ended well, but its output says something failed: 1 of 2"), "{said}");
    }

    #[test]
    fn colours_progress_and_long_lines_are_cut() {
        assert_eq!(plain("\u{1b}[1m\u{1b}[31merror\u{1b}[0m: x\r"), "error: x");
        assert_eq!(plain("10%\r50%\rdone"), "done");
        assert_eq!(plain("\u{1b}]8;;http://x\u{7}link\u{1b}]8;;\u{7}"), "link");
        assert!(cut(&"é".repeat(900)).len() < 400);
    }

    /// Many errors: the first whole, the rest a line each, and the count of what is left.
    #[test]
    fn many_errors_stay_short() {
        let log: String = (0..90).map(|n| format!("error[E0425]: cannot find value `v{n}`\n  --> src/a.rs:{n}:5\n   |\n\n")).collect();
        let said = told(&log, 101);
        assert!(said.contains("90 errors") && said.contains("- src/a.rs:9:5: error[E0425]: cannot find value `v9`") && said.contains("- and 57 more, in the log"), "{said}");
        assert!(said.len() < 4_000, "{}", said.len());
    }
}
