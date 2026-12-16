//! A `design.draw` call read while its input is still being written, so a window can draw what
//! the call will add before it runs.
//!
//! [`read`] takes the JSON of the call's input as far as it is written and answers what it says
//! so far; [`edits`] turns the markup so far into the edits `design.draw` would apply. Neither
//! refuses: what cannot be read yet is left out, and the call itself, once whole, is judged by
//! the engine.

use super::markup;
use super::{parts, NodeKind, NodeOp};
use serde::Deserialize;

/// What a `design.draw` call says so far.
#[derive(Debug, Default, PartialEq)]
pub struct Draft {
    pub design_id: Option<i64>,
    pub page: Option<String>,
    pub title: Option<String>,
    /// The markup as far as it is written: `None` before it begins.
    pub markup: Option<String>,
}

/// A JSON string at the start of `text`, as far as it is written: what it says, whether it is
/// closed, and what follows it. An escape cut off at the end is left out.
fn string(text: &str) -> Option<(String, bool, &str)> {
    let mut chars = text.strip_prefix('"')?.char_indices();
    let from = &text[1..];
    let mut said = String::new();
    // Four hex digits after `\u`, when all four are written.
    let hex = |chars: &mut std::str::CharIndices| -> Option<u32> {
        let mut code = 0;
        for _ in 0..4 {
            code = code * 16 + chars.next()?.1.to_digit(16)?;
        }
        Some(code)
    };
    while let Some((at, c)) = chars.next() {
        match c {
            '"' => return Some((said, true, &from[at + 1..])),
            '\\' => {
                let Some((_, escaped)) = chars.next() else { break };
                match escaped {
                    'n' => said.push('\n'),
                    't' => said.push('\t'),
                    'r' => said.push('\r'),
                    'b' => said.push('\u{8}'),
                    'f' => said.push('\u{c}'),
                    'u' => {
                        let Some(first) = hex(&mut chars) else { break };
                        let code = if (0xD800..0xDC00).contains(&first) {
                            // The first half of a pair: the second is written as its own escape.
                            if chars.next().map(|(_, c)| c) != Some('\\') || chars.next().map(|(_, c)| c) != Some('u') {
                                break;
                            }
                            let Some(second) = hex(&mut chars) else { break };
                            0x10000 + ((first - 0xD800) << 10) + (second.wrapping_sub(0xDC00) & 0x3FF)
                        } else {
                            first
                        };
                        said.push(char::from_u32(code).unwrap_or('\u{FFFD}'));
                    }
                    other => said.push(other),
                }
            }
            c => said.push(c),
        }
    }
    Some((said, false, ""))
}

/// Where a value that is no string ends: at the `,` or `}` after it, once that is written.
fn ends(text: &str) -> Option<usize> {
    let (mut deep, mut quoted, mut escaped) = (0usize, false, false);
    for (at, c) in text.char_indices() {
        if quoted {
            (quoted, escaped) = (escaped || c != '"', !escaped && c == '\\');
            continue;
        }
        match c {
            '"' => quoted = true,
            '[' | '{' => deep += 1,
            ']' | '}' if deep > 0 => deep -= 1,
            ',' | '}' if deep == 0 => return Some(at),
            _ => {}
        }
    }
    None
}

/// What the input of a `design.draw` call says, as far as it is written. A model writes the
/// fields in the order it likes, the markup often first: what is not written yet is `None`, and
/// only the markup is taken before it is whole.
pub fn read(writing: &str) -> Draft {
    let mut draft = Draft::default();
    let Some(mut rest) = writing.trim_start().strip_prefix('{') else { return draft };
    loop {
        rest = rest.trim_start_matches(|c: char| c.is_whitespace() || c == ',');
        let Some((key, true, after)) = string(rest) else { break };
        let Some(value) = after.trim_start().strip_prefix(':').map(str::trim_start) else { break };
        if value.starts_with('"') {
            let Some((said, whole, after)) = string(value) else { break };
            match key.as_str() {
                "markup" => draft.markup = Some(said),
                "page" if whole => draft.page = Some(said),
                "title" if whole => draft.title = Some(said),
                _ => {}
            }
            if !whole {
                break;
            }
            rest = after;
        } else {
            let Some(end) = ends(value) else { break };
            if key == "design_id" {
                draft.design_id = value[..end].trim().parse().ok();
            }
            rest = &value[end..];
        }
    }
    draft
}

