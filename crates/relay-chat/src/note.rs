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

/// The words after a list marker (`3.`, `3)`, `-`, `*`, `- [ ]`, `- [x]`), when `line` starts
/// with one.
fn marked(line: &str) -> Option<&str> {
    let line = line.trim_start();
    let digits = line.bytes().take_while(u8::is_ascii_digit).count();
    let rest = if digits > 0 {
        line[digits..].strip_prefix(['.', ')'])?
    } else {
        line.strip_prefix(['-', '*'])?
    };
    let rest = rest.strip_prefix(' ').or(rest.is_empty().then_some(""))?;
    Some(["[ ] ", "[x] ", "[X] "].iter().find_map(|tick| rest.strip_prefix(tick)).unwrap_or(rest))
}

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
            item.text.push_str(inner.trim_end());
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
    for item in &mut items {
        item.text.truncate(item.text.trim_end().len());
    }
    items
}

/// How the lines of an item under its first are set in: under its words, past `1. `.
const INDENT: &str = "   ";

/// The items as a note's body: a numbered list, each item's pictures under it. An item with
/// neither words nor pictures is left out.
pub fn body(items: &[Item]) -> String {
    let mut body = String::new();
    for (at, item) in items.iter().filter(|item| !item.text.trim().is_empty() || !item.pictures.is_empty()).enumerate() {
        if at > 0 {
            body.push('\n');
        }
        body.push_str(&format!("{}. {}\n", at + 1, item.text.trim().replace('\n', &format!("\n{INDENT}"))));
        for (n, path) in item.pictures.iter().enumerate() {
            let path = if path.contains([' ', '(', ')', '<', '>']) { format!("<{path}>") } else { path.clone() };
            body.push_str(&format!("![Image {}]({path})\n", n + 1));
        }
    }
    body
}

/// An item as one step of a chat's plan: its first line, cut to a length a plan row holds.
pub fn step(item: &Item) -> String {
    let line = item.text.lines().next().unwrap_or_default().trim();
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

/// What a chat is told when a note is handed to it. Its plan already holds the items.
pub fn handed(title: &str, items: &[Item]) -> String {
    let count = if items.len() == 1 { "one thing".to_string() } else { format!("{} things", items.len()) };
    let mut text = format!(
        "{title}: a note of mine with {count} to do, in this order. Your plan already holds them, one step each, \
         worded as each one's first line below. As you go, write the plan again with those same words, each doing and then done; \
         steps of your own go after them.\n"
    );
    for (at, item) in items.iter().enumerate() {
        text.push_str(&format!("\n{}. {}\n", at + 1, item.text.trim().replace('\n', "\n   ")));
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
        assert_eq!(read, [item("Fix the look of the board", &[]), item("cards too round", &[]), item("the bell", &[]), item("icons", &[]), item("", &["/a.png"]), item("last one", &[])]);
        // A line that only looks like a marker is words.
        assert_eq!(items("3.5 GB is too much\n-not a list"), [item("3.5 GB is too much\n-not a list", &[])]);
        assert_eq!(items(""), []);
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
