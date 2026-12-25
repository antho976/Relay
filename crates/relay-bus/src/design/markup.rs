//! A design written as markup: nested tags in place of a list of JSON edits (V5.md, step 7).
//!
//! ```text
//! <col id=login name="Log in" w=390 h=844 fill=#fff gap=16 pad="72 24 32">
//!   <text size=30 weight=700>Welcome back</text>
//!   <row w=fill h=52 r=12 fill=#141414 justify=center items=center color=#fff>Continue</row>
//! </col>
//! ```
//!
//! Nesting says the parent, the tag says the kind, and a mockup's usual choices are the defaults
//! (a frame inside another has no fill; a laid-out frame hugs what it holds), which is where
//! most of an edit list's bytes went (V5-BASELINE, section 7). The names agents reach for from
//! CSS and other tools are taken as written, where an edit list refused them: `hints`' tables,
//! read here as synonyms. [`read`] turns the text into tags, forgiving what a model gets wrong
//! and stopping cleanly where a text still being written stops; [`edits`] turns the tags into
//! `design.apply`'s edits, so one set of rules holds for both ways of writing a design.

use super::hints::{bad_value, field_hint, field_of as named_first, value_hint, KIND_HINTS};
use super::read::probe;
use super::{canonical_key, css, field_kinds, looks, solids, takes, widgets, Node, NodeKind, MAX_DEPTH};
use serde_json::{json, Map, Value};
use std::collections::{HashMap, HashSet};

/// One tag as written.
#[derive(Debug, Clone, PartialEq)]
pub struct El {
    pub tag: String,
    /// In the order written; a bare name (`clip`) has the value `true`.
    pub attrs: Vec<(String, String)>,
    pub parts: Vec<Part>,
    pub line: u32,
    /// Not closed where the text stopped: a markup still being written.
    pub open: bool,
}

/// What a tag holds, in order: words, and the tags inside it.
#[derive(Debug, Clone, PartialEq)]
pub enum Part {
    Text(String),
    El(El),
}

/// A markup read: its outermost tags, and what was put right on the way.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Read {
    pub els: Vec<El>,
    pub warnings: Vec<String>,
}

/// How deep tags nest as read: a design's deepest node, its page written round it, and room for
/// runs of words inside it. A tag deeper than this is put beside the one at this depth, so
/// nothing that walks the tags afterwards goes deeper, however the markup nests.
pub const MAX_NESTING: usize = MAX_DEPTH + 8;

/// The tags of `src`. Nothing is refused here: a close that matches nothing is passed over, a
/// tag left open is closed where its parent closes, each with a warning. With `partial` the text
/// is one still being written: what is open at its end is marked `open`, without a warning, and
/// a tag cut off in the middle is left out. Tags nest at most [`MAX_NESTING`] deep.
pub fn read(src: &str, partial: bool) -> Read {
    let mut warnings = Vec::new();
    let mut stack = vec![El { tag: String::new(), attrs: Vec::new(), parts: Vec::new(), line: 1, open: false }];
    let (mut at, mut line) = (0, 1u32);
    // Tags put beside rather than inside, whose closes then close nothing.
    let (mut beside, mut deep) = (0usize, false);
    let lines = |text: &str| text.bytes().filter(|b| *b == b'\n').count() as u32;
    let close = |stack: &mut Vec<El>| {
        let el = stack.pop().expect("the root stays");
        stack.last_mut().expect("the root stays").parts.push(Part::El(el));
    };
    while at < src.len() {
        let rest = &src[at..];
        let tag = rest.starts_with('<') && rest[1..].starts_with(|c: char| c.is_ascii_alphabetic() || c == '/' || c == '!');
        if partial && rest == "<" {
            break;
        }
        if !tag {
            // Words up to the next tag; a `<` that starts none is a word.
            let first = rest.chars().next().map_or(1, char::len_utf8);
            let end = rest[first..].find('<').map_or(rest.len(), |i| i + first);
            line += lines(&rest[..end]);
            let words = words(&rest[..end]);
            let top = stack.last_mut().expect("the root stays");
            if let Some(Part::Text(text)) = top.parts.last_mut() {
                text.push_str(&words);
            } else {
                top.parts.push(Part::Text(words));
            }
            at += end;
            continue;
        }
        if rest.starts_with("<!--") {
            let Some(end) = rest.find("-->") else { break };
            line += lines(&rest[..end]);
            at += end + 3;
            continue;
        }
        let Some(end) = tag_end(rest) else {
            if !partial {
                warnings.push(format!("line {line}: a tag is never finished: {}", rest.chars().take(40).collect::<String>()));
            }
            break;
        };
        let (inner, written) = (&rest[1..end], line);
        line += lines(inner);
        at += end + 1;
        if let Some(name) = inner.strip_prefix('/') {
            let name = name.trim().to_ascii_lowercase();
            match stack.iter().rposition(|el| el.tag == name).filter(|at| *at > 0) {
                Some(found) => {
                    while stack.len() > found + 1 {
                        let left = stack.last().expect("above the one found");
                        warnings.push(format!("line {}: <{}> was not closed; closed at line {written}'s </{name}>", left.line, left.tag));
                        close(&mut stack);
                    }
                    close(&mut stack);
                }
                None if beside > 0 => beside -= 1,
                None => warnings.push(format!("line {written}: </{name}> closes nothing, and was passed over")),
            }
            continue;
        }
        let (inner, alone) = match inner.trim_end().strip_suffix('/') {
            Some(inner) => (inner, true),
            None => (inner, false),
        };
        let (tag, attrs) = attrs_of(inner);
        // A web page's void tags end where they start, unless a close of theirs comes before the next.
        let closes = |tag: &str| {
            let after = &src[at..];
            after.find(&format!("</{tag}>")).is_some_and(|end| after.find(&format!("<{tag}")).is_none_or(|next| end < next))
        };
        let alone = alone || tag == "br" || (widgets::void(&tag) && !closes(&tag));
        // The stack holds its root besides the open tags.
        if stack.len() > MAX_NESTING {
            if !std::mem::replace(&mut deep, true) {
                warnings.push(format!("line {written}: tags nest more than {MAX_NESTING} deep; <{tag}> and those after it at that depth were put beside, not inside"));
            }
            beside += usize::from(!alone);
            close(&mut stack);
        }
        stack.push(El { tag, attrs, parts: Vec::new(), line: written, open: false });
        if alone {
            close(&mut stack);
        }
    }
    while stack.len() > 1 {
        let left = stack.last_mut().expect("above the root");
        if partial {
            left.open = true;
        } else {
            warnings.push(format!("line {}: <{}> is never closed; closed at the end", left.line, left.tag));
        }
        close(&mut stack);
    }
    let els = stack.pop().expect("the root").parts.into_iter().filter_map(|part| match part {
        Part::El(el) => Some(el),
        Part::Text(text) => {
            if !text.trim().is_empty() && !partial {
                warnings.push(format!("words outside any tag were left out: {}", text.trim().chars().take(40).collect::<String>()));
            }
            None
        }
    }).collect();
    Read { els, warnings }
}

/// Where the tag that starts `rest` ends (its `>`), past quoted values and JSON ones. A quote or
/// a JSON value opens only where a value starts, right after `=`, as [`attrs_of`] reads them:
/// `name=Bob's` is a word with an apostrophe in it, not the start of a quote that runs on past
/// the tags after it. Inside a JSON value its strings are in double quotes, as `balanced` reads.
fn tag_end(rest: &str) -> Option<usize> {
    let (mut quote, mut depth, mut skip, mut value) = (None, 0u32, false, false);
    for (at, c) in rest.char_indices().skip(1) {
        if std::mem::take(&mut skip) {
            continue;
        }
        // A value starts after `=` and any blanks after it.
        let starts = value;
        value = quote.is_none() && (c == '=' || (starts && c.is_whitespace()));
        match (quote, c) {
            (Some(_), '\\') if depth > 0 => skip = true,
            (Some(open), c) if c == open => quote = None,
            (Some(_), _) => {}
            (None, '"') if starts || depth > 0 => quote = Some(c),
            (None, '\'') if starts && depth == 0 => quote = Some(c),
            (None, '{' | '[') if starts || depth > 0 => depth += 1,
            (None, '}' | ']') if depth > 0 => depth -= 1,
            (None, '>') if depth == 0 => return Some(at),
            _ => {}
        }
    }
    None
}

/// A tag's name and attributes from what stands between its `<` and `>`.
fn attrs_of(inner: &str) -> (String, Vec<(String, String)>) {
    let name_end = inner.find(char::is_whitespace).unwrap_or(inner.len());
    let (tag, mut rest) = (inner[..name_end].to_ascii_lowercase(), inner[name_end..].trim_start());
    let mut attrs = Vec::new();
    while !rest.is_empty() {
        let key_end = rest.find(|c: char| c == '=' || c.is_whitespace()).unwrap_or(rest.len());
        let key = &rest[..key_end];
        rest = rest[key_end..].trim_start();
        let Some(after) = rest.strip_prefix('=') else {
            if !key.is_empty() {
                attrs.push((key.to_string(), "true".to_string()));
            }
            continue;
        };
        let after = after.trim_start();
        let (value, used) = match after.chars().next() {
            Some(quote @ ('"' | '\'')) => match after[1..].find(quote) {
                Some(end) => (&after[1..end + 1], end + 2),
                None => (&after[1..], after.len()),
            },
            // A JSON value, bare or in JSX's braces: to its last bracket.
            Some('{' | '[') => {
                let end = balanced(after).unwrap_or_else(|| after.find(char::is_whitespace).unwrap_or(after.len()));
                (&after[..end], end)
            }
            _ => {
                let end = after.find(char::is_whitespace).unwrap_or(after.len());
                (&after[..end], end)
            }
        };
        if !key.is_empty() {
            attrs.push((key.to_string(), decode(value)));
        }
        rest = after[used..].trim_start();
    }
    (tag, attrs)
}

/// Where the JSON value that starts `text` ends, if its brackets close.
fn balanced(text: &str) -> Option<usize> {
    let (mut depth, mut quote, mut skip) = (0u32, false, false);
    for (at, c) in text.char_indices() {
        if std::mem::take(&mut skip) {
            continue;
        }
        match c {
            '\\' if quote => skip = true,
            '"' => quote = !quote,
            '{' | '[' if !quote => depth += 1,
            '}' | ']' if !quote => {
                depth = depth.saturating_sub(1);
                if depth == 0 {
                    return Some(at + 1);
                }
            }
            _ => {}
        }
    }
    None
}

/// Words as written between tags, as a web page reads them: a written `\n` (backslash, n) is a
/// line break, and a line break of the markup's own is one more blank. The `\n` are found before
/// `&#92;` and its kin are read, so a backslash written so before an `n` stays those two.
fn words(raw: &str) -> String {
    raw.split("\\n").map(|piece| decode(piece).replace('\n', " ")).collect::<Vec<_>>().join("\n")
}

/// `&lt;` and its kin as the characters they stand for.
fn decode(text: &str) -> String {
    if !text.contains('&') {
        return text.to_string();
    }
    let mut out = String::with_capacity(text.len());
    let mut rest = text;
    while let Some(at) = rest.find('&') {
        out.push_str(&rest[..at]);
        rest = &rest[at..];
        // By bytes: the tenth can fall inside a character (`&Aページ`).
        let end = rest.as_bytes()[..rest.len().min(10)].iter().position(|b| *b == b';');
        let named = end.and_then(|end| Some((end, match &rest[1..end] {
            "lt" => '<',
            "gt" => '>',
            "amp" => '&',
            "quot" => '"',
            "apos" => '\'',
            "nbsp" => '\u{a0}',
            code => char::from_u32(match code.strip_prefix("#x") {
                Some(hex) => u32::from_str_radix(hex, 16).ok()?,
                None => code.strip_prefix('#')?.parse().ok()?,
            })?,
        })));
        match named {
            Some((end, c)) => {
                out.push(c);
                rest = &rest[end + 1..];
            }
            None => {
                out.push('&');
                rest = &rest[1..];
            }
        }
    }
    out.push_str(rest);
    out
}

