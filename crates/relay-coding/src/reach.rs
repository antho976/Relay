//! Which tests a change can reach, in a Cargo workspace.
//!
//! What each test ran is known ([`crate::learned`]), so the lines a change touches answer for
//! themselves. Lines that hold no code of their own (a constant, a type, a declaration's macro, a
//! file taken in with `include_str!`) are followed by name to the code that uses them. A name is
//! read as [`crate::source`] reads it, with no compiler, so it can lead to too much, or miss what
//! only a macro or a trait object ties together; and a program nothing was learned of yet, a
//! manifest or a build script answers every test. The whole suite still runs at the push.

use crate::learned::Learned;
use crate::source::{lang, wordy, Item, Lang, Part, Source};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::ops::Range;
use std::rc::Rc;

/// Past this much of a program's tests, running all of them costs little more and teaches again
/// which test runs what.
const MOST: f64 = 0.6;
/// How far names are followed through code that no test program holds.
const FAR: usize = 4;

/// Lines a function can have and leave no trace in a program that runs it.
const SMALL: usize = 6;

/// A piece of code that is reached, or changed, as one.
struct Piece {
    file: usize,
    /// The item it is, or is part of; `None` for what stands outside every item.
    item: Option<usize>,
    lines: Range<usize>,
    /// The names that lead to it.
    names: Vec<String>,
    test: bool,
}

impl Piece {
    /// How `name`, one of its own, is said by what uses it.
    fn how(&self, source: &Source, name: &str) -> How {
        self.item.map(|item| &source.items[item]).filter(|item| item.name == name).map_or(How::Word, |item| How::of(source, item))
    }
}

struct File {
    source: Rc<Source>,
    package: usize,
    /// The target it is compiled into: `lib`, a binary's or a test's name.
    target: Target,
}

#[derive(Debug, Clone, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub enum Target {
    /// `--lib`, or a program's own unit tests (`--bins`).
    Unit,
    /// `--test <name>`.
    Test(String),
}

/// A package of the workspace, as `cargo metadata` has it.
#[derive(Debug, Clone, Default)]
pub struct Package {
    pub name: String,
    /// Its folder, from the workspace's root.
    pub folder: String,
    /// Packages of the workspace it builds on, itself not among them.
    pub uses: Vec<String>,
    /// Its test targets: the name and the file each starts at, from the workspace's root.
    pub tests: Vec<(String, String)>,
}

/// A file as it was when a program learned what runs it, against the file as it is.
struct Was {
    source: Rc<Source>,
    /// Lines that are gone or changed, and those in their place.
    hunks: Vec<(Range<usize>, Range<usize>)>,
}

impl Was {
    fn new(now: &Source, was: String) -> Self {
        let diff = similar::TextDiff::from_lines(&was, &now.text);
        let hunks = diff.ops().iter().filter(|op| op.tag() != similar::DiffTag::Equal).map(|op| (op.old_range(), op.new_range())).collect();
        Self { hunks, source: Rc::new(Source::new(now.path.clone(), now.lang, was)) }
    }

    /// Where a line that did not change stood.
    fn line(&self, now: usize) -> Option<usize> {
        let mut moved = 0isize;
        for (old, new) in &self.hunks {
            if new.contains(&now) { return None; }
            if new.start > now { break; }
            moved += old.len() as isize - new.len() as isize;
        }
        now.checked_add_signed(moved)
    }

    /// Where a line stood, or for one that is new, the last one above it that did not change.
    fn near(&self, now: usize) -> usize {
        self.line(now).unwrap_or_else(|| self.hunks.iter().find(|(_, new)| new.contains(&now)).map_or(0, |(old, _)| old.start.saturating_sub(1)))
    }

    /// The lines that run when `line` does, more or less: its function's, or those of the handler
    /// registered there, whose first line every engine that starts runs.
    fn around(&self, line: usize) -> std::ops::RangeInclusive<usize> {
        let Some(item) = self.function(line) else { return line..=line };
        match registered(&self.source, item).into_iter().find(|(part, _)| part.start < line && line < part.end) {
            Some((part, _)) => part.start + 1..=part.end - 1,
            None => self.source.items[item].from..=self.source.items[item].to,
        }
    }

    /// The function `line` stands in, the outer one of two.
    fn function(&self, line: usize) -> Option<usize> {
        let items = &self.source.items;
        let mut at = self.source.at(line)?;
        let mut found = None;
        loop {
            if items[at].kind == "fn" { found = Some(at); }
            match items[at].inside { Some(outer) => at = outer, None => return found }
        }
    }
}

/// What files held when a program learned, read once each.
struct Held<'a> {
    now: &'a BTreeMap<String, String>,
    was: &'a dyn Fn(&str) -> Option<String>,
    kept: HashMap<(String, String), Option<Rc<Was>>>,
}

impl Held<'_> {
    /// Nothing for a file the program held no code of; an error where git has it no more.
    fn of(&mut self, learned: &Learned, now: &Rc<Source>) -> Result<Option<Rc<Was>>, ()> {
        let Some(sha) = learned.files.get(&now.path) else { return Ok(None) };
        self.kept.entry((now.path.clone(), sha.clone())).or_insert_with(|| {
            if self.now.get(&now.path) == Some(sha) { return Some(Rc::new(Was { source: now.clone(), hunks: Vec::new() })); }
            Some(Rc::new(Was::new(now, (self.was)(sha)?)))
        }).clone().map(Some).ok_or(())
    }
}

/// A piece that says a name which leads to a change, and how far from it that was; `new` where
/// only a line that did not say so yet counts.
struct Step {
    piece: usize,
    name: String,
    how: How,
    far: usize,
    new: bool,
}