/// The edits the markup written so far stands for, on `page`: what `design.draw` would apply if
/// it ended here. A tag cut off in the middle is left out and one left open is taken as it
/// stands. A tag that gives no id gets `draft-<kind>-<n>`, the same on every reading as the
/// markup grows; the engine names it otherwise when the call runs. `known` answers the kind of
/// a node the design has, `kept` the markup of a part it keeps, and `frames` are the page's own
/// frames as [`markup::beside`] takes them. `None` when what is written does not read as edits
/// (a tag that is no kind of node, a part that cannot be one): what was read before still holds.
pub fn edits(
    markup: &str, page: &str, known: &dyn Fn(&str) -> Option<NodeKind>, kept: &dyn Fn(&str) -> Option<String>, frames: impl IntoIterator<Item = (f64, f64, f64)>,
) -> Option<Vec<NodeOp>> {
    let placed = parts::place(markup::read(markup, true).els, kept).ok()?;
    let mut made = 0;
    let mut fresh = |kind: NodeKind| {
        made += 1;
        format!("draft-{}-{made}", kind.name())
    };
    let mut edits = markup::edits(&placed.els, page, known, &mut fresh).ok()?;
    markup::beside(&mut edits, frames);
    // An edit whose values do not read yet is left out; the call itself will be judged whole.
    Some(edits.ops.iter().filter_map(|edit| NodeOp::deserialize(edit).ok()).collect())
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::{json, Value};

    #[test]
    fn a_call_is_read_as_far_as_it_is_written() {
        assert_eq!(read(""), Draft::default());
        assert_eq!(read("{\"mark"), Draft::default());
        assert_eq!(read("{\"markup\": \"").markup.as_deref(), Some(""));
        // An escape cut in the middle waits for its end.
        assert_eq!(read(r#"{"markup": "<col pad=\"72 24\">\n<text>A\"#).markup.as_deref(), Some("<col pad=\"72 24\">\n<text>A"));
        assert_eq!(read(r#"{"markup": "café \ud83d"#).markup.as_deref(), Some("café "));
        assert_eq!(read(r#"{"markup": "café 😀!"#).markup.as_deref(), Some("café 😀!"));
        // The fields come in the order the model likes, and a number counts once it is ended.
        assert_eq!(read(r#"{"design_id": 1"#).design_id, None);
        let first = read(r#"{"design_id": 12, "page": "Flows", "markup": "<frame"#);
        assert_eq!((first.design_id, first.page.as_deref(), first.markup.as_deref()), (Some(12), Some("Flows"), Some("<frame")));
        let last = read(r#"{"markup": "<frame/>", "title": "Phone login", "base_rev": 3, "design_id": 7}"#);
        assert_eq!((last.design_id, last.title.as_deref(), last.markup.as_deref()), (Some(7), Some("Phone login"), Some("<frame/>")));
        // A name half written is not a name yet.
        assert_eq!(read(r#"{"markup": "<frame/>", "title": "Phone lo"#).title, None);
    }

    fn drawn(markup: &str, frames: &[(f64, f64, f64)]) -> Vec<Value> {
        let known = |id: &str| (id == "home").then_some(NodeKind::Frame);
        let kept = |name: &str| (name == "chip").then(|| "<part name=chip label=\"\"><text size=12>{label}</text></part>".to_string());
        edits(markup, "page-1", &known, &kept, frames.iter().copied()).unwrap().iter().map(|op| serde_json::to_value(op).unwrap()).collect()
    }

    #[test]
    fn a_markup_still_being_written_draws_what_is_whole_and_what_is_open() {
        // The screen is open, its title is being written, and the next tag is cut in the middle.
        let ops = drawn("<col id=login w=390 h=844 fill=#fff>\n<text size=30>Welcome ba", &[(0., 40., 300.), (500., 40., 0.)]);
        assert_eq!(ops.len(), 2);
        // Beside the frame that reaches furthest right: the one with no width counts 400 wide.
        assert_eq!((&ops[0]["node"]["id"], &ops[0]["node"]["x"], &ops[0]["node"]["y"]), (&json!("login"), &json!(980.0), &json!(40.0)));
        assert_eq!((&ops[1]["node"]["id"], &ops[1]["node"]["parent"], &ops[1]["node"]["text"]), (&json!("draft-text-1"), &json!("login"), &json!("Welcome ba")));
        let more = drawn("<col id=login w=390 h=844 fill=#fff>\n<text size=30>Welcome back</text>\n<rect w=342 h=5", &[]);
        assert_eq!((more.len(), &more[1]["node"]["id"], &more[1]["node"]["text"]), (2, &json!("draft-text-1"), &json!("Welcome back")));
    }

    #[test]
    fn a_draft_changes_what_the_design_has_and_places_the_parts_it_keeps() {
        let ops = drawn("<frame id=home fill=#101010><chip label=New/>", &[]);
        assert_eq!((&ops[0]["op"], &ops[0]["id"], &ops[0]["set"]["fill"]), (&json!("update"), &json!("home"), &json!("#101010")));
        assert_eq!((&ops[1]["op"], &ops[1]["node"]["parent"], &ops[1]["node"]["text"]), (&json!("add"), &json!("home"), &json!("New")));
        // What does not read as edits yet is no draft.
        assert!(edits("<nonsense>", "page-1", &|_| None, &|_| None, []).is_none());
    }
}
