//! What a reply points at: `[Desk](relay:design/12/desk)`. Alone on its line a link is a card, with
//! a picture where there is one and the key that opens it beside the chat; in a sentence it is a
//! link that opens the same thing. A file named the way agents name one (`[rows.rs](src/rows.rs#L40)`)
//! opens in the chat's Files, and a picture (`![The page](shots/page.png)`) is shown. Nothing here
//! draws: the window does.

use std::ops::Range;
use std::path::{Component, Path};

/// Something a link opens.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Place {
    /// A design of the chat's project, at one of its layers when that is named.
    Design { id: i64, layer: Option<String> },
    /// A file of the chat's folder, from its root.
    File(String),
    /// What the chat changed in a file of its folder, or in all of them.
    Change(Option<String>),
    /// A picture's file: from the folder's root, or anywhere on this machine.
    Picture(String),
    /// A video of the project.
    Video(i64),
    /// A page of the web, or an address to write to.
    Web(String),
}

/// `%20` and its like as the characters they stand for; one that is no such thing stays.
fn plain(text: &str) -> String {
    let (bytes, mut out, mut at) = (text.as_bytes(), Vec::with_capacity(text.len()), 0);
    while at < bytes.len() {
        let code = (bytes[at] == b'%').then(|| text.get(at + 1..at + 3)).flatten().and_then(|two| u8::from_str_radix(two, 16).ok());
        out.push(code.unwrap_or(bytes[at]));
        at += if code.is_some() { 3 } else { 1 };
    }
    String::from_utf8(out).unwrap_or_else(|_| text.to_string())
}

/// A path without the line it names: `src/rows.rs#L40-L52`, `src/rows.rs:40:3`.
fn lineless(path: &str) -> &str {
    let path = path.rsplit_once("#L").filter(|(_, line)| line.starts_with(|c: char| c.is_ascii_digit())).map_or(path, |(path, _)| path);
    let number = |text: &str| !text.is_empty() && text.bytes().all(|b| b.is_ascii_digit() || b == b'-');
    (0..2).fold(path, |path, _| path.rsplit_once(':').filter(|(_, line)| number(line)).map_or(path, |(path, _)| path))
}

/// `path` from `root`, when it is a file inside it.
fn inside(path: &str, root: &str) -> Option<String> {
    let path = Path::new(path);
    let path = if path.is_absolute() { path.strip_prefix(Some(root).filter(|root| !root.is_empty())?).ok()? } else { path };
    let parts: Vec<&str> = path.components().filter(|part| *part != Component::CurDir).map(|part| match part {
        Component::Normal(name) => name.to_str(),
        _ => None,
    }).collect::<Option<_>>()?;
    (!parts.is_empty()).then(|| parts.join("/"))
}

/// The kinds of picture a window shows.
pub fn is_picture(path: &str) -> bool {
    Path::new(path).extension().and_then(|ext| ext.to_str()).is_some_and(|ext| matches!(ext.to_ascii_lowercase().as_str(), "png" | "jpg" | "jpeg" | "gif" | "webp"))
}

impl Place {
    /// What `to`, a link's address, opens in a chat whose folder is `root`. `None` for one that
    /// opens nothing here: a file outside the folder, a scheme Relay does not know.
    pub fn read(to: &str, root: &str) -> Option<Place> {
        let to = to.trim();
        if let Some(at) = to.strip_prefix("relay:") {
            let at = at.trim_start_matches('/');
            let (kind, rest) = at.split_once('/').unwrap_or((at, ""));
            let rest = plain(rest);
            return match kind {
                "design" => {
                    let (id, layer) = rest.split_once('/').unwrap_or((&rest, ""));
                    Some(Place::Design { id: id.parse().ok().filter(|id| *id > 0)?, layer: Some(layer.trim_matches('/').to_string()).filter(|layer| !layer.is_empty()) })
                }
                "file" => inside(lineless(&rest), root).map(Place::File),
                "change" | "changes" if rest.is_empty() => Some(Place::Change(None)),
                "change" | "changes" => inside(lineless(&rest), root).map(|path| Place::Change(Some(path))),
                "picture" | "image" => Some(rest).filter(|path| is_picture(path)).map(Place::Picture),
                "video" => rest.parse().ok().filter(|id| *id > 0).map(Place::Video),
                _ => None,
            };
        }
        if ["http://", "https://", "mailto:"].iter().any(|scheme| to.get(..scheme.len()).is_some_and(|start| start.eq_ignore_ascii_case(scheme))) {
            return Some(Place::Web(to.to_string()));
        }
        let path = plain(to.strip_prefix("file://").unwrap_or(to));
        let path = lineless(&path);
        // `data:`, `javascript:`, `#heading`: no file.
        if path.is_empty() || path.starts_with('#') || path.split('/').next().is_some_and(|first| first.contains(':')) {
            return None;
        }
        match inside(path, root) {
            Some(path) if is_picture(&path) => Some(Place::Picture(path)),
            Some(path) => Some(Place::File(path)),
            None => (Path::new(path).is_absolute() && is_picture(path)).then(|| Place::Picture(path.to_string())),
        }
    }
}