/// `design.apply`'s edits for a markup, in the order written.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Edits {
    pub ops: Vec<Value>,
    /// The line each edit was written on.
    pub lines: Vec<u32>,
    pub warnings: Vec<String>,
    /// The adds put on a page with no `x` or `y`: whoever applies them finds them room.
    pub unplaced: Vec<usize>,
    /// The nodes of the outermost tags, in the order written.
    pub outer: Vec<String>,
}

/// Between one screen and the next put beside it.
const BESIDE: f64 = 80.;
/// The room a screen is given when nothing says how wide it is: it hugs what it holds.
const UNSIZED: f64 = 400.;

/// A model's frame that says no size is this wide and high.
const MODEL_SIDE: i64 = 400;

/// Gives a place to each add that names none: beside what the page holds, and the next beside
/// it. `frames` are the page's own frames as stored, each one's `x`, `y` and `w` (0 for none).
pub fn beside(edits: &mut Edits, frames: impl IntoIterator<Item = (f64, f64, f64)>) {
    if edits.unplaced.is_empty() {
        return;
    }
    // The frame that reaches furthest right, by its right edge and its top.
    let last = frames.into_iter().map(|(x, y, w)| (x + if w > 0. { w } else { UNSIZED }, y))
        .fold(None, |last: Option<(f64, f64)>, frame| Some(last.map_or(frame, |last| if frame.0 > last.0 { frame } else { last })));
    let (mut x, y) = last.map_or((0., 0.), |(right, y)| (right + BESIDE, y));
    for at in std::mem::take(&mut edits.unplaced) {
        let node = &mut edits.ops[at]["node"];
        let wide = node["w"].as_f64().filter(|w| *w > 0.).unwrap_or(UNSIZED);
        (node["x"], node["y"]) = (serde_json::json!(x), serde_json::json!(y));
        x += wide + BESIDE;
    }
}

/// The kinds whose words are their own (a text, a note, a shape's or line's label).
pub(super) fn holds_words(kind: NodeKind) -> bool {
    matches!(kind, NodeKind::Text | NodeKind::Sticky | NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon | NodeKind::Line)
}

/// What text takes from the frames around it when it does not say, as on a web page.
const INHERITED: &[&str] = &["color", "font", "font_size", "font_weight", "line_height", "letter_spacing", "align", "italic"];

/// The node a tag is, with what the tag says beyond its kind (`<row>` is a frame laid out in a
/// row). Kinds by their names, then the names agents use for them (`hints::KIND_HINTS`).
pub(super) fn kind_of(tag: &str) -> Option<(NodeKind, &'static [(&'static str, &'static str)])> {
    let preset: &[(&str, &str)] = match tag {
        "row" => &[("layout", "row")],
        "col" | "column" | "stack" => &[("layout", "column")],
        "grid" => &[("layout", "grid")],
        "b" | "strong" => &[("font_weight", "700")],
        "i" | "em" => &[("italic", "true")],
        "triangle" => &[("sides", "3")],
        "diamond" => &[("sides", "4")],
        "hexagon" => &[("sides", "6")],
        "star" => &[("star", "0.4")],
        "arrow" => &[("arrow_end", "true")],
        "h1" => &[("font_size", "32"), ("font_weight", "700"), ("line_height", "1.2")],
        "h2" => &[("font_size", "24"), ("font_weight", "700"), ("line_height", "1.25")],
        "h3" => &[("font_size", "20"), ("font_weight", "600")],
        "h4" => &[("font_size", "16"), ("font_weight", "600")],
        // What it says is in its middle, as a page's button has it.
        "button" => &[("layout", "row"), ("items", "center"), ("justify", "center"), ("padding", "10 16")],
        "chip" | "tag" | "badge" => &[("layout", "row"), ("items", "center"), ("justify", "center"), ("padding", "4 10")],
        _ => &[],
    };
    let named = NodeKind::ALL.into_iter().find(|kind| kind.name() == tag);
    let kind = named.or_else(|| match tag {
        "row" | "col" | "column" | "stack" | "grid" | "div" | "model" => Some(NodeKind::Frame),
        "p" | "h1" | "h2" | "h3" | "h4" | "b" | "strong" | "i" | "em" | "span" => Some(NodeKind::Text),
        _ => {
            let hint = KIND_HINTS.iter().find(|(names, _)| names.contains(&tag))?.1;
            let word = hint.strip_prefix("use ")?.split(' ').next()?;
            NodeKind::ALL.into_iter().find(|kind| kind.name() == word)
        }
    })?;
    Some((kind, preset))
}

/// A tag markup itself has: a kind, or one of the names written for one. The other names taken
/// for a kind (`button`, `card`: `hints::KIND_HINTS`) are free for a part.
pub(super) fn core(tag: &str) -> bool {
    NodeKind::ALL.into_iter().any(|kind| kind.name() == tag)
        || matches!(tag, "row" | "col" | "column" | "stack" | "grid" | "div" | "model" | "p" | "h1" | "h2" | "h3" | "h4" | "b" | "strong" | "i" | "em" | "span" | "triangle" | "diamond" | "hexagon" | "star" | "arrow")
}

/// The field an attribute sets, whichever of its names it was written with.
pub(super) fn field(key: &str) -> String {
    field_of(&snake(key)).to_string()
}

/// A name as a field's: `fontSize` and `font-size` are `font_size`.
pub(super) fn snake(name: &str) -> String {
    let mut out = String::with_capacity(name.len() + 2);
    for c in name.chars() {
        if c == '-' {
            out.push('_');
        } else if c.is_ascii_uppercase() {
            if out.ends_with(|c: char| c.is_ascii_lowercase()) {
                out.push('_');
            }
            out.push(c.to_ascii_lowercase());
        } else {
            out.push(c);
        }
    }
    out
}

/// Whether a laid-out frame written with no width, and with no height, takes all the frame it
/// sits in has for it: its width in a column that does not say where its children stand across
/// it, as a block in a page does, and its cell in a grid, so the cards of a row are as tall as
/// one another. Both ways of the markup go by it, so what is read back draws as it was.
fn stretches(layout: Option<&str>, items: bool) -> [bool; 2] {
    match layout {
        Some("column") => [!items, false],
        Some("grid") => [true, !items],
        _ => [false; 2],
    }
}

/// The field an attribute names: the short forms markup is written in, then what agents write
/// from CSS and other tools (`hints::FIELD_HINTS` names the same ones to refuse them).
fn field_of(key: &str) -> &str {
    match key {
        "r" | "rounded" | "border_radius" | "corner_radius" => "radius",
        "pad" | "p" => "padding",
        "bg" | "background" | "background_color" => "fill",
        "border" | "border_color" | "outline" => "stroke",
        "sw" | "border_width" | "stroke_weight" | "line_width" => "stroke_width",
        "size" => "font_size",
        "weight" => "font_weight",
        "family" | "font_family" => "font",
        "text_align" => "align",
        "text_color" | "font_color" => "color",
        "lh" => "line_height",
        "ls" | "tracking" => "letter_spacing",
        "spacing" => "gap",
        "align_items" => "items",
        "justify_content" | "justify_items" => "justify",
        "cols" | "grid_columns" | "template_columns" | "grid_template_columns" => "columns",
        "column_span" | "grid_column" | "colspan" => "col_span",
        "direction" | "flex_direction" => "layout",
        "width" => "w",
        "height" => "h",
        "min_width" => "min_w",
        "max_width" => "max_w",
        "min_height" => "min_h",
        "max_height" => "max_h",
        "rotate" => "rotation",
        "label" | "content" => "text",
        "class" => "style",
        "box_shadow" | "drop_shadow" => "shadow",
        "text_transform" => "text_case",
        "dasharray" | "dash_array" | "stroke_dasharray" => "dash",
        "line_cap" | "stroke_linecap" => "stroke_cap",
        "line_join" | "stroke_linejoin" => "stroke_join",
        "stroke_position" | "stroke_alignment" | "border_align" => "stroke_align",
        "object_fit" => "fit",
        "object_position" => "position",
        "filter" => "adjust",
        "marker_end" | "arrowhead" | "end_arrow" => "arrow_end",
        "marker_start" | "start_arrow" => "arrow_start",
        "backdrop_filter" | "background_blur" => "backdrop_blur",
        other => other,
    }
}

/// A number as written, `px` allowed after it.
pub(super) fn number(text: &str) -> Option<f64> {
    let text = text.trim();
    text.strip_suffix("px").unwrap_or(text).parse::<f64>().ok().filter(|n| n.is_finite())
}

/// Numbers apart by spaces or commas; `None` when one of them is no number.
pub(super) fn numbers(text: &str) -> Option<Vec<f64>> {
    text.split(|c: char| c == ',' || c.is_whitespace()).filter(|part| !part.is_empty()).map(number).collect()
}

pub(super) fn num(n: f64) -> Value {
    if n.fract() == 0. && n.abs() < 1e15 { json!(n as i64) } else { json!(n) }
}

/// An attribute's value as its field holds it. What cannot be read as that is passed on as
/// written, for design.apply to say what the field takes.
fn value_of(field: &str, raw: &str) -> Value {
    // Words are kept as written, blanks at their ends too.
    if matches!(field, "name" | "text") {
        return Value::String(raw.to_string());
    }
    let raw = raw.trim();
    if matches!(field, "fill" | "stroke" | "color") {
        return Value::String(css::color(raw).unwrap_or_else(|| raw.to_string()));
    }
    let painted;
    let raw = if matches!(field, "shadow" | "gradient" | "stroke_gradient") && !raw.starts_with(['{', '[']) {
        painted = css::colors(raw);
        painted.as_str()
    } else {
        raw
    };
    let text = || Value::String(raw.to_string());
    if matches!(field, "id" | "font" | "src" | "icon" | "icon_path" | "from" | "to" | "style" | "instance_of") {
        return text();
    }
    if raw.starts_with(['{', '[']) {
        // JSX's braces around a value come off: chart={{…}}.
        let inner = raw.strip_prefix('{').and_then(|rest| rest.strip_suffix('}')).filter(|inner| inner.trim_start().starts_with(['{', '[']));
        return serde_json::from_str(inner.unwrap_or(raw)).map_or_else(|_| text(), |mut value| {
            css::colors_in(&mut value);
            value
        });
    }
    let words: Vec<&str> = raw.split_whitespace().collect();
    match field {
        "columns" => return super::Columns::css(raw).map_or_else(|_| text(), |columns| json!(columns)),
        // CSS's `span 2`, and a page's `colspan`.
        "col_span" => return raw.trim_start_matches("span").trim().parse::<u8>().map_or_else(|_| text(), |span| json!(span)),
        // CSS's three (top, sides, bottom) are the four a node keeps.
        "padding" | "stroke_widths" if numbers(raw).is_some_and(|list| list.len() == 3) => {
            return numbers(raw).map_or_else(text, |list| [list[0], list[1], list[2], list[1]].into_iter().map(num).collect());
        }
        "padding" | "dash" | "radii" | "stroke_widths" => return numbers(raw).map_or_else(text, |list| list.into_iter().map(num).collect()),
        "points" => {
            let flat = numbers(raw).filter(|flat| flat.len() % 2 == 0);
            return flat.map_or_else(text, |flat| flat.chunks(2).map(|pair| json!([num(pair[0]), num(pair[1])])).collect());
        }
        "position" => return looks::position(raw).unwrap_or_else(text),
        "adjust" => return looks::adjust(raw).unwrap_or_else(text),
        "arrow_start" | "arrow_end" if raw == "none" => return json!(false),
        // CSS's order: [inset] x y blur [spread] colour; two numbers short is a glow's blur alone.
        "shadow" => {
            let inset = words.first() == Some(&"inset");
            let (sizes, color): (Vec<&str>, Vec<&str>) = words.iter().copied().skip(usize::from(inset)).partition(|word| number(word).is_some());
            let sizes: Vec<f64> = sizes.into_iter().filter_map(number).collect();
            let mut shadow = Map::new();
            let names: &[&str] = match sizes.len() {
                1 => &["blur"],
                3 => &["x", "y", "blur"],
                4 => &["x", "y", "blur", "spread"],
                _ => return text(),
            };
            for (name, size) in names.iter().zip(sizes) {
                shadow.insert(name.to_string(), num(size));
            }
            if let [color] = color[..] {
                shadow.insert("color".into(), json!(color));
            }
            if inset {
                shadow.insert("inset".into(), json!(true));
            }
            return Value::Object(shadow);
        }
        // A kind, an angle if any, then the colours, spread evenly.
        "gradient" | "stroke_gradient" => {
            let Some((kind, rest)) = words.split_first() else { return text() };
            // `linear, red, blue` and `linear red blue` are the same, and a stop's place is even.
            let rest: Vec<&str> = rest.iter().map(|word| word.trim_end_matches(',')).filter(|word| !word.ends_with('%') && *word != "to").collect();
            let kind = &kind.trim_end_matches(',');
            let (angle, colors) = match rest.split_first() {
                Some((first, more)) if number(first.trim_end_matches("deg")).is_some() => (number(first.trim_end_matches("deg")), more),
                _ => (None, &rest[..]),
            };
            if colors.len() < 2 {
                return text();
            }
            let last = (colors.len() - 1) as f64;
            let stops: Vec<Value> = colors.iter().enumerate().map(|(at, color)| json!({"at": num((at as f64 / last * 1000.).round() / 1000.), "color": color})).collect();
            let mut gradient = json!({"kind": value_hint("gradient.kind", kind).unwrap_or(*kind), "stops": stops});
            if let Some(angle) = angle {
                gradient["angle"] = num(angle);
            }
            return gradient;
        }
        "arc" => {
            let sizes: Vec<f64> = words.iter().filter_map(|word| number(word)).collect();
            let mut arc = Map::new();
            for (name, size) in ["start", "sweep", "inner"].iter().zip(&sizes) {
                arc.insert(name.to_string(), num(*size));
            }
            if let Some(cap) = words.iter().find(|word| number(word).is_none()) {
                arc.insert("cap".into(), json!(value_hint("arc.cap", cap).unwrap_or(*cap)));
            }
            return if sizes.len() < 2 { text() } else { Value::Object(arc) };
        }
        _ => {}
    }
    match raw {
        "true" => json!(true),
        "false" => json!(false),
        _ => match number(raw) {
            Some(n) => num(n),
            None => {
                let word = if field == "layout" && raw == "col" { "column" } else { value_hint(field, raw).unwrap_or(raw) };
                // `space-between`, as a style sheet has it.
                Value::String(if field_kinds(field).is_some() { word.replace('-', "_") } else { word.to_string() })
            }
        },
    }
}

