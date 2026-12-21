//! A source file as its items: what each function, type and constant is called, where it starts
//! and ends, and what it stands in.
//!
//! Read with a small lexer and the shapes of each language's declarations, not a grammar. A
//! grammar loses its place in Unreal's macros (`class GAME_API AFoo`, `UPROPERTY(…)`) and in a file
//! an agent is halfway through changing; braces and indentation hold in both, and reading them is
//! fast enough that nothing has to be kept between two questions.

use std::path::Path;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Lang {
    Rust,
    Kotlin,
    Cpp,
    Java,
    Script,
    Python,
    Go,
    Shell,
    Markdown,
    /// Text whose words are searched and nothing more (TOML, JSON, CSS…).
    Plain,
}

pub fn lang(path: &str) -> Option<Lang> {
    let file = path.rsplit('/').next().unwrap_or(path);
    let end = Path::new(file).extension()?.to_str()?;
    Some(match end {
        "rs" => Lang::Rust,
        "kt" | "kts" => Lang::Kotlin,
        "c" | "cc" | "cpp" | "cxx" | "h" | "hh" | "hpp" | "inl" | "metal" | "glsl" | "wgsl" | "usf" | "ush" => Lang::Cpp,
        "java" | "cs" => Lang::Java,
        "js" | "jsx" | "mjs" | "cjs" | "ts" | "tsx" | "svelte" => Lang::Script,
        "py" | "star" => Lang::Python,
        "go" => Lang::Go,
        "sh" | "bash" | "fish" => Lang::Shell,
        "md" => Lang::Markdown,
        "toml" | "yml" | "yaml" | "css" | "sql" | "gradle" | "ini" | "uproject" | "uplugin" => Lang::Plain,
        _ => return None,
    })
}

/// What a byte of the file is.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Part {
    Code,
    Comment,
    Text,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Item {
    pub name: String,
    pub kind: &'static str,
    /// The item it stands in, by its place in the list.
    pub inside: Option<usize>,
    /// Lines, from 0: its comment and attributes, its own first line, its last.
    pub from: usize,
    pub head: usize,
    pub to: usize,
}

/// A file read once: its text, what each byte is, where its lines start and its items.
pub struct Source {
    pub path: String,
    pub lang: Lang,
    pub text: String,
    /// The text with comments and strings as spaces, the same length.
    pub code: Vec<u8>,
    /// Comment (1), string (2) or code (0), by byte.
    parts: Vec<u8>,
    pub lines: Vec<usize>,
    pub items: Vec<Item>,
}

impl Source {
    pub fn new(path: String, lang: Lang, text: String) -> Self {
        let (code, parts) = mask(&text, lang);
        let mut lines = vec![0];
        lines.extend(memchr::memchr_iter(b'\n', text.as_bytes()).map(|at| at + 1));
        if lines.len() > 1 && lines.last() == Some(&text.len()) { lines.pop(); }
        let mut source = Self { path, lang, text, code, parts, lines, items: Vec::new() };
        source.items = match lang {
            Lang::Python => python(&source),
            Lang::Markdown => markdown(&source),
            Lang::Plain => Vec::new(),
            _ => braces(&source),
        };
        source
    }

    pub fn line_of(&self, at: usize) -> usize {
        self.lines.partition_point(|start| *start <= at) - 1
    }

    fn span(&self, line: usize) -> std::ops::Range<usize> {
        let start = self.lines[line];
        let end = self.lines.get(line + 1).map_or(self.text.len(), |next| next - 1);
        start..end.max(start)
    }

    pub fn line(&self, line: usize) -> &str {
        self.text[self.span(line)].trim_end()
    }

    /// The line with comments and strings blank.
    pub fn code_line(&self, line: usize) -> &str {
        std::str::from_utf8(&self.code[self.span(line)]).unwrap_or("").trim_end()
    }

    pub fn part(&self, at: usize) -> Part {
        match self.parts[at] { 0 => Part::Code, 1 => Part::Comment, _ => Part::Text }
    }

    /// Whether there is nothing on the line but a comment, or nothing at all.
    pub fn silent(&self, line: usize) -> bool {
        let span = self.span(line);
        self.text.as_bytes()[span.clone()].iter().zip(&self.parts[span]).all(|(b, part)| b.is_ascii_whitespace() || *part == 1)
    }

    /// The innermost item `line` is in, functions and types alike.
    pub fn at(&self, line: usize) -> Option<usize> {
        // Items are in the order they start, so the last that still holds the line is innermost.
        let end = self.items.partition_point(|item| item.from <= line);
        self.items[..end].iter().rposition(|item| item.to >= line)
    }

