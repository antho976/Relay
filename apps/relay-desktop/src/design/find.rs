//! A field over a list that finds in it, there when the list is long enough to need one: the
//! designs by name, the layers of the page by name or by their words. Accents and capitals do
//! not count. Enter opens the first one found; Esc shows the whole list again.
use super::Design;
use crate::icons::icon;
use crate::theme::*;
use gpui::{Context, Div, Entity, Focusable as _, KeyDownEvent, Subscription, Window, div, prelude::*, px, rgb};
use gpui_component::Sizable as _;
use gpui_component::input::{Input, InputEvent, InputState};
use relay_client::design::names::name_key;
use serde_json::Value;

/// Fewer designs or layers than this are seen at a glance.
pub(super) const DESIGNS: usize = 8;
pub(super) const LAYERS: usize = 16;

/// What a field finds in.
#[derive(Clone, Copy, PartialEq)]
pub(super) enum In {
    Designs,
    Layers,
}

pub(super) struct Find {
    field: Entity<InputState>,
    /// What is looked for, as [`name_key`] writes it.
    pub(super) key: String,
    _heard: Subscription,
}

/// Whether a list row with these `words` is one of those looked for: every word of `key` is in it.
pub(super) fn found<'a>(key: &str, words: impl IntoIterator<Item = &'a str>) -> bool {
    let words: Vec<String> = words.into_iter().map(name_key).collect();
    key.split_whitespace().all(|part| words.iter().any(|words| words.contains(part)))
}

impl Design {
    fn find(&mut self, of: In) -> &mut Option<Find> {
        match of {
            In::Designs => &mut self.finds,
            In::Layers => &mut self.hand.layers.find,
        }
    }

    /// Enter in a field: the first of what was found is opened, or picked.
    fn open_found(&mut self, of: In, window: &mut Window, cx: &mut Context<Self>) {
        match of {
            In::Layers => if let Some(id) = self.hand.layers.first() {
                self.focus.focus(window, cx);
                self.go_to(id, cx);
            },
            In::Designs => {
                let first = self.list.iter().find(|row| self.lists(row)).and_then(|row| row["id"].as_i64());
                if let Some(id) = first {
                    self.finds = None;
                    // The keys are the canvas's, which is what shows next.
                    self.focus.focus(window, cx);
                    self.read(Some((id, None)), cx);
                }
            }
        }
    }

    /// Whether the list of designs shows this one.
    pub(super) fn lists(&self, row: &Value) -> bool {
        self.finds.as_ref().is_none_or(|find| found(&find.key, row["title"].as_str()))
    }

    /// Makes the field for a list of `count` rows when it needs one, and takes it away when it
    /// does not and nothing is typed in it.
    pub(super) fn need_find(&mut self, of: In, count: usize, window: &mut Window, cx: &mut Context<Self>) {
        let needs = count >= if of == In::Designs { DESIGNS } else { LAYERS };
        let find = self.find(of);
        if !needs && find.as_ref().is_some_and(|find| find.key.is_empty()) {
            *find = None;
        }
        if !needs || find.is_some() {
            return;
        }
        let field = cx.new(|cx| InputState::new(window, cx).placeholder(if of == In::Designs { "Find a design" } else { "Find a layer" }));
        let heard = cx.subscribe_in(&field, window, move |design: &mut Design, field, event: &InputEvent, window, cx| match event {
            InputEvent::Change => {
                let key = name_key(field.read(cx).value().trim());
                if let Some(find) = design.find(of) && find.key != key {
                    find.key = key;
                    design.hand.layers.found_again();
                    cx.notify();
                }
            }
            InputEvent::PressEnter { .. } => design.open_found(of, window, cx),
            _ => {}
        });
        *self.find(of) = Some(Find { field, key: String::new(), _heard: heard });
    }

    /// The field itself.
    pub(super) fn find_field(&self, of: In, window: &Window, cx: &mut Context<Self>) -> Option<Div> {
        let find = match of { In::Designs => &self.finds, In::Layers => &self.hand.layers.find }.as_ref()?;
        let typed = find.field.focus_handle(cx).is_focused(window);
        Some(div().h(px(28.)).pl(px(8.)).flex().flex_none().items_center().gap(px(2.)).rounded(px(8.)).bg(rgb(if typed { SELECTED } else { CARD })).text_size(px(12.5))
            .capture_key_down(cx.listener(move |design, event: &KeyDownEvent, window, cx| {
                if event.keystroke.key == "escape" {
                    if let Some(find) = design.find(of) {
                        find.field.update(cx, |field, cx| field.set_value("", window, cx));
                        find.key.clear();
                        design.hand.layers.found_again();
                    }
                    design.focus.focus(window, cx);
                    cx.notify();
                    cx.stop_propagation();
                }
            }))
            .child(icon("search", 13, INK3))
            .child(div().flex_1().min_w_0().child(Input::new(&find.field).with_size(gpui_component::Size::XSmall).appearance(false).context_menu(crate::fields::menu(&find.field)))))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_row_is_found_by_any_of_its_words_whatever_their_accents() {
        assert!(found("", ["Home"]) && found("ecole", ["École"]) && found("save", ["Rect 4", "Save trip"]));
        assert!(found("trip save", ["Save trip"]) && !found("save card", ["Save trip"]));
    }
}