/// The words of a tag whose words are its own, as a web page would show them: runs of blanks
/// are one space, `<br>` and a written `\n` (a line break as [`read`] gives it) break the line. `<b>`, `<i>`, `<u>`, `<s>` and
/// `<span …>` inside them become `runs`.
fn words_of(el: &El, warnings: &mut Vec<String>) -> (String, Vec<Value>) {
    struct Said {
        text: String,
        chars: usize,
        gap: bool,
        runs: Vec<Value>,
    }
    fn walk(parts: &[Part], look: &Map<String, Value>, said: &mut Said, warnings: &mut Vec<String>) {
        for part in parts {
            match part {
                Part::Text(text) => {
                    let mut first = None;
                    for (at, piece) in text.split('\n').enumerate() {
                        if at > 0 {
                            said.text.push('\n');
                            said.chars += 1;
                            said.gap = false;
                        }
                        for c in piece.chars() {
                            if c.is_whitespace() && c != '\u{a0}' {
                                said.gap = true;
                                continue;
                            }
                            if std::mem::take(&mut said.gap) && said.chars > 0 && !said.text.ends_with('\n') {
                                said.text.push(' ');
                                said.chars += 1;
                            }
                            first.get_or_insert(said.chars);
                            said.text.push(c);
                            said.chars += 1;
                        }
                    }
                    if let (Some(first), false) = (first, look.is_empty()) {
                        let mut run = look.clone();
                        run.insert("start".into(), json!(first));
                        run.insert("end".into(), json!(said.chars));
                        said.runs.push(Value::Object(run));
                    }
                }
                Part::El(inner) if inner.tag == "br" => {
                    said.text.push('\n');
                    said.chars += 1;
                    said.gap = false;
                }
                Part::El(inner) => {
                    let mut look = look.clone();
                    match inner.tag.as_str() {
                        "b" | "strong" => drop(look.insert("font_weight".into(), json!(700))),
                        "i" | "em" => drop(look.insert("italic".into(), json!(true))),
                        "u" => drop(look.insert("underline".into(), json!(true))),
                        "s" | "strike" | "del" => drop(look.insert("strike".into(), json!(true))),
                        "code" => drop(look.insert("font".into(), json!("Geist Mono"))),
                        "span" => {}
                        other => warnings.push(format!("line {}: <{other}> inside words is read as its words alone", inner.line)),
                    }
                    for (key, raw) in &inner.attrs {
                        let key = snake(key);
                        let field = if key == "bold" { "font_weight" } else { field_of(&key) };
                        if matches!(field, "color" | "font" | "font_size" | "font_weight" | "italic" | "underline" | "strike" | "rise" | "letter_spacing") {
                            look.insert(field.to_string(), if key == "bold" { json!(700) } else { value_of(field, raw) });
                        } else {
                            warnings.push(format!("line {}: a run of words does not take {key}", inner.line));
                        }
                    }
                    walk(&inner.parts, &look, said, warnings);
                }
            }
        }
    }
    let mut said = Said { text: String::new(), chars: 0, gap: false, runs: Vec::new() };
    walk(&el.parts, &Map::new(), &mut said, warnings);
    (said.text, said.runs)
}

/// Turns tags into edits, for a design that `known` and `fresh` speak for.
struct Writer<'a> {
    known: &'a dyn Fn(&str) -> Option<NodeKind>,
    fresh: &'a mut dyn FnMut(NodeKind) -> String,
    /// What this markup has added so far: said again, a node is changed.
    added: HashMap<String, NodeKind>,
    out: Edits,
}

/// `design.apply`'s edits for `els`, what is outermost going on `page`.
///
/// A tag with an `id` the design has (`known` answers its kind) changes that node: only what
/// the tag says is set, and what is inside it is read the same way, so a markup sent twice
/// draws once. Any other tag adds a node, with the id it gives or one from `fresh`. `<del>`,
/// `<move>`, `<copy>`, `<color>` and `<style>` are the edits of those names. `Err` names the
/// line of an outermost tag that is no kind of node. Everything else that is off is a warning:
/// an unknown tag inside a drawing is read as a frame or a text, or left out, and a value its
/// field cannot hold is left out. What only the whole design can tell design.apply judges.
pub fn edits<'a>(els: &[El], page: &str, known: &'a dyn Fn(&str) -> Option<NodeKind>, fresh: &'a mut dyn FnMut(NodeKind) -> String) -> Result<Edits, String> {
    let mut writer = Writer { known, fresh, added: HashMap::new(), out: Edits::default() };
    for el in els {
        if let Some(id) = writer.el(el, page, (NodeKind::Page, [false; 2], [None; 2]), &Map::new())? {
            writer.out.outer.push(id);
        }
    }
    Ok(writer.out)
}

