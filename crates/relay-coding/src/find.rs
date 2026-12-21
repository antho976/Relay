//! `relay where`: where something is in a project's code and what uses it, in one short answer.
//!
//! - A **name** (`Engine::register`, `MAX_LIVE`) answers where it is declared, its text when that is
//!   short, and every place that uses it with the function that place is in.
//! - **Words** (`how long an idle chat stays`) answer the functions, constants and document sections
//!   that are about them, best first.
//! - A **file** answers its outline, a **folder** what each of its files is for.
//!
//! There is no index. Every answer reads the project's files as they are, all of them, on a few
//! threads: under a tenth of a second for this repository's 50 MB. So nothing is built when a chat
//! starts, nothing goes stale while an agent writes, and nothing is kept in memory after.

use crate::log::cut;
use crate::source::{lang, wordy, Lang, Part, Source};
use memchr::memmem;
use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicUsize, Ordering};

/// Files past this are data, or made by a program.
const BIGGEST: u64 = 1_500_000;
/// A declaration's whole text is told when it is this short.
const BODY: usize = 30;
/// The most uses told a line each.
const USES: usize = 20;
/// How many of them when there are more: past that the count by file says as much, for less.
const SAMPLE: usize = 10;
/// The most declarations told of one name.
const DECLARED: usize = 8;
/// The most items told for words, and the most of one file.
const ITEMS: usize = 8;
const OF_ONE: usize = 4;
/// How many files are read for their items, by how much of what was asked they say.
const FILES: usize = 40;
/// The most lines of an outline.
const OUTLINE: usize = 150;

/// The project's files, as git has them: tracked, and new ones it does not ignore.
pub struct Project {
    pub root: PathBuf,
    pub files: Vec<String>,
}

impl Project {
    /// The project `at` is in. A folder that is in no repository is read whole, without its hidden
    /// folders and what builds leave.
    pub fn open(at: &Path) -> std::io::Result<Self> {
        let git = |args: &[&str]| std::process::Command::new("git").args(args).current_dir(at).stdin(std::process::Stdio::null()).stderr(std::process::Stdio::null()).output().ok().filter(|out| out.status.success());
        // The root is where `.git` is, a folder or a linked checkout's file; asking git costs a process.
        let at = &std::fs::canonicalize(at)?;
        let top = at.ancestors().find(|folder| folder.join(".git").exists());
        if let (Some(top), Some(list)) = (top, git(&["ls-files", "-coz", "--exclude-standard", "--full-name", ":/"])) {
            let root = top.to_path_buf();
            let mut files: Vec<String> = list.stdout.split(|b| *b == 0).filter(|name| !name.is_empty()).filter_map(|name| String::from_utf8(name.to_vec()).ok()).collect();
            files.sort_unstable();
            files.dedup();
            return Ok(Self { root, files });
        }
        let root = std::fs::canonicalize(at)?;
        let mut files = Vec::new();
        let mut folders = vec![root.clone()];
        while let Some(folder) = folders.pop() {
            for entry in std::fs::read_dir(&folder).into_iter().flatten().flatten() {
                let name = entry.file_name();
                let name = name.to_string_lossy();
                let Ok(kind) = entry.file_type() else { continue };
                if kind.is_dir() {
                    if !name.starts_with('.') && !matches!(&*name, "target" | "node_modules" | "build" | "Intermediate" | "Binaries" | "Saved" | "DerivedDataCache" | "__pycache__") { folders.push(entry.path()); }
                } else if kind.is_file() {
                    if let Ok(path) = entry.path().strip_prefix(&root) { files.push(path.to_string_lossy().into_owned()); }
                }
            }
        }
        files.sort_unstable();
        Ok(Self { root, files })
    }

    /// A file's text, of no more than `most` bytes. A link is not followed: it can lead out of the project.
    fn text(&self, path: &str, most: u64) -> Option<String> {
        let file = self.root.join(path);
        if !std::fs::symlink_metadata(&file).is_ok_and(|file| file.is_file() && file.len() <= most) { return None; }
        Some(String::from_utf8(std::fs::read(&file).ok()?).unwrap_or_else(|bad| String::from_utf8_lossy(bad.as_bytes()).into_owned()))
    }

