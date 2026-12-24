//! Parts: markup a design names once and places with one tag (V5.md, step 7).
//!
//! ```text
//! <part name=nav-row icon=file label="">
//!   <row h=32 pad="0 10" gap=8 items=center r=8>
//!     <icon icon={icon} size=16/><text size=13>{label}</text><slot/>
//!   </row>
//! </part>
//! <nav-row id=library icon=layers label=Library fill=$selected/>
//! ```
//!
//! A part's attributes besides `name` are what a use may say, each with what holds when the use
//! does not say it; `{icon}` in the part is then that value. Whatever else the use says is said
//! of the part's outermost node (its place, its size, a fill), and what the use holds goes where
//! `<slot/>` is. The nodes a use makes are plain nodes: nothing ties them to the part afterwards,
//! so changing a part changes only what is drawn with it from then on.
//!
//! A use with an `id` gives every node it makes an id that follows from it (`library.1`, or
//! `library-title` for one the part calls `title`), so the same use sent again changes those
//! nodes, as any tag with an id the design has does.

use super::markup::{self, El, Part, MAX_NESTING};
use super::{MAX_DESIGN_BYTES, MAX_NODES};
use std::collections::HashMap;
use std::rc::Rc;

/// The most parts a design keeps, and the most their markup comes to.
pub const MAX_PARTS: usize = 128;
pub const MAX_BYTES: usize = 128 * 1024;
/// How far a part may use parts that use parts.
const DEEPEST: usize = 12;
/// The most tags the parts of one markup place, and the bytes of what those tags say: twice what
/// a design holds, so parts that use parts many times over are refused, not followed out of
/// memory. A part that uses the next four times, twelve deep, is sixteen million tags.
const MOST_TAGS: usize = 2 * MAX_NODES;
const MOST_BYTES: usize = 2 * MAX_DESIGN_BYTES as usize;

/// Tags that are edits or pieces of markup, never a part's name.
const TAKEN: &[&str] = &["part", "slot", "color", "colors", "style", "del", "delete", "remove", "move", "copy", "br", "u", "s"];

/// A markup with its parts put in place.
#[derive(Debug, Default, PartialEq)]
pub struct Placed {
    pub els: Vec<El>,
    /// The parts this markup named, in order: each one's markup, or `None` for one taken away
    /// (a `<part name=…/>` that holds nothing).
    pub named: Vec<(String, Option<String>)>,
    pub warnings: Vec<String>,
}

struct Def {
    /// What a use may say, with what holds when it does not.
    params: Vec<(String, String)>,
    root: El,
}

struct Placer<'a> {
    stored: &'a dyn Fn(&str) -> Option<String>,
    /// Parts by name as found so far; `None` for a name that is no part.
    defs: HashMap<String, Option<Rc<Def>>>,
    spent: Spent,
}

/// What the uses of parts have placed so far: tags, and the bytes they say and were read from.
#[derive(Default)]
struct Spent {
    tags: usize,
    bytes: usize,
}

fn attr<'a>(el: &'a El, name: &str) -> Option<&'a str> {
    el.attrs.iter().find(|(key, _)| key == name).map(|(_, value)| value.as_str())
}

/// The nodes a tag holds, words left aside.
fn held(el: &El) -> Vec<&El> {
    el.parts.iter().filter_map(|part| match part {
        Part::El(el) => Some(el),
        Part::Text(_) => None,
    }).collect()
}

/// A `<part>` tag as the part it names; `None` when it holds no node.
fn def(el: &El) -> Result<Option<Def>, String> {
    let name = attr(el, "name").unwrap_or_default();
    match held(el).as_slice() {
        [] => Ok(None),
        [root] => Ok(Some(Def {
            params: el.attrs.iter().filter(|(key, _)| !matches!(key.as_str(), "name" | "id")).cloned().collect(),
            root: (*root).clone(),
        })),
        more => Err(format!("line {}: part \"{name}\" holds {} nodes; put them in one frame, which a use then places", el.line, more.len())),
    }
}

/// A tag as markup again: what a design keeps of a part, and what `design.read` answers.
pub fn said(el: &El) -> String {
    let mut out = String::new();
    say(el, &mut out);
    out
}