/// How a name is said where it means what is followed.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
enum How {
    /// In any way: a type, a constant, an op.
    Word,
    /// `name(`, `path::name`, or handed on as `name`.
    Function,
    /// `.name(`, `Type::name`.
    Method,
}

impl How {
    fn of(source: &Source, item: &Item) -> Self {
        if item.kind != "fn" { return Self::Word; }
        let inside = item.inside.map(|outer| source.items[outer].kind);
        if !matches!(inside, Some("impl" | "trait")) { return Self::Function; }
        // A method is never called bare, but a function a test declares inside itself is.
        Self::Method
    }

    /// Whether `line` of a file, among a piece's `around`, says `name` so.
    fn said(self, source: &Source, line: usize, name: &str, around: &Range<usize>) -> bool {
        if self == Self::Word { return source.line(line).contains(name); }
        let code = source.code_line(line);
        // `#[serde(default = "name")]`.
        if self == Self::Function && code.trim_start().starts_with("#[") && source.line(line).contains(&format!("\"{name}\"")) { return true; }
        let mut from = 0;
        while let Some(at) = code[from..].find(name).map(|at| at + from) {
            let (before, after) = (&code[..at], &code[at + name.len()..]);
            from = at + name.len();
            if before.bytes().next_back().is_some_and(wordy) || after.bytes().next().is_some_and(wordy) { continue; }
            if before.ends_with("::") { return true; }
            // `..name()` spreads what it answers.
            let dot = before.trim_end().ends_with('.') && !before.ends_with("..") || before.trim().is_empty() && line > around.start && source.code_line(line - 1).trim_end().ends_with('.');
            let called = after.starts_with('(') || after.starts_with("::<");
            match self {
                Self::Method => if dot && called { return true; },
                _ if dot => {}
                _ if called => if !before.trim_end().ends_with("fn") { return true; },
                // `.map(name)`: unless something here is bound to that name.
                _ => if before.trim_end().ends_with(['(', ',', '=', '{', ':', '[']) && after.trim_start().starts_with([')', ',', ';', '}', ']']) && !around.clone().any(|line| bound(source.code_line(line), name)) || before.trim_start().starts_with("use ") { return true; },
            }
        }
        false
    }
}

/// `let name`, `name: T`, `|name|`, `Some(name)`, `for name in`.
fn bound(code: &str, name: &str) -> bool {
    code.match_indices(name).any(|(at, _)| {
        let (before, after) = (code[..at].trim_end(), code[at + name.len()..].trim_start());
        if code[..at].bytes().next_back().is_some_and(wordy) || code[at + name.len()..].bytes().next().is_some_and(wordy) { return false; }
        after.starts_with(':') && !after.starts_with("::") || after.starts_with("= ") || after.starts_with("in ") || ["let", "mut", "ref", "for", "|"].iter().any(|word| before.ends_with(word))
            || code.trim_start().starts_with("if let") && before.ends_with('(') || after.starts_with(") =>") || after.starts_with(") = ")
    })
}

#[derive(Default)]
struct Next {
    todo: Vec<Step>,
    seen: HashSet<(usize, String, How, bool)>,
}

pub struct Workspace {
    packages: Vec<Package>,
    files: Vec<File>,
    pieces: Vec<Piece>,
    /// Which pieces say a word, and which hold a string that is one dotted name.
    says: HashMap<String, Vec<u32>>,
    /// How many items are called a name.
    called: HashMap<String, u32>,
    /// Whether a package builds on another, by their places.
    builds_on: Vec<Vec<bool>>,
}

/// The tests of one program to run.
#[derive(Debug, Clone, PartialEq)]
pub enum Pick {
    /// Every one, and why.
    All(String),
    Some(BTreeSet<String>),
}

pub type Picks = BTreeMap<(String, Target), Pick>;

/// One changed file: its lines that changed, from 0, in the file as it is.
#[derive(Debug, Clone)]
pub struct Change {
    pub path: String,
    /// `None` when all of it did, or it is gone.
    pub lines: Option<Vec<Range<usize>>>,
}

fn dotted(text: &str) -> bool {
    text.len() > 3 && text.contains('.') && text.split('.').all(|part| !part.is_empty() && part.bytes().all(|b| b.is_ascii_lowercase() || b == b'_' || b.is_ascii_digit()))
}

/// The statements of a function that register something under a name, each with those names.
fn registered(source: &Source, item: usize) -> Vec<(Range<usize>, Vec<String>)> {
    let one = &source.items[item];
    let mut out: Vec<(Range<usize>, Vec<String>)> = Vec::new();
    if one.to - one.head < 20 { return out; }
    let indent = |line: usize| { let code = source.code_line(line); code.len() - code.trim_start().len() };
    let own = indent(one.head) + 4;
    let mut line = one.head + 1;
    while line < one.to {
        let code = source.code_line(line);
        // `e.register::<List>(|ctx, p| {`, `server.on("chat.open", |…|`: a call with what it is
        // called by first, and code after.
        let call = indent(line) == own && code.trim_start().starts_with(|c: char| c.is_ascii_lowercase()) && !code.trim_start().starts_with("let ");
        let keys = if call { keys(source, line) } else { Vec::new() };
        if keys.is_empty() { line += 1; continue; }
        let mut end = line;
        if !code.trim_end().ends_with(';') {
            end = (line + 1..one.to).find(|line| indent(*line) == own && !source.code_line(*line).trim().is_empty() && source.code_line(*line).trim_end().ends_with(';')).unwrap_or(one.to - 1);
        }
        out.push((line..end + 1, keys));
        line = end + 1;
    }
    out
}

