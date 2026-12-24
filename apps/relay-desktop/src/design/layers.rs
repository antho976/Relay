//! The layers of the page as a tree, beside the canvas when it is asked for: the top layer first,
//! as they lie on each other, folded to what was opened and the way down to what is picked. A
//! press picks a layer (Shift adds or takes away) and brings its artboard into view; an eye hides
//! it and a lock keeps it from the hand; a right press offers what one on the canvas does. A long
//! list has a field that finds in it, and then shows what it found alone. Only the rows in view
//! are built.
use super::find::{Find, In, found};
use super::{Design, moves};
use crate::icons::icon;
use crate::terminal::corner;
use crate::theme::*;
use gpui::{AnyElement, ClickEvent, Context, Div, MouseButton, MouseDownEvent, ScrollStrategy, SharedString, UniformListScrollHandle, Window, div, prelude::*, px, rgb, uniform_list};
use relay_bus::design::{Node, NodeKind};
use relay_client::design::Scene;
use relay_client::design::names::display_name;
use std::collections::HashSet;
use std::ops::Range;
use std::rc::Rc;

const WIDE: f32 = 208.;

#[derive(Default)]
pub(super) struct Layers {
    pub(super) shown: bool,
    open: HashSet<String>,
    /// What was picked when the tree was last drawn: another pick is opened to and scrolled to.
    picked: Vec<String>,
    /// The page the rows are of, and the rows: made again only when either changed.
    of: Option<Rc<Scene>>,
    rows: Rc<Vec<Row>>,
    scroll: UniformListScrollHandle,
    pub(super) find: Option<Find>,
}

impl Layers {
    /// Another design: nothing of it was opened.
    pub(super) fn renew(&mut self) {
        (self.open, self.picked, self.of) = (HashSet::new(), Vec::new(), None);
        // The next long list makes a field with nothing in it.
        self.find = None;
    }

    /// The first layer of the list.
    pub(super) fn first(&self) -> Option<String> {
        self.rows.first().map(|row| row.id.clone())
    }

    /// Something else is looked for: the rows are listed again, from their top.
    pub(super) fn found_again(&mut self) {
        self.of = None;
        self.scroll.scroll_to_item(0, ScrollStrategy::Top);
    }
}

#[derive(Clone, Debug, PartialEq)]
struct Row {
    id: String,
    depth: usize,
    /// Whether it holds layers, and whether they are listed under it.
    holds: bool,
    open: bool,
}

/// The rows of a page, top layer first, those under what is open with them.
fn rows(scene: &Scene, page: &str, open: &HashSet<String>) -> Vec<Row> {
    let mut rows = Vec::new();
    // Kept bottom to top, so the last in is the top one.
    let mut stack: Vec<(&String, usize)> = scene.children(page).iter().map(|id| (id, 0)).collect();
    while let Some((id, depth)) = stack.pop() {
        let kids = scene.children(id);
        let row = Row { id: id.clone(), depth, holds: !kids.is_empty(), open: !kids.is_empty() && open.contains(id) };
        if row.open {
            stack.extend(kids.iter().map(|id| (id, depth + 1)));
        }
        rows.push(row);
    }
    rows
}

/// The layers of a page found by their name or their words, top layer first, one under the other.
fn found_rows(scene: &Scene, page: &str, key: &str) -> Vec<Row> {
    let mut all = rows(scene, page, &scene.subtree(page).into_iter().collect());
    all.retain(|row| scene.node(&row.id).is_some_and(|node| found(key, [display_name(node).as_str(), node.text.as_deref().unwrap_or_default()])));
    all.into_iter().map(|row| Row { depth: 0, holds: false, open: false, ..row }).collect()
}

/// How far in a row is: a deep nest keeps room for its names.
fn indent(depth: usize) -> f32 {
    depth.min(6) as f32 * 12. + depth.saturating_sub(6).min(6) as f32 * 4.
}

fn glyph(node: &Node) -> &'static str {
    match node.kind {
        _ if node.model.is_some() => "file-asset",
        NodeKind::Page => "file",
        NodeKind::Frame => "shape-frame",
        NodeKind::Group => "shape-group",
        NodeKind::Rect => "shape-rect",
        NodeKind::Ellipse => "shape-ellipse",
        NodeKind::Line => "shape-line",
        NodeKind::Text => "shape-text",
        NodeKind::Sticky => "message",
        NodeKind::Path => "pen-tool",
        NodeKind::Image => "image",
        NodeKind::Polygon => "shape-polygon",
        NodeKind::Icon => "star",
    }
}