fn say(el: &El, out: &mut String) {
    out.push('<');
    out.push_str(&el.tag);
    for (key, value) in &el.attrs {
        // Bare where it reads back as written: a word, a number, a colour, one `{name}`.
        let word = |text: &str| !text.is_empty() && text.chars().all(|c| c.is_ascii_alphanumeric() || "_#$.%:-".contains(c));
        let bare = word(value) || value.strip_prefix('{').and_then(|rest| rest.strip_suffix('}')).is_some_and(word);
        out.push_str(&format!(" {key}={}", if bare { value.clone() } else { markup::quoted(value) }));
    }
    // Blanks between nodes are how the markup was set out, not words; inside words they count.
    let words = markup::kind_of(&el.tag).is_some_and(|(kind, _)| markup::holds_words(kind));
    let parts: Vec<&Part> = el.parts.iter().filter(|part| words || !matches!(part, Part::Text(blank) if blank.trim().is_empty())).collect();
    if parts.is_empty() {
        out.push_str("/>");
        return;
    }
    out.push('>');
    for part in parts {
        match part {
            // A line break is written `\n`, so a backslash of the words is written so it is not one.
            Part::Text(words) => out.push_str(&words.replace('&', "&amp;").replace('<', "&lt;").replace('\\', "&#92;").replace('\n', "\\n")),
            Part::El(el) => say(el, out),
        }
    }
    out.push_str(&format!("</{}>", el.tag));
}

/// `els` with every use of a part replaced by the part's markup, and the `<part>` tags among
/// them taken out as `named`. `stored` answers the markup a design keeps for a name. `Err`
/// names the line of a part that cannot be one.
pub fn place(els: Vec<El>, stored: &dyn Fn(&str) -> Option<String>) -> Result<Placed, String> {
    let mut placer = Placer { stored, defs: HashMap::new(), spent: Spent::default() };
    let mut out = Placed::default();
    let mut rest = Vec::new();
    // Named first, wherever they stand: a part may be used above where it is written.
    for el in els {
        if el.tag != "part" {
            rest.push(el);
            continue;
        }
        let name = attr(&el, "name").unwrap_or_default().to_string();
        let fits = name.len() <= 64 && name.starts_with(|c: char| c.is_ascii_lowercase()) && name.chars().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '-' || c == '_');
        if !fits {
            return Err(format!("line {}: a part needs a name of small letters, digits, - and _, a letter first: <part name=nav-row>", el.line));
        }
        if markup::core(&name) || TAKEN.contains(&name.as_str()) {
            return Err(format!("line {}: a part cannot be named {name}: markup has a tag of that name", el.line));
        }
        if el.parts.iter().any(|part| matches!(part, Part::Text(words) if !words.trim().is_empty())) {
            out.warnings.push(format!("line {} <part>: words outside the part's node were left out", el.line));
        }
        let def = def(&el)?;
        out.named.retain(|(named, _)| *named != name);
        out.named.push((name.clone(), def.is_some().then(|| said(&el))));
        placer.defs.insert(name, def.map(Rc::new));
    }
    for el in rest {
        out.els.push(placer.el(el, 0, 1)?);
    }
    out.els = super::widgets::expand(std::mem::take(&mut out.els), &mut out.warnings);
    Ok(out)
}

impl Placer<'_> {
    fn find(&mut self, tag: &str) -> Option<Rc<Def>> {
        if markup::core(tag) || TAKEN.contains(&tag) {
            return None;
        }
        if let Some(found) = self.defs.get(tag) {
            return found.clone();
        }
        let found = (self.stored)(tag).and_then(|src| {
            let part = markup::read(&src, false).els.into_iter().find(|el| el.tag == "part")?;
            def(&part).ok().flatten().map(Rc::new)
        });
        self.defs.insert(tag.to_string(), found.clone());
        found
    }

    /// `el` with the parts it uses placed: `depth` uses of parts inside one another, at `level`
    /// of the markup's nesting (an outermost tag is at 1).
    fn el(&mut self, mut el: El, depth: usize, level: usize) -> Result<El, String> {
        if el.tag == "part" {
            return Err(format!("line {}: a part is named beside the nodes, not inside one", el.line));
        }
        if let Some(def) = self.find(&el.tag) {
            if depth >= DEEPEST {
                return Err(format!("line {}: part <{}> is used inside itself", el.line, el.tag));
            }
            let line = el.line;
            let placed = used(el, &def, &mut self.spent);
            if self.spent.tags > MOST_TAGS || self.spent.bytes > MOST_BYTES {
                return Err(format!("line {line}: the parts this markup uses come to more than {MOST_TAGS} tags or {} KiB once placed; use fewer, or parts that use fewer parts", MOST_BYTES / 1024));
            }
            return self.el(placed, depth + 1, level);
        }
        // Read markup nests no deeper than this; a part placed inside parts can.
        if level > MAX_NESTING {
            return Err(format!("line {}: the parts placed here nest <{}> more than {MAX_NESTING} deep", el.line, el.tag));
        }
        // A model's solids are its own: a part the design calls `box` is not one of them.
        let model = el.tag == "model";
        let mut parts = Vec::with_capacity(el.parts.len());
        for part in std::mem::take(&mut el.parts) {
            parts.push(match part {
                Part::El(inside) if model && super::solids::solid(&inside) => Part::El(inside),
                Part::El(inside) => Part::El(self.el(inside, depth, level + 1)?),
                words => words,
            });
        }
        el.parts = parts;
        Ok(el)
    }
}

