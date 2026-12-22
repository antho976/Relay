//! `ue_api`: what a C++ type or function of this engine and this project is, read from the headers
//! on disk: its declaration and the members asked for, the `#include`, the module for Build.cs and
//! the plugin it needs, and a function's body. Agents read more engine source than anything else;
//! this answers with the lines that matter instead of whole headers.
//!
//! No index: 50,000 headers are read and searched in a fraction of a second once the system has
//! them in memory, and an index would be one more thing that can be out of date.

use anyhow::{bail, Result};
use regex::Regex;
use std::sync::LazyLock;
use std::path::{Path, PathBuf};
use std::sync::Mutex;

/// Folders that hold no header or source anyone includes.
const SKIP: [&str; 13] = ["ThirdParty", "Intermediate", "Binaries", "Content", "Resources", "Saved", "Shaders", "Config", "DerivedDataCache", ".git", "Programs", "Extras", "Documentation"];
const MINOR: [&str; 5] = ["#", "DECLARE_", "using", "extern", "typedef"];
const PREFIXES: [&str; 7] = ["U", "A", "F", "E", "I", "S", "T"];

pub struct Code {
    /// The engine folder (the one holding `Engine/`) and the project's.
    roots: Vec<PathBuf>,
    headers: Vec<PathBuf>,
}

/// Where a type is declared.
#[derive(Clone, Debug)]
pub struct Place {
    file: PathBuf,
    /// Offset of the declaration's first keyword, and its line.
    at: usize,
    line: usize,
    name: String,
    /// A delegate, macro, alias or global, not a type: a type of that name comes first.
    minor: bool,
}

#[derive(Debug, Clone)]
struct Member {
    access: &'static str,
    doc: String,
    /// UPROPERTY(...), UFUNCTION(...), UE_DEPRECATED(...).
    marks: Vec<String>,
    text: String,
    line: usize,
}

impl Place {
    pub fn file(&self) -> &Path { &self.file }
}

impl Code {
    pub fn read(engine: &Path, project: &Path) -> Code {
        let mut tops = Vec::new();
        for dir in ["Engine/Source/Runtime", "Engine/Source/Editor", "Engine/Source/Developer", "Engine/Plugins"] {
            tops.extend(folders(&engine.join(dir)));
        }
        // Engine/Plugins has few, deep folders: one more level down spreads the work.
        let plugins = engine.join("Engine/Plugins");
        tops = tops.into_iter().flat_map(|dir| if dir.starts_with(&plugins) { folders(&dir) } else { vec![dir] }).collect();
        tops.extend([project.join("Source"), project.join("Plugins")]);
        let found = Mutex::new(Vec::new());
        spread(&tops, |dir| {
            let mut own = Vec::new();
            walk(dir, "h", &mut own);
            found.lock().unwrap().extend(own);
        });
        let mut headers = found.into_inner().unwrap();
        headers.sort();
        Code { roots: vec![engine.to_path_buf(), project.to_path_buf()], headers }
    }

    /// The headers whose text has `word`, with their text.
    fn holding(&self, word: &str) -> Vec<(PathBuf, String)> {
        holding(&self.headers, word)
    }

    /// Where `name` is declared: a class, struct, enum, delegate, alias or macro. The prefix may be
    /// left out (CharacterMovementComponent). Public headers come first, then the project's own.
    pub fn find(&self, name: &str) -> Vec<Place> {
        let bare = name.trim_start_matches("unreal.");
        let declared = |name: &str| -> Vec<Place> {
            let Ok(re) = Regex::new(&format!(
                r"(?m)^[ \t]*(?:(?:template\s*<[^;{{]*>\s*)?(?:class|struct|union|enum\s+class|enum\s+struct|enum|namespace)\s+(?:[A-Z][A-Z0-9_]*(?:\([^)\n]*\))?\s+|alignas\([^)]*\)\s*|\[\[[^\]]*\]\]\s*)*{0}\b(?:\s*<[^;{{}}]*>)?\s*(?:final\s*)?(?::[^;{{]*)?\{{|DECLARE_\w*(?:DELEGATE(?:_[A-Za-z]+Params?)?\(|(?:_RetVal|EVENT)\w*\([^,;()]*,)\s*{0}\s*[,)]|extern\s[^;(]*\b{0}\s*;|using\s+{0}\s*=|typedef\s[^;{{]*\b{0}\s*(?:\)[^;{{]*)?;|#[ \t]*define\s+{0}\b)",
                regex::escape(name)
            )) else { return Vec::new() };
            let mut out: Vec<Place> = self.holding(name).iter().filter_map(|(file, text)| {
                re.find_iter(text).map(|m| {
                    let at = m.start() + (text[m.start()..].len() - text[m.start()..].trim_start().len());
                    Place { file: file.clone(), at, line: line_of(text, at), name: name.to_string(), minor: MINOR.iter().any(|s| text[at..].starts_with(s)) }
                }).min_by_key(|p| p.minor)
            }).collect();
            // Some platforms, and the reflection of the maths types, have a namesake of their own.
            out.retain(|p| !p.file.ends_with("NoExportTypes.h"));
            let odd = |p: &Place| ["Android", "IOS", "Apple", "Windows", "Mac"].iter().any(|s| p.file.components().any(|c| c.as_os_str() == *s));
            out.sort_by_key(|p| (p.minor, odd(p), is_private(&p.file), !p.file.starts_with(&self.roots[1]), p.file.components().count(), p.file.clone()));
            out
        };
        let found = declared(bare);
        if !found.is_empty() || bare.contains("::") {
            return found;
        }
        PREFIXES.iter().map(|prefix| declared(&format!("{prefix}{bare}"))).find(|places| !places.is_empty()).unwrap_or_default()
    }