    /// `look` over every file whose words can be read, on a few threads; what it answers, by path.
    fn each<T: Send>(&self, under: &str, look: impl Fn(&str, Lang, String) -> Option<T> + Sync) -> Vec<T> {
        let files: Vec<(&str, Lang)> = self.files.iter().filter(|path| within(path, under)).filter_map(|path| Some((path.as_str(), lang(path)?))).collect();
        let next = AtomicUsize::new(0);
        let threads = std::thread::available_parallelism().map_or(4, |n| n.get()).min(8);
        let mut found: Vec<(usize, T)> = std::thread::scope(|scope| {
            let workers: Vec<_> = (0..threads).map(|_| scope.spawn(|| {
                let mut found = Vec::new();
                loop {
                    let from = next.fetch_add(16, Ordering::Relaxed);
                    if from >= files.len() { return found; }
                    for (n, (path, lang)) in files.iter().enumerate().skip(from).take(16) {
                        let Some(text) = self.text(path, BIGGEST) else { continue };
                        if let Some(one) = look(path, *lang, text) { found.push((n, one)); }
                    }
                }
            })).collect();
            workers.into_iter().flat_map(|worker| worker.join().unwrap_or_default()).collect()
        });
        found.sort_unstable_by_key(|(n, _)| *n);
        found.into_iter().map(|(_, one)| one).collect()
    }
}

fn within(path: &str, under: &str) -> bool {
    under.is_empty() || path == under || path.strip_prefix(under).is_some_and(|rest| rest.starts_with('/'))
}

/// A test, by where it is: what is found there is told apart, or last.
fn tests(path: &str) -> bool {
    path.split('/').any(|part| matches!(part, "tests" | "test" | "androidTest" | "benches" | "examples" | "__tests__") || part.starts_with("test_") || part.contains(".test.") || part.ends_with("_test.go") || part.ends_with("_test.py") || part.ends_with("Test.kt"))
}

fn in_tests(source: &Source, line: usize) -> bool {
    let mut item = source.at(line);
    while let Some(at) = item {
        if source.items[at].kind == "mod" && source.items[at].name.contains("test") { return true; }
        item = source.items[at].inside;
    }
    tests(&source.path)
}

/// What to look for, and how it was asked.
pub struct Ask<'a> {
    pub words: &'a str,
    /// Only files under this folder, from the project's root.
    pub under: &'a str,
    /// Every use, however many.
    pub all: bool,
}

pub fn answer(project: &Project, ask: &Ask) -> String {
    let asked = ask.words.trim();
    let path = asked.trim_end_matches('/').trim_start_matches("./");
    if !path.is_empty() && !path.contains(char::is_whitespace) {
        if project.files.binary_search_by(|file| file.as_str().cmp(path)).is_ok() { return outline(project, path, ask.all); }
        if project.files.iter().any(|file| within(file, path) && file != path) && (asked.contains('/') || project.root.join(path).is_dir()) { return folder(project, path); }
        // `gaming.rs`: a file by its own name.
        if path.contains('.') {
            let ends = format!("/{path}");
            let named: Vec<&String> = project.files.iter().filter(|file| file.ends_with(&ends)).collect();
            match named[..] {
                [one] => return outline(project, one, ask.all),
                [_, _, ..] => return format!("{} files are called {path}:\n{}", named.len(), named.iter().take(20).map(|file| format!("- {file}\n")).collect::<String>()),
                [] => {}
            }
        }
    }
    let one = !asked.contains(char::is_whitespace);
    if one { if let Some(told) = name(project, asked, ask) { return told; } }
    words(project, asked, ask, one)
}

/// One file's items, a line each. Its tests are only counted.
fn outline(project: &Project, path: &str, all: bool) -> String {
    let Some(text) = project.text(path, 64 * BIGGEST) else { return format!("{path} cannot be read as a file of this project.\n") };
    let source = Source::new(path.to_owned(), lang(path).unwrap_or(Lang::Plain), text);
    let mut out = format!("{path}, {} lines", source.lines.len());
    if let Some(about) = source.about() { out.push_str(&format!(": {about}")); }
    out.push('\n');
    let test: Vec<bool> = source.items.iter().map(|item| !tests(path) && in_tests(&source, item.head)).collect();
    // A long file is told without its fields and what stands inside a function, then by its types and functions alone.
    let main: Vec<usize> = (0..source.items.len()).filter(|n| all || !test[*n] && depth(&source, *n) < 3 && source.items[*n].inside.is_none_or(|outer| !matches!(source.items[outer].kind, "fn" | "fun" | "function" | "def" | "method"))).collect();
    let shown = if all { main.len() } else { OUTLINE };
    for item in main.iter().take(shown) {
        let one = &source.items[*item];
        let line = if one.head == one.to { format!("{}", one.head + 1) } else { format!("{}-{}", one.head + 1, one.to + 1) };
        let mut said = source.signature(*item);
        if said.chars().count() > 120 { said = format!("{}…", said.chars().take(120).collect::<String>()); }
        out.push_str(&format!("{}{line} {said}\n", "  ".repeat(depth(&source, *item))));
    }
    if main.len() > shown { out.push_str(&format!("and {} more items (--all)\n", main.len() - shown)); }
    let tested = test.iter().zip(&source.items).filter(|(test, item)| **test && matches!(item.kind, "fn")).count();
    if tested > 0 && !all { out.push_str(&format!("and {tested} tests\n")); }
    out
}

