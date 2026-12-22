//! A file's colours and folds, made ready off the window's thread. The kit makes a highlighter as
//! an editor is first drawn: it compiles its language's queries and parses the text there, which
//! held the window for some 50 ms at every file opened. Here both are done where the file was
//! read, and the highlighter of a file closed is kept for the next one of its language.
use gpui::{App, Context, HighlightStyle, SharedString, Window};
use gpui_component::highlighter::{LanguageRegistry, SyntaxHighlighter};
use gpui_component::input::{EditorState, HighlightStyleResolver, InputEdit, InputHighlighter, InputHighlighterFactory, Rope};
use gpui_base::input::{FoldRange, RopeExt as _};
use std::cell::RefCell;
use std::ops::Range;
use std::rc::Rc;
use std::sync::Mutex;
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::Duration;

/// Highlighters of files closed, for the next of their languages: each is its language's queries,
/// compiled.
static SPARE: Mutex<Vec<SyntaxHighlighter>> = Mutex::new(Vec::new());
const SPARES: usize = 3;
/// How long the pointer is over a name before it is thought to stay.
const RESTS: Duration = Duration::from_millis(40);

/// A text's colours and folds, made.
pub struct Coloured {
    highlighter: SyntaxHighlighter,
    folds: Vec<FoldRange>,
}

/// `text` coloured as `language`, none for one the kit has no grammar of. Off the window's thread.
pub fn coloured(language: &str, text: &str) -> Option<Coloured> {
    let registry = LanguageRegistry::singleton();
    let name = registry.language(language).filter(|config| config.has_grammar())?.name;
    let spare = {
        let mut spare = SPARE.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
        spare.iter().position(|kept| *kept.language() == name).map(|at| spare.remove(at))
    };
    let mut highlighter = spare.unwrap_or_else(|| SyntaxHighlighter::new(language));
    highlighter.update(None, &Rope::from(text), None);
    let folds = folds(&highlighter);
    Some(Coloured { highlighter, folds })
}

/// What an editor takes its colours from, for as long as it lives.
#[derive(Clone, Default)]
pub struct Colours {
    /// The colours of the text in the editor, none while they are being made or when it has none.
    now: Rc<RefCell<Option<Coloured>>>,
    /// The colours of the text about to be put in the editor.
    next: Rc<RefCell<Option<Coloured>>>,
}

impl Colours {
    /// Brings the colours of the text the editor is given next.
    pub fn bring(&self, coloured: Option<Coloured>) {
        *self.next.borrow_mut() = coloured;
    }

    /// The colours of a text the editor already shows without them.
    pub fn late(&self, coloured: Coloured, shown: &mut EditorState, cx: &mut Context<EditorState>) {
        if coloured.highlighter.text() == shown.text() {
            let folds = coloured.folds.clone();
            self.now.replace(Some(coloured)).into_iter().for_each(spare);
            shown.apply_highlighter_fold_candidates(folds, cx);
        }
    }

    pub fn factory(&self) -> InputHighlighterFactory {
        let colours = self.clone();
        Rc::new(move |language| Some(Box::new(Shown { language: language.to_string().into(), colours: colours.clone() }) as Box<dyn InputHighlighter>))
    }
}

struct Shown {
    language: SharedString,
    colours: Colours,
}

/// Keeps a highlighter for the next file of its language, holding no text.
fn spare(mut coloured: Coloured) {
    coloured.highlighter.update(None, &Rope::new(), None);
    keep(coloured.highlighter);
}

fn keep(highlighter: SyntaxHighlighter) {
    let mut spare = SPARE.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    if spare.iter().all(|kept| kept.language() != highlighter.language()) {
        if spare.len() >= SPARES {
            spare.remove(0);
        }
        spare.push(highlighter);
    }
}

/// The pointer rests on the name of a file in `language`: its highlighter is made before the press,
/// as it takes longer than all the rest of opening one. Passed over, nothing is.
pub fn expect(language: &'static str, cx: &App) {
    static LAST: AtomicU64 = AtomicU64::new(0);
    let nth = LAST.fetch_add(1, Ordering::Relaxed) + 1;
    let run = cx.background_executor().clone();
    cx.background_executor().spawn(async move {
        run.timer(RESTS).await;
        let registry = LanguageRegistry::singleton();
        let Some(name) = registry.language(language).filter(|config| config.has_grammar()).map(|config| config.name) else { return };
        let there = || SPARE.lock().unwrap_or_else(|poisoned| poisoned.into_inner()).iter().any(|kept| *kept.language() == name);
        if LAST.load(Ordering::Relaxed) == nth && !there() {
            keep(SyntaxHighlighter::new(language));
        }
    }).detach();
}