/// A link on a line of its own.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Card {
    /// What the agent calls it; may be empty.
    pub words: String,
    /// Its address as written: [`Place::read`] says what it opens.
    pub to: String,
}

impl Card {
    /// The card a line is: `[words](relay:…)` or `![words](a picture)` and nothing else, as an
    /// item of a list or not. A file or a web page linked the usual way stays a link.
    pub fn read(line: &str) -> Option<Card> {
        let line = line.trim();
        let line = ["- ", "* ", "+ "].iter().find_map(|mark| line.strip_prefix(mark)).unwrap_or(line).trim_start();
        let (shown, link) = line.strip_prefix('!').map_or((false, line), |rest| (true, rest));
        let (words, to) = link.strip_prefix('[')?.strip_suffix(')')?.split_once("](")?;
        // A second link on the line makes it a sentence.
        if to.contains("](") || words.contains('\n') {
            return None;
        }
        let to = to.strip_prefix('<').and_then(|to| to.strip_suffix('>')).unwrap_or(to).trim();
        let relays = to.starts_with("relay:") && Place::read(to, "").is_some_and(|place| !matches!(place, Place::File(_)))
            || to.starts_with("relay:file/");
        let picture = shown && !relays && !matches!(Place::read(to, ""), Some(Place::Web(_)))
            && is_picture(lineless(&plain(to)));
        (relays || picture).then(|| Card { words: words.trim().trim_matches(['*', '`']).to_string(), to: to.to_string() })
    }
}

/// Whether what was said may hold a card: the quick look before it is cut into pieces.
pub fn may_hold(text: &str) -> bool {
    text.contains("](relay:") || text.contains("![")
}

/// `text` without a card still being written on its last line, so half an address is never shown.
pub(crate) fn unfinished(line: &str) -> bool {
    let start = line.trim_start().trim_start_matches(['-', '*', '+', ' ']);
    (start.starts_with('[') && start.contains("](relay:") || start.starts_with("![")) && !start.contains(')')
}

/// A web address in words a person or an agent wrote. `at` is the stretch of the text it takes,
/// `shown` the words a link draws (the address itself, or the words of `[words](address)`), and
/// `to` where it opens.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Web {
    pub at: Range<usize>,
    pub shown: Range<usize>,
    pub to: String,
}

/// The web addresses in `text`, in order: `http://` or `https://` on a word's start, bare or as
/// `[words](address)`. Punctuation that ends a sentence, and a closing bracket the address does
/// not open, is not part of it.
pub fn web(text: &str) -> Vec<Web> {
    let mut found = Vec::new();
    let mut from = 0;
    while let Some(start) = scheme_at(text, from) {
        let end = start + address_len(&text[start..]);
        from = end.max(start + 1);
        // The scheme alone is no address.
        if text[start..end].find("://").is_none_or(|at| at + 3 >= end - start) {
            continue;
        }
        // Inside `[words](address)`: the link is the words, and the brackets and address go with it.
        let markdown = text[..start].strip_suffix("](").and_then(|before| {
            let open = before.rfind('[')?;
            let words = &before[open + 1..];
            (!words.contains(']') && text[end..].starts_with(')')).then_some((open, start - 2))
        });
        found.push(match markdown {
            Some((open, close)) => {
                from = end + 1;
                Web { at: open..end + 1, shown: open + 1..close, to: text[start..end].to_string() }
            }
            None => Web { at: start..end, shown: start..end, to: text[start..end].to_string() },
        });
    }
    found
}

/// The first `http://` or `https://` at or after `from` that starts a word.
fn scheme_at(text: &str, from: usize) -> Option<usize> {
    let bytes = text.as_bytes();
    (from..bytes.len()).find(|&at| {
        text.is_char_boundary(at)
            && [&b"http://"[..], &b"https://"[..]].iter().any(|scheme| bytes[at..].get(..scheme.len()).is_some_and(|head| head.eq_ignore_ascii_case(scheme)))
            && !text[..at].chars().next_back().is_some_and(|c| c.is_alphanumeric() || matches!(c, '/' | '@' | '.'))
    })
}