    /// `Engine::register`, `tests::it_adds`.
    pub fn full_name(&self, item: usize) -> String {
        let item = &self.items[item];
        let sep = if matches!(self.lang, Lang::Rust | Lang::Cpp) { "::" } else { "." };
        match item.inside {
            Some(outer) if self.lang != Lang::Markdown && !item.name.contains("::") => format!("{}{sep}{}", self.items[outer].name, item.name),
            _ => item.name.clone(),
        }
    }

    /// The declaration without its body, in a line.
    pub fn signature(&self, item: usize) -> String {
        let item = &self.items[item];
        let mut out = String::new();
        for line in item.head..=item.to.min(item.head + 14) {
            let text = self.line(line).trim();
            let code = self.code_line(line);
            // Up to the body: an opening brace at the end of a line, or the end of the statement.
            let stop = code.ends_with(['{', ';', ':']) || code.trim_end().ends_with('}');
            if !out.is_empty() && !out.ends_with('(') && !text.starts_with(')') { out.push(' '); }
            out.push_str(text);
            if stop || out.len() > 400 { break; }
        }
        // `{` alone at the end says a body follows, which the line numbers say already.
        let out = out.trim_end().trim_end_matches('{').trim_end().to_owned();
        crate::log::cut(&out)
    }

    /// The first sentence of the comment above it, or of its docstring.
    pub fn says(&self, item: usize) -> Option<String> {
        let item = &self.items[item];
        let mut words = String::new();
        for line in item.from..item.head {
            let text = self.line(line).trim();
            if text.starts_with("#[") || text.starts_with('@') { continue; }
            words.push_str(text.trim_start_matches(['/', '*', '!', '#']).trim_end_matches("*/").trim());
            words.push(' ');
        }
        if words.trim().is_empty() && self.lang == Lang::Python {
            let next = self.line((item.head + 1).min(self.lines.len() - 1)).trim();
            if next.starts_with("\"\"\"") || next.starts_with("'''") { words = next.trim_matches(['"', '\'']).to_owned(); }
        }
        first_sentence(&words)
    }

    /// What the file says of itself at its top.
    pub fn about(&self) -> Option<String> {
        let mut words = String::new();
        for line in 0..self.lines.len().min(40) {
            let text = self.line(line).trim();
            let own = match self.lang {
                Lang::Rust => text.strip_prefix("//!"),
                Lang::Markdown => (!text.starts_with('#')).then_some(text),
                Lang::Python => Some(text.trim_matches('"')).filter(|_| self.parts.get(self.lines[line]).is_some_and(|part| *part != 0)),
                _ => text.strip_prefix("//").or_else(|| text.strip_prefix('*')).or_else(|| text.strip_prefix("/*")).or_else(|| text.strip_prefix('#').filter(|_| self.lang != Lang::Cpp)).map(|text| text.trim_start_matches(['*', '!', '/'])),
            };
            match own {
                Some(text) if !text.trim().is_empty() => { words.push_str(text.trim()); words.push(' '); }
                _ if !words.is_empty() => break,
                // What stands under the first code is about that code.
                _ if !matches!(self.lang, Lang::Rust | Lang::Markdown) && !text.is_empty() && !["#", "import", "from", "package", "using", "use ", "\"use", "'use", "<script", "@file"].iter().any(|start| text.starts_with(start)) => break,
                _ => {}
            }
        }
        first_sentence(&words)
    }
}

fn first_sentence(words: &str) -> Option<String> {
    let words = words.trim();
    let end = words.match_indices(". ").map(|(at, _)| at).find(|at| *at > 20).unwrap_or(words.len());
    let one = words[..end].trim_end_matches('.').trim();
    (!one.is_empty()).then(|| if one.chars().count() > 150 { format!("{}…", one.chars().take(150).collect::<String>().trim_end()) } else { one.to_owned() })
}

pub fn wordy(b: u8) -> bool {
    b.is_ascii_alphanumeric() || b == b'_' || b >= 0x80
}

