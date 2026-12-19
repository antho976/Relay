//! A note as the list it is in v5 (docs/V5.md, "Notes"): things to do, each with the pictures
//! that show it, handed to a chat as they stand. The stored note stays the Markdown v4 writes,
//! a numbered list with picture references under each item, so both windows read the same one
//! and an agent reads it as written.

/// One thing to do.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Item {
    pub text: String,
    /// Paths of its pictures, as the note references them.
    pub pictures: Vec<String>,
}

/// The words after a list marker (`3.`, `3)`, `-`, `*`), when `line` starts with one. A v4
/// checklist's tick (`- [ ]`, `- [x]`) stays with the words: a note edited here keeps it.
fn marked(line: &str) -> Option<&str> {
    let line = line.trim_start();
    let digits = line.bytes().take_while(u8::is_ascii_digit).count();
    let rest = if digits > 0 {
        line[digits..].strip_prefix(['.', ')'])?
    } else {
        line.strip_prefix(['-', '*'])?
    };
    rest.strip_prefix(' ').or(rest.is_empty().then_some(""))
}

/// `text` without a v4 checklist's tick before it.
fn unticked(text: &str) -> &str {
    ["[ ]", "[x]", "[X]"].iter().find_map(|tick| text.strip_prefix(tick).filter(|rest| rest.is_empty() || rest.starts_with([' ', '\n']))).unwrap_or(text)
}

/// The most items a note hands to a chat: a chat's plan holds 60 steps (`chat.plan`).
pub const HANDED_MAX: usize = 60;

/// The path of a line that is nothing but one picture: `![Image 1](/a/b.png)`, or
/// `![Image 1](</a b/c.png>)` for a path with spaces or brackets.
fn picture(line: &str) -> Option<String> {
    let rest = line.trim().strip_prefix("![")?;
    let (alt, rest) = rest.split_once("](")?;
    let path = match rest.strip_prefix('<') {
        Some(inner) => inner.strip_suffix(">)")?,
        None => rest.strip_suffix(')')?,
    };
    (!alt.contains(']') && !path.trim().is_empty()).then(|| path.trim().to_string())
}

/// A note's body as its items. An item starts at a list marker or after an empty line; a line
/// that is only a picture belongs to the item above it. The lines of an item under its first are
/// indented as [`body`] writes them, an empty one too, and are its words whatever they hold (a
/// list of the person's own, `1. open`, is no new item).
pub fn items(body: &str) -> Vec<Item> {
    let mut items: Vec<Item> = Vec::new();
    let mut open = false;
    for line in body.lines() {
        let words = open && items.last().is_some_and(|item| item.pictures.is_empty());
        if let Some(inner) = line.strip_prefix(INDENT).filter(|_| words && picture(line).is_none()) {
            let item = items.last_mut().expect("an item is open");
            item.text.push('\n');
            item.text.push_str(unescaped(inner.trim_end()));
        } else if line.trim().is_empty() {
            open = false;
        } else if let Some(path) = picture(line) {
            if !open {
                items.push(Item::default());
            }
            items.last_mut().expect("an item is open").pictures.push(path);
            open = true;
        } else if let Some(text) = marked(line) {
            items.push(Item { text: text.trim_end().to_string(), pictures: Vec::new() });
            open = true;
        } else if open && items.last().is_some_and(|item| item.pictures.is_empty()) {
            let item = items.last_mut().expect("an item is open");
            item.text.push_str(if item.text.is_empty() { "" } else { "\n" });
            item.text.push_str(line.trim());
        } else {
            items.push(Item { text: line.trim().to_string(), pictures: Vec::new() });
            open = true;
        }
    }
    // A marker with nothing after it (`-`, `1.`, `- [ ]`) is no item, unless a picture is.
    for item in &mut items {
        item.text = item.text.trim().to_string();
    }
    items.retain(|item| !unticked(&item.text).trim().is_empty() || !item.pictures.is_empty());
    items
}

/// How the lines of an item under its first are set in: under its words, past `1. `.
const INDENT: &str = "   ";