/// The length of the address that starts `text`: up to a space or a character no address holds,
/// without the punctuation that ends a sentence and a closing bracket it does not open.
fn address_len(text: &str) -> usize {
    let end = text.find(|c: char| c.is_whitespace() || matches!(c, '<' | '>' | '"' | '`' | '[' | ']' | '{' | '}')).unwrap_or(text.len());
    let mut kept = &text[..end];
    loop {
        match kept.chars().last() {
            Some(c) if ".,:;!?'*_~".contains(c) => kept = &kept[..kept.len() - c.len_utf8()],
            Some(')') if kept.matches('(').count() < kept.matches(')').count() => kept = &kept[..kept.len() - 1],
            _ => break,
        }
    }
    kept.len()
}

/// What `text` says as HTML for a window to draw as text: its characters escaped, its lines
/// broken, and each web address a link (`<a href>`). `None` when it holds no address, so a window
/// keeps drawing it as the plain words it is.
pub fn said_html(text: &str) -> Option<String> {
    let links = web(text);
    if links.is_empty() {
        return None;
    }
    let escape = |words: &str| words.replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;").replace('"', "&quot;");
    let mut html = String::new();
    let mut last = 0;
    for link in &links {
        html.push_str(&escape(&text[last..link.at.start]));
        html.push_str(&format!("<a href=\"{}\">{}</a>", escape(&link.to), escape(&text[link.shown.clone()])));
        last = link.at.end;
    }
    html.push_str(&escape(&text[last..]));
    Some(html.replace("\r\n", "\n").replace('\n', "<br>"))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::chart::{pieces, Piece};

    fn read(to: &str) -> Option<Place> {
        Place::read(to, "/home/a/relay")
    }

    /// The addresses of `text` and what each draws, as the window's reader finds them.
    fn found(text: &str) -> Vec<(String, String)> {
        web(text).into_iter().map(|link| (text[link.shown].to_string(), link.to)).collect()
    }

    #[test]
    fn a_web_address_in_words_is_found_without_the_punctuation_after_it() {
        assert_eq!(found("see https://docs.rs/gpui."), [("https://docs.rs/gpui".into(), "https://docs.rs/gpui".into())]);
        assert_eq!(found("(https://a.b/c) and more"), [("https://a.b/c".into(), "https://a.b/c".into())], "a closing bracket it does not open is left out");
        assert_eq!(found("https://en.wikipedia.org/wiki/Foo_(bar)!"), [("https://en.wikipedia.org/wiki/Foo_(bar)".into(), "https://en.wikipedia.org/wiki/Foo_(bar)".into())]);
        assert_eq!(found("go to https://a.b?x=1&y=2, then"), [("https://a.b?x=1&y=2".into(), "https://a.b?x=1&y=2".into())]);
        assert_eq!(found("<https://a.b/c>"), [("https://a.b/c".into(), "https://a.b/c".into())]);
        assert_eq!(found("**HTTPS://A.B**"), [("HTTPS://A.B".into(), "HTTPS://A.B".into())], "its case is kept, and emphasis is not part of it");
    }

    #[test]
    fn a_markdown_link_is_its_words_and_opens_its_address() {
        let text = "read [the docs](https://docs.rs/gpui) now";
        let links = web(text);
        assert_eq!(links.len(), 1);
        assert_eq!(&text[links[0].at.clone()], "[the docs](https://docs.rs/gpui)");
        assert_eq!(&text[links[0].shown.clone()], "the docs");
        assert_eq!(links[0].to, "https://docs.rs/gpui");
        assert_eq!(found("[a](https://x.y) [b](http://z.w)"), [("a".into(), "https://x.y".into()), ("b".into(), "http://z.w".into())]);
    }

    #[test]
    fn a_word_that_only_ends_in_the_scheme_is_no_address() {
        assert!(web("xhttps://nope").is_empty());
        assert!(web("http://").is_empty(), "an address needs something after the scheme");
        assert!(web("no address here: https").is_empty());
    }

    #[test]
    fn text_with_an_address_is_said_as_html_with_its_links_and_its_lines_broken() {
        assert_eq!(said_html("no link here"), None);
        assert_eq!(
            said_html("a <b> & https://x.y/?a=1&b=2\nnext \"q\""),
            Some("a &lt;b&gt; &amp; <a href=\"https://x.y/?a=1&amp;b=2\">https://x.y/?a=1&amp;b=2</a><br>next &quot;q&quot;".to_string())
        );
        assert_eq!(said_html("[docs](https://d.rs)."), Some("<a href=\"https://d.rs\">docs</a>.".to_string()));
    }

    #[test]
    fn an_address_named_in_a_chat_opens_on_the_web() {
        assert_eq!(read("https://docs.rs/gpui"), Some(Place::Web("https://docs.rs/gpui".into())));
    }

    #[test]
    fn an_address_names_what_it_opens() {
        assert_eq!(read("relay:design/12"), Some(Place::Design { id: 12, layer: None }));
        assert_eq!(read("relay://design/12/desk%20lamp"), Some(Place::Design { id: 12, layer: Some("desk lamp".into()) }));
        assert_eq!(read("relay:change/src/a.rs"), Some(Place::Change(Some("src/a.rs".into()))));
        assert_eq!(read("relay:changes"), Some(Place::Change(None)));
        assert_eq!(read("relay:file/src/a.rs:40"), Some(Place::File("src/a.rs".into())));
        assert_eq!(read("relay:video/3"), Some(Place::Video(3)));
        assert_eq!(read("https://docs.rs/gpui"), Some(Place::Web("https://docs.rs/gpui".into())));
        for none in ["relay:design/desk", "relay:design/0", "relay:design", "relay:settings", "relay:file/../../etc/passwd", "relay:picture/a.sh", "javascript:alert(1)", "data:image/png;base64,AA", "#top", ""] {
            assert_eq!(read(none), None, "{none}");
        }
    }

    #[test]
    fn a_file_is_one_of_the_folders_and_its_line_is_left_off() {
        for (to, path) in [("src/rows.rs", "src/rows.rs"), ("./src/rows.rs#L40-L52", "src/rows.rs"), ("/home/a/relay/src/rows.rs:40:3", "src/rows.rs"), ("file:///home/a/relay/My%20notes.md", "My notes.md"), ("Cargo.toml:12", "Cargo.toml")] {
            assert_eq!(read(to), Some(Place::File(path.into())), "{to}");
        }
        for outside in ["/etc/passwd", "../other/a.rs", "/home/a/relay-two/a.rs", "/home/a/relay/../.ssh/id"] {
            assert_eq!(read(outside), None, "{outside}");
        }
        // A picture may be anywhere: a screenshot is often in the machine's temporary folder.
        assert_eq!(read("/tmp/shot.png"), Some(Place::Picture("/tmp/shot.png".into())));
        assert_eq!(read("shots/page.PNG"), Some(Place::Picture("shots/page.PNG".into())));
        // A chat with no folder has no files.
        assert_eq!(Place::read("/etc/passwd", ""), None);
    }

    #[test]
    fn a_link_alone_on_its_line_is_a_card() {
        let card = |words: &str, to: &str| Some(Card { words: words.into(), to: to.into() });
        assert_eq!(Card::read("[Desk](relay:design/12/desk)"), card("Desk", "relay:design/12/desk"));
        assert_eq!(Card::read("  - [**Desk**](<relay:design/12/writing desk>)"), card("Desk", "relay:design/12/writing desk"));
        assert_eq!(Card::read("[`rows.rs`](relay:file/src/rows.rs)"), card("rows.rs", "relay:file/src/rows.rs"));
        assert_eq!(Card::read("![The page](shots/page.png)"), card("The page", "shots/page.png"));
        for line in ["See [Desk](relay:design/12).", "[Desk](relay:design/12) is done", "[a](relay:design/1) [b](relay:design/2)", "[rows.rs](src/rows.rs)", "[Docs](https://docs.rs)", "![x](https://a.b/c.png)", "![x](notes.txt)", "[Desk](relay:nowhere/1)", "[Desk]"] {
            assert_eq!(Card::read(line), None, "{line}");
        }
    }

    #[test]
    fn cards_that_follow_each_other_stand_together() {
        let said = "Two ways to do it:\n\n[A](relay:design/1/a)\n\n[B](relay:design/1/b)\n\nI prefer the first.";
        let cards = |cut: &[Piece], at: usize| match &cut[at] { Piece::Cards(cards) => cards.iter().map(|card| card.words.clone()).collect::<Vec<_>>(), other => panic!("{other:?}") };
        let cut = pieces(said, false);
        assert_eq!((cut.len(), cards(&cut, 1)), (3, vec!["A".to_string(), "B".to_string()]));
        assert_eq!(cut[0], Piece::Text("Two ways to do it:\n".into()));
        assert_eq!(cut[2], Piece::Text("\nI prefer the first.".into()));
        // In a block of code it is code.
        let code = "Write:\n```md\n[A](relay:design/1)\n```";
        assert_eq!(pieces(code, false), [Piece::Text(code.into())]);
        // One still being written shows nothing of its address.
        assert_eq!(pieces("Here it is:\n\n[Desk](relay:desi", true), [Piece::Text("Here it is:\n".into())]);
        assert_eq!(pieces("Here it is:\n\n![Pa", true), [Piece::Text("Here it is:\n".into())]);
        // A finished reply keeps its last line as written, a picture linked by reference too.
        for finished in ["Done.\n![diagram][d]", "Here it is:\n\n[Desk](relay:desi"] {
            assert_eq!(pieces(finished, false), [Piece::Text(finished.into())], "{finished}");
        }
        assert!(may_hold(said) && !may_hold("Nothing [here](src/a.rs)."));
    }
}