/// Comments and strings out of the way: spaces in their place, line ends kept.
fn mask(text: &str, lang: Lang) -> (Vec<u8>, Vec<u8>) {
    let b = text.as_bytes();
    let mut code = b.to_vec();
    let mut parts = vec![0u8; b.len()];
    if matches!(lang, Lang::Markdown | Lang::Plain) {
        return (code, parts);
    }
    let slashes = !matches!(lang, Lang::Python | Lang::Shell);
    let mut hide = |from: usize, to: usize, what: u8| {
        for at in from..to.min(b.len()) {
            if b[at] != b'\n' { code[at] = b' '; }
            parts[at] = what;
        }
    };
    let mut at = 0;
    while at < b.len() {
        let c = b[at];
        let next = b.get(at + 1).copied().unwrap_or(0);
        match c {
            b'/' if slashes && next == b'/' => {
                let end = memchr::memchr(b'\n', &b[at..]).map_or(b.len(), |n| at + n);
                hide(at, end, 1);
                at = end;
            }
            b'/' if slashes && next == b'*' => {
                let (mut depth, mut end) = (1, at + 2);
                while end < b.len() && depth > 0 {
                    match (b[end], b.get(end + 1)) {
                        (b'*', Some(b'/')) => { depth -= 1; end += 2; }
                        (b'/', Some(b'*')) if matches!(lang, Lang::Rust | Lang::Kotlin) => { depth += 1; end += 2; }
                        _ => end += 1,
                    }
                }
                hide(at, end, 1);
                at = end;
            }
            b'#' if !slashes && (at == 0 || !wordy(b[at - 1]) && b[at - 1] != b'$') => {
                let end = memchr::memchr(b'\n', &b[at..]).map_or(b.len(), |n| at + n);
                hide(at, end, 1);
                at = end;
            }
            b'r' if lang == Lang::Rust && (at == 0 || !wordy(b[at - 1]) || b[at - 1] == b'b' && (at < 2 || !wordy(b[at - 2]))) && (next == b'"' || next == b'#') => {
                let hashes = b[at + 1..].iter().take_while(|b| **b == b'#').count();
                if b.get(at + 1 + hashes) != Some(&b'"') { at += 1; continue; }
                let close: Vec<u8> = std::iter::once(b'"').chain(std::iter::repeat_n(b'#', hashes)).collect();
                let from = at + 2 + hashes;
                let end = memchr::memmem::find(&b[from..], &close).map_or(b.len(), |n| from + n + close.len());
                hide(at + 1, end, 2);
                at = end;
            }
            b'"' | b'\'' | b'`' => {
                let triple = matches!(lang, Lang::Python | Lang::Kotlin | Lang::Java) && b[at..].starts_with(&[c, c, c]);
                if triple {
                    let end = memchr::memmem::find(&b[at + 3..], &[c, c, c]).map_or(b.len(), |n| at + n + 6);
                    hide(at, end, 2);
                    at = end;
                    continue;
                }
                if c == b'`' && lang != Lang::Script && lang != Lang::Go { at += 1; continue; }
                if c == b'\'' && matches!(lang, Lang::Rust | Lang::Cpp) {
                    // A lifetime, or a digit separator, is no string.
                    let long = if next == b'\\' { memchr::memchr(b'\'', &b[(at + 3).min(b.len())..]).filter(|n| *n < 10).map(|n| n + 4) }
                        else { text[at + 1..].chars().next().filter(|c| b.get(at + 1 + c.len_utf8()) == Some(&b'\'')).map(|c| c.len_utf8() + 2) };
                    match long {
                        Some(long) if at == 0 || !wordy(b[at - 1]) || lang == Lang::Rust => { hide(at, at + long, 2); at += long; }
                        _ => at += 1,
                    }
                    continue;
                }
                let lines = lang == Lang::Rust || c == b'`' || lang == Lang::Shell;
                let mut end = at + 1;
                while end < b.len() && b[end] != c {
                    if b[end] == b'\\' && !(lang == Lang::Shell && c == b'\'') { end += 1; }
                    // An apostrophe in a Svelte page's text, a string left open: not the rest of the file.
                    else if b[end] == b'\n' && !lines { break; }
                    end += 1;
                }
                let end = if b.get(end) == Some(&c) { end + 1 } else { end.min(b.len()) };
                hide(at, end, 2);
                at = end;
            }
            _ => at += 1,
        }
    }
    (code, parts)
}

/// The word `line` starts with, and what follows it.
fn word(line: &str) -> (&str, &str) {
    let line = line.trim_start();
    let end = line.bytes().position(|b| !wordy(b)).unwrap_or(line.len());
    line.split_at(end)
}

fn some(name: &str, kind: &'static str) -> Option<(String, &'static str)> {
    (!name.is_empty() && !name.as_bytes()[0].is_ascii_digit()).then(|| (name.to_owned(), kind))
}