/// Whether a line of an item's words under its first is written with a `\` before it: one that
/// would read back as a picture (`![logo](/a.png)`, typed as words), or one that starts with
/// such a `\` already, so each reads back as it was typed.
fn escaped(line: &str) -> bool {
    picture(line).is_some() || line.strip_prefix('\\').is_some_and(escaped)
}

/// A line of an item's words as typed, from the line [`body`] wrote.
fn unescaped(line: &str) -> &str {
    line.strip_prefix('\\').filter(|rest| escaped(rest)).unwrap_or(line)
}

/// The items as a note's body: a numbered list, each item's pictures under it. An item with
/// neither words nor pictures is left out.
pub fn body(items: &[Item]) -> String {
    let mut body = String::new();
    for (at, item) in items.iter().filter(|item| !item.text.trim().is_empty() || !item.pictures.is_empty()).enumerate() {
        if at > 0 {
            body.push('\n');
        }
        let lines: Vec<String> = item.text.trim().split('\n').enumerate()
            .map(|(n, line)| if n > 0 && escaped(line) { format!("\\{line}") } else { line.to_string() }).collect();
        body.push_str(&format!("{}. {}\n", at + 1, lines.join(&format!("\n{INDENT}"))));
        for (n, path) in item.pictures.iter().enumerate() {
            let path = if path.contains([' ', '(', ')', '<', '>']) { format!("<{path}>") } else { path.clone() };
            body.push_str(&format!("![Image {}]({path})\n", n + 1));
        }
    }
    body
}

/// An item as one step of a chat's plan: its first line, without a v4 tick, cut to a length a
/// plan row holds.
pub fn step(item: &Item) -> String {
    let line = unticked(item.text.trim()).lines().map(str::trim).find(|line| !line.is_empty()).unwrap_or_default();
    let line = if line.is_empty() && !item.pictures.is_empty() { "What the picture shows" } else { line };
    match line.char_indices().nth(140) {
        Some((cut, _)) => format!("{}…", line[..cut].trim_end()),
        None => line.to_string(),
    }
}

/// Whether a plan step is this handed item: the same words, however an agent spaced or cased
/// them when it wrote its plan again.
pub fn same(step: &str, handed: &str) -> bool {
    let plain = |text: &str| text.split_whitespace().collect::<Vec<_>>().join(" ").trim_end_matches(['.', '…']).to_lowercase();
    plain(step) == plain(handed)
}

/// A note as two people left it, each from `base`: `ours` and `theirs` both kept. An item either
/// took away is gone, and every item either wrote is there: theirs where they put it, ours after
/// the item before it in ours. An item both changed is there twice, as each wrote it. With only
/// one side changed, that side is the note, its order too. Items that are the same are told
/// apart by which of them each is (the first, the second), so two stay two and one of them
/// taken away is gone.
pub fn merge(base: &[Item], ours: &[Item], theirs: &[Item]) -> Vec<Item> {
    if theirs == base {
        return ours.to_vec();
    }
    if ours == base || ours == theirs {
        return theirs.to_vec();
    }
    let (base, ours) = (counted(base), counted(ours));
    // What they kept or added, less what we took away.
    let mut merged: Vec<(&Item, usize)> = counted(theirs).into_iter().filter(|item| !base.contains(item) || ours.contains(item)).collect();
    let mut at = 0;
    for item in &ours {
        if let Some(found) = merged.iter().position(|kept| kept == item) {
            at = found + 1;
        } else if !base.contains(item) {
            merged.insert(at, *item);
            at += 1;
        }
    }
    merged.into_iter().map(|(item, _)| item.clone()).collect()
}

/// Each item with how many the same come before it: the one it is of them.
fn counted(items: &[Item]) -> Vec<(&Item, usize)> {
    items.iter().enumerate().map(|(at, item)| (item, items[..at].iter().filter(|before| *before == item).count())).collect()
}