/// What one use fills a part with.
struct Fill<'a> {
    /// What stands for each `{name}`, by the name.
    args: HashMap<&'a str, &'a str>,
    /// The use's id, which the ids inside follow from.
    id: Option<&'a str>,
    line: u32,
    /// The nodes made so far, the outermost aside.
    made: u32,
    /// What the use holds, until a `<slot/>` takes it.
    slot: Option<Vec<Part>>,
    spent: &'a mut Spent,
}

impl Fill<'_> {
    /// Each `{name}` in `text` as what stands for it, in one pass: what is put in is not read
    /// again, so a value that says `{name}` many times over stays as it is said. The bytes read
    /// or made, whichever is more, are counted; what would take them past [`MOST_BYTES`] is
    /// left as it was, and the use refused. Put in words (`said`), a value's written `\n` breaks
    /// the line, as it would written there.
    fn words(&mut self, text: &mut String, said: bool) {
        let had = text.len();
        if !self.args.is_empty() && text.contains('{') {
            let mut out = String::with_capacity(had);
            let mut rest = text.as_str();
            while let Some(close) = rest.find('}') {
                let Some(open) = rest[..close].rfind('{') else {
                    out.push_str(&rest[..=close]);
                    rest = &rest[close + 1..];
                    continue;
                };
                out.push_str(&rest[..open]);
                let value = self.args.get(&rest[open + 1..close]).copied().unwrap_or(&rest[open..=close]);
                if self.spent.bytes.saturating_add(out.len() + value.len()) > MOST_BYTES {
                    self.spent.bytes = usize::MAX;
                    return;
                }
                match said && value.contains("\\n") {
                    true => out.push_str(&value.replace("\\n", "\n")),
                    false => out.push_str(value),
                }
                rest = &rest[close + 1..];
            }
            out.push_str(rest);
            *text = out;
        }
        self.spent.bytes = self.spent.bytes.saturating_add(had.max(text.len()));
    }

    /// `el` filled in. `outermost` is the part's own node; `run` a tag inside words, which is
    /// no node and takes no id.
    fn el(&mut self, el: &mut El, outermost: bool, run: bool) {
        el.line = self.line;
        self.spent.tags += 1;
        self.spent.bytes = self.spent.bytes.saturating_add(el.tag.len() + el.attrs.iter().map(|(key, _)| key.len()).sum::<usize>());
        for (_, value) in &mut el.attrs {
            self.words(value, false);
        }
        if !outermost && !run {
            self.made += 1;
            let own = el.attrs.iter().position(|(key, _)| key == "id");
            match (self.id, own) {
                (Some(id), Some(at)) => el.attrs[at].1 = format!("{id}-{}", el.attrs[at].1),
                (Some(id), None) => el.attrs.insert(0, ("id".to_string(), format!("{id}.{}", self.made))),
                (None, Some(at)) => drop(el.attrs.remove(at)),
                (None, None) => {}
            }
        }
        let run = run || markup::kind_of(&el.tag).is_some_and(|(kind, _)| markup::holds_words(kind));
        let mut parts = Vec::with_capacity(el.parts.len());
        for part in std::mem::take(&mut el.parts) {
            match part {
                Part::Text(mut words) => {
                    self.words(&mut words, true);
                    parts.push(Part::Text(words));
                }
                Part::El(inside) if inside.tag == "slot" => parts.extend(self.slot.take().unwrap_or_default()),
                Part::El(mut inside) => {
                    // `if={icon}`: a node the use says nothing for is not there.
                    if let Some(at) = inside.attrs.iter().position(|(key, _)| key == "if") {
                        let mut asked = inside.attrs.remove(at).1;
                        self.words(&mut asked, false);
                        if asked.trim().is_empty() {
                            continue;
                        }
                    }
                    self.el(&mut inside, false, run);
                    parts.push(Part::El(inside));
                }
            }
        }
        el.parts = parts;
    }
}