/// What a line of masked code declares. `body` is whether it stands in a function's body, `typed`
/// whether in a type's.
fn declares(lang: Lang, line: &str, body: bool, typed: bool) -> Option<(String, &'static str)> {
    let mut line = line.trim_start();
    if line.is_empty() || matches!(line.as_bytes()[0], b'}' | b')' | b'.' | b'(' | b'[' | b'|' | b'&' | b'=' | b'?' | b'+' | b'-' | b',') { return None; }
    match lang {
        Lang::Rust => loop {
            let (first, rest) = word(line);
            match first {
                "pub" => line = rest.trim_start().strip_prefix('(').and_then(|rest| rest.split_once(')')).map_or(rest, |(_, rest)| rest).trim_start(),
                "async" | "unsafe" | "extern" | "default" => line = rest.trim_start(),
                "const" if matches!(word(rest).0, "fn" | "unsafe" | "async") => line = rest.trim_start(),
                "fn" => return some(word(rest).0, "fn"),
                "struct" | "enum" | "union" | "trait" | "mod" if rest.starts_with(' ') => return some(word(rest).0, match first { "struct" => "struct", "enum" => "enum", "trait" => "trait", "mod" => "mod", _ => "union" }).filter(|_| first != "mod" || !rest.trim_end().ends_with(';')),
                "type" => return some(word(rest).0, "type"),
                "const" | "static" => { let rest = rest.trim_start(); return some(word(rest.strip_prefix("mut ").unwrap_or(rest)).0, if first == "const" { "const" } else { "static" }).filter(|(name, _)| name != "_"); }
                "macro_rules" => return some(word(rest.trim_start_matches(['!', ' '])).0, "macro"),
                "impl" if !body => {
                    let mut rest = rest.trim_start();
                    if rest.starts_with('<') { rest = &rest[angle(rest)..]; }
                    let whole = rest.split(['{']).next().unwrap_or(rest).split(" where ").next().unwrap_or(rest);
                    let name = whole.rsplit_once(" for ").map_or(whole, |(_, name)| name).trim_start_matches(['&', ' ']).split('<').next().unwrap_or("").trim();
                    return some(name.rsplit("::").next().unwrap_or(name).trim(), "impl");
                }
                _ => return None,
            }
        },
        Lang::Kotlin => loop {
            if line.starts_with('@') {
                let (_, rest) = word(&line[1..]);
                line = if rest.starts_with('(') { &rest[round(rest)..] } else { rest }.trim_start();
                continue;
            }
            let (first, rest) = word(line);
            match first {
                "public" | "private" | "internal" | "protected" | "override" | "open" | "abstract" | "final" | "suspend" | "inline" | "operator" | "infix" | "data" | "sealed" | "enum" | "value" | "inner" | "const" | "lateinit" | "tailrec" | "external" | "actual" | "expect" | "annotation" | "companion" if rest.starts_with(' ') => line = rest.trim_start(),
                "fun" => {
                    let mut rest = rest.trim_start();
                    if rest.starts_with("interface ") { return some(word(&rest[10..]).0, "interface"); }
                    if rest.starts_with('<') { rest = rest[angle(rest)..].trim_start(); }
                    let head = rest.split('(').next().unwrap_or(rest);
                    return some(head.rsplit('.').next().unwrap_or(head).trim().trim_matches('`'), "fun").filter(|(name, _)| !name.contains(' '));
                }
                "class" | "interface" | "typealias" => return some(word(rest).0, match first { "class" => "class", "interface" => "interface", _ => "typealias" }),
                "object" => return some(if word(rest).0.is_empty() { "Companion" } else { word(rest).0 }, "object").filter(|_| !rest.trim_start().starts_with(':')),
                "val" | "var" if !body => {
                    let head = rest.split([':', '=']).next().unwrap_or(rest);
                    return some(word(head.rsplit('.').next().unwrap_or(head)).0, if first == "val" { "val" } else { "var" });
                }
                _ => return None,
            }
        },
        Lang::Go => {
            let (first, rest) = word(line);
            let rest = rest.trim_start();
            match first {
                "func" => some(word(if rest.starts_with('(') { &rest[round(rest)..] } else { rest }).0, "func"),
                "type" => some(word(rest).0, "type"),
                "const" | "var" if !body && !rest.starts_with('(') => some(word(rest).0, if first == "const" { "const" } else { "var" }),
                _ => None,
            }
        }
        Lang::Shell => {
            let (first, rest) = word(line);
            if first == "function" { return some(rest.split_whitespace().next().unwrap_or("").trim_end_matches("()"), "function"); }
            some(first, "function").filter(|_| rest.trim_start().starts_with("()"))
        }
        Lang::Script => loop {
            let (first, rest) = word(line);
            match first {
                "export" | "default" | "async" | "declare" | "abstract" | "public" | "private" | "protected" | "static" | "readonly" | "override" if rest.starts_with(' ') => line = rest.trim_start(),
                "function" => return some(word(rest.trim_start_matches(['*', ' '])).0, "function"),
                "class" | "interface" | "enum" | "namespace" if rest.starts_with(' ') => return some(word(rest).0, match first { "class" => "class", "interface" => "interface", "enum" => "enum", _ => "namespace" }),
                "type" if rest.contains('=') => return some(word(rest).0, "type"),
                "const" | "let" | "var" if !body && !typed => return some(word(rest).0, "const"),
                "if" | "for" | "while" | "switch" | "return" | "catch" | "new" | "await" | "else" | "" => return None,
                _ => return some(first, "method").filter(|_| typed && !body && rest.trim_start().starts_with(['(', '<']) && line.trim_end().ends_with('{')),
            }
        },
        Lang::Cpp | Lang::Java => {
            if let Some(rest) = line.strip_prefix('#') {
                let (first, rest) = word(rest);
                return if first == "define" { some(word(rest).0, "define") } else { None };
            }
            // `template <…>`, and Unreal's and others' macros before a name.
            let (first, _) = word(line);
            if matches!(first, "if" | "for" | "while" | "switch" | "return" | "else" | "do" | "case" | "throw" | "new" | "delete" | "using" | "typedef" | "goto" | "import" | "package" | "try" | "catch" | "co_return" | "co_await" | "static_assert" | "") || body { return None; }
            for kind in ["enum", "class", "struct", "namespace", "interface", "record", "union"] {
                let Some(at) = find_word(line, kind) else { continue };
                if line[..at].contains(['(', '=']) && !line[..at].contains("template") { continue; }
                let mut rest = line[at + kind.len()..].trim_start();
                // `enum class EFoo : uint8`, `class GAME_API AFoo : public AActor`.
                if kind == "enum" { rest = rest.strip_prefix("class ").or(rest.strip_prefix("struct ")).unwrap_or(rest).trim_start(); }
                let head = rest.split([':', '{', ';', '<', '(']).next().unwrap_or(rest);
                let name = head.split_whitespace().filter(|word| *word != "final").next_back().unwrap_or("");
                // `class AFoo;` only says there is one.
                if rest.trim_end().ends_with(';') && !rest.contains('{') { return None; }
                return some(word(name).0, match kind { "class" => "class", "struct" => "struct", "enum" => "enum", "namespace" => "namespace", "interface" => "interface", "record" => "record", _ => "union" });
            }
            let open = line.find('(');
            let equals = line.find('=');
            if let Some(open) = open.filter(|open| equals.is_none_or(|equals| *open < equals) || line[..*open].contains("operator")) {
                // `void AFoo::Bar(`: a type before the name, or a constructor's `AFoo::AFoo(`.
                let head = line[..open].trim_end();
                let name = head.rsplit(|c: char| !(c.is_alphanumeric() || matches!(c, '_' | ':' | '~'))).next().unwrap_or("");
                let before = head[..head.len() - name.len()].trim();
                let shouts = !name.is_empty() && name.bytes().all(|b| b.is_ascii_uppercase() || b.is_ascii_digit() || b == b'_');
                if name.is_empty() || shouts || before.ends_with(['.', ',', '(', '!']) || before.ends_with("->") { return None; }
                if before.is_empty() && !name.contains("::") && !typed { return None; }
                return some(name, "function");
            }
            // A field or a global: `float Reload = 1.2f;`, `static constexpr int Max = 4;`.
            if line.trim_end().ends_with([';', '{', ',']) || equals.is_some() {
                let head = line.split(['=', ';', '{', '[']).next().unwrap_or(line).trim_end();
                let name = head.rsplit(|c: char| !(c.is_alphanumeric() || c == '_')).next().unwrap_or("");
                let before = head[..head.len() - name.len()].trim();
                return some(name, "field").filter(|_| !before.is_empty() && !before.ends_with([':', ',', '.', '>']) | before.ends_with("*") | before.ends_with('>') && !before.ends_with("->"));
            }
            None
        }
        Lang::Python | Lang::Markdown | Lang::Plain => None,
    }
}

