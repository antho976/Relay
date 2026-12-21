//! Which tests a change can reach, in a Cargo workspace.
//!
//! From each function, type or constant a change touches, to everything that names it, and on, up
//! to the tests. Names are read as [`crate::source`] reads them, with no compiler, so this can be
//! wrong both ways: it takes in tests that only share a name, and can miss one that gets there
//! through a trait object or a macro. That is why it serves while working and the whole suite
//! still runs at the push, and why whatever it cannot follow (a build script, a manifest, a file
//! nothing names) answers everything.
//!
//! An engine that registers its handlers in one function (`e.register::<List>(|ctx, p| …)`) would
//! tie every handler to every test. So each such statement counts as a piece of its own, reached
//! and followed by what it registers: the type, and the name that type's declaration gives it
//! (`op!(List, "overlap.list", …)`), which is what a test calls.

use crate::source::{lang, wordy, Lang, Source};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::ops::Range;

/// Past this much of the tests, choosing among them saves nothing.
const MOST: f64 = 0.7;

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

struct File {
    source: Source,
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

pub struct Workspace {
    packages: Vec<Package>,
    files: Vec<File>,
    pieces: Vec<Piece>,
    /// Which pieces say a word, and which hold a string that is one dotted name.
    says: HashMap<String, Vec<u32>>,
    /// How many items are called a name.
    called: HashMap<String, u32>,
}

/// What a change means for the tests.
#[derive(Debug, Clone, PartialEq)]
pub enum Reach {
    /// These, by package and target, each by its full name as the test program lists it.
    Tests(BTreeMap<(String, Target), BTreeSet<String>>),
    /// Every test of these packages, and why no fewer.
    All(Vec<String>, String),
}

/// One changed file: its lines that changed, from 0, in the file as it is.
#[derive(Debug, Clone)]
pub struct Change {
    pub path: String,
    /// `None` when all of it did, or it is gone.
    pub lines: Option<Vec<Range<usize>>>,
    /// Names of what was taken out or renamed, which nothing in the file says any more.
    pub gone: Vec<String>,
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
            let package = (0..packages.len()).filter(|n| path.strip_prefix(packages[*n].folder.as_str()).is_some_and(|rest| rest.starts_with('/'))).max_by_key(|n| packages[*n].folder.len())?;
            Some((package, path))
        }).collect();
        let threads = std::thread::available_parallelism().map_or(4, |n| n.get()).min(8);
        let read = &read;
        let mut files: Vec<File> = std::thread::scope(|scope| {
            let workers: Vec<_> = owned.chunks(owned.len().div_ceil(threads).max(1)).map(|part| {
                let packages = &packages;
                scope.spawn(move || part.iter().filter_map(|(package, path)| {
                    let source = Source::new((*path).clone(), Lang::Rust, read(path)?);
                    Some(File { target: Target::Unit, package: *package, source }).map(|file| (file, packages))
                }).map(|(file, _)| file).collect::<Vec<_>>())
            }).collect();
            workers.into_iter().flat_map(|worker| worker.join().unwrap_or_default()).collect()
        });
        // A test target is its first file and every file that one names with `mod`.
        let targets = targets(&packages, &files);
        for (file, target) in files.iter_mut().zip(targets) { file.target = target; }

        let mut out = Self { packages, files, pieces: Vec::new(), says: HashMap::new(), called: HashMap::new() };
        out.pieces();
        out
    }

    fn pieces(&mut self) {
        for (at, file) in self.files.iter().enumerate() {
            let source = &file.source;
            let mut taken = vec![false; source.lines.len()];
            for (n, item) in source.items.iter().enumerate() {
                *self.called.entry(item.name.clone()).or_default() += 1;
                // What holds others is only its own lines: each of the others is a piece itself.
                let holds = source.items.get(n + 1).is_some_and(|next| next.inside == Some(n)) && item.kind != "fn";
                let outer = item.inside.map(|outer| &source.items[outer]);
                if outer.is_some_and(|outer| outer.kind == "fn") { continue; }
                let test = item.kind == "fn" && (item.from..item.head).any(|line| { let text = source.line(line).trim(); text == "#[test]" || text.starts_with("#[tokio::test") || text.starts_with("#[test_case") });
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
            let inside = (0..self.packages.len()).filter(|n| change.path.strip_prefix(self.packages[*n].folder.as_str()).is_some_and(|rest| rest.starts_with('/'))).max_by_key(|n| self.packages[*n].folder.len());
            out.extend(inside.map_or_else(|| (0..self.packages.len()).collect(), |n| self.dependents(n)));
        }
        out.into_iter().map(|n| self.packages[n].name.clone()).collect()
    }

    /// The tests `changes` can reach. `nothing` names the changed files that no test reads.
    pub fn reached(&self, changes: &[Change]) -> (Reach, Vec<String>) {
        let mut nothing = Vec::new();
        let mut packages: BTreeSet<usize> = BTreeSet::new();
        let mut why = None;
        let mut start: Vec<usize> = Vec::new();
        let mut gone: Vec<(usize, String)> = Vec::new();
        for change in changes {
            let path = change.path.as_str();
            let file = path.rsplit('/').next().unwrap_or(path);
            if matches!(file, "Cargo.toml" | "Cargo.lock" | "build.rs" | "rust-toolchain" | "rust-toolchain.toml") || path.contains(".cargo/") {
                let inside = (0..self.packages.len()).filter(|n| path.strip_prefix(self.packages[*n].folder.as_str()).is_some_and(|rest| rest.starts_with('/'))).max_by_key(|n| self.packages[*n].folder.len());
                packages.extend(inside.map_or_else(|| (0..self.packages.len()).collect(), |n| self.dependents(n)));
                why.get_or_insert_with(|| format!("{path} changes how it builds"));
                continue;
            }
            let Some(at) = self.files.iter().position(|one| one.source.path == path) else {
                // Not a source: whatever names it reads it (`include_str!`, a fixture).
                let stem = file.rsplit_once('.').map_or(file, |(stem, _)| stem);
                let readers: Vec<usize> = (0..self.pieces.len()).filter(|n| { let text = self.text(*n); text.contains(file) || lang(path) == Some(Lang::Rust) && text.contains(&format!("mod {stem};")) }).collect();
                if readers.is_empty() { nothing.push(path.to_owned()); }
                start.extend(readers);
                continue;
            };
            let package = self.files[at].package;
            packages.extend(self.dependents(package));
            gone.extend(change.gone.iter().map(|name| (at, name.clone())));
            let touched = |piece: &Piece| piece.file == at && change.lines.as_ref().is_none_or(|lines| lines.iter().any(|lines| piece.lines.start < lines.end.max(lines.start + 1) && lines.start < piece.lines.end));
            start.extend((0..self.pieces.len()).filter(|n| touched(&self.pieces[*n])));
            // The tests written beside it are about it, whatever they name.
            start.extend((0..self.pieces.len()).filter(|n| self.pieces[*n].file == at && self.pieces[*n].test && self.files[at].target == Target::Unit));
        }
        if let Some(why) = why {
            return (Reach::All(packages.iter().map(|n| self.packages[*n].name.clone()).collect(), why), nothing);
        }
        for piece in &start { packages.extend(self.dependents(self.files[self.pieces[*piece].file].package)); }

        let mut seen = vec![false; self.pieces.len()];
        let mut names: HashSet<(String, usize)> = HashSet::new();
        let mut next = Vec::new();
        for piece in start { if !std::mem::replace(&mut seen[piece], true) { next.push(piece); } }
        for (file, name) in gone { self.follow(file, None, &name, &mut names, &mut seen, &mut next); }
        while let Some(at) = next.pop() {
            let piece = &self.pieces[at];
            if piece.test { continue; }
            for name in &piece.names { self.follow(piece.file, piece.item, name, &mut names, &mut seen, &mut next); }
        }

        let mut tests: BTreeMap<(String, Target), BTreeSet<String>> = BTreeMap::new();
        let (mut count, mut total) = (0usize, 0usize);
        for (n, piece) in self.pieces.iter().enumerate().filter(|(_, piece)| piece.test) {
            let file = &self.files[piece.file];
            if !packages.contains(&file.package) { continue; }
            total += 1;
            if !seen[n] { continue; }
            count += 1;
            tests.entry((self.packages[file.package].name.clone(), file.target.clone())).or_default().insert(self.test_name(piece));
        }
        if total > 40 && count as f64 > total as f64 * MOST {
            return (Reach::All(packages.iter().map(|n| self.packages[*n].name.clone()).collect(), format!("the change reaches {count} of {total} tests")), nothing);
        }
        (Reach::Tests(tests), nothing)
    }

    /// Everything that says `name` and can mean the one of `file`.
    fn follow(&self, file: usize, item: Option<usize>, name: &str, names: &mut HashSet<(String, usize)>, seen: &mut [bool], next: &mut Vec<usize>) {
        let Some(says) = self.says.get(name) else { return };
        let source = &self.files[file].source;
        let owner = item.and_then(|item| source.items[item].inside).map(|outer| source.items[outer].name.as_str());
        // One of many by its name (`get`, `new`): only where its type or its module is named too.
        let shared = !name.contains('.') && self.called.get(name).copied().unwrap_or(0) > 1;
        if !names.insert((name.to_owned(), if shared { file } else { usize::MAX })) { return; }
        let module = module(&source.path);
        let from = self.files[file].package;
        for piece in says {
            let piece = *piece as usize;
            if seen[piece] { continue; }
            let other = &self.files[self.pieces[piece].file];
            if other.package != from && !self.depends(other.package, from) { continue; }
            if shared && self.pieces[piece].file != file {
                let named = |word: &str| self.says.get(word).is_some_and(|says| says.iter().any(|at| self.pieces[*at as usize].file == self.pieces[piece].file));
                if !named(module) && !owner.is_some_and(named) { continue; }
            }
            seen[piece] = true;
            next.push(piece);
        }
    }

    fn depends(&self, package: usize, on: usize) -> bool {
        // The workspace is small and this is asked often: a walk each time costs nothing to read.
        let mut next = vec![package];
        let mut seen = HashSet::new();
        while let Some(at) = next.pop() {
            for name in &self.packages[at].uses {
                if *name == self.packages[on].name { return true; }
                if let Some(n) = self.packages.iter().position(|package| package.name == *name) { if seen.insert(n) { next.push(n); } }
            }
        }
        false
    }

    fn text(&self, piece: usize) -> &str {
        let piece = &self.pieces[piece];
        let source = &self.files[piece.file].source;
        let to = source.lines.get(piece.lines.end).copied().unwrap_or(source.text.len());
        &source.text[source.lines[piece.lines.start]..to]
    }

    /// The test as its program lists it: `handlers::git::tests::it_adds`.
    fn test_name(&self, piece: &Piece) -> String {
        let file = &self.files[piece.file];
        let source = &file.source;
        let mut parts = Vec::new();
        let mut item = piece.item;
        while let Some(at) = item { parts.push(source.items[at].name.clone()); item = source.items[at].inside; }
        let folder = self.packages[file.package].folder.as_str();
        let path = source.path[folder.len() + 1..].trim_end_matches(".rs");
        let (root, inside) = match &file.target {
            Target::Unit => ("src/", path.strip_prefix("src/").unwrap_or(path)),
            Target::Test(_) => ("tests/", path.strip_prefix("tests/").unwrap_or(path)),
        };
        let _ = root;
        let first = match &file.target { Target::Test(name) => self.packages[file.package].tests.iter().any(|(test, start)| test == name && *start == source.path), Target::Unit => matches!(inside, "lib" | "main") };
        if !first { parts.extend(inside.trim_end_matches("/mod").rsplit('/').map(str::to_owned)); }
        parts.reverse();
        parts.join("::")
    }

    /// How many tests the packages hold, for what is left out.
    pub fn tests(&self) -> usize { self.pieces.iter().filter(|piece| piece.test).count() }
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