    /// The header somebody means by `#include "name"`.
    pub fn header(&self, name: &str) -> Option<PathBuf> {
        let file = Path::new(name).file_name()?;
        let mut hits: Vec<&PathBuf> = self.headers.iter().filter(|h| h.file_name() == Some(file)).collect();
        hits.sort_by_key(|h| (!h.ends_with(name), is_private(h), h.components().count()));
        hits.first().map(|h| h.to_path_buf())
    }

    /// `#include "..."`, the module and the plugin of a header.
    pub fn needs(&self, file: &Path) -> Needs {
        static ON: LazyLock<Regex> = LazyLock::new(|| Regex::new(r#""EnabledByDefault"\s*:\s*true"#).unwrap());
        let mut needs = Needs::default();
        let text = file.to_string_lossy();
        needs.include = ["/Public/", "/Classes/", "/Internal/"].iter().filter_map(|mark| text.find(mark).map(|at| text[at + mark.len()..].to_string())).min_by_key(|s| std::cmp::Reverse(s.len()));
        for dir in file.ancestors().skip(1) {
            if self.roots.iter().any(|root| root == dir) { break; }
            for entry in std::fs::read_dir(dir).into_iter().flatten().flatten() {
                let name = entry.file_name().to_string_lossy().into_owned();
                if needs.module.is_none() && name.ends_with(".Build.cs") {
                    needs.module = name.strip_suffix(".Build.cs").map(str::to_string);
                    // A module without Public and Classes folders is included from its own root.
                    if needs.include.is_none() && !text.contains("/Private/") {
                        needs.include = file.strip_prefix(dir).ok().map(|p| p.to_string_lossy().into_owned());
                    }
                }
                if name.ends_with(".uplugin") {
                    needs.plugin = name.strip_suffix(".uplugin").map(str::to_string);
                    needs.plugin_on = std::fs::read_to_string(entry.path()).is_ok_and(|t| ON.is_match(&t));
                }
            }
            if needs.plugin.is_some() { break; }
        }
        needs
    }

    fn short(&self, file: &Path) -> String {
        self.roots.iter().find_map(|root| file.strip_prefix(root).ok()).unwrap_or(file).to_string_lossy().into_owned()
    }

    fn heading(&self, place: &Place) -> String {
        let needs = self.needs(&place.file);
        let mut out = format!("{}:{}", self.short(&place.file), place.line);
        match needs.include {
            Some(include) => out.push_str(&format!("\n  #include \"{include}\"")),
            None => out.push_str("\n  private header, no module can include it"),
        }
        if let Some(module) = needs.module { out.push_str(&format!(" · Build.cs: \"{module}\"")); }
        if let Some(plugin) = needs.plugin { out.push_str(&format!(" · plugin {plugin}{}", if needs.plugin_on { "" } else { " (off by default: add it to the .uproject)" })); }
        out
    }

    /// One answer per asked name.
    pub fn tell(&self, ask: &str, members: Option<&Regex>, body: bool) -> Result<String> {
        let ask = ask.trim().trim_end_matches("()");
        let (owner, member) = match ask.rsplit_once("::").or_else(|| ask.strip_prefix("unreal.").unwrap_or(ask).split_once('.')) {
            Some((owner, member)) => (owner, Some(member)),
            None => (ask, None),
        };
        let places = self.find(owner);
        let Some(place) = places.first() else {
            return match member {
                None => self.anywhere(owner, body),
                Some(_) => bail!("no type {owner} in this engine or project"),
            };
        };
        match member {
            Some(member) => self.one_member(place, member, body),
            None => Ok(self.whole(place, &places[1..], members)),
        }
    }

    fn whole(&self, place: &Place, others: &[Place], members: Option<&Regex>) -> String {
        let text = std::fs::read_to_string(&place.file).unwrap_or_default();
        let (head, inside) = declaration(&text, place.at);
        let mut out = format!("{}\n  {}", one_line(head), self.heading(place));
        let doc = doc_before(&text, place.at);
        if !doc.is_empty() { out.push_str(&format!("\n  {doc}")); }
        let others: Vec<String> = others.iter().filter(|p| !is_private(&p.file)).take(3).map(|p| format!("{}:{}", self.short(&p.file), p.line)).collect();
        if !others.is_empty() { out.push_str(&format!("\n  also declared in {}", others.join(", "))); }
        let Some((from, inside)) = inside else { return out };
        if head.trim_start().starts_with("enum") {
            let meta = Regex::new(r"UMETA\s*\(.*\)").unwrap();
            let values: Vec<String> = strip_comments(inside).split(',').map(|v| meta.replace(&one_line(v), "").trim().to_string()).filter(|v| !v.is_empty()).collect();
            return format!("{out}\n  {}", clip(&values.join(", "), 3000));
        }
        let all = read_members(inside, line_of(&text, from), default_access(head));
        let wanted: Vec<&Member> = match members {
            Some(re) => all.iter().filter(|m| re.is_match(&m.text)).collect(),
            // Overrides are the bases' business, and nobody calls a constructor.
            None => all.iter().filter(|m| (m.access != "private" || m.marks.iter().any(|s| ["Edit", "Visible", "Blueprint"].iter().any(|k| s.contains(k))))
                && !["static_assert", "using ", "typedef "].iter().any(|s| m.text.starts_with(s)) && !m.named().ends_with("_DEPRECATED") && !(m.marks.is_empty() && (m.text.contains(" override") || m.named().trim_start_matches('~') == place.name))).collect(),
        };
        // Everything about a few, the bare lines of many.
        let full = wanted.len() <= 12;
        let mut size = 0;
        for (n, m) in wanted.iter().enumerate() {
            let line = m.show(full);
            size += line.len();
            if size > 7000 {
                out.push_str(&format!("\n  … {} more of {} members: ask with members=<regex>", wanted.len() - n, wanted.len()));
                break;
            }
            out.push_str(&format!("\n  {line}"));
        }
        if wanted.is_empty() && members.is_some() {
            out.push_str(&format!("\n  none of its {} own members match; its bases may have it: ask for Type::Member", all.len()));
        }
        out
    }

    /// A member by name, looked for in the type and then in its bases.
    fn one_member(&self, place: &Place, member: &str, body: bool) -> Result<String> {
        let mut queue = vec![place.clone()];
        let mut seen = Vec::new();
        while let Some(at) = queue.pop() {
            if seen.contains(&at.name) || seen.len() > 24 { continue; }
            seen.push(at.name.clone());
            let text = std::fs::read_to_string(&at.file).unwrap_or_default();
            let (head, inside) = declaration(&text, at.at);
            if let Some((from, inside)) = inside {
                let members = read_members(inside, line_of(&text, from), default_access(head));
                let hits: Vec<&Member> = members.iter().filter(|m| m.named().eq_ignore_ascii_case(member)).collect();
                if !hits.is_empty() {
                    let from = if at.name == place.name { String::new() } else { format!(" (inherited from {})", at.name) };
                    let mut out = format!("{}::{}{from}  {}", place.name, hits[0].named(), self.heading(&Place { line: hits[0].line, ..at.clone() }));
                    for m in &hits { out.push_str(&format!("\n  {}", m.show(true))); }
                    if body { out.push_str(&self.body(&at, hits[0].named())); }
                    return Ok(out);
                }
            }
            let mut bases = bases(head);
            bases.reverse();
            for base in bases {
                if let Some(next) = self.find(&base).into_iter().next() { queue.push(next); }
            }
        }
        // A near name is most often what was meant.
        let text = std::fs::read_to_string(&place.file).unwrap_or_default();
        let (head, inside) = declaration(&text, place.at);
        let low = member.to_lowercase();
        let near: Vec<String> = inside.map(|(_, t)| read_members(t, 0, default_access(head))).unwrap_or_default().iter()
            .map(|m| m.named().to_string()).filter(|n| !n.is_empty() && (n.to_lowercase().contains(&low) || low.contains(&n.to_lowercase()) && n.len() > 4)).take(8).collect();
        bail!("{} and its bases ({}) have no {member}{}", place.name, seen[1..].join(", "), if near.is_empty() { String::new() } else { format!(". Near: {}", near.join(", ")) })
    }

    /// A function or property known only by its name: every type that declares it.
    fn anywhere(&self, name: &str, body: bool) -> Result<String> {
        let types = Regex::new(r"(?m)^[ \t]*(?:class|struct)\s+(?:[A-Z][A-Z0-9_]*(?:\([^)\n]*\))?\s+)*([A-Za-z_]\w*)\b[^;{]*\{").unwrap();
        let mut hits: Vec<(bool, usize, String)> = Vec::new();
        for (file, text) in self.holding(name) {
            for found in types.captures_iter(&text) {
                let at = found.get(0).unwrap().start();
                let (head, inside) = declaration(&text, at);
                let Some((from, inside)) = inside.filter(|(_, t)| t.contains(name)) else { continue };
                for m in read_members(inside, line_of(&text, from), default_access(head)).iter().filter(|m| m.named() == name) {
                    let place = Place { file: file.clone(), at, line: m.line, name: found[1].to_string(), minor: false };
                    let marked = m.marks.iter().any(|s| s.starts_with('U'));
                    let body = if body { self.body(&place, name) } else { String::new() };
                    hits.push((is_private(&file) || m.access == "private", if marked { 0 } else { 1 }, format!("{}::{name}  {}\n  {}{body}", found[1].trim(), self.heading(&place), m.show(false))));
                }
            }
        }
        if hits.is_empty() {
            bail!("nothing called {name} is declared in this engine's or project's headers");
        }
        hits.sort();
        let more = hits.len().saturating_sub(8);
        let mut out = hits.into_iter().take(8).map(|h| h.2).collect::<Vec<_>>().join("\n");
        if more > 0 { out.push_str(&format!("\n… and {more} more; ask for Type::{name}")); }
        Ok(clip(&out, 12_000))
    }

    /// A function's definition, from the sources of its module.
    fn body(&self, place: &Place, member: &str) -> String {
        let Some(module) = place.file.ancestors().skip(1).find(|dir| {
            std::fs::read_dir(dir).into_iter().flatten().flatten().any(|e| e.file_name().to_string_lossy().ends_with(".Build.cs"))
        }) else { return String::new() };
        let mut sources = Vec::new();
        for ext in ["cpp", "inl", "h"] { walk(module, ext, &mut sources); }
        let re = Regex::new(&format!(r"(?m)^[^\n;]*\b{}\s*::\s*{}(?:_Implementation)?\s*\([^;{{]*\{{", regex::escape(&place.name), regex::escape(member))).unwrap();
        let mut out = String::new();
        for (file, text) in holding(&sources, member) {
            for m in re.find_iter(&text) {
                let end = balanced(&text, m.end() - 1).unwrap_or(text.len());
                let first = line_of(&text, m.start());
                let lines: Vec<&str> = text[m.start()..end].lines().collect();
                out.push_str(&format!("\n--- {}:{first}\n{}", self.short(&file), lines[..lines.len().min(160)].join("\n").replace('\t', "  ")));
                if lines.len() > 160 { out.push_str(&format!("\n… {} more lines", lines.len() - 160)); }
            }
        }
        if out.is_empty() { "\n  (no body found in its module: inline in the header, or generated)".into() } else { out }
    }
}

#[derive(Default, Debug)]
pub struct Needs {
    pub include: Option<String>,
    pub module: Option<String>,
    pub plugin: Option<String>,
    pub plugin_on: bool,
}

impl Member {
    /// The declared name: what stands before the parameter list, the initializer or the end.
    fn named(&self) -> &str {
        let text = &self.text;
        let end = text.find(['(', '=', '{', ';', '[', ':']).unwrap_or(text.len());
        // `Type::Nested Name`: a double colon is part of a type, not the end.
        let end = if text[end..].starts_with("::") { text.find(['(', '=', '{', ';', '[']).unwrap_or(text.len()) } else { end };
        let head = text[..end].trim_end();
        let start = head.rfind(|c: char| !(c.is_alphanumeric() || c == '_' || c == '~')).map_or(0, |i| i + 1);
        &head[start..]
    }

    fn show(&self, full: bool) -> String {
        // Compiled once: a class has hundreds of members to show.
        static NOISE: LazyLock<Vec<Regex>> = LazyLock::new(|| [r#",?\s*\bCategory\s*=\s*(?:"[^"]*"|[\w|]+)"#, r#",?\s*meta\s*=\s*\((?:[^()"]|"[^"]*"|\([^()]*\))*\)"#, r#",?\s*DisplayName\s*=\s*"[^"]*""#].iter().map(|r| Regex::new(r).unwrap()).collect());
        static API: LazyLock<Regex> = LazyLock::new(|| Regex::new(r"\b(?:UE|[A-Z][A-Z0-9]*)_API ").unwrap());
        let mut marks = self.marks.join(" ");
        if !full {
            for noise in NOISE.iter() {
                marks = noise.replace_all(&marks, "").into_owned();
            }
            marks = marks.replace("(, ", "(").replace("UPROPERTY()", "UPROPERTY").replace("UFUNCTION()", "UFUNCTION");
        }
        let mut out = String::new();
        if self.access != "public" { out.push_str(self.access); out.push(' '); }
        if !marks.is_empty() { out.push_str(&marks); out.push(' '); }
        out.push_str(&API.replace_all(&self.text, ""));
        if !self.doc.is_empty() { out.push_str(&format!("  // {}", clip(&self.doc, if full { 500 } else { 70 }))); }
        out
    }
}

fn default_access(head: &str) -> &'static str {
    if head.trim_start().starts_with("class") || head.contains(" class ") { "private" } else { "public" }
}

/// The members of a class body. Read as text: macros, preprocessor lines and inline bodies are
/// skipped or kept whole, never understood.
fn read_members(body: &str, first_line: usize, access: &'static str) -> Vec<Member> {
    let mut out = Vec::new();
    let (mut access, mut doc, mut marks) = (access, String::new(), Vec::new());
    let bytes = body.as_bytes();
    let mut i = 0;
    while i < bytes.len() {
        let rest = &body[i..];
        let c = bytes[i];
        if c.is_ascii_whitespace() || c == b';' { i += 1; continue; }
        if rest.starts_with("//") {
            let end = rest.find('\n').unwrap_or(rest.len());
            let said = rest[..end].trim_start_matches('/').trim().trim_start_matches('<').trim();
            if !said.starts_with("~") { if !doc.is_empty() { doc.push(' '); } doc.push_str(said); }
            i += end;
            continue;
        }
        if rest.starts_with("/*") {
            let end = rest.find("*/").map_or(rest.len(), |e| e + 2);
            doc = comment(&rest[..end]);
            i += end;
            continue;
        }
        if c == b'#' {
            let mut end = 0;
            loop {
                let line = rest[end..].find('\n').map_or(rest.len(), |e| end + e + 1);
                let more = rest[end..line].trim_end().ends_with('\\');
                end = line;
                if !more || end >= rest.len() { break; }
            }
            i += end;
            continue;
        }
        let word: usize = rest.bytes().take_while(|b| b.is_ascii_alphanumeric() || *b == b'_').count();
        let name = &rest[..word];
        let after = rest[word..].trim_start();
        if let Some(now) = ["public", "protected", "private"].into_iter().find(|a| *a == name) {
            if after.starts_with(':') && !after.starts_with("::") {
                access = now;
                doc.clear();
                i += rest.find(':').unwrap() + 1;
                continue;
            }
        }
        // A macro with arguments and no semicolon: UPROPERTY(...), GENERATED_BODY(), DECLARE_...(...).
        if word > 2 && name.bytes().all(|b| b.is_ascii_uppercase() || b.is_ascii_digit() || b == b'_') && after.starts_with('(') {
            let open = i + rest.find('(').unwrap();
            let end = balanced(body, open).unwrap_or(bytes.len());
            if matches!(name, "UPROPERTY" | "UFUNCTION" | "UDELEGATE" | "UE_DEPRECATED") {
                marks.push(one_line(&strip_comments(&body[i..end])));
            } else if matches!(name, "GENERATED_UCLASS_BODY" | "GENERATED_USTRUCT_BODY") {
                access = "public";
            } else if !name.contains("GENERATED") && !matches!(name, "UCLASS" | "USTRUCT" | "UENUM" | "UINTERFACE" | "UMETA") {
                doc.clear();
                marks.clear();
            }
            i = end;
            continue;
        }
        // One declaration, to its semicolon or past its inline body.
        let start = i;
        let mut end = bytes.len();
        let mut text_end = end;
        let mut j = i;
        while j < bytes.len() {
            match bytes[j] {
                b'(' | b'[' => { j = balanced(body, j).unwrap_or(bytes.len()); continue; }
                b'"' => { j = after_string(bytes, j); continue; }
                b'/' if body[j..].starts_with("//") => { j += body[j..].find('\n').unwrap_or(body.len() - j); continue; }
                b'/' if body[j..].starts_with("/*") => { j += body[j..].find("*/").map_or(body.len() - j, |e| e + 2); continue; }
                b';' => { end = j + 1; text_end = j; break; }
                b'{' => {
                    let close = balanced(body, j).unwrap_or(bytes.len());
                    let tail = body[close..].trim_start();
                    let said = &body[start..j];
                    text_end = j;
                    end = close;
                    if tail.starts_with(';') {
                        end = close + body[close..].find(';').unwrap() + 1;
                    } else if !said.contains('(') && !said.trim_start().starts_with("enum") {
                        // `int32 A{1}, B{2};`
                        j = close;
                        continue;
                    }
                    break;
                }
                _ => j += 1,
            }
        }
        // A comment behind the semicolon on the same line belongs to this member.
        let line_end = body[end.min(body.len())..].find('\n').map_or(body.len(), |e| end + e);
        if let Some(note) = body.get(end..line_end).and_then(|t| t.trim().strip_prefix("//")) {
            if doc.is_empty() { doc = note.trim_start_matches(['/', '<']).trim().to_string(); }
            end = line_end;
        }
        let text = one_line(&strip_comments(&body[start..text_end]));
        if !text.is_empty() && !text.starts_with("friend ") && !text.starts_with("class ") && !text.starts_with('}') {
            out.push(Member { access, doc: std::mem::take(&mut doc), marks: std::mem::take(&mut marks), text, line: first_line + body[..start].matches('\n').count() });
        }
        doc.clear();
        marks.clear();
        i = end.max(start + 1);
        while !body.is_char_boundary(i) { i += 1; }
    }
    out
}

/// The declaration that starts at `at`: its head, and where its braces' inside starts with the text.
fn declaration(text: &str, at: usize) -> (&str, Option<(usize, &str)>) {
    let rest = &text[at..];
    if MINOR.iter().any(|s| rest.starts_with(s)) {
        let end = match rest.as_bytes()[0] {
            b'#' => rest.find('\n'),
            b'D' => rest.find('(').and_then(|open| balanced(rest, open)),
            _ => rest.find(';'),
        }.unwrap_or(rest.len());
        return (&rest[..end], None);
    }
    let Some(open) = rest.find('{') else { return (rest.lines().next().unwrap_or(""), None) };
    let end = balanced(text, at + open).unwrap_or(text.len());
    (&rest[..open], Some((at + open + 1, &text[at + open + 1..end.max(at + open + 2) - 1])))
}

fn bases(head: &str) -> Vec<String> {
    // The list starts at a single colon.
    let Some(at) = head.char_indices().find(|(i, c)| *c == ':' && !head[i + 1..].starts_with(':') && !head[..*i].ends_with(':')).map(|(i, _)| i) else { return Vec::new() };
    head[at + 1..].split(',').filter_map(|part| {
        let name = part.split('<').next()?.split_whitespace().rfind(|w| !matches!(*w, "public" | "protected" | "private" | "virtual"))?;
        name.chars().all(|c| c.is_alphanumeric() || c == '_').then(|| name.to_string())
    }).collect()
}

/// The comment right before a type's UCLASS(...) or its keyword.
fn doc_before(text: &str, at: usize) -> String {
    let mut head = text[..at].trim_end();
    if head.ends_with(')') {
        if let Some(open) = ["UCLASS(", "USTRUCT(", "UENUM(", "UINTERFACE("].iter().filter_map(|m| head.rfind(m)).max() {
            head = head[..open].trim_end();
        }
    }
    if head.ends_with("*/") {
        return head.rfind("/*").map(|from| clip(&comment(&head[from..]), 400)).unwrap_or_default();
    }
    let lines: Vec<&str> = head.lines().rev().take_while(|l| l.trim_start().starts_with("//")).collect();
    clip(&lines.iter().rev().map(|l| l.trim().trim_start_matches('/').trim()).collect::<Vec<_>>().join(" "), 400)
}

fn comment(text: &str) -> String {
    one_line(&text.trim_start_matches("/*").trim_end_matches("*/").lines().map(|l| l.trim().trim_start_matches('*').trim()).collect::<Vec<_>>().join(" ")).trim_start_matches('*').trim().to_string()
}

fn one_line(text: &str) -> String {
    text.split_whitespace().collect::<Vec<_>>().join(" ")
}

fn clip(text: &str, max: usize) -> String {
    if text.len() <= max { return text.to_string(); }
    let end = (0..=max).rev().find(|i| text.is_char_boundary(*i)).unwrap_or(0);
    format!("{}…", &text[..end])
}

fn strip_comments(text: &str) -> String {
    static COMMENT: LazyLock<Regex> = LazyLock::new(|| Regex::new(r"(?s)/\*.*?\*/|//[^\n]*").unwrap());
    COMMENT.replace_all(text, " ").into_owned()
}

fn after_string(bytes: &[u8], at: usize) -> usize {
    let mut i = at + 1;
    while i < bytes.len() && bytes[i] != b'"' && bytes[i] != b'\n' { i += if bytes[i] == b'\\' { 2 } else { 1 }; }
    (i + 1).min(bytes.len())
}

/// The offset past the bracket that closes the one at `open`, over strings and comments.
fn balanced(text: &str, open: usize) -> Option<usize> {
    let bytes = text.as_bytes();
    let mut depth = 0usize;
    let mut i = open;
    while i < bytes.len() {
        match bytes[i] {
            b'(' | b'[' | b'{' => depth += 1,
            b')' | b']' | b'}' => {
                depth = depth.saturating_sub(1);
                if depth == 0 { return Some(i + 1); }
            }
            b'"' => { i = after_string(bytes, i); continue; }
            b'\'' if bytes.get(i + 2) == Some(&b'\'') => i += 2,
            b'/' if bytes.get(i + 1) == Some(&b'/') => { i += bytes[i..].iter().position(|b| *b == b'\n')?; continue; }
            b'/' if bytes.get(i + 1) == Some(&b'*') => { i += text.get(i..)?.find("*/")? + 2; continue; }
            _ => {}
        }
        i += 1;
    }
    None
}

fn line_of(text: &str, at: usize) -> usize {
    text.as_bytes()[..at.min(text.len())].iter().filter(|b| **b == b'\n').count() + 1
}

fn is_private(file: &Path) -> bool {
    file.components().any(|c| c.as_os_str() == "Private")
}

fn folders(dir: &Path) -> Vec<PathBuf> {
    std::fs::read_dir(dir).into_iter().flatten().flatten().map(|e| e.path()).filter(|p| p.is_dir() && !skipped(p)).collect()
}

fn skipped(dir: &Path) -> bool {
    dir.file_name().is_some_and(|n| SKIP.iter().any(|s| n == *s))
}

fn walk(dir: &Path, ext: &str, out: &mut Vec<PathBuf>) {
    for entry in std::fs::read_dir(dir).into_iter().flatten().flatten() {
        let Ok(kind) = entry.file_type() else { continue };
        let path = entry.path();
        if kind.is_dir() {
            if !skipped(&path) { walk(&path, ext, out); }
        } else if path.extension().is_some_and(|e| e == ext) {
            out.push(path);
        }
    }
}

/// Every item once, over as many threads as the machine has.
fn spread<T: Sync>(items: &[T], each: impl Fn(&T) + Sync) {
    let next = std::sync::atomic::AtomicUsize::new(0);
    std::thread::scope(|scope| {
        for _ in 0..std::thread::available_parallelism().map_or(4, |n| n.get()).min(32) {
            scope.spawn(|| while let Some(item) = items.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) { each(item) });
        }
    });
}

fn holding(files: &[PathBuf], word: &str) -> Vec<(PathBuf, String)> {
    let Ok(re) = regex::bytes::Regex::new(&format!(r"\b{}\b", regex::escape(word))) else { return Vec::new() };
    let found = Mutex::new(Vec::new());
    let chunks: Vec<&[PathBuf]> = files.chunks(128).collect();
    spread(&chunks, |chunk| {
        let mut buffer = Vec::new();
        for file in chunk.iter() {
            buffer.clear();
            let Ok(mut open) = std::fs::File::open(file) else { continue };
            if std::io::Read::read_to_end(&mut open, &mut buffer).is_ok() && re.is_match(&buffer) {
                found.lock().unwrap().push((file.clone(), String::from_utf8_lossy(&buffer).replace("\r\n", "\n")));
            }
        }
    });
    let mut found = found.into_inner().unwrap();
    found.sort();
    found
}

#[cfg(test)]
mod tests {
    use super::*;

    const HEADER: &str = r#"
#pragma once
class AActor;
/**
 * A thing that walks.
 * It walks well.
 */
UCLASS(config=Game, meta=(BlueprintSpawnableComponent))
class GAME_API AWalker : public APawn, public IWalks
{
	GENERATED_BODY()
	int32 Hidden;
public:
	/** How fast, in cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Walk|Speed", meta=(ClampMin="0", DisplayName="Speed (cm/s)"))
	float MaxSpeed = 600.f;

	UFUNCTION(BlueprintCallable, Category=Walk)
	virtual void Walk(const FVector& To, bool bRun = false) { Super::Walk(To); }
	TMap<FName, int32> Steps{};  // counted per foot
#if WITH_EDITOR
	virtual void PostEditChange() override;
#endif
	UE_DEPRECATED(5.9, "Use Walk")
	void Go();
protected:
	struct FStep { int32 A; };
	FStep* Last = nullptr;
};
UENUM(BlueprintType)
enum class EGait : uint8 { Walk UMETA(DisplayName="Walk"), Run, /* not yet */ Crawl = 5 };
"#;

    fn game() -> (tempfile::TempDir, Code) {
        let root = tempfile::tempdir().unwrap();
        let write = |path: &str, text: &str| {
            let path = root.path().join(path);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(path, text).unwrap();
        };
        write("ue/Engine/Source/Runtime/Engine/Classes/GameFramework/Pawn.h", "typedef TMap<FString, int32> FNamedArguments;\ntypedef void (*FOnStep)(int32 Foot);\nUCLASS()\nclass APawn : public AActor\n{\npublic:\n\tUFUNCTION()\n\tENGINE_API float GetBaseAimRotation() const;\n};\n");
        write("ue/Engine/Source/Runtime/Engine/Engine.Build.cs", "");
        write("ue/Engine/Plugins/Runtime/Walks/Walks.uplugin", "{\"EnabledByDefault\": false}");
        write("ue/Engine/Plugins/Runtime/Walks/Source/Walks/Walks.Build.cs", "");
        write("ue/Engine/Plugins/Runtime/Walks/Source/Walks/Public/Walks.h", "class IWalks\n{\npublic:\n\tvirtual bool IsWalking() const = 0;\n};\n");
        write("game/Source/Game/Game.Build.cs", "");
        write("game/Source/Game/Walker.h", HEADER);
        write("game/Source/Game/Walker.cpp", "void AWalker::Go()\n{\n\tif (true) { Walk({}); }\n}\nvoid AWalker::Other() {}\n");
        let code = Code::read(&root.path().join("ue"), &root.path().join("game"));
        (root, code)
    }

    #[test]
    fn a_type_is_told_with_what_it_takes_to_use_it() {
        let (_root, code) = game();
        let said = code.tell("Walker", None, false).unwrap();
        assert!(said.starts_with("class GAME_API AWalker : public APawn, public IWalks\n  Source/Game/Walker.h:9\n  #include \"Walker.h\" · Build.cs: \"Game\"\n  A thing that walks. It walks well."), "{said}");
        assert!(said.contains("UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=\"Walk|Speed\", meta=(ClampMin=\"0\", DisplayName=\"Speed (cm/s)\")) float MaxSpeed = 600.f  // How fast, in cm/s."), "{said}");
        assert!(said.contains("\n  UFUNCTION(BlueprintCallable, Category=Walk) virtual void Walk(const FVector& To, bool bRun = false)\n"), "{said}");
        assert!(said.contains("\n  TMap<FName, int32> Steps  // counted per foot") && !said.contains("PostEditChange"), "{said}");
        assert!(said.contains("\n  UE_DEPRECATED(5.9, \"Use Walk\") void Go()") && said.contains("\n  protected FStep* Last = nullptr") && !said.contains("Hidden"), "{said}");
        let some = code.tell("AWalker", Some(&Regex::new("(?i)speed").unwrap()), false).unwrap();
        assert!(some.contains("MaxSpeed") && !some.contains("PostEdit"), "{some}");
        assert!(code.tell("EGait", None, false).unwrap().ends_with("\n  Walk, Run, Crawl = 5"), "{}", code.tell("EGait", None, false).unwrap());
    }

    #[test]
    fn a_member_is_found_in_the_bases_and_by_its_name_alone() {
        let (_root, code) = game();
        let said = code.tell("AWalker::IsWalking", None, false).unwrap();
        assert!(said.starts_with("AWalker::IsWalking (inherited from IWalks)") && said.contains("plugin Walks (off by default"), "{said}");
        assert!(code.tell("AWalker.getbaseaimrotation", None, false).unwrap().contains("#include \"GameFramework/Pawn.h\" · Build.cs: \"Engine\""));
        let said = code.tell("Go", None, true).unwrap();
        assert!(said.starts_with("AWalker::Go") && said.contains("--- Source/Game/Walker.cpp:1\nvoid AWalker::Go()\n{\n  if (true) { Walk({}); }\n}") && !said.contains("Other"), "{said}");
        let error = code.tell("AWalker::Speed", None, false).unwrap_err().to_string();
        assert!(error.contains("Near: MaxSpeed"), "{error}");
        assert!(code.tell("FNamedArguments", None, false).unwrap().starts_with("typedef TMap<FString, int32> FNamedArguments\n  Engine/Source/Runtime/Engine/Classes/GameFramework/Pawn.h:1\n"));
        assert!(code.tell("FOnStep", None, false).unwrap().starts_with("typedef void (*FOnStep)(int32 Foot)\n"));
        assert!(code.tell("ANobody", None, false).is_err());
    }
}