fn find_word(line: &str, what: &str) -> Option<usize> {
    line.match_indices(what).map(|(at, _)| at).find(|at| {
        let b = line.as_bytes();
        (*at == 0 || !wordy(b[at - 1])) && b.get(at + what.len()).is_some_and(|b| *b == b' ')
    })
}

/// Past the `<…>` or `(…)` a text starts with.
fn past(text: &str, open: u8, close: u8) -> usize {
    let mut depth = 0;
    for (at, b) in text.bytes().enumerate() {
        if b == open { depth += 1; }
        // `->` in a bound closes nothing.
        if b == close && !(close == b'>' && at > 0 && text.as_bytes()[at - 1] == b'-') { depth -= 1; if depth == 0 { return at + 1; } }
    }
    text.len()
}
fn angle(text: &str) -> usize { past(text, b'<', b'>') }
fn round(text: &str) -> usize { past(text, b'(', b')') }

fn holds(kind: &str) -> bool {
    matches!(kind, "impl" | "trait" | "mod" | "struct" | "enum" | "class" | "interface" | "object" | "namespace" | "record" | "union")
}

/// The items of a language whose bodies stand in braces.
fn braces(source: &Source) -> Vec<Item> {
    struct Open { item: Option<usize>, depth: i32 }
    let mut items: Vec<Item> = Vec::new();
    let mut open: Vec<Open> = Vec::new();
    // The item whose body or end is still to come, and the brackets open since its first line.
    let mut waits: Option<(usize, i32)> = None;
    let (mut depth, mut round) = (0i32, 0i32);
    let count = source.lines.len();
    for line in 0..count {
        let code = source.code_line(line);
        if code.trim().is_empty() { continue; }
        let indent = code.len() - code.trim_start().len();
        // Kotlin's `fun a() = b` and a script's `const a = b` end with neither brace nor semicolon.
        if let Some((item, at)) = waits {
            let head = source.code_line(items[item].head);
            let own = head.len() - head.trim_start().len();
            let goes_on = code.trim_start().starts_with(['.', '{', ')', '?', ':', '=', '|', '&', '+']);
            if matches!(source.lang, Lang::Kotlin | Lang::Script | Lang::Go | Lang::Shell) && round <= at && indent <= own && !goes_on { waits = None; }
        }
        let inner = open.iter().rev().find_map(|open| open.item);
        let body = inner.is_some_and(|item| !holds(items[item].kind)) || open.last().is_some_and(|open| open.item.is_none()) && depth > 0;
        let typed = inner.is_some_and(|item| holds(items[item].kind));
        if waits.is_none() && round == 0 {
            if let Some((name, kind)) = declares(source.lang, code, body, typed) {
                items.push(Item { name, kind, inside: inner, from: above(source, line), head: line, to: line });
                waits = Some((items.len() - 1, round));
            }
        }
        if source.lang == Lang::Cpp && code.trim_start().starts_with('#') {
            // A macro ends where its last continued line does, and opens nothing.
            if waits.is_some() && !code.ends_with('\\') { waits = None; }
            continue;
        }
        if source.lang == Lang::Shell && code.trim() == "end" && indent == 0 {
            if let Some(item) = items.last_mut() { item.to = line; }
            waits = None;
        }
        for b in code.bytes() {
            match b {
                b'(' | b'[' => round += 1,
                b')' | b']' => round = (round - 1).max(0),
                b'{' => {
                    let item = waits.take_if(|(item, at)| round <= *at || holds(items[*item].kind)).map(|(item, _)| item);
                    open.push(Open { item, depth });
                    depth += 1;
                }
                b'}' => {
                    depth = (depth - 1).max(0);
                    while open.last().is_some_and(|open| open.depth >= depth) {
                        if let Some(item) = open.pop().and_then(|open| open.item) { items[item].to = line; }
                    }
                    if open.is_empty() { round = 0; }
                }
                b';' => if let Some((item, at)) = waits {
                    if round <= at { items[item].to = line; waits = None; }
                },
                b',' if source.lang == Lang::Cpp => {}
                _ => {}
            }
        }
        if let Some((item, _)) = waits { items[item].to = line; }
    }
    // What a file cut short leaves open ends with it.
    for open in open { if let Some(item) = open.item { items[item].to = count - 1; } }
    items
}