fn depth(source: &Source, item: usize) -> usize {
    std::iter::successors(source.items[item].inside, |outer| source.items[*outer].inside).count()
}

/// What each file of a folder is for, and the folders in it.
fn folder(project: &Project, path: &str) -> String {
    let mut folders: BTreeMap<&str, usize> = BTreeMap::new();
    for file in project.files.iter().filter(|file| within(file, path)) {
        if let Some((folder, _)) = file[path.len() + 1..].split_once('/') { *folders.entry(folder).or_default() += 1; }
    }
    let files = project.each(path, |file, lang, text| {
        if file[path.len() + 1..].contains('/') { return None; }
        let source = Source::new(file.to_owned(), lang, text);
        Some(format!("{} ({}){}\n", &file[path.len() + 1..], source.lines.len(), source.about().map(|about| format!(": {about}")).unwrap_or_default()))
    });
    let mut out = format!("{path}/, files with their lines:\n");
    for (folder, count) in folders { out.push_str(&format!("{folder}/ ({count} files)\n")); }
    out.extend(files);
    out
}

/// One use of a name.
struct Use {
    line: usize,
    part: Part,
    import: bool,
}

struct Named {
    source: Source,
    declared: Vec<usize>,
    uses: Vec<Use>,
}

/// Where `name` stands alone in `text`: not inside a longer word.
fn stands(finder: &memmem::Finder, text: &[u8]) -> Vec<usize> {
    let long = finder.needle().len();
    finder.find_iter(text).filter(|at| (*at == 0 || !wordy(text[at - 1])) && text.get(at + long).is_none_or(|b| !wordy(*b))).collect()
}

fn look_up(project: &Project, name: &str, owner: Option<&str>, under: &str) -> Vec<Named> {
    let finder = memmem::Finder::new(name);
    project.each(under, |path, lang, text| {
        let at = stands(&finder, text.as_bytes());
        if at.is_empty() { return None; }
        let source = Source::new(path.to_owned(), lang, text);
        let declared: Vec<usize> = (0..source.items.len()).filter(|n| {
            let item = &source.items[*n];
            item.kind != "section" && (item.name == name || item.name.rsplit("::").next() == Some(name))
                && owner.is_none_or(|owner| source.full_name(*n).rsplit_once(['.', ':']).is_some_and(|(outer, _)| outer.trim_end_matches(':').rsplit("::").next() == Some(owner)))
        }).collect();
        let mut uses: Vec<Use> = Vec::new();
        for at in at {
            let line = source.line_of(at);
            let part = if matches!(lang, Lang::Markdown) { Part::Comment } else { source.part(at) };
            if part == Part::Code && declared.iter().any(|item| source.items[*item].head == line) { continue; }
            if uses.last().is_some_and(|last| last.line == line) { continue; }
            let text = source.code_line(line).trim_start();
            let import = part == Part::Code && (text.starts_with("use ") || text.starts_with("pub use ") || text.starts_with("import ") || text.starts_with("from ") || text.starts_with("#include"));
            uses.push(Use { line, part, import });
        }
        Some(Named { source, declared, uses })
    })
}