impl Design {
    /// Opens the tree to what is picked, and lists it, when either changed since it was drawn.
    pub(super) fn list_layers(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let count = self.shown.as_ref().filter(|_| self.hand.layers.shown).map_or(0, |shown| shown.scene.subtree(&shown.page).len());
        self.need_find(In::Layers, count, window, cx);
        let Some(shown) = self.shown.as_ref().filter(|_| self.hand.layers.shown) else { return };
        let layers = &mut self.hand.layers;
        let new = layers.picked != shown.selected;
        if new {
            layers.picked = shown.selected.clone();
            for id in &shown.selected {
                layers.open.extend(shown.scene.ancestors(id).into_iter().filter(|above| above != id).map(str::to_string));
            }
        }
        if new || layers.of.as_ref().is_none_or(|of| !Rc::ptr_eq(of, &shown.scene)) {
            layers.rows = Rc::new(match &layers.find {
                Some(find) if !find.key.is_empty() => found_rows(&shown.scene, &shown.page, &find.key),
                _ => rows(&shown.scene, &shown.page, &layers.open),
            });
            layers.of = Some(shown.scene.clone());
        }
        // Picked by a press on its row it is in view already, and the list stays where it is.
        if new && let Some(at) = layers.picked.first().and_then(|id| layers.rows.iter().position(|row| row.id == *id)) {
            layers.scroll.scroll_to_item(at, ScrollStrategy::Nearest);
        }
    }

    fn unfold(&mut self, id: &str, cx: &mut Context<Self>) {
        let layers = &mut self.hand.layers;
        if !layers.open.remove(id) {
            layers.open.insert(id.to_string());
        }
        layers.of = None;
        cx.notify();
    }

    /// A press on a layer's row picks it.
    fn pick_row(&mut self, id: String, shift: bool, window: &mut Window, cx: &mut Context<Self>) {
        // The keys are the canvas's: the arrows move what was picked here too.
        self.focus.focus(window, cx);
        self.settle(cx);
        let Some((scene, _)) = self.page() else { return };
        if shift {
            let ids = moves::toggled(&scene, self.picked().to_vec(), &id);
            return self.choose(ids, cx);
        }
        self.go_to(id, cx);
    }

