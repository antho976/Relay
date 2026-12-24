//! An option that was given and that the call never looked at. A recipe that says `size=.01` where `size`
//! has no say builds something a hundred times too large without a word, so it is an error, found here for
//! every call at once: [`crate::starlib::Bound`] marks what is looked at, and what is left when it goes is
//! noted; the next statement, or the end of the recipe, stops on it.

use crate::recipe::{RecipeError, Span};
use std::cell::RefCell;

thread_local! { static LEFT: RefCell<Vec<(&'static str, &'static str)>> = const { RefCell::new(Vec::new()) }; }

/// How many statements back the one that made the call is looked for: those of the functions it called itself come after it.
pub const BACK: usize = 24;

pub fn note(call: &'static str, option: &'static str) {
    LEFT.with(|l| l.borrow_mut().push((call, option)));
}

pub fn any() -> bool {
    LEFT.with(|l| !l.borrow().is_empty())
}

pub fn forget() {
    LEFT.with(|l| l.borrow_mut().clear());
}

/// The first of them as an error, looked for in the statements that ran last (from where to where in the text, the oldest first).
pub fn error(file: &str, text: &str, ran: &[(usize, usize)]) -> Option<RecipeError> {
    let (call, option) = LEFT.with(|l| std::mem::take(&mut *l.borrow_mut())).into_iter().next()?;
    let at = place(text, ran, call, option);
    let before = &text[..at.min(text.len())];
    let line = before.matches('\n').count() as u32 + 1;
    let col = before.rsplit('\n').next().unwrap_or("").chars().count() as u32 + 1;
    let (why, fix) = instead(call, option);
    Some(RecipeError { at: Span { file: file.into(), line, col }, message: format!("{call}() `{option}` does nothing here: {why}"), fix: Some(fix.into()) })
}

/// Where in the text the option was given; the call, or the statement, where it is not written out.
fn place(text: &str, ran: &[(usize, usize)], call: &str, option: &str) -> usize {
    let short = format!("{}(", call.rsplit('.').next().unwrap_or(call));
    let word = |c: char| c.is_alphanumeric() || c == '_';
    let mut plain = None;
    for (from, to) in ran.iter().rev() {
        let Some(said) = text.get(*from..(*to).min(text.len())) else { continue };
        let calls = said.match_indices(&short).filter(|(i, _)| !said[..*i].ends_with(word)).map(|c| c.0);
        for c in calls.collect::<Vec<_>>().into_iter().rev() {
            let named = said[c..].match_indices(option).find(|(i, _)| {
                let (a, b) = (&said[c..c + i], &said[c + i + option.len()..]);
                !a.ends_with(word) && b.trim_start().starts_with('=') && !b.trim_start().starts_with("==")
            });
            if let Some((i, _)) = named { return from + c + i }
            plain = plain.or(Some(from + c));
        }
    }
    plain.or(ran.last().map(|r| r.0)).unwrap_or(0)
}

/// Why an option has no say, and what to write for it.
fn instead(call: &str, option: &str) -> (&'static str, &'static str) {
    match (call, option) {
        ("solid.sweep", "size") => ("a section of your own points is in metres as it is, and `size` is for one by name", "scale=.01 makes your points a hundredth as large; or name one: solid.sweep(\"square\", path, size=.01)"),
        ("solid.sweep", "seg") => ("only a round section by its name has sides to count", "leave it out"),
        (_, "at" | "rot") => ("m=xf(at, rot) already says where it stands", "leave out m=, or put it in xf(..)"),
        _ => ("with what else is said it has no say", "leave it out, or see what goes with it in art_spec"),
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn an_option_is_found_where_it_is_written() {
        let text = "a = 1\nx = f(solid.sweep(sq, p(1), size=.01), size=2)\n";
        let ran = [(0, 5), (6, text.len())];
        assert_eq!(&text[super::place(text, &ran, "solid.sweep", "size")..][..9], "size=.01)");
        assert_eq!(&text[super::place(text, &ran, "solid.sweep", "seg")..][..6], "sweep(");
        assert_eq!(super::place(text, &ran, "tube", "seg"), 6);
    }
}