fn name(project: &Project, asked: &str, ask: &Ask) -> Option<String> {
    let asked = asked.trim_matches(['`', '"', '\'']).trim_end_matches("()");
    if asked.is_empty() { return None; }
    // `task.list` is a name of its own in many projects; `store.rows` is a field of something.
    let plain = asked.bytes().all(wordy);
    let mut found = look_up(project, asked, None, ask.under);
    let mut called = asked;
    if !plain && found.iter().all(|file| file.declared.is_empty()) {
        let last = asked.rsplit(['.', ':', '#']).next().unwrap_or(asked);
        let owner = asked[..asked.len() - last.len()].trim_end_matches(['.', ':', '#']).rsplit(['.', ':']).next().filter(|owner| !owner.is_empty());
        let literal = found.iter().any(|file| file.uses.iter().any(|one| one.part == Part::Text));
        if !literal && !last.is_empty() {
            let owned = look_up(project, last, owner, ask.under);
            // `Engine::register`: used as `engine.register(…)`, so every use of the last word counts.
            if owned.iter().any(|file| !file.declared.is_empty()) { found = owned; called = last; }
        }
    }
    if found.is_empty() { return None; }

    let mut declared: Vec<(&Named, usize)> = found.iter().flat_map(|file| file.declared.iter().map(move |item| (file, *item))).collect();
    // What it is comes before what is written for it (`impl`), and code before its tests.
    declared.sort_by_key(|(file, item)| (in_tests(&file.source, file.source.items[*item].head), file.source.items[*item].kind == "impl", file.source.lang != Lang::Rust && file.source.items[*item].from == file.source.items[*item].to));
    let main = declared.iter().filter(|(file, item)| file.source.items[*item].kind != "impl").count();
    let mut out = String::new();
    for (n, (file, item)) in declared.iter().take(DECLARED).enumerate() {
        let one = &file.source.items[*item];
        let lines = one.to - one.from + 1;
        out.push_str(&format!("{}:{}{}\n", file.source.path, one.from + 1, if lines > 1 { format!("-{}", one.to + 1) } else { String::new() }));
        if n == 0 && main <= 2 && lines <= BODY {
            for line in one.from..=one.to { out.push_str(&format!("{}\n", cut(file.source.line(line)))); }
        } else {
            if let Some(says) = file.source.says(*item).filter(|_| n < 3) { out.push_str(&format!("  // {says}\n")); }
            let inside = one.inside.map(|outer| format!("  (in {})", file.source.items[outer].name)).unwrap_or_default();
            out.push_str(&format!("  {}{inside}\n", file.source.signature(*item)));
        }
    }
    if declared.len() > DECLARED {
        out.push_str(&format!("and {} more called {called}; name its type to choose: Type::{called}\n", declared.len() - DECLARED));
    }

    let mut code: Vec<(&Named, &Use)> = Vec::new();
    let (mut imports, mut tested, mut said, mut docs, mut texts) = (Tally::default(), Tally::default(), Tally::default(), Tally::default(), Vec::new());
    let home = declared.first().map(|(file, _)| file.source.path.clone()).unwrap_or_default();
    for file in &found {
        for one in &file.uses {
            let path = file.source.path.as_str();
            match one.part {
                Part::Comment if file.source.lang == Lang::Markdown => docs.add(path),
                Part::Comment => said.add(path),
                Part::Text => texts.push((file, one)),
                Part::Code if one.import => imports.add(path),
                Part::Code if in_tests(&file.source, one.line) => tested.add(path),
                Part::Code => code.push((file, one)),
            }
        }
    }
    let near = |path: &str| path.split('/').zip(home.split('/')).take_while(|(a, b)| a == b).count();
    code.sort_by_key(|(file, one)| (std::cmp::Reverse(near(&file.source.path)), file.source.path.as_str(), one.line));
    texts.sort_by_key(|(file, one)| (tests(&file.source.path) || in_tests(&file.source, one.line), std::cmp::Reverse(near(&file.source.path)), file.source.path.as_str(), one.line));
    let most = if ask.all { usize::MAX } else { USES };
    if declared.is_empty() {
        out.push_str(&format!("No declaration of {called} found; where it stands:\n"));
    } else if code.is_empty() {
        out.push_str(if tested.0.is_empty() { "\nNothing uses it in code.\n" } else { "\nOnly tests use it.\n" });
    } else {
        out.push_str(&format!("\nUsed {} time{}:\n", code.len(), if code.len() == 1 { "" } else { "s" }));
    }
    list(&code, called, most, &mut out);
    // What only strings hold: an op's name, a setting's key.
    if !texts.is_empty() && (declared.is_empty() || texts.len() <= 6 || ask.all) {
        if !(declared.is_empty() && code.is_empty()) { out.push_str("In strings:\n"); }
        list(&texts, called, if ask.all { usize::MAX } else if declared.is_empty() { USES } else { 6 }, &mut out);
    } else if !texts.is_empty() {
        let mut tally = Tally::default();
        for (file, _) in &texts { tally.add(&file.source.path); }
        tally.tell("In strings", &mut out);
    }
    imports.tell("Imported in", &mut out);
    tested.tell("In tests", &mut out);
    if declared.is_empty() || ask.all { said.tell("In comments", &mut out); }
    docs.tell("In documents", &mut out);
    Some(out)
}