impl Writer<'_> {
    /// Takes out of `fields` each value its field cannot hold, said as a warning: one of them
    /// would refuse the whole drawing. What a node lacks is left for design.apply to say, and an
    /// icon's name too, which may be one saved.
    fn judge(&mut self, el: &El, kind: NodeKind, stored: bool, fields: &mut Map<String, Value>) {
        for round in 0..64 {
            let mut node = fields.clone();
            node.retain(|field, value| !value.is_null() && field != "icon" && field != "style");
            node.insert("kind".into(), json!(kind.name()));
            if kind != NodeKind::Page {
                node.insert("parent".into(), json!("p"));
            }
            if kind == NodeKind::Icon && !node.contains_key("icon_path") {
                node.insert("icon".into(), json!(super::ICONS[0]));
            }
            let found = Node::read(Value::Object(node.clone())).and_then(|read| {
                // Read whole, or with what did not read put aside: that is told in its own words.
                match read.extra.iter().find(|(field, _)| fields.contains_key(*field)) {
                    Some((field, value)) => Err(match probe(kind, field, value) {
                        Err(why) => bad_value(field, value, &why),
                        Ok(()) => return Ok(()),
                    }),
                    None => read.validate().and_then(|()| read.check_new()),
                }
            });
            let Err(why) = found else { return };
            let Some(field) = named_first(&why).map(|path| canonical_key(path.split(['.', '[']).next().unwrap_or(path)).to_string()) else { return };
            // The model's tags are judged by design.apply, which knows what the design's has.
            if field == "model" || field == "parent" || (stored && matches!(field.as_str(), "runs" | "max_lines")) {
                return;
            }
            if fields.remove(&field).is_none() || round == 63 {
                return;
            }
            self.warn(el, format!("{why}; it was left out"));
        }
    }

    fn push(&mut self, line: u32, op: Value) {
        self.out.ops.push(op);
        self.out.lines.push(line);
    }

    fn warn(&mut self, el: &El, why: impl std::fmt::Display) {
        self.out.warnings.push(format!("line {} <{}>: {why}", el.line, el.tag));
    }

    /// One tag's edits, and what is inside it; the id of the node it is, when it is one.
    /// `across`: whether what it sits in gives it all its width, and its height, when it says
    /// none ([`stretches`]).
    /// `room` is what the frame it sits in leaves inside, across and down, where that is known: a
    /// size in percent is that much of it.
    fn el(&mut self, el: &El, parent: &str, (parent_kind, across, room): (NodeKind, [bool; 2], [Option<f64>; 2]), inherited: &Map<String, Value>) -> Result<Option<String>, String> {
        let attr = |name: &str| el.attrs.iter().find(|(key, _)| key == name).map(|(_, value)| value.as_str());
        match el.tag.as_str() {
            // <color ink=#141414 card=#171717/>, or name and value.
            "color" | "colors" => {
                match (attr("name"), attr("value")) {
                    (Some(name), Some(value)) => self.push(el.line, json!({"op": "color", "name": name, "value": css::color(value).unwrap_or_else(|| value.to_string())})),
                    _ => {
                        for (name, value) in &el.attrs {
                            self.push(el.line, json!({"op": "color", "name": name, "value": css::color(value).unwrap_or_else(|| value.clone())}));
                        }
                    }
                }
                return Ok(None);
            }
            "style" => {
                let mut set = Map::new();
                for (key, raw) in el.attrs.iter().filter(|(key, _)| key != "name") {
                    let key = snake(key);
                    let field = if key == "bold" { "font_weight" } else { field_of(&key) };
                    set.insert(field.to_string(), if key == "bold" { json!(700) } else if raw == "null" { Value::Null } else { value_of(field, raw) });
                }
                match attr("name") {
                    Some(name) => self.push(el.line, json!({"op": "style", "name": name, "set": set})),
                    None => self.warn(el, "a style needs a name, and was left out"),
                }
                return Ok(None);
            }
            "del" | "delete" | "remove" => {
                for id in attr("id").unwrap_or_default().split(|c: char| c == ',' || c.is_whitespace()).filter(|id| !id.is_empty()) {
                    self.push(el.line, json!({"op": "delete", "id": id}));
                }
                return Ok(None);
            }
            "move" | "copy" => {
                let mut op = Map::new();
                op.insert("op".into(), json!(el.tag));
                for (key, raw) in &el.attrs {
                    let key = match key.as_str() {
                        "into" | "to" => "parent",
                        "keep" => "keep_position",
                        other => other,
                    };
                    op.insert(key.to_string(), if matches!(key, "id" | "parent" | "as") { json!(raw) } else { value_of(key, raw) });
                }
                self.push(el.line, Value::Object(op));
                return Ok(None);
            }
            _ => {}
        }
        let Some((tagged, preset)) = kind_of(&el.tag) else {
            // Inside a drawing one tag that is nothing costs its own node, not the drawing; round one
            // (`<screen>`), it is the frame that holds it.
            let nodes = el.parts.iter().any(|part| matches!(part, Part::El(_)));
            if parent_kind != NodeKind::Page || nodes {
                let words = !nodes && el.parts.iter().any(|part| matches!(part, Part::Text(text) if !text.trim().is_empty()));
                let read = if nodes { "frame" } else { "text" };
                if !nodes && !words {
                    self.warn(el, "is no kind of node and holds nothing, and was left out; draw it with frame, rect, ellipse, polygon, path, line, icon or text");
                    return Ok(None);
                }
                self.warn(el, format!("is no kind of node, and was read as a {read}"));
                let read = El { tag: read.into(), ..el.clone() };
                return self.el(&read, parent, (parent_kind, across, room), inherited);
            }
            return Err(format!("line {}: <{}> is no kind of node. The kinds are frame (also row, col), group, rect, ellipse, line, text, sticky, path, image, polygon, icon and page", el.line, el.tag));
        };
        let id = attr("id").map(str::to_string);
        let stored = id.as_deref().and_then(|id| self.added.get(id).copied().or_else(|| (self.known)(id)));
        let kind = stored.unwrap_or(tagged);
        if stored.is_some_and(|stored| stored != tagged) {
            self.warn(el, format!("{} is a {} in this design, and is changed as one", id.as_deref().unwrap_or_default(), kind.name()));
        }
        // What the tag says, field by field; what a frame says of text is for the text inside it.
        let mut fields = Map::new();
        let mut passed = inherited.clone();
        let written = preset.iter().filter(|_| stored.is_none()).map(|(key, raw)| (key.to_string(), raw.to_string())).chain(el.attrs.iter().cloned());
        // A text's `fill`, as SVG and most tools mean it, is the colour of its words.
        let mut inked = false;
        let (model, mut own) = (el.tag == "model", Map::new());
        for (key, raw) in written {
            let key = snake(&key);
            if model && solids::owns(&key) {
                own.insert(key, if raw == "null" { Value::Null } else { number(&raw).map_or_else(|| json!(raw), num) });
                continue;
            }
            inked |= kind == NodeKind::Text && key == "fill";
            let sized = raw.ends_with('%') || number(&raw).is_none();
            let (field, value) = match key.as_str() {
                "id" | "aspect" | "aspect_ratio" | "ratio" => continue,
                "row" | "col" | "column" | "wrap" | "grid" if raw == "true" => ("layout", json!(if key == "col" { "column" } else { key.as_str() })),
                "bold" => ("font_weight", json!(700)),
                "visible" => ("hidden", json!(raw == "false")),
                "w" | "width" | "h" | "height" if sized => {
                    let field = if key.starts_with('w') { "w_sizing" } else { "h_sizing" };
                    if let Some(share) = raw.strip_suffix('%').and_then(number).filter(|share| *share > 0. && *share != 100.) {
                        match room[usize::from(field == "h_sizing")] {
                            Some(room) => fields.insert(field[..1].into(), num((room * share / 100.).round())),
                            None => {
                                self.warn(el, format!("{raw} of a frame with no {} of its own is not known here: it was made to fill what is left", if field == "w_sizing" { "width" } else { "height" }));
                                fields.insert(field.into(), json!("fill"))
                            }
                        };
                        continue;
                    }
                    (field, json!(if raw == "100%" { "fill" } else { value_hint(field, &raw).unwrap_or(&raw) }))
                }
                "size" if kind == NodeKind::Icon => {
                    fields.insert("w".into(), value_of("w", &raw));
                    ("h", value_of("h", &raw))
                }
                key => {
                    let field = field_of(key);
                    (field, if raw == "null" { Value::Null } else { value_of(field, &raw) })
                }
            };
            if takes(kind, field) {
                fields.insert(field.to_string(), value);
            } else if INHERITED.contains(&field) && kind.holds_children() {
                passed.insert(field.to_string(), value);
            } else if field_kinds(field).is_some() {
                self.warn(el, format!("{} nodes take no {field}, which was left out", kind.name()));
            } else {
                let hint = field_hint(field).map(|hint| format!(" ({hint})")).unwrap_or_default();
                self.warn(el, format!("{key} is no field{hint}, and was left out"));
            }
        }
        if inked && !fields.contains_key("color") {
            if let Some(ink) = fields.remove("fill") {
                fields.insert("color".into(), ink);
            }
        }
        // A shape of so many wide by so many high, given one of them; with neither, its height
        // follows the width its layout gives it.
        if let Some(ratio) = el.attrs.iter().find(|(key, _)| matches!(snake(key).as_str(), "aspect" | "aspect_ratio" | "ratio")).and_then(|(_, raw)| ratio(raw)) {
            let size = |field: &str| fields.get(field).and_then(Value::as_f64);
            match (size("w"), size("h")) {
                (Some(w), None) => drop(fields.insert("h".into(), num((w / ratio).round()))),
                (None, Some(h)) => drop(fields.insert("w".into(), num((h * ratio).round()))),
                (Some(_), Some(_)) => {}
                (None, None) if !takes(kind, "aspect") => self.warn(el, format!("{} nodes take no aspect, which was left out", kind.name())),
                (None, None) if fields.get("h_sizing").is_some_and(|rule| !rule.is_null() && rule != "fixed") => self.warn(el, "aspect gives the height, which h already says: aspect was left out"),
                (None, None) => {
                    let laid = fields.get("layout").is_some_and(|layout| layout != "none");
                    if stored.is_none() && !fields.contains_key("w_sizing") && !laid && across[0] && fields.get("absolute") != Some(&json!(true)) {
                        fields.insert("w_sizing".into(), json!("fill"));
                    }
                    if stored.is_some() {
                        fields.extend([("h".into(), json!(0)), ("h_sizing".into(), Value::Null)]);
                    }
                    if stored.is_some() || laid || fields.contains_key("w_sizing") {
                        fields.insert("aspect".into(), num((ratio * 1e4).round() / 1e4));
                    } else {
                        self.warn(el, "aspect needs a w (px or fill) or an h to go by, and was left out");
                    }
                }
            }
        }
        let id = id.unwrap_or_else(|| (self.fresh)(kind));
        let within = match fields.get("layout").and_then(Value::as_str) {
            layout if stored.is_none() && kind == NodeKind::Frame => stretches(layout, fields.contains_key("items")),
            _ => [false; 2],
        };
        // A stack fills the width of what it sits in, and so has it to share out.
        let laid_in = within != [false; 2];
        let mut inside: Vec<&Part> = Vec::new();
        if holds_words(kind) {
            let (text, runs) = words_of(el, &mut self.out.warnings);
            if !text.is_empty() {
                fields.insert("text".into(), json!(text));
                if !runs.is_empty() || stored.is_some() {
                    fields.insert("runs".into(), if runs.is_empty() { Value::Null } else { json!(runs) });
                }
            }
        } else if kind.holds_children() {
            inside = el.parts.iter().filter(|part| !matches!(part, Part::El(el) if model && solids::solid(el))).collect();
            if model {
                let mut warnings = Vec::new();
                fields.extend(solids::model(el, own, stored.is_some(), &mut warnings).map(|value| ("model".to_string(), value)));
                self.out.warnings.extend(warnings);
            }
        } else if el.parts.iter().any(|part| matches!(part, Part::El(_))) {
            self.warn(el, format!("a {} holds nothing; what is inside it was left out", kind.name()));
        }
        self.judge(el, kind, stored.is_some(), &mut fields);
        let mut inner = [("w", "w_sizing", 0, across[0]), ("h", "h_sizing", 1, false)].map(|(size, sizing, at, fills)| {
            let pad: Vec<f64> = fields.get("padding").and_then(Value::as_array).into_iter().flatten().filter_map(Value::as_f64).collect();
            let edges = match pad[..] {
                [all] => 2. * all,
                [down, side] => 2. * if at == 0 { side } else { down },
                [top, right, bottom, left] => if at == 0 { left + right } else { top + bottom },
                _ => 0.,
            };
            let filled = fields.get(sizing).map_or(fills && laid_in, |sizing| sizing == "fill" && (fills || at == 1 && parent_kind == NodeKind::Page));
            fields.get(size).and_then(Value::as_f64).or(room[at].filter(|_| filled)).map(|size| (size - edges).max(0.))
        });
        // What is in a grid has its column's width to go by, where they share it evenly.
        if fields.get("layout").is_some_and(|layout| layout == "grid") {
            let gap = fields.get("gap").and_then(Value::as_f64).unwrap_or(0.);
            let count = fields.get("columns").map_or(Some(2.), Value::as_f64);
            inner = [inner[0].zip(count).map(|(wide, count)| ((wide - gap * (count - 1.)) / count).max(0.)), None];
        }
        if stored.is_some() {
            if !fields.is_empty() {
                self.push(el.line, json!({"op": "update", "id": id, "set": fields}));
            }
        } else {
            if kind == NodeKind::Text && !fields.contains_key("style") {
                for (field, value) in inherited {
                    fields.entry(field.clone()).or_insert_with(|| value.clone());
                }
            }
            if model {
                for size in ["w", "h"] {
                    if !fields.contains_key(size) && !fields.contains_key(&format!("{size}_sizing")) {
                        fields.insert(size.into(), json!(MODEL_SIDE));
                    }
                }
            }
            if kind == NodeKind::Frame {
                // A mockup's usual choices: nothing behind a frame inside another, and a
                // laid-out frame as large as what it holds.
                let bare = !["fill", "gradient", "style"].iter().any(|field| fields.contains_key(*field));
                if bare && parent_kind != NodeKind::Page {
                    fields.insert("fill".into(), json!("#00000000"));
                }
                if fields.get("layout").is_some_and(|layout| layout != "none") {
                    for (size, sizing, all) in [("w", "w_sizing", across[0]), ("h", "h_sizing", across[1])] {
                        if !fields.contains_key(size) && !fields.contains_key(sizing) && !(size == "h" && fields.contains_key("aspect")) {
                            // As a block in a page is: a stack in a column is as wide as it. A
                            // button or a chip is as wide as its words.
                            let block = !matches!(el.tag.as_str(), "button" | "chip" | "tag" | "badge") && fields.get("absolute") != Some(&json!(true));
                            fields.insert(sizing.into(), json!(if all && block { "fill" } else { "hug" }));
                        }
                    }
                }
            }
            let mut node = Map::new();
            node.insert("id".into(), json!(id));
            if kind != NodeKind::Page {
                node.insert("parent".into(), json!(parent));
                if parent_kind == NodeKind::Page && !fields.contains_key("x") && !fields.contains_key("y") {
                    self.out.unplaced.push(self.out.ops.len());
                }
            }
            node.insert("kind".into(), json!(kind.name()));
            node.extend(fields);
            self.push(el.line, json!({"op": "add", "node": node}));
            self.added.insert(id.clone(), kind);
        }
        for part in inside {
            match part {
                Part::El(child) => drop(self.el(child, &id, (kind, within, inner), &passed)?),
                // Words straight in a frame are a text in it: <row …>Continue</row>.
                Part::Text(text) => {
                    let said = El { tag: "text".into(), attrs: Vec::new(), parts: vec![Part::Text(text.clone())], line: el.line, open: false };
                    if !text.trim().is_empty() {
                        self.el(&said, &id, (kind, within, inner), &passed)?;
                    }
                }
            }
        }
        Ok(Some(id))
    }
}

/// `16/9`, `16:9` or `1.78`: how many times as wide as high.
fn ratio(raw: &str) -> Option<f64> {
    let (wide, high) = raw.split_once(['/', ':']).unwrap_or((raw, "1"));
    Some(number(wide)? / number(high)?).filter(|ratio| ratio.is_finite() && (0.01..=100.).contains(ratio))
}