impl Drop for Shown {
    fn drop(&mut self) {
        self.colours.now.take().into_iter().for_each(spare);
    }
}

impl InputHighlighter for Shown {
    fn language(&self) -> SharedString {
        self.language.clone()
    }

    /// Nobody types in a file here: a text comes with its colours, or they come after it (`late`).
    fn update(&mut self, _: Option<InputEdit>, text: &Rope, _: bool, _: &mut Window, _: &mut Context<EditorState>) {
        let mut now = self.colours.now.borrow_mut();
        if now.as_ref().is_none_or(|now| now.highlighter.text() != text) {
            let ready = self.colours.next.borrow_mut().take_if(|ready| ready.highlighter.text() == text);
            std::mem::replace(&mut *now, ready).into_iter().for_each(spare);
        }
    }

    fn styles(&self, range: &Range<usize>, resolver: &dyn HighlightStyleResolver) -> Vec<(Range<usize>, HighlightStyle)> {
        match &*self.colours.now.borrow() {
            Some(now) => now.highlighter.styles(range, resolver),
            None => vec![(range.clone(), HighlightStyle::default())],
        }
    }

    fn fold_ranges(&self, _: &Rope) -> Vec<FoldRange> {
        self.colours.now.borrow().as_ref().map_or(Vec::new(), |now| now.folds.clone())
    }
}

/// What can be folded, as the kit's own highlighter says it: each node on more rows than one, from
/// its first row, its last row staying when it closes a bracket the first opens or has more code
/// after it.
fn folds(highlighter: &SyntaxHighlighter) -> Vec<FoldRange> {
    let (Some(tree), text) = (highlighter.tree(), highlighter.text()) else { return Vec::new() };
    let mut folds: Vec<FoldRange> = Vec::new();
    let mut cursor = tree.walk();
    if !cursor.goto_first_child() {
        return folds;
    }
    loop {
        let node = cursor.node();
        let (start, end) = (node.start_position().row, node.end_position().row);
        let deep = node.is_named() && end > start;
        if deep {
            let last = if node.end_position().column == 0 {
                (end - start >= 2).then_some(end)
            } else {
                let (first_row, last_row) = (text.slice_line(start).to_string(), text.slice_line(end).to_string());
                let rest = last_row.get(node.end_position().column..).unwrap_or_default();
                if closes(&first_row, &last_row) || goes_on(rest) { (end - start >= 2).then_some(end) } else { Some(end + 1) }
            };
            folds.extend(last.map(|last| FoldRange::new(start, last)));
        }
        if deep && cursor.goto_first_child() {
            continue;
        }
        while !cursor.goto_next_sibling() {
            if !cursor.goto_parent() {
                folds.sort_by_key(|fold| fold.start_line);
                folds.dedup_by_key(|fold| fold.start_line);
                return folds;
            }
        }
    }
}

/// The first row ends with an opening bracket and the last begins with the one that closes it.
fn closes(first: &str, last: &str) -> bool {
    let close = match first.trim_end().chars().last() {
        Some('(') => ')',
        Some('[') => ']',
        Some('{') => '}',
        _ => return false,
    };
    last.trim_start().starts_with(close)
}

/// Code stands after a node on its last row, and not only a separator or a comment.
fn goes_on(rest: &str) -> bool {
    let rest = rest.trim_start_matches(|c: char| c.is_whitespace() || c == ';' || c == ',');
    !(rest.is_empty() || rest.starts_with("--") || rest.starts_with("//") || rest.starts_with('#'))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_file_is_coloured_and_folded_and_its_highlighter_serves_the_next() {
        let rust = "fn main() {\n    let a = 1;\n    let b = 2;\n}\n\nfn two() {\n    1;\n}\n";
        let first = coloured("rust", rust).expect("rust has a grammar");
        assert_eq!(first.folds, [FoldRange::new(0, 3), FoldRange::new(5, 7)]);
        spare(first);
        let again = coloured("rust", "struct A {\n    a: u8,\n}\n").expect("the spare one serves");
        assert_eq!((again.folds.clone(), again.highlighter.text().to_string()), (vec![FoldRange::new(0, 2)], "struct A {\n    a: u8,\n}\n".to_string()));
        assert!(coloured("text", "words").is_none(), "words have no colours");
    }
}