fn keys(source: &Source, line: usize) -> Vec<String> {
    let code = source.code_line(line).trim_start();
    let Some(open) = code.find('(') else { return Vec::new() };
    let head = &code[..open];
    if !head.contains('.') && !head.contains("::<") { return Vec::new(); }
    let mut keys = Vec::new();
    if let Some(types) = head.split_once("::<").map(|(_, types)| types) {
        let first = types.split(|c: char| !(c.is_alphanumeric() || c == '_' || c == ':')).next().unwrap_or("");
        let first = first.rsplit("::").next().unwrap_or(first);
        if first.starts_with(|c: char| c.is_ascii_uppercase()) { keys.push(first.to_owned()); }
    }
    let text = source.line(line);
    if keys.is_empty() {
        // The first argument, when it is a string.
        if let Some(name) = text.split_once("(\"").and_then(|(_, rest)| rest.split('"').next()).filter(|name| dotted(name)) { keys.push(name.to_owned()); }
    }
    keys
}

/// The dotted names in a piece's strings.
fn dots(text: &str) -> impl Iterator<Item = &str> {
    text.split('"').filter(|part| part.len() < 60 && dotted(part))
}

impl Workspace {
    /// Reads every Rust file of `packages`. `read` answers a file's text.
    pub fn read(packages: Vec<Package>, files: &[String], read: impl Fn(&str) -> Option<String> + Sync) -> Self {
        let owned: Vec<(usize, &String)> = files.iter().filter(|path| lang(path) == Some(Lang::Rust)).filter_map(|path| {
            // The innermost package whose folder holds it.
            let package = (0..packages.len()).filter(|n| rest(path, &packages[*n].folder).is_some()).max_by_key(|n| packages[*n].folder.len())?;
            Some((package, path))
        }).collect();
        let threads = std::thread::available_parallelism().map_or(4, |n| n.get()).min(8);
        let read = &read;
        let read: Vec<(usize, Source)> = std::thread::scope(|scope| {
            let workers: Vec<_> = owned.chunks(owned.len().div_ceil(threads).max(1)).map(|part| {
                scope.spawn(move || part.iter().filter_map(|(package, path)| Some((*package, Source::new((*path).clone(), Lang::Rust, read(path)?)))).collect::<Vec<_>>())
            }).collect();
            workers.into_iter().flat_map(|worker| worker.join().unwrap_or_default()).collect()
        });
        let mut files: Vec<File> = read.into_iter().map(|(package, source)| File { target: Target::Unit, package, source: Rc::new(source) }).collect();
        // A test target is its first file and every file that one names with `mod`.
        let targets = targets(&packages, &files);
        for (file, target) in files.iter_mut().zip(targets) { file.target = target; }

        let builds_on = (0..packages.len()).map(|n| (0..packages.len()).map(|on| builds_on(&packages, n, on)).collect()).collect();
        let mut out = Self { packages, files, pieces: Vec::new(), says: HashMap::new(), called: HashMap::new(), builds_on };
        out.pieces();
        out
    }

    fn pieces(&mut self) {
        for (at, file) in self.files.iter().enumerate() {
            let source = &file.source;
            // A crate's examples, benches and build script are in none of its test programs.
            let tested = file.target != Target::Unit || rest(&source.path, &self.packages[file.package].folder).is_some_and(|path| path.starts_with("src/"));
            let mut taken = vec![false; source.lines.len()];
            for (n, item) in source.items.iter().enumerate() {
                *self.called.entry(item.name.clone()).or_default() += 1;
                // What holds others is only its own lines: each of the others is a piece itself.
                let holds = source.items.get(n + 1).is_some_and(|next| next.inside == Some(n)) && item.kind != "fn";
                let outer = item.inside.map(|outer| &source.items[outer]);
                if outer.is_some_and(|outer| outer.kind == "fn") { continue; }
                let test = tested && item.kind == "fn" && (item.from..item.head).any(|line| { let text = source.line(line).trim(); text == "#[test]" || text.starts_with("#[tokio::test") || text.starts_with("#[test_case") });
                let mut names = vec![item.name.clone()];
                // `fmt` in `impl Display for Exit` is never called by that name: whoever uses the type may.
                if let Some(outer) = outer.filter(|outer| outer.kind == "impl") {
                    if source.code_line(outer.head).contains(" for ") { names = vec![outer.name.clone()]; }
                }
                let parts = if item.kind == "fn" && !test { registered(source, n) } else { Vec::new() };
                for (lines, keys) in &parts {
                    taken[lines.clone()].fill(true);
                    self.pieces.push(Piece { file: at, item: Some(n), lines: lines.clone(), names: keys.clone(), test: false });
                }
                let lines = if holds { item.from..source.items[n + 1].from.max(item.head + 1) } else { item.from..item.to + 1 };
                let free: Vec<usize> = lines.clone().filter(|line| !taken[*line]).collect();
                taken[lines.clone()].fill(true);
                if parts.is_empty() { self.pieces.push(Piece { file: at, item: Some(n), lines, names, test }); continue; }
                // The rest of a function that registers: its lines that are in no registration.
                for line in free { self.pieces.push(Piece { file: at, item: Some(n), lines: line..line + 1, names: names.clone(), test }); }
            }
            // `op!(List, "overlap.list", …)` outside every item: what it makes, and the name it gives.
            let mut line = 0;
            while line < source.lines.len() {
                let code = source.code_line(line);
                if taken[line] || code.trim().is_empty() { line += 1; continue; }
                let mut end = line;
                while end + 1 < source.lines.len() && !taken[end + 1] && !source.code_line(end).trim_end().ends_with([';', '}']) { end += 1; }
                let mut names = Vec::new();
                if let Some((_, rest)) = code.split_once("!(").or_else(|| code.split_once("! {")) {
                    let first = rest.trim_start().split(|c: char| !(c.is_alphanumeric() || c == '_')).next().unwrap_or("");
                    if !first.is_empty() { names.push(first.to_owned()); }
                    let from = source.lines[line];
                    let to = source.lines.get(end + 1).copied().unwrap_or(source.text.len());
                    names.extend(dots(&source.text[from..to]).map(str::to_owned));
                }
                self.pieces.push(Piece { file: at, item: None, lines: line..end + 1, names, test: false });
                line = end + 1;
            }
        }
        for (n, piece) in self.pieces.iter().enumerate() {
            let source = &self.files[piece.file].source;
            let from = source.lines[piece.lines.start];
            let to = source.lines.get(piece.lines.end).copied().unwrap_or(source.text.len());
            let mut words: HashSet<&str> = HashSet::new();
            let code = &source.code[from..to];
            let mut at = 0;
            while at < code.len() {
                if !wordy(code[at]) { at += 1; continue; }
                let end = at + code[at..].iter().position(|b| !wordy(*b)).unwrap_or(code.len() - at);
                if end - at > 1 && !code[at].is_ascii_digit() { if let Ok(word) = std::str::from_utf8(&code[at..end]) { words.insert(word); } }
                at = end;
            }
            words.extend(dots(&source.text[from..to]));
            for word in words { self.says.entry(word.to_owned()).or_default().push(n as u32); }
        }
    }