/// A value as an attribute's: bare where a tag can be read without quotes around it.
pub(super) fn quoted(text: &str) -> String {
    let bare = !text.is_empty() && text.chars().all(|c| c.is_ascii_alphanumeric() || "_#$.%:-".contains(c)) && !matches!(text, "true" | "false" | "null") && number(text).is_none();
    if bare {
        return text.to_string();
    }
    let text = text.replace('&', "&amp;").replace('\n', "&#10;");
    if text.contains('"') && !text.contains('\'') { format!("'{text}'") } else { format!("\"{}\"", text.replace('"', "&quot;")) }
}

/// A field's value as markup writes it; `None` for what only JSON says.
fn written(field: &str, value: &Value) -> Option<String> {
    let plain = |n: &Value| n.as_f64().map(|n| num(n).to_string());
    let list = |list: &[Value]| list.iter().map(plain).collect::<Option<Vec<String>>>();
    let only = |map: &Map<String, Value>, names: &[&str]| map.keys().all(|key| names.contains(&key.as_str()));
    Some(match (field, value) {
        (_, Value::String(text)) => quoted(text),
        (_, Value::Number(_)) => plain(value)?,
        (_, Value::Bool(on)) => on.to_string(),
        ("padding" | "dash" | "radii" | "stroke_widths" | "position", Value::Array(sizes)) => format!("\"{}\"", list(sizes)?.join(" ")),
        ("columns", Value::Array(each)) => {
            let words: Option<Vec<String>> = each.iter().map(|column| column.as_str().map(str::to_string).or_else(|| plain(column))).collect();
            format!("\"{}\"", words?.join(" "))
        }
        ("points", Value::Array(points)) => {
            let pairs: Option<Vec<String>> = points.iter().map(|point| Some(list(point.as_array().filter(|pair| pair.len() == 2)?)?.join(","))).collect();
            format!("\"{}\"", pairs?.join(" "))
        }
        ("shadow", Value::Object(shadow)) if only(shadow, &["x", "y", "blur", "spread", "color", "inset"]) && shadow.get("inset").is_none_or(|inset| inset == true) => {
            let size = |name: &str| shadow.get(name).map_or(Some("0".to_string()), plain);
            let mut words = vec![size("x")?, size("y")?, size("blur")?];
            words.extend(shadow.get("spread").filter(|spread| spread.as_f64() != Some(0.)).and_then(plain));
            words.extend(shadow.get("color").and_then(Value::as_str).map(str::to_string));
            format!("\"{}{}\"", if shadow.contains_key("inset") { "inset " } else { "" }, words.join(" "))
        }
        ("gradient" | "stroke_gradient", Value::Object(gradient)) if only(gradient, &["kind", "angle", "stops"]) => {
            let stops = gradient.get("stops")?.as_array()?;
            let last = (stops.len().max(2) - 1) as f64;
            let even = stops.iter().enumerate().all(|(at, stop)| {
                stop.as_object().is_some_and(|stop| only(stop, &["at", "color"])) && stop["at"].as_f64().is_some_and(|stop| (stop - (at as f64 / last * 1000.).round() / 1000.).abs() < 1e-9)
            });
            let colors: Option<Vec<&str>> = stops.iter().map(|stop| stop["color"].as_str()).collect();
            if !even || stops.len() < 2 {
                return None;
            }
            let angle = gradient.get("angle").and_then(plain).map(|angle| format!(" {angle}")).unwrap_or_default();
            format!("\"{}{angle} {}\"", gradient.get("kind")?.as_str()?, colors?.join(" "))
        }
        ("adjust", Value::Object(tones)) if !tones.is_empty() => {
            let words: Option<Vec<String>> = tones.iter().map(|(name, amount)| Some(format!("{name} {}", plain(amount)?))).collect();
            format!("\"{}\"", words?.join(" "))
        }
        ("arc", Value::Object(arc)) if only(arc, &["start", "sweep", "inner", "cap"]) && (arc.contains_key("inner") || !arc.contains_key("cap")) => {
            let mut words = vec![plain(arc.get("start")?)?, plain(arc.get("sweep")?)?];
            words.extend(arc.get("inner").and_then(plain));
            words.extend(arc.get("cap").and_then(Value::as_str).map(str::to_string));
            format!("\"{}\"", words.join(" "))
        }
        _ => return None,
    })
}

/// Words as a tag's own, if a page showing them would show these very words: `None` for
/// blanks at an end or two together, or any blank but a plain space (a tab, a no-break or narrow
/// space, an ideographic one), which a page shows as a plain space and only an attribute keeps.
fn body(text: &str, runs: Option<&Vec<Value>>) -> Option<String> {
    let clean = !text.is_empty() && text.split('\n').all(|line| line == line.trim() && !line.contains("  ") && !line.chars().any(|c| c.is_whitespace() && c != ' '));
    if !clean {
        return None;
    }
    let chars: Vec<char> = text.chars().collect();
    let said = |from: usize, to: usize| -> String {
        chars[from.min(chars.len())..to.min(chars.len())].iter().map(|c| match c {
            '&' => "&amp;".to_string(),
            '<' => "&lt;".to_string(),
            '>' => "&gt;".to_string(),
            '\\' => "&#92;".to_string(),
            '\n' => "<br/>".to_string(),
            c => c.to_string(),
        }).collect()
    };
    let mut out = String::new();
    let mut at = 0;
    for run in runs.into_iter().flatten() {
        let (start, end) = (run["start"].as_u64()? as usize, run["end"].as_u64()? as usize);
        // A run that starts or ends on a blank would lose it between two tags.
        let edge = |at: usize| chars.get(at).is_none_or(|c| !c.is_whitespace());
        if start < at || end <= start || end > chars.len() || !edge(start) || !edge(end - 1) {
            return None;
        }
        out.push_str(&said(at, start));
        out.push_str("<span");
        for (field, value) in run.as_object()?.iter().filter(|(field, _)| !matches!(field.as_str(), "start" | "end")) {
            out.push_str(&format!(" {}={}", short(field), written(field, value)?));
        }
        out.push('>');
        out.push_str(&said(start, end));
        out.push_str("</span>");
        at = end;
    }
    out.push_str(&said(at, chars.len()));
    Some(out)
}

/// A field's name as markup writes it.
fn short(field: &str) -> &str {
    match field {
        "radius" => "r",
        "padding" => "pad",
        "font_size" => "size",
        "font_weight" => "weight",
        "stroke_width" => "sw",
        other => other,
    }
}

/// A design's nodes (as `design.get` answers them: parents first, siblings in paint order) as
/// the markup that draws them, a tag for each with its id. What a chart draws is left out: the
/// chart draws it again. A frame says its fill wherever [`edits`] would give it another.
pub fn write(nodes: &[Value]) -> String {
    let ids: HashSet<&str> = nodes.iter().filter_map(|node| node["id"].as_str()).collect();
    let mut inside: HashMap<&str, Vec<&Value>> = HashMap::new();
    let mut outer = Vec::new();
    for node in nodes.iter().filter(|node| node["generated"] != true) {
        match node["parent"].as_str().filter(|parent| ids.contains(parent)) {
            Some(parent) => inside.entry(parent).or_default().push(node),
            None => outer.push(node),
        }
    }
    let mut out = String::new();
    for node in outer {
        tag(node, None, [false; 2], &inside, 0, &mut out);
    }
    out
}

/// One node and what is inside it; `holder` is the kind it sits in, when that is written too.
fn tag(node: &Value, holder: Option<&str>, across: [bool; 2], inside: &HashMap<&str, Vec<&Value>>, depth: usize, out: &mut String) {
    let Some(fields) = node.as_object() else { return };
    let text = |field: &str| fields.get(field).and_then(Value::as_str);
    let (kind, id) = (text("kind").unwrap_or("frame"), text("id").unwrap_or_default());
    let laid = kind == "frame" && text("layout").is_some_and(|layout| layout != "none");
    let model = fields.get("model").filter(|_| kind == "frame" && !laid);
    let name = match (kind, text("layout")) {
        _ if model.is_some() => "model",
        ("frame", Some("row")) => "row",
        ("frame", Some("column")) => "col",
        ("frame", Some("grid")) => "grid",
        _ => kind,
    };
    let words = Some(kind).filter(|kind| matches!(*kind, "text" | "sticky" | "rect" | "ellipse" | "polygon" | "line"))
        .and_then(|_| body(text("text")?, fields.get("runs").and_then(Value::as_array)));
    let mut attrs = vec![format!("id={}", quoted(id))];
    let mut attr = |field: &str, value: String| attrs.push(if value == "true" { field.to_string() } else { format!("{field}={value}") });
    for field in ["name", "x", "y"] {
        if let Some(value) = fields.get(field).filter(|value| value.as_f64() != Some(0.)) {
            attr(field, written(field, value).unwrap_or_default());
        }
    }
    let side = |size: &str| fields.get(size).and_then(Value::as_f64).unwrap_or(0.);
    let square = kind == "icon" && side("w") == side("h") && side("w") != 0. && !fields.contains_key("w_sizing") && !fields.contains_key("h_sizing");
    if square {
        attr("size", num(side("w")).to_string());
    }
    let all = across.map(|all| all && fields.get("absolute") != Some(&json!(true)));
    for (size, sizing, all) in [("w", "w_sizing", all[0]), ("h", "h_sizing", all[1])].into_iter().filter(|_| !square) {
        let fixed = side(size);
        match text(sizing) {
            // What a tag with no size would be given is left unsaid.
            Some("fill") if laid && all => {}
            Some("fill") => attr(size, "fill".into()),
            Some("hug") if !laid || all => attr(size, "hug".into()),
            Some("hug") => {}
            // The height follows the width.
            None | Some("fixed") if size == "h" && fixed == 0. && fields.contains_key("aspect") => {}
            _ if fixed != 0. || laid => attr(size, num(fixed).to_string()),
            _ => {}
        }
    }
    // Where markup would give a frame a fill of its own, the one it has is said.
    let bare = !["fill", "gradient", "style"].iter().any(|field| fields.contains_key(*field));
    if kind == "frame" && bare && holder != Some("page") {
        attr("fill", "#FFFFFF".into());
    }
    for (field, value) in fields {
        let skip = matches!(field.as_str(), "id" | "parent" | "kind" | "name" | "x" | "y" | "w" | "h" | "w_sizing" | "h_sizing" | "generated")
            // An icon's outline is the engine's copy of the icon named.
            || (field == "icon_path" && fields.contains_key("icon"))
            || (field == "layout" && name != kind)
            // Said with the head it is the shape of.
            || matches!(field.as_str(), "arrow_start_kind" | "arrow_end_kind")
            || (field == "model" && model.is_some())
            // Its own height wins over it.
            || (field == "aspect" && (side("h") != 0. || matches!(text("h_sizing"), Some("fill" | "hug"))))
            || (matches!(field.as_str(), "text" | "runs") && words.is_some())
            || (field == "fill" && kind == "frame" && value == "#00000000" && holder.is_some_and(|holder| holder != "page"))
            || value.is_null();
        if !skip {
            // What markup has no short way to say is JSON, in quotes a JSON string never ends.
            let value = Some(value).filter(|value| **value == true).and_then(|_| text(&format!("{field}_kind"))).map(quoted).or_else(|| written(field, value)).unwrap_or_else(|| format!("'{}'", value.to_string().replace('&', "&amp;").replace('\'', "&#39;")));
            // A ground behind a text's words is written `bg`: its `fill` would read as their colour.
            attr(if field == "fill" && kind == "text" { "bg" } else { short(field) }, value);
        }
    }
    attrs.extend(model.map(solids::own).unwrap_or_default());
    let children = inside.get(id).map(Vec::as_slice).unwrap_or_default();
    out.push_str(&format!("{}<{name} {}", " ".repeat(depth), attrs.join(" ")));
    // A design an older Relay stored deeper than markup nests is written down to that depth, and
    // what is inside past it is counted, not walked: walked, each level was a frame of the stack.
    let deeper = (depth + 1 >= MAX_NESTING && !children.is_empty()).then(|| held(inside, id));
    let solid = model.is_some_and(|model| model["parts"].as_array().is_some_and(|parts| !parts.is_empty()));
    match (&words, children.is_empty() && !solid) {
        (Some(words), _) => out.push_str(&format!(">{words}</{name}>\n")),
        (None, true) => out.push_str("/>\n"),
        (None, false) => {
            out.push_str(">\n");
            let within = stretches(text("layout").filter(|_| kind == "frame"), fields.contains_key("items"));
            if let Some(model) = model {
                solids::write(model, depth + 1, out);
            }
            if let Some(deeper) = deeper {
                out.push_str(&format!("{}<!-- {deeper} layers inside it nest deeper than markup is read; design.get answers them -->\n", " ".repeat(depth + 1)));
            }
            for child in children.iter().filter(|_| deeper.is_none()) {
                tag(child, Some(kind), within, inside, depth + 1, out);
            }
            out.push_str(&format!("{}</{name}>\n", " ".repeat(depth)));
        }
    }
}