/// What a chat is told when a note is handed to it. Its plan already holds the items.
pub fn handed(title: &str, items: &[Item]) -> String {
    let count = if items.len() == 1 { "one thing".to_string() } else { format!("{} things", items.len()) };
    let mut text = format!(
        "{title}: a note of mine with {count} to do, in this order. Your plan already holds them, one step each, \
         worded as each one's first line below. As you go, write the plan again with those same words, each doing and then done; \
         steps of your own go after them.\n"
    );
    for (at, item) in items.iter().enumerate() {
        // Worded as its step is: a v4 tick is not the agent's to copy.
        text.push_str(&format!("\n{}. {}\n", at + 1, unticked(item.text.trim()).trim_start().replace('\n', "\n   ")));
        for path in &item.pictures {
            text.push_str(&format!("   Picture: {path}\n"));
        }
    }
    text
}

#[cfg(test)]
mod tests {
    use super::*;

    fn item(text: &str, pictures: &[&str]) -> Item {
        Item { text: text.into(), pictures: pictures.iter().map(|path| path.to_string()).collect() }
    }

    #[test]
    fn a_body_reads_as_items_and_is_written_back_the_same() {
        let written = "1. The side list jumps when a chat ends\n![Image 1](/p/.relay/notes/images/a.png)\n![Image 2](</p/with space/b.png>)\n\n2. Settings: the gear is off centre\n   by a pixel or two\n\n3. Monitor says 5.0 GB\n";
        let read = items(written);
        assert_eq!(read, [
            item("The side list jumps when a chat ends", &["/p/.relay/notes/images/a.png", "/p/with space/b.png"]),
            item("Settings: the gear is off centre\nby a pixel or two", &[]),
            item("Monitor says 5.0 GB", &[]),
        ]);
        assert_eq!(body(&read), written);
    }

    #[test]
    fn a_note_written_in_v4_reads_as_items_too() {
        // Paragraphs, a checklist with a ticked line, a bare list, a picture on its own.
        let read = items("Fix the look of the board\n\n- [ ] cards too round\n- [x] the bell\n* icons\n\n![Image 1](/a.png)\n\nlast one\n");
        assert_eq!(read, [item("Fix the look of the board", &[]), item("[ ] cards too round", &[]), item("[x] the bell", &[]), item("icons", &[]), item("", &["/a.png"]), item("last one", &[])]);
        // Its ticks stay when it is written back from here, and a plan step goes without them.
        assert_eq!(items(&body(&read)), read);
        assert_eq!((step(&read[1]), step(&read[2])), ("cards too round".to_string(), "the bell".to_string()));
        assert!(handed("Board", &read[1..3]).ends_with("\n1. cards too round\n\n2. the bell\n"), "the chat is told the words of its steps");
        // A line that only looks like a marker is words.
        assert_eq!(items("3.5 GB is too much\n-not a list"), [item("3.5 GB is too much\n-not a list", &[])]);
        assert_eq!(items(""), []);
    }

    #[test]
    fn words_under_an_item_that_look_like_a_picture_stay_words() {
        // Typed under an item's first line, picture syntax is words: no picture, no second item.
        let written = [item("Logo is wrong\n![logo](/a.png)\n  ![b](</x y.png>)\n\\![c](/c.png)\n\\ plain\nsee header", &["/real.png"]), item("last", &[])];
        assert_eq!(items(&body(&written)), written);
        assert_eq!(body(&items(&body(&written))), body(&written));
    }

    #[test]
    fn an_item_of_several_lines_is_one_item_when_read_back() {
        // Typed with Shift Enter or pasted: a list of its own, an empty line, a picture under it.
        let written = [item("Crash when:\n- opening settings\n\nalso on close", &["p.png"]), item("Steps:\n1. open\n2. click\n   indented", &[]), item("last", &[])];
        assert_eq!(items(&body(&written)), written);
        assert_eq!(body(&items(&body(&written))), body(&written));
    }

    #[test]
    fn an_empty_item_is_not_written() {
        assert_eq!(body(&[item("a", &[]), item("  ", &[]), item("", &["/b.png"])]), "1. a\n\n2. \n![Image 1](/b.png)\n");
    }

