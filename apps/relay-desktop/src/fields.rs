//! The menu a text field opens on a right press: Cut, Copy, Paste and Select all, each greyed
//! when it cannot act now (no selection, a field that cannot change, an empty clipboard). Every
//! text field of the window hands its `context_menu` here, so the four items and their greying
//! are the same everywhere. The kit draws the menu where the press was, in the window's colours
//! (`theme::apply`), and each item dispatches the kit's own action, as Ctrl C, Ctrl V and the
//! others do.
use gpui::{App, ClipboardEntry, Entity, Window};
use gpui_component::input::{Copy, Cut, InputState, Paste, SelectAll, TextareaState};
use gpui_component::native_menu::NativeMenu;
use std::ops::Range;

/// What the four items need to know about a field, read when its menu opens.
pub struct Facts {
    /// Text can change: not disabled, not read only.
    editable: bool,
    /// Something is selected (and it is not a masked field's).
    copyable: bool,
    /// The field holds no text.
    empty: bool,
    /// All of its text is selected.
    all: bool,
}

/// A text field's state, as the menu reads it.
pub trait Field: 'static {
    fn facts(&self) -> Facts;
}

fn facts(editable: bool, copyable: bool, len: usize, selected: Range<usize>) -> Facts {
    Facts { editable, copyable, empty: len == 0, all: len > 0 && selected == (0..len) }
}

impl Field for InputState {
    fn facts(&self) -> Facts {
        facts(self.is_editable(), self.is_copyable(), self.value().len(), self.selected_range())
    }
}

impl Field for TextareaState {
    fn facts(&self) -> Facts {
        facts(self.is_editable(), self.is_copyable(), self.value().len(), self.selected_range())
    }
}

/// Whether the clipboard holds something Paste would put in: text, a picture or files.
fn pasteable(cx: &App) -> bool {
    cx.read_from_clipboard().is_some_and(|item| {
        item.text().is_some_and(|text| !text.is_empty()) || item.entries().iter().any(|entry| !matches!(entry, ClipboardEntry::String(_)))
    })
}

/// The `context_menu` of a field whose state is `state`, for `Input` and `Textarea` alike.
pub fn menu<S: Field>(state: &Entity<S>) -> impl Fn(NativeMenu, &mut Window, &mut App) -> NativeMenu + 'static {
    let state = state.clone();
    move |items, _, cx| {
        let facts = state.read(cx).facts();
        items.menu_with_disabled("Cut", !(facts.editable && facts.copyable), Box::new(Cut))
            .menu_with_disabled("Copy", !facts.copyable, Box::new(Copy))
            .menu_with_disabled("Paste", !(facts.editable && pasteable(cx)), Box::new(Paste))
            .separator()
            .menu_with_disabled("Select all", facts.empty || facts.all, Box::new(SelectAll))
    }
}