/// Uses a line each, by file: the line, the function it is in, its text.
fn list(uses: &[(&Named, &Use)], called: &str, most: usize, out: &mut String) {
    let mut path = "";
    let most = if uses.len() > most { most.min(SAMPLE) } else { most };
    for (file, one) in uses.iter().take(most) {
        if file.source.path != path { path = &file.source.path; out.push_str(&format!("{path}\n")); }
        let inside = file.source.at(one.line).map(|item| format!(" {}:", file.source.full_name(item))).unwrap_or_default();
        let text = around(file.source.line(one.line).trim(), called);
        out.push_str(&format!("  {}{inside} {text}\n", one.line + 1));
    }
    if uses.len() > most {
        let mut tally = Tally::default();
        for (file, _) in uses.iter().skip(most) { tally.add(&file.source.path); }
        tally.tell(&format!("and {} more (--all)", uses.len() - most), out);
    }
}

/// A line's text, and of a long one what stands around `called`.
fn around(text: &str, called: &str) -> String {
    const WIDE: usize = 110;
    let chars: Vec<char> = text.chars().collect();
    if chars.len() <= WIDE { return text.to_owned(); }
    let at = text.find(called).map_or(0, |at| text[..at].chars().count());
    let from = if at + called.len() < WIDE { 0 } else { at.saturating_sub(WIDE / 2) };
    let to = chars.len().min(from + WIDE);
    format!("{}{}{}", if from > 0 { "…" } else { "" }, chars[from..to].iter().collect::<String>(), if to < chars.len() { "…" } else { "" })
}

/// How many in each file, for what is only counted.
#[derive(Default)]
struct Tally(BTreeMap<String, usize>);

impl Tally {
    fn add(&mut self, path: &str) { *self.0.entry(path.to_owned()).or_default() += 1; }

    fn tell(&self, what: &str, out: &mut String) {
        if self.0.is_empty() { return; }
        let mut files: Vec<(&String, &usize)> = self.0.iter().collect();
        files.sort_by_key(|(path, count)| (std::cmp::Reverse(**count), path.as_str()));
        let told: Vec<String> = files.iter().take(4).map(|(path, count)| format!("{path} ({count})")).collect();
        let more = files.len().saturating_sub(4);
        out.push_str(&format!("{what}: {}{}\n", told.join(", "), if more > 0 { format!(" and {more} more files") } else { String::new() }));
    }
}

/// Words that say nothing of what is looked for.
/// How much more a thing counts whose name is all words that were asked.
const FIT: f64 = 0.6;

const EMPTY: &[&str] = &[
    "the", "and", "are", "for", "from", "with", "that", "this", "what", "where", "when", "which", "who", "how", "why", "does", "did", "was", "were", "has", "have", "had", "its", "it", "is", "in",
    "of", "to", "on", "at", "by", "an", "as", "be", "or", "if", "so", "do", "my", "me", "you", "your", "can", "not", "no", "code", "file", "find", "function", "defined", "written", "called", "name",
    "there", "their", "them", "they", "then", "than", "into", "out", "up", "one", "all", "any", "get", "gets", "set", "use", "used", "uses", "while", "about", "after", "before", "only", "also", "now", "relay", "would", "should", "could", "will",
    "may", "most", "many", "much", "long", "give", "gives", "each", "own", "decides", "decided",
];

/// The words of a question, each cut to what its other forms share (`limits`, `limited`: `limit`).
fn terms(asked: &str) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    let mut spread = String::new();
    let mut last = ' ';
    for c in asked.chars() {
        if c.is_uppercase() && last.is_lowercase() { spread.push(' '); }
        spread.push(if c.is_alphanumeric() { c } else { ' ' });
        last = c;
    }
    for word in spread.split_whitespace() {
        let word = word.to_lowercase();
        if word.len() < 2 || EMPTY.contains(&word.as_str()) { continue; }
        let mut stem = word.as_str();
        for end in ["ingly", "ings", "ing", "edly", "ies", "ied", "ed", "es", "s", "ly", "er", "e"] {
            if let Some(cut) = stem.strip_suffix(end).filter(|cut| cut.len() >= 4 || cut.len() == 3 && end == "s") { stem = cut; break; }
        }
        // `stopped`, `running`: the letter doubled before the ending.
        let b = stem.as_bytes();
        if stem.len() < word.len() && stem.len() >= 4 && b[b.len() - 1] == b[b.len() - 2] && !matches!(b[b.len() - 1], b's' | b'l') { stem = &stem[..stem.len() - 1]; }
        if !out.iter().any(|known| known == stem) { out.push(stem.to_owned()); }
    }
    out
}