/// The part's markup as this use places it, counted in `spent`.
fn used(mut by: El, def: &Def, spent: &mut Spent) -> El {
    let slot = std::mem::take(&mut by.parts);
    let mut args = HashMap::with_capacity(def.params.len());
    for (name, default) in &def.params {
        args.entry(name.as_str()).or_insert_with(|| attr(&by, name).unwrap_or(default));
    }
    let mut fill = Fill { args, id: attr(&by, "id"), line: by.line, made: 0, slot: Some(slot), spent };
    let mut root = def.root.clone();
    fill.el(&mut root, true, false);
    // With no slot, what the use holds goes last in the part's node.
    root.parts.extend(fill.slot.take().unwrap_or_default());
    // What the use says beyond the part's own words is said of the outermost node.
    for (key, value) in by.attrs.iter().filter(|(key, _)| !def.params.iter().any(|(name, _)| name == key)) {
        let field = markup::field(key);
        match root.attrs.iter_mut().find(|(said, _)| markup::field(said) == field) {
            Some(said) => said.1 = value.clone(),
            None => root.attrs.push((key.clone(), value.clone())),
        }
    }
    root
}

#[cfg(test)]
mod tests {
    use super::*;

    const ROW: &str = r##"<part name=nav-row icon=file label="" tone=#9A9A9A>
  <row h=32 pad="0 10" gap=8 items=center r=8>
    <icon icon={icon} size=16 stroke={tone}/><text id=label size=13>{label} <b>new</b></text><slot/>
  </row>
</part>"##;

    fn placed(src: &str, stored: &[(&str, &str)]) -> Result<Placed, String> {
        place(markup::read(src, false).els, &|name| stored.iter().find(|(named, _)| *named == name).map(|(_, src)| src.to_string()))
    }

    fn text(placed: &Placed) -> String {
        placed.els.iter().map(said).collect::<Vec<_>>().join("\n")
    }