/// Where the comment and the attributes over `line` start.
fn above(source: &Source, line: usize) -> usize {
    let mut from = line;
    while from > 0 {
        let start = source.lines[from - 1];
        let text = source.line(from - 1).trim();
        let own = !text.is_empty() && !text.starts_with("//!") && (text.starts_with("#[") || text.starts_with('@') || text.starts_with("UFUNCTION") || text.starts_with("UPROPERTY") || text.starts_with("UCLASS") || text.starts_with("USTRUCT") || text.starts_with("UENUM") || text.starts_with("template")
            || source.code_line(from - 1).trim().is_empty() && source.parts[start + source.line(from - 1).len() - source.line(from - 1).trim_start().len()] == 1);
        if !own { break; }
        from -= 1;
    }
    from
}

fn python(source: &Source) -> Vec<Item> {
    let mut items: Vec<Item> = Vec::new();
    // The items still open, with how far each is indented.
    let mut open: Vec<(usize, usize)> = Vec::new();
    let mut round = 0i32;
    let mut last = 0;
    for line in 0..source.lines.len() {
        let code = source.code_line(line);
        if source.line(line).trim().is_empty() { continue; }
        if code.trim().is_empty() {
            // Comments and docstrings belong to what they stand in, once more of it follows.
            if source.parts[source.lines[line]..].first() == Some(&2) || round > 0 { last = line; }
            continue;
        }
        let indent = code.len() - code.trim_start().len();
        if round == 0 {
            while open.last().is_some_and(|(_, own)| *own >= indent) { let (item, _) = open.pop().unwrap(); items[item].to = last; }
            let bare = code.trim_start();
            let bare = bare.strip_prefix("async ").unwrap_or(bare);
            let (first, rest) = word(bare);
            let found = match first {
                "def" => some(word(rest).0, "def"),
                "class" => some(word(rest).0, "class"),
                _ if indent == 0 && rest.trim_start().starts_with('=') && !rest.trim_start().starts_with("==") => some(first, "const"),
                _ => None,
            };
            if let Some((name, kind)) = found {
                items.push(Item { name, kind, inside: open.last().map(|(item, _)| *item), from: above(source, line), head: line, to: line });
                open.push((items.len() - 1, indent));
            }
        }
        for b in code.bytes() { match b { b'(' | b'[' | b'{' => round += 1, b')' | b']' | b'}' => round = (round - 1).max(0), _ => {} } }
        last = line;
    }
    for (item, _) in open { items[item].to = last; }
    items
}