/// How often `term` starts a word in `low`: `limit` in `rate_limits` and `rateLimit`, not in `delimit`.
fn counts(finder: &memmem::Finder, low: &[u8], text: &[u8]) -> usize {
    let short = finder.needle().len() <= 3;
    let long = finder.needle().len();
    finder.find_iter(low).filter(|at| {
        let starts = *at == 0 || !low[at - 1].is_ascii_alphabetic() || text[*at].is_ascii_uppercase() && !text[at - 1].is_ascii_uppercase();
        starts && (!short || low.get(at + long).is_none_or(|b| !b.is_ascii_alphabetic() || *b == b's'))
    }).count()
}

struct Read {
    path: String,
    lang: Lang,
    text: String,
    low: Vec<u8>,
    counts: Vec<usize>,
}

fn words(project: &Project, asked: &str, ask: &Ask, one: bool) -> String {
    let terms_of = terms;
    let terms = terms(asked);
    if terms.is_empty() { return format!("Nothing to look for in \"{asked}\": name a function, a type or a file, or say what it does.\n"); }
    let finders: Vec<memmem::Finder> = terms.iter().map(|term| memmem::Finder::new(term.as_str())).collect();
    let total = AtomicUsize::new(0);
    let read = project.each(ask.under, |path, lang, text| {
        total.fetch_add(1, Ordering::Relaxed);
        let low = text.as_bytes().to_ascii_lowercase();
        let path_low = path.to_ascii_lowercase();
        let counts: Vec<usize> = finders.iter().map(|finder| counts(finder, &low, text.as_bytes()) + 3 * counts(finder, path_low.as_bytes(), path_low.as_bytes())).collect();
        counts.iter().any(|count| *count > 0).then(|| Read { path: path.to_owned(), lang, text, low, counts })
    });
    let total = total.into_inner().max(1) as f64;
    // A word in every file says little; one in three files says nearly everything.
    let rare: Vec<f64> = (0..terms.len()).map(|n| {
        let held = read.iter().filter(|file| file.counts[n] > 0).count() as f64;
        ((total - held + 0.5) / (held + 0.5) + 1.0).ln()
    }).collect();
    let whole: f64 = (0..terms.len()).filter(|n| read.iter().any(|file| file.counts[*n] > 0)).map(|n| rare[n]).sum();
    if whole == 0.0 { return format!("Nothing here says \"{asked}\"{}.\n", if ask.under.is_empty() { String::new() } else { format!(" under {}", ask.under) }); }
    let mean = read.iter().map(|file| file.text.len()).sum::<usize>() as f64 / read.len().max(1) as f64;
    let weigh = |counts: &[usize], long: f64| -> f64 { counts.iter().enumerate().map(|(n, count)| { let count = *count as f64; rare[n] * count * 2.2 / (count + 1.2 * (0.4 + 0.6 * long)) }).sum() };
    let kind = |path: &str, lang: Lang| -> f64 {
        let apart = if tests(path) { 0.6 } else { 1.0 };
        apart * match lang { Lang::Markdown => 0.3, Lang::Plain => 0.5, _ => 1.0 }
    };
    let mut files: Vec<(f64, Read)> = read.into_iter().map(|file| (weigh(&file.counts, file.text.len() as f64 / mean) * kind(&file.path, file.lang), file)).collect();
    files.sort_by(|a, b| b.0.total_cmp(&a.0).then_with(|| a.1.path.cmp(&b.1.path)));
    files.truncate(FILES);
    let best = files.first().map_or(1.0, |(score, _)| *score);

    struct Hit { file: usize, item: usize, score: f64 }
    let mut hits: Vec<Hit> = Vec::new();
    let mut sources: Vec<Source> = Vec::new();
    for (n, (score, file)) in files.into_iter().enumerate() {
        let source = Source::new(file.path, file.lang, file.text);
        let about = source.about().unwrap_or_default().to_ascii_lowercase();
        let count = |from: usize, to: usize| -> Vec<usize> { finders.iter().map(|finder| counts(finder, &file.low[from..to], &source.text.as_bytes()[from..to])).collect() };
        for (at, item) in source.items.iter().enumerate() {
            let outer = item.inside.map(|outer| source.items[outer].kind);
            if outer.is_some_and(|kind| matches!(kind, "fn" | "fun" | "function" | "def" | "method")) || in_tests(&source, item.head) && !tests(&source.path) { continue; }
            // A type or a module is judged by its own lines: what stands in it is judged by itself.
            let end = source.items[at + 1..].iter().take_while(|next| next.from <= item.to).find(|next| next.inside == Some(at)).map_or(item.to + 1, |next| next.from);
            let from = source.lines[item.from];
            let head = source.lines[item.head];
            let to = source.lines.get(end.max(item.head + 1)).copied().unwrap_or(source.text.len());
            let (says, body) = (count(from, head), count(head, to));
            let called = { let name = source.full_name(at); let low = name.to_ascii_lowercase(); finders.iter().map(|finder| counts(finder, low.as_bytes(), name.as_bytes())).collect::<Vec<_>>() };
            let long = ((to - from) as f64 / 800.0).min(4.0);
            let mut score_of = 0.0;
            let mut held = 0.0;
            for n in 0..terms.len() {
                let count = 3.0 * called[n] as f64 + 4.0 * says[n] as f64 + 0.5 * body[n] as f64;
                // What the file says it is for holds for everything in it, a little.
                let file = finders[n].find(about.as_bytes()).is_some();
                if count > 0.0 { held += rare[n]; } else if file { held += rare[n] * 0.5; }
                score_of += rare[n] * (count * 2.2 / (count + 1.2 * (0.4 + 0.6 * long)) + if file { 1.0 } else { 0.0 });
            }
            if held == 0.0 { continue; }
            // `CONTEXT` for "the context": called by the words asked and by nothing else.
            let parts = terms_of(&item.name).len().max(1);
            let named = called.iter().filter(|count| **count > 0).count().min(parts) as f64 / parts as f64;
            // Half the words in one place beat all of them spread over a file.
            let told = score_of * (1.0 + FIT * named) * held / whole * kind(&source.path, source.lang) * (0.5 + 0.5 * score / best);
            hits.push(Hit { file: n, item: at, score: told });
        }
        sources.push(source);
    }
    hits.sort_by(|a, b| b.score.total_cmp(&a.score));
    let mut kept: Vec<Hit> = Vec::new();
    let least = hits.first().map_or(0.0, |hit| hit.score * 0.35);
    for hit in hits {
        if kept.len() == ITEMS || hit.score < least { break; }
        if kept.iter().filter(|other| other.file == hit.file).count() < OF_ONE { kept.push(hit); }
    }
    let mut out = if one { format!("Nothing is called {asked}; nearest:\n") } else { String::new() };
    let mut order: Vec<usize> = Vec::new();
    for hit in &kept { if !order.contains(&hit.file) { order.push(hit.file); } }
    for file in order {
        let source = &sources[file];
        out.push_str(&source.path);
        if let Some(about) = source.about().filter(|_| source.lang != Lang::Markdown) { out.push_str(&format!(": {about}")); }
        out.push('\n');
        let mut of: Vec<&Hit> = kept.iter().filter(|hit| hit.file == file).collect();
        of.sort_by_key(|hit| source.items[hit.item].head);
        for hit in of {
            let item = &source.items[hit.item];
            let lines = if item.from == item.to { format!("{}", item.from + 1) } else { format!("{}-{}", item.from + 1, item.to + 1) };
            let inside = item.inside.filter(|_| source.lang != Lang::Markdown).map(|outer| format!(" (in {})", source.items[outer].name)).unwrap_or_default();
            let mut said = source.signature(hit.item);
            if said.chars().count() > 140 { said = format!("{}…", said.chars().take(140).collect::<String>()); }
            out.push_str(&format!("  {lines} {said}{inside}\n"));
            if let Some(says) = source.says(hit.item).filter(|_| source.lang != Lang::Markdown) { out.push_str(&format!("    // {says}\n")); }
        }
    }
    if out.is_empty() { out = format!("Nothing here is about \"{asked}\".\n"); }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn project(files: &[(&str, &str)]) -> (tempfile::TempDir, Project) {
        let dir = tempfile::tempdir().unwrap();
        for (path, text) in files {
            let path = dir.path().join(path);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(path, text).unwrap();
        }
        let project = Project::open(dir.path()).unwrap();
        (dir, project)
    }

    fn ask(project: &Project, words: &str) -> String {
        answer(project, &Ask { words, under: "", all: false })
    }

    fn fixture() -> (tempfile::TempDir, Project) {
        project(&[
            ("src/pool.rs", "//! Chats kept alive between two messages.\n\n/// How long a chat with nothing to do is kept.\npub const IDLE: u64 = 900;\n\npub struct Pool;\n\nimpl Pool {\n    /// Ends what was quiet for too long.\n    pub fn sweep(&self) -> usize {\n        // IDLE is in seconds\n        self.quiet(IDLE)\n    }\n    fn quiet(&self, _for: u64) -> usize { 0 }\n}\n\n#[cfg(test)]\nmod tests {\n    #[test]\n    fn it_sweeps() { assert_eq!(super::Pool.sweep(), 0); }\n}\n"),
            ("src/main.rs", "use pool::Pool;\n\nfn main() {\n    let pool = Pool;\n    pool.sweep();\n    register(\"pool.sweep\", 1);\n}\n"),
            ("docs/POOL.md", "# The pool\n\nIt calls `sweep` every minute.\n"),
            ("Tools/a.bin", "sweep"),
        ])
    }

    #[test]
    fn a_name_answers_where_it_is_and_who_uses_it() {
        let (_dir, project) = fixture();
        assert_eq!(ask(&project, "sweep"), "src/pool.rs:9-13\n    /// Ends what was quiet for too long.\n    pub fn sweep(&self) -> usize {\n        // IDLE is in seconds\n        self.quiet(IDLE)\n    }\n\nUsed 1 time:\nsrc/main.rs\n  5 main: pool.sweep();\nIn strings:\nsrc/main.rs\n  6 main: register(\"pool.sweep\", 1);\nIn tests: src/pool.rs (1)\nIn documents: docs/POOL.md (1)\n");
        assert_eq!(ask(&project, "Pool::sweep"), ask(&project, "sweep"));
        assert!(ask(&project, "pool.sweep").contains("No declaration of pool.sweep found; where it stands:\nsrc/main.rs\n  5 main: pool.sweep();\nIn strings:\nsrc/main.rs\n  6 main:"), "{}", ask(&project, "pool.sweep"));
        assert!(ask(&project, "IDLE").contains("Used 1 time:\nsrc/pool.rs\n  12 Pool::sweep: self.quiet(IDLE)"), "a comment is no use: {}", ask(&project, "IDLE"));
    }

    #[test]
    fn words_answer_what_is_about_them() {
        let (_dir, project) = fixture();
        let said = ask(&project, "how long is an idle chat kept?");
        assert!(said.starts_with("src/pool.rs: Chats kept alive between two messages\n  3-4 pub const IDLE: u64 = 900;\n    // How long a chat with nothing to do is kept\n"), "{said}");
        assert!(ask(&project, "sweeper").starts_with("Nothing is called sweeper; nearest:\nsrc/pool.rs"), "{}", ask(&project, "sweeper"));
        assert_eq!(ask(&project, "zebra crossing"), "Nothing here says \"zebra crossing\".\n");
        assert!(ask(&project, "what is it").starts_with("Nothing to look for"));
    }

    #[test]
    fn a_file_answers_its_outline_and_a_folder_its_files() {
        let (_dir, project) = fixture();
        let outline = "src/pool.rs, 21 lines: Chats kept alive between two messages\n4 pub const IDLE: u64 = 900;\n6 pub struct Pool;\n8-15 impl Pool\n  10-13 pub fn sweep(&self) -> usize\n  14 fn quiet(&self, _for: u64) -> usize { 0 }\nand 1 tests\n";
        assert_eq!(ask(&project, "src/pool.rs"), outline);
        assert_eq!(ask(&project, "pool.rs"), outline);
        assert_eq!(ask(&project, "src/"), "src/, files with their lines:\nmain.rs (7)\npool.rs (21): Chats kept alive between two messages\n");
    }

    #[test]
    fn a_repository_s_ignored_files_are_not_read() {
        let (dir, _) = fixture();
        std::fs::write(dir.path().join(".gitignore"), "/src/pool.rs\n").unwrap();
        assert!(std::process::Command::new("git").args(["init", "-q"]).current_dir(dir.path()).status().unwrap().success());
        let project = Project::open(&dir.path().join("src")).unwrap();
        assert!(project.files.contains(&"src/main.rs".to_owned()) && !project.files.contains(&"src/pool.rs".to_owned()), "{:?}", project.files);
        let apart = tempfile::tempdir().unwrap();
        std::fs::write(apart.path().join("kept.rs"), "pub fn kept_apart() {}\n").unwrap();
        std::os::unix::fs::symlink(apart.path().join("kept.rs"), dir.path().join("src/link.rs")).unwrap();
        let project = Project::open(dir.path()).unwrap();
        assert!(!ask(&project, "kept_apart").contains("link.rs") && !ask(&project, "src/link.rs").contains("kept_apart"), "a link leads nowhere");
    }

    #[test]
    fn a_question_s_words_lose_their_endings() {
        assert_eq!(terms("What limits the rateLimits of stopped, running agents?"), ["limit", "rate", "stop", "run", "agent"]);
    }
}