    /// The packages a change in `package` can be seen from, itself first.
    fn dependents(&self, package: usize) -> Vec<usize> {
        let mut out = vec![package];
        let mut at = 0;
        while at < out.len() {
            let name = &self.packages[out[at]].name;
            for (n, other) in self.packages.iter().enumerate() { if other.uses.contains(name) && !out.contains(&n) { out.push(n); } }
            at += 1;
        }
        out
    }

    /// The packages that hold what `changes` changed, and those that build on them.
    pub fn seen_from(&self, changes: &[Change]) -> Vec<String> {
        let mut out: BTreeSet<usize> = BTreeSet::new();
        for change in changes {
            out.extend(self.package_of(&change.path).map_or_else(|| (0..self.packages.len()).collect(), |n| self.dependents(n)));
        }
        out.into_iter().map(|n| self.packages[n].name.clone()).collect()
    }

    /// The tests to run for `changes`, by program, and the changed files that nothing reads.
    /// `now` is what each file holds, by the name git gives that; `was` answers such a name.
    pub fn choose(&self, learned: &BTreeMap<(String, Target), Learned>, changes: &[Change], now: &BTreeMap<String, String>, was: impl Fn(&str) -> Option<String>) -> (Picks, Vec<String>) {
        let mut picks = Picks::new();
        let mut nothing = Vec::new();
        // The packages everything of is run, and why.
        let mut whole: BTreeMap<usize, String> = BTreeMap::new();
        let mut readers: Vec<(usize, String)> = Vec::new();
        let mut touched: BTreeSet<usize> = BTreeSet::new();
        for change in changes {
            let path = change.path.as_str();
            let file = path.rsplit('/').next().unwrap_or(path);
            let inside = self.package_of(path);
            if matches!(file, "Cargo.toml" | "Cargo.lock" | "build.rs" | "rust-toolchain" | "rust-toolchain.toml") || path.contains(".cargo/") {
                for n in inside.map_or_else(|| (0..self.packages.len()).collect(), |n| self.dependents(n)) { whole.entry(n).or_insert_with(|| format!("{path} changed")); }
                continue;
            }
            if lang(path) == Some(Lang::Rust) {
                if let Some(n) = inside { touched.extend(self.dependents(n)); }
                continue;
            }
            // Not a source: whatever names it reads it (`include_str!`, a fixture).
            let named: Vec<usize> = (0..self.pieces.len()).filter(|n| self.takes_in(*n, file)).collect();
            if named.is_empty() {
                match inside.filter(|_| lang(path) != Some(Lang::Markdown)) {
                    // Beside a package's code and named nowhere: a test may read its whole folder.
                    Some(n) => { whole.entry(n).or_insert_with(|| format!("{path} changed, and what reads it is not known")); }
                    None => nothing.push(path.to_owned()),
                }
            }
            for piece in named { touched.extend(self.dependents(self.files[self.pieces[piece].file].package)); readers.push((piece, file.to_owned())); }
        }
        let mut held = Held { now, was: &was, kept: HashMap::new() };
        for (n, package) in self.packages.iter().enumerate() {
            let programs = std::iter::once(Target::Unit).chain(package.tests.iter().map(|(name, _)| Target::Test(name.clone())));
            for target in programs {
                let key = (package.name.clone(), target);
                if !self.pieces.iter().any(|piece| piece.test && self.files[piece.file].package == n && self.files[piece.file].target == key.1) { continue; }
                let pick = if let Some(why) = whole.get(&n) { Pick::All(why.clone()) }
                    else if !touched.contains(&n) { continue }
                    else {
                        match learned.get(&key) {
                            None => Pick::All("what each of its tests runs is not known yet".into()),
                            Some(learned) => self.walk((n, &key.1), learned, changes, &readers, &mut held),
                        }
                    };
                if pick != Pick::Some(BTreeSet::new()) { picks.insert(key, pick); }
            }
        }
        (picks, nothing)
    }

    fn package_of(&self, path: &str) -> Option<usize> {
        (0..self.packages.len()).filter(|n| rest(path, &self.packages[*n].folder).is_some()).max_by_key(|n| self.packages[*n].folder.len())
    }