/// A document's sections, each inside the one it is part of.
fn markdown(source: &Source) -> Vec<Item> {
    let mut items: Vec<Item> = Vec::new();
    let mut open: Vec<(usize, usize)> = Vec::new();
    let mut fenced = false;
    let count = source.lines.len();
    for line in 0..count {
        let text = source.line(line);
        if text.trim_start().starts_with("```") { fenced = !fenced; }
        let level = text.bytes().take_while(|b| *b == b'#').count();
        if fenced || level == 0 || level > 6 || !text[level..].starts_with(' ') { continue; }
        while open.last().is_some_and(|(_, own)| *own >= level) { let (item, _) = open.pop().unwrap(); items[item].to = line - 1; }
        items.push(Item { name: text[level..].trim().to_owned(), kind: "section", inside: open.last().map(|(item, _)| *item), from: line, head: line, to: line });
        open.push((items.len() - 1, level));
    }
    for (item, _) in open { items[item].to = count - 1; }
    items
}

#[cfg(test)]
mod tests {
    use super::*;

    fn read(path: &str, text: &str) -> Vec<String> {
        let source = Source::new(path.into(), lang(path).unwrap(), text.into());
        (0..source.items.len()).map(|n| format!("{} {} {}-{}", source.items[n].kind, source.full_name(n), source.items[n].from + 1, source.items[n].to + 1)).collect()
    }

    #[test]
    fn rust() {
        let text = r##"//! A file.
use a::b;

/// How long.
pub const IDLE: Duration = Duration::from_secs(15 * 60);
static S: [&str; 2] = ["fn no(", r#"} fn no() {"#];

/// It is one.
#[derive(Debug)]
pub(crate) struct Engine<'a> {
    a: &'a str, // }
}
struct Unit;

impl<'a, F: Fn(&str) -> u8> Engine<'a> {
    /// Adds.
    pub async fn register<T>(
        &mut self,
        c: char,
    ) -> Result<(), String>
    where T: Sized {
        if c == '{' { let _ = '\''; }
        fn inner() {}
        Ok(())
    }
}
impl std::fmt::Display for Unit { fn fmt(&self) {} }
mod other;
#[cfg(test)]
mod tests {
    #[test]
    fn it_adds() { assert!(true); }
}
macro_rules! m { () => {} }
"##;
        assert_eq!(read("a.rs", text), [
            "const IDLE 4-5", "static S 6-6", "struct Engine 8-12", "struct Unit 13-13", "impl Engine 15-26", "fn Engine::register 16-25", "fn register::inner 23-23",
            "impl Unit 27-27", "mod tests 29-33", "fn tests::it_adds 31-32", "macro m 34-34",
        ]);
    }