    /// A marker with nothing after it is no item, so no empty step a chat cannot write back; one
    /// with a picture under it is the picture's.
    #[test]
    fn a_bare_marker_is_no_item() {
        assert_eq!(items("-\n- [ ]\n2.\n\n- the bell\n*\n![Image 1](/a.png)\n"), [item("the bell", &[]), item("", &["/a.png"])]);
        // Words under a bare marker are its item's.
        let read = items("1.\n   the popup\n");
        assert_eq!((read.clone(), step(&read[0])), (vec![item("the popup", &[])], "the popup".to_string()));
        assert!(items("-\n\n- [x]").iter().all(|item| !step(item).is_empty()));
    }

    /// Changed here and elsewhere at once: both are kept, and what either took away is gone.
    #[test]
    fn a_note_changed_in_two_places_keeps_both() {
        let [a, b, c, d, e] = ["a", "b", "c", "d", "e"].map(|text| item(text, &[]));
        let base = [a.clone(), b.clone(), c.clone()];
        // One side alone: that side, its order too.
        assert_eq!(merge(&base, &[c.clone(), a.clone()], &base), [c.clone(), a.clone()]);
        assert_eq!(merge(&base, &base, &[a.clone(), d.clone()]), [a.clone(), d.clone()]);
        // Each added one, and each took one away.
        assert_eq!(merge(&base, &[a.clone(), c.clone(), e.clone()], &[b.clone(), c.clone(), d.clone()]), [c.clone(), e.clone(), d.clone()]);
        // An item each changed is there as each wrote it, ours in its place.
        let (ours, theirs) = (item("b, as I wrote it", &[]), item("b, as they wrote it", &[]));
        assert_eq!(merge(&base, &[a.clone(), ours.clone(), c.clone()], &[a.clone(), theirs.clone(), c.clone()]), [a.clone(), ours, theirs, c.clone()]);
        // A picture added is a change to its item.
        let pictured = item("a", &["/p.png"]);
        assert_eq!(merge(&base, &[pictured.clone(), b.clone(), c.clone()], &[a.clone(), b.clone(), c.clone(), d.clone()]), [pictured, b, c, d]);
        assert_eq!(merge(&[], std::slice::from_ref(&e), std::slice::from_ref(&a)), [e, a]);
    }

    /// Two items with the same words are two: both added stay, and one of them taken away is gone.
    #[test]
    fn items_the_same_are_kept_apart_when_merged() {
        let [a, t, x] = ["a", "t", "x"].map(|text| item(text, &[]));
        // We added two the same, they one of their own.
        assert_eq!(merge(&[], &[x.clone(), x.clone()], std::slice::from_ref(&t)), [x.clone(), x.clone(), t.clone()]);
        assert_eq!(merge(std::slice::from_ref(&a), &[a.clone(), x.clone(), x.clone()], &[a.clone(), t.clone()]), [a.clone(), x.clone(), x.clone(), t.clone()]);
        // We took one of two away as they added one: it stays away.
        assert_eq!(merge(&[a.clone(), a.clone()], std::slice::from_ref(&a), &[a.clone(), a.clone(), t.clone()]), [a.clone(), t.clone()]);
        // They took one of two away as we added one.
        assert_eq!(merge(&[a.clone(), a.clone()], &[a.clone(), a.clone(), x.clone()], std::slice::from_ref(&a)), [a.clone(), x]);
    }

    #[test]
    fn a_step_is_the_items_first_line_and_matches_however_it_is_spaced() {
        assert_eq!(step(&item("Fix the bell\nit rings twice", &[])), "Fix the bell");
        assert_eq!(step(&item("", &["/a.png"])), "What the picture shows");
        assert!(step(&item(&"word ".repeat(60), &[])).ends_with('…'));
        assert!(same("fix  the Bell.", "Fix the bell"));
        assert!(!same("Fix the board", "Fix the bell"));
    }

    #[test]
    fn a_handed_note_starts_with_its_title_and_names_each_picture() {
        let text = handed("Window fixes", &[item("Fix the bell", &["/a.png"]), item("Trim the popup", &[])]);
        assert!(text.starts_with("Window fixes: a note of mine with 2 things to do"), "{text}");
        assert!(text.contains("\n1. Fix the bell\n   Picture: /a.png\n\n2. Trim the popup\n"), "{text}");
    }
}