    /// The tests of one program, by what it learned.
    fn walk(&self, (package, target): (usize, &Target), learned: &Learned, changes: &[Change], readers: &[(usize, String)], held: &mut Held) -> Pick {
        let forgotten = |path: &str| Pick::All(format!("what {path} held when its tests were learned is gone"));
        let ours = |file: &File| file.package == package && (file.target == *target || file.target == Target::Unit && *target != Target::Unit) || self.builds_on[package][file.package] && file.target == Target::Unit;
        let its = |file: &File| file.package == package && file.target == *target;
        let mut next = Next::default();
        for (piece, name) in readers { next.todo.push(Step { piece: *piece, name: name.clone(), how: How::Word, far: 0, new: false }); }

        // A test that is newer than what was learned, whatever changed.
        let known: HashSet<&str> = learned.tests.iter().map(String::as_str).collect();
        let mut tests: BTreeSet<String> = self.pieces.iter().filter(|piece| piece.test && its(&self.files[piece.file])).filter(|piece| {
            let path = &self.files[piece.file].source.path;
            learned.files.get(path).is_none_or(|sha| held.now.get(path) != Some(sha))
        }).map(|piece| self.test_name(piece)).filter(|name| !known.contains(name.as_str())).collect();

        // They run every time until it learns again, so many of them are a reason to.
        if tests.len() * 10 > learned.tests.len() { return Pick::All(format!("tests newer than what is known of it: {}", tests.len())); }

        for change in changes {
            if lang(&change.path) != Some(Lang::Rust) { continue; }
            // One that is gone: whoever used it had to change as well.
            let Some(at) = self.files.iter().position(|file| file.source.path == change.path).filter(|at| ours(&self.files[*at])) else { continue };
            let source = &self.files[at].source;
            let changed: Vec<Range<usize>> = change.lines.clone().unwrap_or_else(|| std::iter::once(0..source.lines.len()).collect());
            let Ok(was) = held.of(learned, source) else { return forgotten(&change.path) };
            let Some(was) = was else {
                // It held no code of this program: new, or types and constants alone.
                for lines in &changed { self.enter(at, lines, None, its(&self.files[at]), &mut tests, &mut next); }
                continue;
            };
            // Lines that are as they were when it learned: only what failed then is still to pass.
            if !learned.failed.is_empty() {
                for line in changed.iter().flat_map(Clone::clone) {
                    let Some(line) = was.line(line) else { continue };
                    tests.extend(learned.runs(&change.path, line, line..=line, false).into_iter().flatten().filter(|test| learned.failed.contains(*test)).map(str::to_owned));
                }
            }
            for (old, new) in &was.hunks {
                let loud = |source: &Source, lines: &Range<usize>| lines.clone().any(|line| !source.silent(line));
                if !loud(&was.source, old) && !loud(source, new) { continue; }
                // Changed on another branch, and brought in with it.
                if !changed.iter().any(|lines| lines.start <= new.end && new.start <= lines.end) { continue; }
                self.enter(at, new, Some(&was), its(&self.files[at]), &mut tests, &mut next);
                // What was put between two lines of a function changes that function.
                let lines: Vec<usize> = if old.is_empty() { old.start.checked_sub(1).filter(|above| was.function(*above).is_some_and(|item| was.function(old.start) == Some(item))).into_iter().collect() } else { old.clone().filter(|line| !was.source.silent(*line)).collect() };
                for line in lines {
                    let function = was.function(line).map(|item| &was.source.items[item]);
                    let ran = learned.runs(&change.path, line, was.around(line), true);
                    // Of a function folded into its callers, some of them may hold no line.
                    let whole = if ran.is_none() { function.is_some_and(|item| long(&was.source, item)) } else { function.is_none_or(|item| learned.has(&change.path, item.head)) };
                    tests.extend(ran.into_iter().flatten().map(str::to_owned));
                    if let Some(item) = function.or_else(|| was.source.at(line).map(|item| &was.source.items[item])) { self.by_name((at, owner(&was.source, item)), &item.name, How::of(&was.source, item), 0, whole, &mut next); }
                }
            }
        }
        while let Some(Step { piece: at, name, how, far, new }) = next.todo.pop() {
            let piece = &self.pieces[at];
            let file = &self.files[piece.file];
            let source = &file.source;
            if !ours(file) { continue; }
            let Ok(was) = held.of(learned, source) else { return forgotten(&source.path) };
            let says: Vec<usize> = piece.lines.clone().filter(|line| how.said(source, *line, &name, &piece.lines)).filter(|line| !new || was.as_ref().is_none_or(|was| was.line(*line).is_none())).collect();
            // Nothing says so that did not when it was learned, and what did is known.
            if says.is_empty() { continue; }
            if piece.test { if its(file) { tests.insert(self.test_name(piece)); } continue; }
            let mut whole = false;
            if let (Some(was), Some(item)) = (&was, piece.item.map(|item| &source.items[item]).filter(|item| item.kind == "fn")) {
                for line in says {
                    let line = was.near(line);
                    let Some(function) = was.function(line).map(|item| &was.source.items[item]).filter(|function| function.name == item.name) else { whole = false; break };
                    let ran = learned.runs(&source.path, line, was.around(line), false);
                    whole = ran.is_some() || long(&was.source, function);
                    if !whole { break; }
                    tests.extend(ran.into_iter().flatten().map(str::to_owned));
                }
            }
            if far < FAR { for name in &piece.names { self.by_name((piece.file, piece.item.and_then(|item| owner(source, &source.items[item]))), name, piece.how(source, name), far + 1, whole, &mut next); } }
        }
        // One that starts a program of the project may run anything of what that is built from.
        if !tests.is_empty() || changes.iter().any(|change| self.package_of(&change.path) == Some(package)) { tests.extend(learned.started.iter().cloned()); }
        let all = learned.tests.len();
        if all > 20 && tests.len() as f64 > all as f64 * MOST { return Pick::All(format!("the change reaches {} of its {all} tests", tests.len())); }
        Pick::Some(tests)
    }