/// How many nodes `id` holds, every level of them, counted without walking them one in another.
fn held(inside: &HashMap<&str, Vec<&Value>>, id: &str) -> usize {
    let (mut count, mut next) = (0, vec![id]);
    while let Some(at) = next.pop() {
        for child in inside.get(at).into_iter().flatten() {
            count += 1;
            next.extend(child["id"].as_str());
        }
    }
    count
}

#[cfg(test)]
mod tests {
    use super::*;

    fn drawn(src: &str) -> Edits {
        let read = read(src, false);
        assert_eq!(read.warnings, Vec::<String>::new());
        let mut n = 0;
        edits(&read.els, "page-1", &|id| (id == "old").then_some(NodeKind::Frame), &mut |kind| {
            n += 1;
            format!("{}-{n}", kind.name())
        }).unwrap()
    }

    #[test]
    fn a_screen_is_its_edits_with_a_mockups_defaults() {
        let edits = drawn(r##"<col id=login name="Log in" w=390 h=844 fill=#fff gap=16 pad="72 24 32" color=#141414>
  <text size=30 weight=700>Welcome back</text>
  <row id=go w=fill h=52 r=12 fill=#141414 justify=center items=center color=#fff>Continue</row>
  <row gap=8><icon icon=lock size=16 stroke=#888/> <text style=cap>Private</text></row>
</col>"##);
        assert_eq!(edits.warnings, Vec::<String>::new());
        assert_eq!(edits.ops, vec![
            json!({"op": "add", "node": {"id": "login", "parent": "page-1", "kind": "frame", "layout": "column", "name": "Log in", "w": 390, "h": 844, "fill": "#fff", "gap": 16, "padding": [72, 24, 32, 24]}}),
            // The frame's colour is the text's; nothing of its own is written twice.
            json!({"op": "add", "node": {"id": "text-1", "parent": "login", "kind": "text", "font_size": 30, "font_weight": 700, "text": "Welcome back", "color": "#141414"}}),
            json!({"op": "add", "node": {"id": "go", "parent": "login", "kind": "frame", "layout": "row", "w_sizing": "fill", "h": 52, "radius": 12, "fill": "#141414", "justify": "center", "items": "center"}}),
            json!({"op": "add", "node": {"id": "text-2", "parent": "go", "kind": "text", "text": "Continue", "color": "#fff"}}),
            // A frame inside another: no fill, and as large as what it holds.
            json!({"op": "add", "node": {"id": "frame-3", "parent": "login", "kind": "frame", "layout": "row", "gap": 8, "fill": "#00000000", "w_sizing": "fill", "h_sizing": "hug"}}),
            json!({"op": "add", "node": {"id": "icon-4", "parent": "frame-3", "kind": "icon", "icon": "lock", "w": 16, "h": 16, "stroke": "#888"}}),
            // A style of its own: the frame's colour is not put over it.
            json!({"op": "add", "node": {"id": "text-5", "parent": "frame-3", "kind": "text", "style": "cap", "text": "Private"}}),
        ]);
        assert_eq!(edits.lines, vec![1, 2, 3, 3, 4, 4, 4]);
        // The screen itself said no place: whoever applies it finds it room.
        assert_eq!(edits.unplaced, vec![0]);
    }

    #[test]
    fn a_tag_with_an_id_the_design_has_changes_that_node() {
        let edits = drawn(r##"<frame id=old fill=#2EC469><text>New</text></frame><del id="a b"/><move id=a into=old index=0/>
<color ink=#141414 card=#171717/><style name=title size=30 bold color=$ink/><copy id=old as=old-2 dx=360 instance/>"##);
        assert_eq!(edits.ops, vec![
            json!({"op": "update", "id": "old", "set": {"fill": "#2EC469"}}),
            json!({"op": "add", "node": {"id": "text-1", "parent": "old", "kind": "text", "text": "New"}}),
            json!({"op": "delete", "id": "a"}),
            json!({"op": "delete", "id": "b"}),
            json!({"op": "move", "id": "a", "parent": "old", "index": 0}),
            json!({"op": "color", "name": "ink", "value": "#141414"}),
            json!({"op": "color", "name": "card", "value": "#171717"}),
            json!({"op": "style", "name": "title", "set": {"font_size": 30, "font_weight": 700, "color": "$ink"}}),
            json!({"op": "copy", "id": "old", "as": "old-2", "dx": 360, "instance": true}),
        ]);
        assert!(edits.unplaced.is_empty());
        assert_eq!(edits.outer, vec!["old"]);
        // Said twice in one markup, a node is added once and then changed.
        let twice = drawn("<rect id=a w=10 h=10/><rect id=a fill=#fff/>");
        assert_eq!(twice.ops[1], json!({"op": "update", "id": "a", "set": {"fill": "#fff"}}));
    }

    #[test]
    fn the_names_agents_write_from_css_are_taken_and_what_is_no_field_is_left_out_with_a_warning() {
        let edits = drawn(r##"<div id=card background="#171717" border-radius=14 padding=16 flexDirection=column alignItems=centre boxShadow="0 4 16 #0000001F" z-index=3>
  <circle w=24 h=24 radius=4 gradient="linear 135 #4C9DFF #A178FF" arc="0 252 0.82 round"/>
  <line points="0,0 40,0" dash="6 4" stroke=#fff/>
  <rect w=80 h=28 chart={{"kind":"bar"}}>OK</rect>
</div>"##);
        assert_eq!(edits.ops[0], json!({"op": "add", "node": {"id": "card", "parent": "page-1", "kind": "frame", "fill": "#171717", "radius": 14, "padding": [16], "layout": "column", "items": "center",
            "shadow": {"x": 0, "y": 4, "blur": 16, "color": "#0000001F"}, "w_sizing": "hug", "h_sizing": "hug"}}));
        assert_eq!(edits.ops[1]["node"], json!({"id": "ellipse-1", "parent": "card", "kind": "ellipse", "w": 24, "h": 24,
            "gradient": {"kind": "linear", "angle": 135, "stops": [{"at": 0, "color": "#4C9DFF"}, {"at": 1, "color": "#A178FF"}]}, "arc": {"start": 0, "sweep": 252, "inner": 0.82, "cap": "round"}}));
        assert_eq!(edits.ops[2]["node"], json!({"id": "line-2", "parent": "card", "kind": "line", "points": [[0, 0], [40, 0]], "dash": [6, 4], "stroke": "#fff"}));
        assert_eq!(edits.ops[3]["node"]["text"], "OK");
        let warned = edits.warnings.join("\n");
        assert!(warned.contains("line 1 <div>: z_index is no field (paint order is the place among siblings: move with index), and was left out"), "{warned}");
        assert!(warned.contains("line 2 <circle>: ellipse nodes take no radius"), "{warned}");
        assert!(warned.contains("line 4 <rect>: rect nodes take no chart"), "{warned}");
        assert_eq!(edits.warnings.len(), 3, "{warned}");
    }

    #[test]
    fn words_read_as_a_page_would_show_them_with_runs_for_what_is_marked() {
        let edits = drawn("<text size=24>\n  8.4 <span size=14 color=#8C877F>km</span>\n  today<br/>a &lt;b&gt; <b>bold\n  move</b>\n</text>\n<sticky>One\\nTwo</sticky>");
        assert_eq!(edits.ops[0]["node"]["text"], "8.4 km today\na <b> bold move");
        assert_eq!(edits.ops[0]["node"]["runs"], json!([{"font_size": 14, "color": "#8C877F", "start": 4, "end": 6}, {"font_weight": 700, "start": 19, "end": 28}]));
        assert_eq!(edits.ops[1]["node"]["text"], "One\nTwo");
        // Words past ASCII, a `<` that starts no tag, and a run counted in characters.
        let edits = drawn("<text>−12 °C < été <b>où</b></text>");
        assert_eq!(edits.ops[0]["node"], json!({"id": "text-1", "parent": "page-1", "kind": "text", "text": "−12 °C < été où", "runs": [{"font_weight": 700, "start": 13, "end": 15}]}));
        // An `&` whose tenth byte is inside a character is a word, not a cut through it.
        assert_eq!(drawn("<text>Q&Aページ &amp; &#x41;&ペ;</text>").ops[0]["node"]["text"], "Q&Aページ & A&ペ;");
    }

    #[test]
    fn a_backslash_an_odd_blank_and_an_apostrophe_read_back_as_they_were_written() {
        // A backslash before an `n` is those two characters, not a line break; a narrow or an
        // ideographic space is not a plain one.
        let nodes = vec![
            json!({"id": "path", "parent": "page-1", "kind": "text", "text": "C:\\new\nprint(\"a\\nb\")"}),
            json!({"id": "price", "parent": "page-1", "kind": "text", "text": "12\u{202f}€ 日本語\u{3000}テキスト"}),
            json!({"id": "tab", "parent": "page-1", "kind": "sticky", "text": "a\tb"}),
        ];
        let markup = write(&nodes);
        assert!(markup.contains("<text id=path>C:&#92;new<br/>print(\"a&#92;nb\")</text>"), "{markup}");
        let back = read(&markup, false);
        assert_eq!(back.warnings, Vec::<String>::new());
        let drawn = edits(&back.els, "page-1", &|_| None, &mut |_| unreachable!("every tag has its id")).unwrap();
        assert_eq!(drawn.ops.iter().map(|op| op["node"]["text"].clone()).collect::<Vec<_>>(), nodes.iter().map(|node| node["text"].clone()).collect::<Vec<_>>());
        // Written by hand, `\n` still breaks the line, and a line break of the markup's own is a blank.
        assert_eq!(drawn_text("<text>One\\nTwo\n  three &#92;n</text>"), "One\nTwo three \\n");
        // An apostrophe in a value written bare is a letter of it, not a quote that runs on past
        // the tags after it.
        let both = read("<text id=t name=Bob's>Hi</text><text id=u>It's ok</text><text id=v name='Ann' title= \"a>b\">Yo</text>", false);
        assert_eq!(both.warnings, Vec::<String>::new());
        let said: Vec<_> = both.els.iter().map(|el| (el.attrs.clone(), el.parts.clone())).collect();
        assert_eq!(said, [
            (vec![("id".into(), "t".into()), ("name".into(), "Bob's".into())], vec![Part::Text("Hi".into())]),
            (vec![("id".into(), "u".into())], vec![Part::Text("It's ok".into())]),
            (vec![("id".into(), "v".into()), ("name".into(), "Ann".into()), ("title".into(), "a>b".into())], vec![Part::Text("Yo".into())]),
        ]);
    }

    fn drawn_text(src: &str) -> Value {
        drawn(src).ops[0]["node"]["text"].clone()
    }

    #[test]
    fn a_design_stored_deeper_than_markup_nests_is_written_down_to_that_depth() {
        // A chain an older Relay stored, far past what any walk of it may follow.
        let mut nodes = vec![json!({"id": "page-1", "kind": "page"})];
        nodes.extend((1..5_000).map(|n| json!({"id": format!("f{n}"), "parent": if n == 1 { "page-1".to_string() } else { format!("f{}", n - 1) }, "kind": "group"})));
        let markup = write(&nodes);
        assert!(markup.contains(&format!("<!-- {} layers inside it nest deeper than markup is read", 4_999 - MAX_NESTING + 1)), "{}", &markup[markup.len() - 300..]);
        let back = read(&markup, false);
        assert_eq!(back.warnings, Vec::<String>::new());
    }

    #[test]
    fn tags_nested_past_any_design_are_put_beside_so_nothing_after_goes_deeper() {
        fn deepest(parts: &[Part]) -> usize {
            parts.iter().map(|part| match part { Part::El(el) => 1 + deepest(&el.parts), Part::Text(_) => 0 }).max().unwrap_or(0)
        }
        // Under the half megabyte a markup may be, this many nested tags were as many frames of
        // every walk after: past the stack, which no catching of a panic stops.
        let open = "<frame>".repeat(70_000);
        for src in [open.clone(), format!("{open}{}", "</frame>".repeat(70_000))] {
            let read = read(&src, false);
            let all = read.els.iter().map(|el| Part::El(el.clone())).collect::<Vec<_>>();
            assert_eq!(deepest(&all), MAX_NESTING);
            assert!(read.warnings[0].starts_with(&format!("line 1: tags nest more than {MAX_NESTING} deep")), "{:?}", read.warnings.first());
            // Closed, the closes of those put beside close nothing and say nothing.
            assert_eq!(read.warnings.len(), if src == open { 1 + MAX_NESTING } else { 1 });
        }
        let ops = edits(&read(&"<frame>".repeat(500), true).els, "p", &|_| None, &mut |_| "x".into()).unwrap().ops;
        assert_eq!(ops.len(), 500);
    }

    #[test]
    fn what_a_model_gets_wrong_is_put_right_and_a_text_still_being_written_stops_cleanly() {
        let loose = read("<col id=a>\n<row><text>One</row>\n</bogus>\n<text>Two", false);
        assert_eq!(loose.warnings, vec![
            "line 2: <text> was not closed; closed at line 2's </row>",
            "line 3: </bogus> closes nothing, and was passed over",
            "line 4: <text> is never closed; closed at the end",
            "line 1: <col> is never closed; closed at the end",
        ]);
        assert_eq!(loose.els.len(), 1);
        // The same text cut anywhere reads without a warning, its open tags marked.
        let whole = "<col id=a w=390>\n  <row gap=8><text>One</text></row>\n  <text color=\"#fff\">Two</text>\n</col>";
        for cut in 0..whole.len() {
            let part = read(&whole[..cut], true);
            assert_eq!(part.warnings, Vec::<String>::new(), "cut at {cut}");
            let mut n = 0;
            edits(&part.els, "page-1", &|_| None, &mut |kind| {
                n += 1;
                format!("{}-{n}", kind.name())
            }).unwrap();
        }
        let part = read(&whole[..40], true);
        assert!(part.els[0].open && part.els[0].attrs == vec![("id".to_string(), "a".to_string()), ("w".to_string(), "390".to_string())]);
        assert_eq!(edits(&read("<button>Go</button><marquee/>", false).els, "p", &|_| None, &mut |_| "x".into()).unwrap_err(),
            "line 1: <marquee> is no kind of node. The kinds are frame (also row, col), group, rect, ellipse, line, text, sticky, path, image, polygon, icon and page");
    }

    #[test]
    fn a_texts_fill_is_the_colour_of_its_words_and_bg_the_ground_behind_them() {
        let edits = drawn("<text fill=#6B6B6B>Sign in</text><text fill=#FFE58A color=#141414>Marked</text><text bg=#FFE58A>Ground</text><text id=old-text fill=#fff/><rect fill=#fff/>");
        let node = |at: usize| &edits.ops[at]["node"];
        assert_eq!((&node(0)["color"], &node(0)["fill"]), (&json!("#6B6B6B"), &Value::Null));
        // With a colour of its own beside it, a fill is the ground, as `bg` always is.
        assert_eq!((&node(1)["color"], &node(1)["fill"]), (&json!("#141414"), &json!("#FFE58A")));
        assert_eq!((&node(2)["color"], &node(2)["fill"]), (&Value::Null, &json!("#FFE58A")));
        assert_eq!(node(4)["fill"], "#fff");
        // Written back, the ground is `bg`, so it reads as it was.
        assert_eq!(write(&[json!({"id": "t", "kind": "text", "parent": "page-1", "text": "Ground", "fill": "#FFE58A"})]), "<text id=t bg=#FFE58A>Ground</text>\n");
    }

    #[test]
    fn a_stack_in_a_column_is_as_wide_as_it_unless_either_says_otherwise() {
        let edits = drawn("<col id=a w=390><col id=form><row id=field h=52/></col><col id=chip w=hug/><row id=bar><col id=side/></row></col><col id=b w=390 items=center><col id=card/></col>");
        let wide = |id: &str| edits.ops.iter().find(|op| op["node"]["id"] == id).map(|op| op["node"]["w_sizing"].clone()).unwrap();
        assert_eq!((wide("form"), wide("field"), wide("bar")), (json!("fill"), json!("fill"), json!("fill")));
        // Not one that says its width, one in a row, or one in a column that places its children.
        assert_eq!((wide("chip"), wide("side"), wide("card")), (json!("hug"), json!("hug"), json!("hug")));
        // Written back, each says only what a tag with no width would not be given.
        let nodes: Vec<Value> = edits.ops.iter().map(|op| op["node"].clone()).collect();
        let markup = write(&nodes);
        assert!(markup.contains("<col id=form>") && markup.contains("<row id=field h=52/>") && markup.contains("<col id=chip w=hug/>") && markup.contains("<col id=side/>") && markup.contains("<col id=card/>"), "{markup}");
    }

    /// The node with `id` that `src` draws.
    fn made<'a>(edits: &'a Edits, id: &str) -> &'a Value {
        edits.ops.iter().map(|op| &op["node"]).find(|node| node["id"] == id).unwrap_or_else(|| panic!("no {id}: {:?}", edits.ops))
    }

    fn placed(src: &str) -> Edits {
        let whole = read(src, false);
        let out = super::super::parts::place(whole.els, &|_| None).unwrap();
        let mut n = 0;
        let mut edits = edits(&out.els, "page-1", &|_| None, &mut |kind| {
            n += 1;
            format!("{}-{n}", kind.name())
        }).unwrap();
        edits.warnings.splice(0..0, out.warnings);
        edits
    }

    #[test]
    fn a_value_no_field_can_hold_costs_that_value_and_not_the_drawing() {
        let edits = drawn("<col id=a w=300 radius=big opacity=5 fill=reddish pad=12><text id=t size=14 weight=heavyish>Hi</text></col>");
        let a = made(&edits, "a");
        assert!(["radius", "opacity", "fill"].iter().all(|field| a.get(field).is_none()) && a["w"] == 300 && a["padding"] == json!([12]), "{a}");
        assert_eq!(made(&edits, "t")["text"], "Hi");
        let warned = edits.warnings.join("\n");
        assert_eq!(edits.warnings.len(), 4, "{warned}");
        assert!(["radius", "opacity", "fill", "font_weight"].iter().all(|field| warned.contains(field)) && warned.contains("it was left out"), "{warned}");
    }

    #[test]
    fn a_share_of_a_frame_is_that_much_of_what_it_leaves_inside() {
        let edits = drawn("<row id=bar w=420 h=100 pad=10 justify=space-around><rect id=half w=50% h=25%/><rect id=all w=100%/></row><row id=free><rect id=lost w=30%/></row>");
        assert_eq!((&made(&edits, "half")["w"], &made(&edits, "half")["h"]), (&json!(200), &json!(20)));
        assert_eq!(made(&edits, "all")["w_sizing"], "fill");
        assert_eq!(made(&edits, "lost")["w_sizing"], "fill");
        assert_eq!(made(&edits, "bar")["justify"], "space_around");
        assert_eq!(edits.warnings.len(), 1, "{:?}", edits.warnings);
        assert!(edits.warnings[0].contains("30% of a frame with no width"), "{:?}", edits.warnings);
    }

    #[test]
    fn a_grid_is_drawn_from_how_a_style_sheet_has_one() {
        let edits = drawn(r#"<grid id=cards w=620 grid-template-columns="repeat(3, 1fr)" gap=10 row-gap=20 justify=space-evenly items=baseline>
 <col id=wide grid-column="span 2"/><rect id=part w=50% h=20/></grid>
<grid id=two w=400 columns="120 1fr auto"><col id=card><rect id=pic w=fill aspect=16/9/><text id=t>Hi</text></col><button id=ok>OK</button><col id=pin absolute/></grid>
<grid id=three w=400><rect id=shot aspect=1.5/></grid>"#);
        assert_eq!(edits.warnings, Vec::<String>::new());
        let cards = made(&edits, "cards");
        assert_eq!((&cards["layout"], &cards["columns"], &cards["row_gap"], &cards["justify"], &cards["items"], &cards["h_sizing"]), (&json!("grid"), &json!(3), &json!(20), &json!("space_evenly"), &json!("baseline"), &json!("hug")));
        // Its items stand on a baseline, so a card there is as tall as it needs.
        let wide = made(&edits, "wide");
        assert_eq!((&wide["col_span"], &wide["w_sizing"], &wide["h_sizing"]), (&json!(2), &json!("fill"), &json!("hug")));
        assert_eq!(made(&edits, "part")["w"], 100, "half its column");
        assert_eq!(made(&edits, "two")["columns"], json!([120, "1fr", "hug"]));
        let sides = |id: &str| (made(&edits, id)["w_sizing"].clone(), made(&edits, id)["h_sizing"].clone());
        assert_eq!(sides("card"), (json!("fill"), json!("fill")), "a card fills its cell");
        assert_eq!((sides("ok"), sides("pin")), ((json!("hug"), json!("hug")), (json!("hug"), json!("hug"))));
        assert_eq!((&made(&edits, "pic")["aspect"], made(&edits, "pic").get("h")), (&json!(1.7778), None));
        assert_eq!((&made(&edits, "shot")["aspect"], &made(&edits, "shot")["w_sizing"]), (&json!(1.5), &json!("fill")));
        // What fits as many as it can is a wrap's to do.
        let edits = drawn(r#"<grid id=g w=600 columns="repeat(auto-fit, minmax(200px, 1fr))"><text id=t margin=8 align_self=end>Hi</text></grid>"#);
        let warned = edits.warnings.join("\n");
        assert!(warned.contains("layout wrap") && warned.contains("use gap or padding"), "{warned}");
        assert_eq!((made(&edits, "g").get("columns"), &made(&edits, "t")["align_self"]), (None, &json!("end")));
    }

    #[test]
    fn a_web_pages_tags_and_colours_are_drawn_with_ids_that_follow_from_theirs() {
        let edits = placed(r#"<col id=form w=320 fill="rgba(0,0,0,.5)">
  <h1 id=big>Sign up</h1>
  <input id=mail placeholder="Email">
  <input id=ok type=checkbox checked label="Keep me in">
  <hr>
  <ul id=list><li>One</li><li>Two <b>bold</b></li></ul>
  <table id=t><tr><th>Name</th><th>Sum</th></tr><tr><td>Ann</td><td>4</td></tr></table>
  <svg id=art w=48 viewBox="0 0 24 24"><circle cx=12 cy=12 r=10 fill=red /></svg>
</col>"#);
        assert_eq!(edits.warnings, Vec::<String>::new());
        assert_eq!(made(&edits, "form")["fill"], "#00000080");
        assert_eq!((&made(&edits, "big")["font_size"], &made(&edits, "big")["font_weight"]), (&json!(32), &json!(700)));
        assert_eq!((&made(&edits, "mail")["layout"], &made(&edits, "mail.1")["text"]), (&json!("row"), &json!("Email")));
        assert!(edits.ops.iter().any(|op| op["node"]["icon"] == "check") && edits.ops.iter().any(|op| op["node"]["text"] == "Keep me in"));
        for words in ["One", "Two bold", "Name", "Ann", "4"] {
            assert!(edits.ops.iter().any(|op| op["node"]["text"] == words), "{words}: {:?}", edits.ops);
        }
        let shape = edits.ops.iter().map(|op| &op["node"]).find(|node| node["parent"] == "art").unwrap();
        assert_eq!((&shape["kind"], &shape["fill"], &shape["x"], &shape["y"]), (&json!("path"), &json!("#FF0000"), &json!(4), &json!(4)));
        let ids: std::collections::BTreeSet<_> = edits.ops.iter().map(|op| op["node"]["id"].to_string()).collect();
        assert_eq!(ids.len(), edits.ops.len());
    }

    #[test]
    fn a_button_in_a_column_is_as_wide_as_its_words() {
        let edits = placed("<col id=c w=400 h=300><button id=go>Go</button><chip id=new>New</chip><row id=bar>x</row><button id=wide w=fill>Wide</button><button id=set w=120>Set</button></col>");
        let sizing = |id: &str| made(&edits, id).get("w_sizing").cloned();
        assert_eq!((sizing("go"), sizing("new"), sizing("bar"), sizing("wide"), sizing("set")), (Some(json!("hug")), Some(json!("hug")), Some(json!("fill")), Some(json!("fill")), None));
        assert_eq!(made(&edits, "set")["w"], 120);
    }

    #[test]
    fn a_flowcharts_shapes_hold_their_words_and_a_ratio_gives_the_other_side() {
        let edits = placed("<database id=db w=120 h=90 fill=#fff stroke=#111>Users</database><cloud id=net w=200 h=100/><speech id=say>Hi</speech><image id=pic w=320 aspect=16/9 src=a.png/>");
        assert_eq!(edits.warnings, Vec::<String>::new());
        let db = made(&edits, "db");
        assert_eq!((&db["w"], &db["h"], &db["layout"], db.get("stroke")), (&json!(120), &json!(90), &json!("row"), None));
        let body = made(&edits, "db.1");
        assert_eq!((&body["kind"], &body["fill"], &body["stroke"], &body["absolute"], &body["x"], &body["y"]), (&json!("path"), &json!("#fff"), &json!("#111"), &json!(true), &json!(0), &json!(0)));
        assert!(made(&edits, "db.2").get("fill").is_none(), "its lip is a line over it");
        assert_eq!(made(&edits, "db.3")["text"], "Users");
        for id in ["net.1", "say.1"] {
            let far = |at: usize| made(&edits, id)["points"].as_array().unwrap().iter().map(|p| p[at].as_f64().unwrap()).fold(0., f64::max);
            assert_eq!((far(0), far(1)), if id == "net.1" { (200., 100.) } else { (160., 96.) }, "{id}");
        }
        assert_eq!(made(&edits, "pic")["h"], 180);
    }

    #[test]
    fn path_data_is_drawn_and_a_hole_in_it_stays_one() {
        let edits = placed(r##"<path id=tri d="M10 10 L50 10 L30 40 Z" fill=#fff/><path id=ring d="M0 0H40V40H0ZM10 10V30H30V10Z" fill=#fff/><path id=bad d="oops" fill=#fff/>"##);
        let tri = made(&edits, "tri");
        assert_eq!((&tri["x"], &tri["y"], &tri["points"], &tri["closed"]), (&json!(10), &json!(10), &json!([[0, 0], [40, 0], [40, 0], [20, 30]]), &json!(true)));
        // One outline that goes round both squares, so what is between them alone is filled.
        let ring = made(&edits, "ring");
        assert_eq!((&ring["kind"], ring["points"].as_array().map(Vec::len)), (&json!("path"), Some(22)), "{ring}");
        assert_eq!((&ring["stroke"], &tri["stroke"]), (&json!("#00000000"), &json!("#00000000")), "what says no stroke has none, as in a page");
        assert!(edits.warnings.len() == 1 && edits.warnings[0].contains("<path>: d:"), "{:?}", edits.warnings);
    }

    #[test]
    fn labels_heads_sides_and_tones_are_written_short_both_ways() {
        let markup = r##"<page id=page-1 fill=#161514>
 <line id=yes size=13 stroke=#888888 arrow_start=bar arrow_end=open from=a to=b from_side=right to_side=left route=elbow stroke_width=2 color=#FFFFFF>yes</line>
 <text id=big gradient="linear 90 #4C9DFF #A178FF" stroke=#000000 stroke_width=2 stroke_align=center>Big</text>
 <image id=face w=80 h=80 src=0123456789abcdef0123.png position="0.5 0" adjust="brightness 1.2 grayscale 1"/>
 <polygon id=star w=40 h=40 r=6 star=0.5/>
</page>
"##;
        let read_back = |markup: &str| -> Vec<Value> {
            let back = read(markup, false);
            assert_eq!(back.warnings, Vec::<String>::new());
            let drawn = edits(&back.els, "page-1", &|_| None, &mut |_| unreachable!("every tag has its id")).unwrap();
            assert_eq!(drawn.warnings, Vec::<String>::new());
            drawn.ops.iter().map(|op| op["node"].clone()).collect()
        };
        let nodes = read_back(markup);
        assert_eq!((&nodes[1]["arrow_end"], &nodes[1]["text"]), (&json!("open"), &json!("yes")));
        assert_eq!((&nodes[3]["position"], &nodes[3]["adjust"]), (&json!([0.5, 0]), &json!({"brightness": 1.2, "grayscale": 1})));
        // As they are stored, written out, they read as the same nodes.
        let stored = |nodes: &[Value]| -> Vec<Value> {
            nodes.iter().map(|node| {
                let node = crate::design::Node::read(node.clone()).unwrap();
                assert_eq!((node.check_new(), node.validate()), (Ok(()), Ok(())));
                Value::Object(node.to_map())
            }).collect()
        };
        let first = stored(&nodes);
        assert_eq!((&first[1]["arrow_end"], &first[1]["arrow_end_kind"], &first[1]["arrow_start_kind"]), (&json!(true), &json!("open"), &json!("bar")));
        let out = write(&first);
        assert!(out.contains(" arrow_start=bar arrow_end=open ") && !out.contains("_kind") && out.contains(">yes</line>"), "{out}");
        assert_eq!(stored(&read_back(&out)), first, "{out}");
        // As a web page says it.
        let css = read_back(r#"<image id=i w=9 h=9 src=0123456789abcdef0123.png object-fit=contain object-position=top filter="brightness(120%)"/><line id=l points="0,0 9,9" marker-end=circle/>"#);
        assert_eq!((&css[0]["position"], &css[0]["adjust"], &css[1]["arrow_end"]), (&json!([0.5, 0]), &json!({"brightness": 1.2}), &json!("circle")));
    }

    #[test]
    fn a_design_written_as_markup_reads_back_as_the_same_nodes() {
        let nodes = vec![
            json!({"id": "page-1", "kind": "page", "name": "Main page", "fill": "#161514"}),
            json!({"id": "shot", "parent": "page-1", "kind": "frame", "name": "Log in · \"iPhone\"", "x": 80, "y": 40, "w": 390, "h": 844, "layout": "column", "gap": 16, "padding": [72, 24, 32, 24]}),
            json!({"id": "title", "parent": "shot", "kind": "text", "text": "8.4 km <today>\nA & B", "font_size": 30, "font_weight": 700, "runs": [{"start": 4, "end": 6, "color": "#8C877F", "font_size": 14}]}),
            json!({"id": "odd", "parent": "shot", "kind": "text", "text": " two  blanks ", "w_sizing": "fill"}),
            json!({"id": "card", "parent": "shot", "kind": "frame", "layout": "row", "w_sizing": "fill", "h_sizing": "hug", "fill": "#00000000", "radius": 12,
                "shadow": {"x": 0, "y": 4, "blur": 16, "color": "#0000001F"}, "clip": false, "justify": "space_between"}),
            json!({"id": "white", "parent": "card", "kind": "frame", "w": 40, "h": 40, "shadows": [{"blur": 4, "color": "#4AF0FFCC"}]}),
            json!({"id": "ring", "parent": "card", "kind": "ellipse", "w": 24, "h": 24, "arc": {"start": 0, "sweep": 252, "inner": 0.82, "cap": "round"},
                "gradient": {"kind": "conic", "angle": 350, "stops": [{"at": 0, "color": "#4C9DFF"}, {"at": 0.5, "color": "#fff"}, {"at": 1, "color": "#A178FF"}]}}),
            json!({"id": "plot", "parent": "card", "kind": "frame", "w": 200, "h": 120, "fill": "$card", "chart": {"kind": "bar", "labels": ["Jan", "it's"], "series": [{"name": "Spent", "values": [420, 380]}]}}),
            json!({"id": "plot.bar-0-0", "parent": "plot", "kind": "rect", "generated": true, "w": 10, "h": 10}),
            json!({"id": "wire", "parent": "shot", "kind": "line", "points": [[0, 0], [40.5, 0]], "stroke": "#fff", "arrow_end": true, "absolute": true}),
            json!({"id": "cells", "parent": "shot", "kind": "frame", "layout": "grid", "w_sizing": "fill", "h_sizing": "hug", "fill": "#00000000", "columns": [120, "1fr", "hug"], "gap": 8, "row_gap": 12}),
            json!({"id": "one", "parent": "cells", "kind": "frame", "layout": "column", "w_sizing": "fill", "h_sizing": "fill", "fill": "#00000000", "col_span": 2}),
            json!({"id": "snap", "parent": "one", "kind": "image", "src": "a.png", "w_sizing": "fill", "aspect": 1.7778}),
            json!({"id": "two", "parent": "cells", "kind": "frame", "layout": "row", "w_sizing": "hug", "h_sizing": "hug", "fill": "#00000000", "align_self": "end"}),
            json!({"id": "even", "parent": "shot", "kind": "frame", "layout": "grid", "w_sizing": "hug", "h_sizing": "hug", "fill": "#00000000", "columns": 3, "items": "baseline"}),
        ];
        let markup = write(&nodes);
        assert_eq!(markup, r##"<page id=page-1 name="Main page" fill=#161514>
 <col id=shot name='Log in · "iPhone"' x=80 y=40 w=390 h=844 gap=16 pad="72 24 32 24">
  <text id=title size=30 weight=700>8.4 <span color=#8C877F size=14>km</span> &lt;today&gt;<br/>A &amp; B</text>
  <text id=odd w=fill text=" two  blanks "/>
  <row id=card r=12 shadow="0 4 16 #0000001F" clip=false justify=space_between>
   <frame id=white w=40 h=40 fill=#FFFFFF shadows='[{"blur":4,"color":"#4AF0FFCC"}]'/>
   <ellipse id=ring w=24 h=24 arc="0 252 0.82 round" gradient="conic 350 #4C9DFF #fff #A178FF"/>
   <frame id=plot w=200 h=120 fill=$card chart='{"kind":"bar","labels":["Jan","it&#39;s"],"series":[{"name":"Spent","values":[420,380]}]}'/>
  </row>
  <line id=wire points="0,0 40.5,0" stroke=#fff arrow_end absolute/>
  <grid id=cells columns="120 1fr hug" gap=8 row_gap=12>
   <col id=one col_span=2>
    <image id=snap w=fill src=a.png aspect=1.7778/>
   </col>
   <row id=two w=hug h=hug align_self=end/>
  </grid>
  <grid id=even w=hug columns=3 items=baseline/>
 </col>
</page>
"##);
        let back = read(&markup, false);
        assert_eq!(back.warnings, Vec::<String>::new());
        let drawn = edits(&back.els, "page-1", &|_| None, &mut |_| unreachable!("every tag has its id")).unwrap();
        assert_eq!(drawn.warnings, Vec::<String>::new());
        // The one difference: a frame's white, which markup has to say, is then stored as said.
        let stored: Vec<Value> = nodes.iter().filter(|node| node["generated"] != true).cloned().map(|mut node| {
            if node["id"] == "white" {
                node["fill"] = json!("#FFFFFF");
            }
            node
        }).collect();
        let read: Vec<Value> = drawn.ops.iter().map(|op| op["node"].clone()).collect();
        assert_eq!(read, stored);
    }
}
