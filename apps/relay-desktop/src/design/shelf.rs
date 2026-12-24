//! A design in the project's list: opened by a press on its row, named in its place, deleted and
//! put back. A deleted design is the engine's to keep (`design.restore`), so nothing is asked
//! before; the list says it went, with the way back, until the tab is closed.
use super::Design;
use crate::changes::ago;
use crate::icons::icon;
use crate::theme::*;
use gpui::{AnyElement, ClickEvent, Context, Div, Entity, KeyDownEvent, SharedString, Subscription, Window, div, prelude::*, px, rgb};
use gpui_component::input::{Input, InputEvent, InputState};
use serde_json::{Value, json};

#[derive(Default)]
pub(super) struct Shelf {
    naming: Option<(i64, Entity<InputState>, Subscription)>,
    /// The designs deleted here, the newest last.
    gone: Vec<(i64, String)>,
    said: Option<String>,
}

impl Shelf {
    /// Whether nothing was deleted here.
    pub(super) fn is_empty(&self) -> bool {
        self.gone.is_empty()
    }
}

/// A name as it is stored: its spaces made one, and none when it is empty or as it was.
fn name(typed: &str, was: &str) -> Option<String> {
    let name = typed.split_whitespace().collect::<Vec<_>>().join(" ");
    (!name.is_empty() && name != was).then_some(name)
}

impl Design {
    /// A design's row becomes a field with its name in it: Enter keeps what is typed, Esc or a
    /// press elsewhere leaves the name as it was.
    fn name_design(&mut self, id: i64, window: &mut Window, cx: &mut Context<Self>) {
        let title = self.titled(id);
        let field = cx.new(|cx| InputState::new(window, cx));
        field.update(cx, |field, cx| {
            field.set_value(title, window, cx);
            field.focus(window, cx);
            field.select_all(window, cx);
        });
        let heard = cx.subscribe_in(&field, window, move |design: &mut Design, field, event: &InputEvent, _, cx| match event {
            InputEvent::PressEnter { .. } => {
                let typed = name(&field.read(cx).value(), &design.titled(id));
                design.shelf.naming = None;
                if let Some(title) = typed {
                    // Shown at once; the engine's answer has it as it is kept.
                    if let Some(row) = design.list.iter_mut().find(|row| row["id"].as_i64() == Some(id)) {
                        row["title"] = json!(title);
                    }
                    design.tell_of("design.update", json!({"design_id": id, "title": title}), None, cx);
                }
                cx.notify();
            }
            InputEvent::Blur => {
                design.shelf.naming = None;
                cx.notify();
            }
            _ => {}
        });
        self.shelf.naming = Some((id, field, heard));
        cx.notify();
    }

    fn titled(&self, id: i64) -> String {
        self.list.iter().find(|row| row["id"].as_i64() == Some(id)).and_then(|row| row["title"].as_str()).unwrap_or_default().to_string()
    }

    fn delete_design(&mut self, id: i64, cx: &mut Context<Self>) {
        // What was drawn on it and not sent yet goes first, so that putting it back has it.
        self.settle(cx);
        let title = self.titled(id);
        self.list.retain(|row| row["id"].as_i64() != Some(id));
        self.shelf.gone.push((id, title));
        self.tell_of("design.delete", json!({"design_id": id}), Some(id), cx);
    }

    fn put_back(&mut self, id: i64, cx: &mut Context<Self>) {
        self.shelf.gone.retain(|gone| gone.0 != id);
        self.tell_of("design.restore", json!({"design_id": id}), None, cx);
    }