    /// The tests among some changed lines, and the names that lead on from those that are new or
    /// hold no code of their own.
    fn enter(&self, file: usize, lines: &Range<usize>, was: Option<&Was>, its: bool, tests: &mut BTreeSet<String>, next: &mut Next) {
        let source = &self.files[file].source;
        for piece in self.pieces.iter().filter(|piece| piece.file == file && piece.lines.start < lines.end && lines.start < piece.lines.end) {
            if (piece.lines.start.max(lines.start)..piece.lines.end.min(lines.end)).all(|line| source.silent(line)) { continue; }
            if piece.test { if its { tests.insert(self.test_name(piece)); } continue; }
            let item = piece.item.map(|item| &source.items[item]);
            let code = item.is_some_and(|item| item.kind == "fn");
            // `impl Drop for A { fn drop… }`: nobody calls it by name, whoever has an `A` may run it.
            let implied = item.is_some_and(|item| !piece.names.contains(&item.name));
            let fresh = was.is_none_or(|was| item.is_some_and(|item| !was.source.items.iter().any(|other| other.name == item.name && other.kind == item.kind)));
            // In a file it knew, what the function's lines ran is told by those lines.
            let known = item.is_some_and(|item| code && (was.is_some() || long(source, item)));
            for name in &piece.names { self.by_name((file, item.and_then(|item| owner(source, item))), name, piece.how(source, name), 0, known && !(implied && fresh), next); }
        }
    }

    /// Follows a name that stands in a file, and in a type there, to all that says it; or, where
    /// what ran it is known (`whole`), to what says it only since then.
    fn by_name(&self, (at, owner): (usize, Option<&str>), name: &str, how: How, far: usize, whole: bool, next: &mut Next) {
        let Some(says) = self.says.get(name) else { return };
        let path = self.files[at].source.path.as_str();
        // One of many by its name (`get`, `new`): only where its type or its module is named too.
        let shared = !name.contains('.') && self.called.get(name).copied().unwrap_or(0) > 1;
        let key = |new| (if shared { at } else { usize::MAX }, name.to_owned(), how, new);
        if next.seen.contains(&key(false)) || !next.seen.insert(key(whole)) { return; }
        let package = self.files[at].package;
        // `pictures/mod.rs` and what lies in `pictures/`, which says `super`.
        let folder = path.strip_suffix("/mod.rs").filter(|folder| !folder.ends_with("/src"));
        let told: HashSet<usize> = if shared { std::iter::once(module(path)).chain(owner).filter_map(|word| self.says.get(word)).flatten().map(|at| self.pieces[*at as usize].file).collect() } else { HashSet::new() };
        for from in says {
            let from = *from as usize;
            let file = self.pieces[from].file;
            let other = self.files[file].package;
            if other != package && !self.builds_on[other][package] { continue; }
            if shared && file != at && !told.contains(&file) && !folder.is_some_and(|folder| self.files[file].source.path.strip_prefix(folder).is_some_and(|rest| rest.starts_with('/'))) { continue; }
            next.todo.push(Step { piece: from, name: name.to_owned(), how, far, new: whole });
        }
    }

    /// Whether a piece names `file` in a string, as what a path ends with. A document's bare name
    /// (`"CLAUDE.md"`) means any project's.
    fn takes_in(&self, piece: usize, file: &str) -> bool {
        let piece = &self.pieces[piece];
        let source = &self.files[piece.file].source;
        let from = source.lines[piece.lines.start];
        let text = &source.text[from..source.lines.get(piece.lines.end).copied().unwrap_or(source.text.len())];
        let bare = !file.ends_with(".md");
        text.match_indices(file).any(|(at, _)| {
            let before = text[..at].bytes().next_back();
            (before == Some(b'/') || bare && before == Some(b'"')) && text[at + file.len()..].starts_with('"') && source.part(from + at) == Part::Text
        })
    }

    /// The test as its program lists it: `handlers::git::tests::it_adds`.
    fn test_name(&self, piece: &Piece) -> String {
        let file = &self.files[piece.file];
        let source = &file.source;
        let mut parts = Vec::new();
        let mut item = piece.item;
        while let Some(at) = item { parts.push(source.items[at].name.clone()); item = source.items[at].inside; }
        let path = rest(&source.path, &self.packages[file.package].folder).unwrap_or(&source.path).trim_end_matches(".rs");
        let inside = path.strip_prefix(match &file.target { Target::Unit => "src/", Target::Test(_) => "tests/" }).unwrap_or(path);
        let first = match &file.target { Target::Test(name) => self.packages[file.package].tests.iter().any(|(test, start)| test == name && *start == source.path), Target::Unit => matches!(inside, "lib" | "main") };
        if !first { parts.extend(inside.trim_end_matches("/mod").rsplit('/').map(str::to_owned)); }
        parts.reverse();
        parts.join("::")
    }

    /// How many tests the packages hold, for what is left out.
    pub fn tests(&self) -> usize { self.pieces.iter().filter(|piece| piece.test).count() }
}

/// `path` from `folder`, which is empty for the root.
fn rest<'a>(path: &'a str, folder: &str) -> Option<&'a str> {
    if folder.is_empty() { Some(path) } else { path.strip_prefix(folder)?.strip_prefix('/') }
}

fn builds_on(packages: &[Package], package: usize, on: usize) -> bool {
    let mut next = vec![package];
    let mut seen = HashSet::new();
    while let Some(at) = next.pop() {
        for name in &packages[at].uses {
            if *name == packages[on].name { return true; }
            if let Some(n) = packages.iter().position(|package| package.name == *name) { if seen.insert(n) { next.push(n); } }
        }
    }
    false
}