    fn layer_rows(&mut self, range: Range<usize>, cx: &mut Context<Self>) -> Vec<AnyElement> {
        let (rows, Some((scene, _))) = (self.hand.layers.rows.clone(), self.page()) else { return Vec::new() };
        let edits = self.editable();
        range.filter_map(|at| {
            let row = rows.get(at)?;
            let node = scene.node(&row.id)?;
            let (hidden, locked, on) = (node.is_hidden(), node.is_locked(), self.picked().contains(&row.id));
            // Hidden with what holds it, it is written as faint as if it were itself.
            let faint = hidden || scene.ancestors(&row.id).into_iter().any(|id| scene.node(id).is_some_and(|node| node.is_hidden()));
            let group = SharedString::from(format!("layer-{at}"));
            let (pick, fold, over, offer) = (row.id.clone(), row.id.clone(), row.id.clone(), row.id.clone());
            // Seen under the pointer, and always while it is on.
            let key = |name: &'static str, glyph: &'static str, on: bool, does: &'static str| {
                let (id, flag) = (row.id.clone(), name);
                div().id((name, at)).size(px(20.)).flex().flex_none().items_center().justify_center().rounded(px(5.)).cursor_pointer().hover(|key| key.bg(rgb(PRESSABLE)))
                    .when(!on, |key| key.invisible().group_hover(group.clone(), |key| key.visible())).child(icon(glyph, 12, if on { INK2 } else { INK3 }))
                    .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(does).build(window, cx))
                    .on_click(cx.listener(move |design, _: &ClickEvent, window, cx| {
                        cx.stop_propagation();
                        design.focus.focus(window, cx);
                        design.flag(flag, std::slice::from_ref(&id), cx);
                    }))
            };
            Some(div().id(("layer", at)).group(group.clone()).w_full().h(px(26.)).pl(px(2. + indent(row.depth))).pr(px(2.)).flex().items_center().gap(px(5.)).rounded(px(6.)).cursor_pointer()
                .text_size(px(12.)).text_color(rgb(if faint { INK3 } else if on { INK } else { INK2 }))
                .when(on, |row| row.bg(rgb(SELECTED))).when(!on, |row| row.hover(|row| row.bg(rgb(HOVER))))
                .child(div().id(("fold", at)).size(px(16.)).flex().flex_none().items_center().justify_center().rounded(px(4.))
                    .when(row.holds, |key| key.hover(|key| key.bg(rgb(PRESSABLE))).child(icon(if row.open { "chevron-down" } else { "chevron-right" }, 11, INK3)).on_click(cx.listener(move |design, _, _, cx| {
                        cx.stop_propagation();
                        design.unfold(&fold, cx);
                    }))))
                .child(icon(glyph(node), 12, INK3))
                .child(div().flex_1().min_w_0().truncate().child(SharedString::from(display_name(node))))
                .when(edits, |row| row.child(key("locked", if locked { "lock" } else { "unlock" }, locked, if locked { "Unlock" } else { "Lock" })).child(key("hidden", if hidden { "eye-off" } else { "eye" }, hidden, if hidden { "Show" } else { "Hide" })))
                .on_click(cx.listener(move |design, event: &ClickEvent, window, cx| design.pick_row(pick.clone(), event.modifiers().shift, window, cx)))
                .on_mouse_down(MouseButton::Right, cx.listener(move |design, event: &MouseDownEvent, window, cx| {
                    window.prevent_default();
                    design.offer_for(&offer, event.position, None, window, cx);
                }))
                // The layer of the row under the pointer is outlined on the page.
                .on_hover(cx.listener(move |design, on: &bool, _, cx| {
                    let hand = &mut design.hand;
                    if *on { hand.hover = Some(over.clone()) } else if hand.hover.as_ref() == Some(&over) { hand.hover = None }
                    cx.notify();
                }))
                .into_any_element())
        }).collect()
    }

    /// The key that shows and hides the list.
    pub(super) fn layers_key(&self, cx: &mut Context<Self>) -> gpui::Stateful<Div> {
        corner("layers", "layers", "Layers").when(self.hand.layers.shown, |key| key.bg(rgb(SELECTED))).on_click(cx.listener(|design, _, _, cx| {
            design.hand.layers.shown = !design.hand.layers.shown;
            // Shown again, it goes to what is picked.
            design.hand.layers.picked.clear();
            design.hand.layers.of = None;
            cx.notify();
        }))
    }

    pub(super) fn layers(&self, window: &Window, cx: &mut Context<Self>) -> Option<Div> {
        let layers = &self.hand.layers;
        let none = layers.rows.is_empty() && layers.find.as_ref().is_some_and(|find| !find.key.is_empty());
        layers.shown.then(|| div().w(px(WIDE)).h_full().flex_none().flex().flex_col().border_r_1().border_color(edge()).py(px(6.))
            .children(self.find_field(In::Layers, window, cx).map(|field| field.mx(px(6.)).mb(px(6.))))
            .children(none.then(|| div().px(px(14.)).py(px(4.)).text_size(px(12.)).text_color(rgb(INK3)).child("No layer has that name or those words.")))
            .child(uniform_list("layers-tree", layers.rows.len(), cx.processor(|design: &mut Design, range: Range<usize>, _, cx| design.layer_rows(range, cx)))
                .track_scroll(&layers.scroll).flex_1().min_h_0().w_full().px(px(6.))))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn the_top_layer_is_first_and_what_is_open_is_listed_under_it() {
        let scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "w": 100, "h": 100},
            {"id": "below", "kind": "rect", "parent": "home", "w": 10, "h": 10},
            {"id": "above", "kind": "group", "parent": "home"},
            {"id": "in", "kind": "rect", "parent": "above", "w": 10, "h": 10},
            {"id": "loose", "kind": "text", "parent": "page-1", "text": "Hi"},
        ])).unwrap());
        let listed = |open: &[&str]| rows(&scene, "page-1", &open.iter().map(|id| id.to_string()).collect()).into_iter().map(|row| (row.id, row.depth)).collect::<Vec<_>>();
        let row = |id: &str, depth| (id.to_string(), depth);
        assert_eq!(listed(&[]), [row("loose", 0), row("home", 0)]);
        assert_eq!(listed(&["home", "below"]), [row("loose", 0), row("home", 0), row("above", 1), row("below", 1)]);
        assert_eq!(listed(&["home", "above"]).len(), 5);
        assert!(indent(40) < 110.);
        let found = |key: &str| found_rows(&scene, "page-1", key).into_iter().map(|row| (row.id, row.depth, row.holds)).collect::<Vec<_>>();
        assert_eq!(found("hi"), [("loose".to_string(), 0, false)]);
        assert_eq!(found("rect"), [("in".to_string(), 0, false), ("below".to_string(), 0, false)]);
    }
}