    /// Asks the engine, and reads the list again. Refused, it is said, and a design that did not
    /// go is not among the deleted.
    fn tell_of(&mut self, op: &'static str, payload: Value, deletes: Option<i64>, cx: &mut Context<Self>) {
        let link = self.link.clone();
        self.shelf.said = None;
        cx.spawn(async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call(op, payload) }).await;
            this.update(cx, |design, cx| {
                if let Err(refused) = done {
                    design.shelf.said = Some(refused.words());
                    design.shelf.gone.retain(|gone| Some(gone.0) != deletes);
                }
                design.stale = true;
                cx.notify();
            }).ok();
        }).detach();
        cx.notify();
    }

    /// One design of the list.
    pub(super) fn design_row(&self, at: usize, id: i64, row: &Value, cx: &mut Context<Self>) -> AnyElement {
        let open = self.shown.as_ref().is_some_and(|shown| shown.id == id);
        let line = div().w_full().h(px(30.)).px(px(8.)).mx(px(-8.)).flex().items_center().gap(px(8.)).rounded(px(8.));
        if let Some((_, field, _)) = self.shelf.naming.as_ref().filter(|naming| naming.0 == id) {
            return line.px_0().bg(rgb(SELECTED)).text_size(px(13.))
                .capture_key_down(cx.listener(|design, event: &KeyDownEvent, _, cx| {
                    if event.keystroke.key == "escape" {
                        design.shelf.naming = None;
                        cx.notify();
                        cx.stop_propagation();
                    }
                }))
                .child(Input::new(field).appearance(false).context_menu(crate::fields::menu(field))).into_any_element();
        }
        let layers = row["nodes"].as_i64().unwrap_or(0) - row["pages"].as_i64().unwrap_or(0);
        let key = |name: &'static str, glyph: &'static str, does: &'static str| div().id((name, at)).size(px(22.)).flex().flex_none().items_center().justify_center().rounded(px(6.)).cursor_pointer()
            .tab_index(0).focus_visible(|key| ring_in(key).visible()).invisible().group_hover("design-row", |key| key.visible()).hover(|key| key.bg(rgb(PRESSABLE))).child(icon(glyph, 13, INK3))
            .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(does).build(window, cx));
        line.id(("design", at)).group("design-row").cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
            .when(open, |row| row.bg(rgb(SELECTED))).hover(|row| row.bg(rgb(HOVER)))
            .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).child(SharedString::from(row["title"].as_str().unwrap_or_default().to_string())))
            .child(key("name-design", "edit", "Rename").on_click(cx.listener(move |design, _: &ClickEvent, window, cx| {
                cx.stop_propagation();
                design.name_design(id, window, cx);
            })))
            .child(key("delete-design", "trash", "Delete").on_click(cx.listener(move |design, _: &ClickEvent, _, cx| {
                cx.stop_propagation();
                design.delete_design(id, cx);
            })))
            .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3))
                .child(format!("{layers} {} \u{b7} {}", if layers == 1 { "layer" } else { "layers" }, ago(row["updated_at"].as_str().unwrap_or_default()))))
            .on_click(cx.listener(move |design, _, window, cx| {
                // The keys are the canvas's, which is what shows next: what was copied is pasted there.
                design.focus.focus(window, cx);
                design.read(Some((id, None)), cx);
            })).into_any_element()
    }

    /// The designs deleted here, each with the way back, and what the engine refused.
    pub(super) fn deleted(&self, cx: &mut Context<Self>) -> Vec<Div> {
        let said = self.shelf.said.clone().map(|said| div().py(px(6.)).text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(said)));
        self.shelf.gone.iter().map(|(id, title)| {
            let id = *id;
            div().w_full().h(px(30.)).flex().items_center().gap(px(8.)).text_size(px(12.5)).text_color(rgb(INK3))
                .child(div().min_w_0().truncate().child(SharedString::from(format!("\u{201c}{title}\u{201d} is deleted."))))
                .child(super::over(("put-back", id as usize), "Put back", false).on_click(cx.listener(move |design, _, _, cx| design.put_back(id, cx))))
        }).chain(said).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::name;

    #[test]
    fn a_name_is_one_line_and_an_empty_one_changes_nothing() {
        assert_eq!((name("  Trip \n planner ", "Trip"), name("   ", "Trip"), name("Trip", "Trip")), (Some("Trip planner".into()), None, None));
    }
}