    #[test]
    fn cpp_with_unreal_s_macros() {
        let text = "#pragma once\n#include \"A.h\"\n#define MAX_A 4\nclass UOther;\n\nUENUM()\nenum class EGun : uint8 { Knife, Pistol };\n\nUCLASS(Blueprintable, meta = (A = \"b\"))\nclass GAMETEST_API AGTGun : public AActor\n{\n\tGENERATED_BODY()\npublic:\n\tAGTGun();\n\t/** Reloads. */\n\tUFUNCTION(BlueprintCallable)\n\tvoid Reload(float In = 1.f);\n\tUPROPERTY(EditAnywhere)\n\tfloat ReloadTime = 1.2f;\n\tTArray<int32> Rounds;\n};\n\nnamespace\n{\n\tconstexpr float Kick = 2.f;\n}\n\nAGTGun::AGTGun() : Super()\n{\n\tif (true) { Reload(1.f); }\n}\n\nvoid AGTGun::Reload(float In)\n{\n\tRounds.Add(1);\n}\n";
        let read = read("GTGun.h", text);
        for want in ["define MAX_A 3-3", "enum EGun 6-7", "class AGTGun 9-21", "function AGTGun::Reload 15-17", "field AGTGun::ReloadTime 18-19", "field AGTGun::Rounds 20-20", "function AGTGun::AGTGun 28-31", "function AGTGun::Reload 33-36"] {
            assert!(read.iter().any(|line| line == want), "no {want} in {read:#?}");
        }
        assert!(!read.iter().any(|line| line.contains("UOther") || line.contains("GENERATED") || line.contains("Add")), "{read:#?}");
    }

    #[test]
    fn kotlin() {
        let text = "package a\n\nconst val TAG = \"fun no() {\"\n\n/** One. */\n@Composable\nfun Screen(\n    a: Int,\n) {\n    val b = 1\n    Row { Text(\"x\") }\n}\n\nfun <T> List<T>.second() = this[1]\n\ndata class Point(val x: Int)\nclass Store(private val dao: Dao) : Base() {\n    private val rows = mutableListOf<Int>()\n    override suspend fun load(id: Int): Row? =\n        dao.get(id)\n            .first()\n    companion object {\n        const val MAX = 4\n    }\n}\n";
        assert_eq!(read("A.kt", text), [
            "val TAG 3-3", "fun Screen 5-12", "fun second 14-14", "class Point 16-16", "class Store 17-25", "val Store.rows 18-18", "fun Store.load 19-21", "object Store.Companion 22-24", "val Companion.MAX 23-23",
        ]);
    }

    #[test]
    fn python_and_the_rest() {
        assert_eq!(read("a.py", "\"\"\"Doc.\"\"\"\nimport a\n\nLIMIT = {\n    'def no': 1,\n}\n\n# Why.\n@wraps\ndef go(\n    a,\n):\n    \"\"\"Goes.\"\"\"\n    return 1\n\n\nclass A(B):\n    x = 1\n\n    async def b(self):\n        pass\n\n\nif x == 1:\n    go()\n"),
            ["const LIMIT 4-6", "def go 8-14", "class A 17-21", "def A.b 20-21"]);
        assert_eq!(read("a.ts", "export const MAX = 4;\nexport async function go(a: string) {\n  const b = 1;\n}\nclass A {\n  private run(x: number) {\n    if (x) { go(''); }\n  }\n}\nexport type T = { a: 1 };\n"),
            ["const MAX 1-1", "function go 2-4", "class A 5-9", "method A.run 6-8", "type T 10-10"]);
        assert_eq!(read("a.sh", "# x\ngo() {\n  echo \"}\"\n}\n"), ["function go 1-4"]);
        assert_eq!(read("a.fish", "function go --argument a\n  echo (count $a)\nend\nfunction b\nend\n"), ["function go 1-3", "function b 4-5"]);
        assert_eq!(read("a.go", "func (s *S) Go(a int) error {\n\treturn nil\n}\ntype T struct {\n\ta int\n}\n"), ["func Go 1-3", "type T 4-6"]);
        assert_eq!(read("a.md", "# A\nx\n## B\n```\n# no\n```\n## C\n# D\n"), ["section A 1-7", "section B 3-6", "section C 7-7", "section D 8-8"]);
    }

    #[test]
    fn an_item_s_first_line_and_what_it_says() {
        let source = Source::new("a.rs".into(), Lang::Rust, "//! The door. It opens.\n\n/// Adds two numbers together, always. Never fails.\npub fn add(\n    a: u8,\n    b: u8,\n) -> u8 {\n    a + b\n}\n".into());
        assert_eq!(source.about().as_deref(), Some("The door. It opens"));
        assert_eq!(source.says(0).as_deref(), Some("Adds two numbers together, always"));
        assert_eq!(source.signature(0), "pub fn add(a: u8, b: u8,) -> u8");
        assert_eq!(source.at(7), Some(0));
        assert_eq!(source.at(1), None);
    }
}