    #[test]
    fn a_use_is_the_parts_markup_with_what_it_says_filled_in() {
        let out = placed(&format!("{ROW}<col id=side><nav-row icon=layers label=Library/><nav-row id=home label=Home fill=#222 h=40><text>3</text></nav-row></col>"), &[]).unwrap();
        assert_eq!(text(&out), concat!(
            "<col id=side>",
            // No id on the use: the ones inside are left to be made up.
            r##"<row h=32 pad="0 10" gap=8 items=center r=8><icon icon=layers size=16 stroke=#9A9A9A/><text size=13>Library <b>new</b></text></row>"##,
            // An id: every node follows from it, a tag inside words is no node, what the use
            // says of itself is said of the row, and what it holds stands where the slot is.
            r##"<row h=40 pad="0 10" gap=8 items=center r=8 id=home fill=#222><icon id=home.1 icon=file size=16 stroke=#9A9A9A/><text id=home-label size=13>Home <b>new</b></text><text>3</text></row>"##,
            "</col>",
        ));
        assert_eq!(out.named.len(), 1);
        assert_eq!(out.named[0].0, "nav-row");
        // What is kept of a part reads back as the same part.
        let kept = out.named[0].1.clone().unwrap();
        let again = placed("<nav-row label=Home/>", &[("nav-row", &kept)]).unwrap();
        assert_eq!(text(&again), r##"<row h=32 pad="0 10" gap=8 items=center r=8><icon icon=file size=16 stroke=#9A9A9A/><text size=13>Home <b>new</b></text></row>"##);
        assert!(again.named.is_empty());
    }

    #[test]
    fn a_line_break_and_a_backslash_are_kept_through_a_part() {
        // Kept, a part's words read back as written; a value's `\n` put in words breaks the line.
        let out = placed("<part name=tip label=\"\"><col><text>C:&#92;new\\n{label}</text></col></part><tip label=\"A\\nB\"/>", &[]).unwrap();
        let text = |els: &[El]| match &els[0].parts[0] { Part::El(el) => el.parts.clone(), _ => unreachable!() };
        assert_eq!(text(&out.els), [Part::Text("C:\\new\nA\nB".into())]);
        let kept = out.named[0].1.clone().unwrap();
        assert!(kept.contains("C:&#92;new\\n{label}"), "{kept}");
        let again = placed("<tip label=x/>", &[("tip", &kept)]).unwrap();
        assert_eq!(text(&again.els), [Part::Text("C:\\new\nx".into())]);
    }

    #[test]
    fn parts_use_parts_and_one_named_here_stands_before_the_one_kept() {
        let kept = [("nav-row", ROW), ("chip", "<part name=chip><rect w=8 h=8/></part>")];
        let out = placed(r##"<side id=s/>
<part name=side><col w=240><nav-row label=Home/><chip id=dot/></col></part>
<part name=chip><ellipse w=6 h=6/></part>"##, &kept).unwrap();
        assert_eq!(text(&out), r##"<col w=240 id=s><row h=32 pad="0 10" gap=8 items=center r=8 id=s.1><icon id=s.1.1 icon=file size=16 stroke=#9A9A9A/><text id=s.1-label size=13>Home <b>new</b></text></row><ellipse w=6 h=6 id=s-dot/></col>"##);
        assert_eq!(out.named.iter().map(|(name, _)| name.as_str()).collect::<Vec<_>>(), ["side", "chip"]);
        // One that holds nothing is taken away, and is no tag from then on.
        let gone = placed("<part name=chip/>", &kept).unwrap();
        assert_eq!(gone.named, [("chip".to_string(), None)]);
        assert_eq!(text(&placed("<part name=chip/><chip/>", &kept).unwrap()), "<chip/>");
        // A name markup takes for a kind when no part has it is free for a part.
        assert_eq!(text(&placed("<part name=button><row r=8/></part><button h=40/>", &[]).unwrap()), "<row r=8 h=40/>");
    }

    #[test]
    fn a_part_that_cannot_be_one_is_refused_by_its_line() {
        for (src, why) in [
            ("<frame/>\n<part name=row><rect/></part>", "line 2: a part cannot be named row"),
            ("<part><rect/></part>", "line 1: a part needs a name"),
            ("<part name=Two-Up><rect/></part>", "line 1: a part needs a name"),
            ("<part name=pair><rect/><rect/></part>", "line 1: part \"pair\" holds 2 nodes"),
            ("<frame>\n<part name=x><rect/></part></frame>", "line 2: a part is named beside the nodes"),
            ("<part name=loop><col><loop/></col></part>\n\n<loop/>", "line 3: part <loop> is used inside itself"),
        ] {
            let refused = placed(src, &[]).unwrap_err();
            assert!(refused.starts_with(why), "{src}: {refused}");
        }
    }

    #[test]
    fn parts_that_use_parts_many_times_over_are_refused_not_followed() {
        // Twelve parts, each four uses of the next: sixteen million rects from one tag.
        let mut src: String = (1..12).map(|n| format!("<part name=p{n}><frame>{}</frame></part>", format!("<p{}/>", n + 1).repeat(4))).collect();
        src.push_str("<part name=p12><frame><rect/><rect/><rect/><rect/></frame></part>\n<p1/>");
        let refused = placed(&src, &[]).unwrap_err();
        assert!(refused.starts_with("line 2: the parts this markup uses come to more than 10000 tags"), "{refused}");
        // A value that says another's name is put in as it is said, and not read again: read
        // again, each of a few such values a thousand times over was a thousand times the last.
        let (a, b) = ("{b}".repeat(1000), "{c}".repeat(1000));
        let out = placed(&format!("<part name=x a=\"\" b=\"\" c=\"\"><text>{{a}} {{b}}</text></part><x a=\"{a}\" b=\"{b}\" c=\"{}\"/>", "{a}".repeat(1000)), &[]).unwrap();
        assert_eq!(text(&out), format!("<text>{a} {b}</text>"));
        // What a use would make past what parts may place is refused.
        let refused = placed(&format!("<part name=y a=\"\"><text>{}</text></part><y a=\"{}\"/>", "{a}".repeat(1000), "x".repeat(4096)), &[]).unwrap_err();
        assert!(refused.contains("KiB once placed"), "{refused}");
        // And parts that nest what they place past any design's depth.
        let deep = format!("<part name=d><frame>{}<slot/>{}</frame></part>", "<frame>".repeat(40), "</frame>".repeat(40));
        let refused = placed(&format!("{deep}<d><d><d/></d></d>"), &[]).unwrap_err();
        assert!(refused.contains(&format!("more than {MAX_NESTING} deep")), "{refused}");
    }
}