/// Whether a function has more to it than a compiler can fold away without a trace: a program with no
/// line of it does not have it at all, and none of its tests runs it.
fn long(source: &Source, function: &Item) -> bool {
    (function.head..=function.to).filter(|line| !source.silent(*line)).count() > SMALL
}

/// The type or trait an item is part of.
fn owner<'a>(source: &'a Source, item: &Item) -> Option<&'a str> {
    item.inside.map(|outer| source.items[outer].name.as_str())
}

/// What other files call this one: `git` for `handlers/git.rs`, `design` for `design/mod.rs`.
fn module(path: &str) -> &str {
    let path = path.trim_end_matches(".rs").trim_end_matches("/mod").trim_end_matches("/src/lib");
    path.rsplit('/').next().unwrap_or(path)
}

fn targets(packages: &[Package], files: &[File]) -> Vec<Target> {
    let by_path: HashMap<&str, usize> = files.iter().enumerate().map(|(n, file)| (file.source.path.as_str(), n)).collect();
    let mut out = vec![Target::Unit; files.len()];
    let mut set = vec![false; files.len()];
    for package in packages {
        for (name, start) in &package.tests {
            let mut next: Vec<usize> = by_path.get(start.as_str()).copied().into_iter().collect();
            while let Some(at) = next.pop() {
                if std::mem::replace(&mut set[at], true) { continue; }
                out[at] = Target::Test(name.clone());
                let source = &files[at].source;
                let folder = source.path.rsplit_once('/').map_or("", |(folder, _)| folder);
                for line in 0..source.lines.len() {
                    let code = source.code_line(line).trim();
                    let Some(module) = code.trim_start_matches("pub ").strip_prefix("mod ").and_then(|rest| rest.strip_suffix(';')) else { continue };
                    let named = line.checked_sub(1).and_then(|line| source.line(line).trim().strip_prefix("#[path = \"")?.strip_suffix("\"]"));
                    let tries = match named { Some(path) => vec![format!("{folder}/{path}")], None => vec![format!("{folder}/{module}.rs"), format!("{folder}/{module}/mod.rs")] };
                    next.extend(tries.iter().find_map(|path| by_path.get(path.as_str())).copied());
                }
            }
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    const POOL: &str = "//! The pool.\npub const IDLE: u64 = 900;\n\npub fn sweep(age: u64) -> bool {\n    let old = age > IDLE;\n    old\n}\n\npub fn tiny(age: u64) -> u64 { age + 1 }\n\npub fn apart() -> u64 {\n    7\n}\n\n#[cfg(test)]\nmod tests {\n    #[test]\n    fn it_sweeps() { assert!(super::sweep(1000)); }\n    #[test]\n    fn it_is_apart() { assert_eq!(super::apart(), 7); }\n}\n";
    const LIB: &str = "pub mod pool;\n\npub fn close(age: u64) -> u64 {\n    pool::tiny(age)\n}\n";
    const ALL: &str = "#[test]\nfn it_closes() {\n    assert_eq!(a::close(1), 2);\n}\n\n#[test]\nfn it_reads() {\n    assert!(include_str!(\"said.txt\").len() > 1);\n}\n";

    fn packages() -> Vec<Package> {
        let package = |name: &str, uses: &[&str], tests: &[&str]| Package { name: name.into(), folder: name.into(), uses: uses.iter().map(|name| (*name).to_owned()).collect(), tests: tests.iter().map(|test| ((*test).to_owned(), format!("{name}/tests/{test}.rs"))).collect() };
        vec![package("a", &[], &["all"]), package("b", &["a"], &[]), package("c", &[], &[])]
    }

    fn files() -> BTreeMap<String, String> {
        [("a/src/pool.rs", POOL), ("a/src/lib.rs", LIB), ("a/tests/all.rs", ALL), ("a/tests/said.txt", "said\n"), ("b/src/lib.rs", "pub fn b() -> u64 {\n    a::pool::apart()\n}\n#[test]\nfn it_is_b() { assert_eq!(b(), 7); }\n"), ("c/src/lib.rs", "#[test]\nfn it_is_c() {}\n")]
            .iter().map(|(path, text)| ((*path).to_owned(), (*text).to_owned())).collect()
    }

    /// What a program learned, from its lines (from 0) and the tests that run them.
    fn learned(tests: &[&str], lines: &[(&str, &[(u32, u32)])]) -> Learned {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("a.json");
        let sets: Vec<Vec<usize>> = (0..tests.len()).map(|n| vec![n]).collect();
        let files: BTreeMap<&str, String> = lines.iter().map(|(path, _)| (*path, format!("first {path}"))).collect();
        let lines: BTreeMap<&str, Vec<u32>> = lines.iter().map(|(path, lines)| (*path, lines.iter().flat_map(|(line, test)| [*line, 0, *test]).collect())).collect();
        std::fs::write(&path, json!({"v": 4, "tests": tests, "failed": [], "started": [], "files": files, "sets": sets, "lines": lines}).to_string()).unwrap();
        Learned::read(&path).unwrap()
    }

    fn known() -> BTreeMap<(String, Target), Learned> {
        BTreeMap::from([
            // The compiler left nothing of `tiny`.
            (("a".to_owned(), Target::Unit), learned(&["pool::tests::it_sweeps", "pool::tests::it_is_apart"], &[("a/src/pool.rs", &[(3, 0), (4, 0), (6, 0), (10, 1), (11, 1), (17, 0), (19, 1)])])),
            (("a".to_owned(), Target::Test("all".to_owned())), learned(&["it_closes", "it_reads"], &[("a/src/lib.rs", &[(2, 0), (3, 0)]), ("a/tests/all.rs", &[(1, 0), (2, 0), (6, 1), (7, 1)])])),
            (("b".to_owned(), Target::Unit), learned(&["it_is_b"], &[("a/src/pool.rs", &[(10, 0), (11, 0)]), ("b/src/lib.rs", &[(0, 0), (1, 0), (4, 0)])])),
            (("c".to_owned(), Target::Unit), learned(&["it_is_c"], &[("c/src/lib.rs", &[(1, 0)])])),
        ])
    }

    /// What runs after `edit` changed `path`, as `package target test`.
    fn after(path: &str, edit: impl Fn(&str) -> String) -> Vec<String> {
        let mut files = files();
        let was = files.clone();
        files.insert(path.to_owned(), edit(files.get(path).map_or("", String::as_str)));
        let names: Vec<String> = files.keys().cloned().collect();
        let workspace = Workspace::read(packages(), &names, |path| files.get(path).cloned());
        let now: BTreeMap<String, String> = files.iter().map(|(path, text)| (path.clone(), if was.get(path) == Some(text) { format!("first {path}") } else { "other".into() })).collect();
        let lines = was.get(path).map(|was| crate::change::since(was, &files[path]));
        let (picks, nothing) = workspace.choose(&known(), &[Change { path: path.to_owned(), lines }], &now, |sha| was.get(sha.strip_prefix("first ")?).cloned());
        let mut out: Vec<String> = nothing.iter().map(|path| format!("nothing reads {path}")).collect();
        for ((package, target), pick) in picks {
            let target = match target { Target::Unit => "unit".to_owned(), Target::Test(name) => name };
            match pick { Pick::All(why) => out.push(format!("{package} {target}: {why}")), Pick::Some(tests) => out.extend(tests.iter().map(|test| format!("{package} {target} {test}"))) }
        }
        out
    }

    #[test]
    fn a_changed_line_is_tested_by_what_ran_it() {
        assert_eq!(after("a/src/pool.rs", |text| text.replace("    7\n", "    3 + 4\n")), ["a unit pool::tests::it_is_apart", "b unit it_is_b"]);
        assert_eq!(after("a/src/pool.rs", |text| text.replace("//! The pool.", "//! A pool.")), Vec::<String>::new(), "a comment runs nothing");
        assert_eq!(after("c/src/lib.rs", |text| text.replace("{}", "{ assert!(true); }")), ["c unit it_is_c"]);
    }

    #[test]
    fn what_has_no_code_of_its_own_is_followed_to_who_uses_it() {
        assert_eq!(after("a/src/pool.rs", |text| text.replace("900", "901")), ["a unit pool::tests::it_sweeps"], "a constant");
        assert_eq!(after("a/src/pool.rs", |text| text.replace("age + 1", "1 + age")), ["a all it_closes"], "a function folded into its caller");
        assert_eq!(after("a/tests/said.txt", |_| "other\n".into()), ["a all it_reads"], "a file a test takes in");
    }

    #[test]
    fn what_is_newer_than_what_was_learned_is_run() {
        let test = |text: &str| text.replace("7); }\n", "7); }\n    #[test]\n    fn it_is_new() { super::tiny(3); }\n");
        assert_eq!(after("a/src/pool.rs", test), ["a unit: tests newer than what is known of it: 1"]);
        // A function made since, called by one that is known.
        assert_eq!(after("a/src/pool.rs", |text| text.replace("    7\n", "    seven()\n").replace("pub fn apart", "fn seven() -> u64 { 7 }\n\npub fn apart")), ["a unit pool::tests::it_is_apart", "b unit it_is_b"]);
    }

    #[test]
    fn what_cannot_be_told_runs_everything_it_may_touch() {
        assert_eq!(after("a/Cargo.toml", |_| "[package]\n".into()), ["a unit: a/Cargo.toml changed", "a all: a/Cargo.toml changed", "b unit: a/Cargo.toml changed"]);
        assert_eq!(after("c/data.bin", |_| "x".into()), ["c unit: c/data.bin changed, and what reads it is not known"]);
        assert_eq!(after("README.md", |_| "x".into()), ["nothing reads README.md"]);
        let mut known = known();
        known.remove(&("c".to_owned(), Target::Unit));
        let files = files();
        let workspace = Workspace::read(packages(), &files.keys().cloned().collect::<Vec<_>>(), |path| files.get(path).cloned());
        let (picks, _) = workspace.choose(&known, &[Change { path: "c/src/lib.rs".into(), lines: None }], &BTreeMap::new(), |_| None);
        assert_eq!(picks, Picks::from([(("c".to_owned(), Target::Unit), Pick::All("what each of its tests runs is not known yet".into()))]));
    }

    #[test]
    fn a_name_is_a_call_only_where_it_is_said_as_one() {
        let said = |how: How, line: &str| { let source = Source::new("a.rs".into(), Lang::Rust, format!("fn x() {{\n{line}\n}}\n")); how.said(&source, 1, "lock", &(0..3)) };
        for line in ["lock(&a);", "let a = b.map(lock);", "crate::a::lock(b)", "x(..lock(b))"] { assert!(said(How::Function, line), "{line}"); }
        for line in ["a.lock()", "let lock = 1; f(lock)", "a.lock", "block(a)", "// lock(a)", "\"lock(a)\""] { assert!(!said(How::Function, line), "{line}"); }
        for line in ["a.lock()", "Mutex::lock(&a)"] { assert!(said(How::Method, line), "{line}"); }
        assert!(!said(How::Method, "lock(&a)"));
    }
}
