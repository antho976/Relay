//! The strip of numbers for what is picked: where it is, its size, its colour, its corners, how
//! solid it is, and for a text its size and weight. It is there only while something is picked, and
//! shows only what every layer picked has. A number is kept by Enter or by going elsewhere, takes a
//! sum (`120+16`), and Up and Down step it (by 10 with Shift), seen at once and one edit when the
//! keys rest. Several layers that differ show a dash, and what is typed goes to all of them; the
//! keys that line them up (`align.rs`) stand after the numbers.
use super::edit::Run;
use super::{Design, over};
use crate::icons::icon;
use crate::theme::*;
use gpui::{ClickEvent, Context, Div, Entity, Focusable, KeyDownEvent, MouseButton, SharedString, Subscription, Window, div, prelude::*, px, rgb};
use gpui_component::Sizable as _;
use gpui_component::input::{Input, InputEvent, InputState};
use gpui_component::menu::{PopupMenu, PopupMenuItem};
use relay_bus::design::{Node, NodeKind, NodeOp, parse_color, takes};
use relay_client::design::layout::{self, Placed, is_laid};
use relay_client::design::names::name_key;
use relay_client::design::number::{eval, fmt};
use relay_client::design::{Rect, Scene, color, edit, shapes};
use serde_json::{Map, Value, json};

/// The weights a text is given here: those the window has Geist in.
const WEIGHTS: [(u16, &str); 4] = [(400, "Regular"), (500, "Medium"), (600, "Semibold"), (700, "Bold")];

/// One thing the strip shows and sets.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum Part {
    X,
    Y,
    W,
    H,
    Colour,
    Radius,
    Opacity,
    Size,
}

const PARTS: [Part; 8] = [Part::X, Part::Y, Part::W, Part::H, Part::Colour, Part::Radius, Part::Opacity, Part::Size];

impl Part {
    /// What it is, said under the pointer.
    fn tip(self) -> &'static str {
        match self {
            Part::X => "From the left of what holds it",
            Part::Y => "From the top of what holds it",
            Part::W => "Width",
            Part::H => "Height",
            Part::Colour => "Colour: #RRGGBB, a colour of the design by its name, or none",
            Part::Radius => "Corner radius",
            Part::Opacity => "Opacity, in percent",
            Part::Size => "Text size",
        }
    }

    fn wide(self) -> f32 {
        match self {
            Part::Colour => 70.,
            Part::Radius | Part::Opacity | Part::Size => 34.,
            _ => 42.,
        }
    }

    /// Whether a layer has it to be set.
    fn of(self, scene: &Scene, node: &Node) -> bool {
        // A line between two shapes goes where they do.
        let joins = node.from.is_some() || node.to.is_some();
        // A flat line has no size across it.
        let flat = |along: usize| matches!(node.kind, NodeKind::Line | NodeKind::Path) && node.points.as_ref().is_some_and(|points| points.iter().all(|point| points.first().is_some_and(|first| point[along] == first[along])));
        match self {
            Part::X | Part::Y => !joins && node.kind != NodeKind::Page && !is_laid(scene, &node.id),
            Part::W | Part::H => !joins && !matches!(node.kind, NodeKind::Page | NodeKind::Group) && !flat(usize::from(self == Part::H)),
            Part::Colour => ink(node).is_some(),
            Part::Radius => takes(node.kind, "radius"),
            Part::Opacity => takes(node.kind, "opacity"),
            Part::Size => worded(node),
        }
    }

    /// What it reads for one layer, as it is written in the strip.
    fn read(self, scene: &Scene, placed: &Placed, node: &Node) -> String {
        let r = placed.rect(&node.id);
        let from = scene.parent(&node.id).filter(|id| scene.node(id).is_some_and(|node| node.kind != NodeKind::Page)).and_then(|id| placed.rect(id)).map_or((0., 0.), |r| (r.x, r.y));
        match self {
            // One that is hidden shows nowhere: what it stores.
            Part::X => fmt(r.map_or(node.x, |r| r.x - from.0).round()),
            Part::Y => fmt(r.map_or(node.y, |r| r.y - from.1).round()),
            Part::W => fmt(r.map_or(0., |r| r.w).round()),
            Part::H => fmt(r.map_or(0., |r| r.h).round()),
            Part::Colour => coloured(scene, node),
            Part::Radius => fmt(shapes::radius(node)),
            Part::Opacity => fmt((node.opacity.unwrap_or(1.) * 100.).round()),
            Part::Size => fmt(node.font_size.unwrap_or(16.)),
        }
    }
}

/// Whether a layer has words with a size: a text, a note, a shape with a label.
fn worded(node: &Node) -> bool {
    takes(node.kind, "font_size") && (matches!(node.kind, NodeKind::Text | NodeKind::Sticky) || node.text.as_deref().is_some_and(|text| !text.is_empty()))
}

/// The field a layer's own colour is in: a text's words, a line's or an icon's stroke, else what
/// it is filled with.
fn ink(node: &Node) -> Option<&'static str> {
    match node.kind {
        NodeKind::Text => Some("color"),
        NodeKind::Line | NodeKind::Path | NodeKind::Icon => Some("stroke"),
        kind => takes(kind, "fill").then_some("fill"),
    }
}

/// A layer's colour as the strip writes it: its name when the design has one for it.
fn coloured(scene: &Scene, node: &Node) -> String {
    let stored = scene.stored(&node.id).unwrap_or(node);
    let named = |colour: &Option<String>| colour.as_ref().and_then(|colour| colour.strip_prefix('$')).map(str::to_string);
    match ink(node) {
        Some("color") => named(&stored.color).unwrap_or_else(|| color::text_color(scene, node)),
        Some("stroke") => named(&stored.stroke).unwrap_or_else(|| node.stroke.clone().unwrap_or_else(|| if node.kind == NodeKind::Icon { color::text_color(scene, node) } else { color::STROKE.into() })),
        _ => named(&stored.fill).filter(|_| node.gradient.is_none()).unwrap_or_else(|| color::ground_of(node).unwrap_or_default()),
    }
}

fn unseen(colour: &str) -> bool {
    parse_color(colour).is_some_and(|[.., alpha]| alpha == 0)
}

/// What is typed for a colour, as a layer stores it: a name of the design's (`$` or not), or
/// `#RGB` and longer with or without its `#`, or `none`.
fn colour(scene: &Scene, typed: &str) -> Option<String> {
    let typed = typed.trim();
    let name = typed.strip_prefix('$').unwrap_or(typed);
    if scene.styles().colors.contains_key(name) {
        return Some(format!("${name}"));
    }
    if name == "none" {
        return Some("#00000000".into());
    }
    let hex = format!("#{}", typed.trim_start_matches('#')).to_uppercase();
    parse_color(&hex).map(|_| hex)
}

/// The parts every one of `ids` has, none for a layer that is locked.
pub(super) fn parts(scene: &Scene, ids: &[String]) -> Vec<Part> {
    let nodes: Vec<&Node> = ids.iter().filter_map(|id| scene.node(id)).collect();
    if nodes.is_empty() || edit::unlocked(scene, ids.to_vec()).len() < ids.len() {
        return Vec::new();
    }
    PARTS.into_iter().filter(|part| nodes.iter().all(|node| part.of(scene, node))).collect()
}

/// What a part reads for all of `ids`: nothing when they differ.
pub(super) fn reads(scene: &Scene, placed: &Placed, ids: &[String], part: Part) -> String {
    let mut all = ids.iter().filter_map(|id| scene.node(id)).map(|node| part.read(scene, placed, node));
    let first = all.next().unwrap_or_default();
    // Nothing is seen of it, whatever it would be.
    let first = if part == Part::Colour && unseen(&first) { "none".into() } else { first };
    let mut all = all.map(|other| if part == Part::Colour && unseen(&other) { "none".into() } else { other });
    if all.all(|other| other == first) { first } else { String::new() }
}

/// The edits that give each of `ids` what is typed for `part`; `None` when it is no value of it.
pub(super) fn typed(scene: &Scene, placed: &Placed, ids: &[String], part: Part, text: &str) -> Option<Vec<NodeOp>> {
    let ids = edit::unlocked(scene, ids.to_vec());
    let set = |set: Map<String, Value>| ids.iter().map(|id| NodeOp::Update { id: id.clone(), set: set.clone() }).collect::<Vec<_>>();
    if part == Part::Colour {
        let colour = colour(scene, text)?;
        return Some(ids.iter().filter_map(|id| {
            let node = scene.stored(id)?;
            let field = ink(node)?;
            let mut set = Map::from_iter([(field.to_string(), json!(colour))]);
            // A gradient is drawn over the colour: it goes.
            if field == "fill" && node.gradient.is_some() {
                set.insert("gradient".into(), Value::Null);
            }
            if field == "stroke" && node.stroke_gradient.is_some() {
                set.insert("stroke_gradient".into(), Value::Null);
            }
            Some(NodeOp::Update { id: id.clone(), set })
        }).collect());
    }
    let v = eval(text)?;
    Some(match part {
        // Each goes there by its own way, through its pins.
        Part::X | Part::Y => ids.iter().flat_map(|id| {
            let by = scene.node(id).and_then(|node| eval(&part.read(scene, placed, node))).map_or(0., |now| v.round() - now);
            edit::nudge(scene, placed, std::slice::from_ref(id), if part == Part::X { by } else { 0. }, if part == Part::Y { by } else { 0. })
        }).filter(|op| !matches!(op, NodeOp::Update { set, .. } if set.is_empty())).collect(),
        // As it shows: through the pins that size it with its parent.
        Part::W | Part::H => ids.iter().filter_map(|id| {
            let (node, axis, v) = (scene.stored(id)?, if part == Part::W { "w" } else { "h" }, v.max(1.).round());
            let stored = placed.rect(id).filter(|_| !is_laid(scene, id)).map_or(v, |r| {
                let parent = scene.parent(id).unwrap_or_default();
                let (x, y) = placed.origin(parent);
                let shown = Rect::new(r.x - x, r.y - y, if part == Part::W { v } else { r.w }, if part == Part::H { v } else { r.h });
                let r = layout::unpinned(node, layout::fit_of(scene, placed, parent), shown);
                if part == Part::W { r.w } else { r.h }
            });
            Some(NodeOp::Update { id: id.clone(), set: edit::size_set(node, axis, stored.round())? })
        }).collect(),
        Part::Radius => shapes::radius_ops(scene, &ids, v),
        Part::Opacity => {
            let share = (v / 100.).clamp(0., 1.);
            set(Map::from_iter([("opacity".to_string(), if share >= 1. { Value::Null } else { json!(share) })]))
        }
        Part::Size => set(Map::from_iter([("font_size".to_string(), json!(v.clamp(1., 1000.)))])),
        Part::Colour => Vec::new(),
    })
}

/// The weight of the words of `ids`, when each has words: `Some(None)` when they differ.
fn weight(scene: &Scene, ids: &[String]) -> Option<Option<u16>> {
    let nodes: Vec<&Node> = ids.iter().filter_map(|id| scene.node(id)).collect();
    if nodes.is_empty() || !nodes.iter().all(|node| worded(node)) {
        return None;
    }
    let first = nodes[0].font_weight.unwrap_or(400);
    Some(nodes.iter().all(|node| node.font_weight.unwrap_or(400) == first).then_some(first))
}

/// A field of the strip, made when its part is first shown.
struct Cell {
    part: Part,
    state: Entity<InputState>,
    /// What the strip wrote in it: text that differs was typed, and is not kept yet.
    wrote: String,
    _heard: Subscription,
}

#[derive(Default)]
pub(super) struct Strip {
    cells: Vec<Cell>,
}

impl Strip {
    /// The fields are of one window: in another they are made again.
    pub(super) fn renew(&mut self) {
        self.cells.clear();
    }

    /// Whether the keyboard is in one of its fields.
    pub(super) fn is_typed_in(&self, window: &Window, cx: &gpui::App) -> bool {
        self.cells.iter().any(|cell| cell.state.focus_handle(cx).is_focused(window))
    }
}

impl Design {
    /// Gives each field what the page now drawn says, except where something is typed.
    pub(super) fn write_strip(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let Some((scene, placed)) = self.hand.preview.clone().or_else(|| self.page()).filter(|_| self.editable()) else { return };
        let ids = self.picked().to_vec();
        for part in parts(&scene, &ids) {
            if !self.hand.strip.cells.iter().any(|cell| cell.part == part) {
                let state = cx.new(|cx| InputState::new(window, cx).placeholder("\u{2013}"));
                let heard = cx.subscribe_in(&state, window, |design: &mut Design, _, event: &InputEvent, window, cx| match event {
                    InputEvent::PressEnter { .. } => {
                        design.settle(cx);
                        design.focus.focus(window, cx);
                    }
                    InputEvent::Blur => design.settle(cx),
                    _ => {}
                });
                self.hand.strip.cells.push(Cell { part, state, wrote: String::new(), _heard: heard });
            }
            let value = reads(&scene, &placed, &ids, part);
            let Some(cell) = self.hand.strip.cells.iter_mut().find(|cell| cell.part == part) else { continue };
            if cell.wrote != value && cell.state.read(cx).value().as_ref() == cell.wrote {
                cell.wrote = value.clone();
                cell.state.update(cx, |state, cx| state.set_value(value, window, cx));
            }
        }
    }

    /// Keeps what is typed in a field and not kept yet; what is no value of it is written over.
    pub(super) fn take_typed(&mut self, cx: &mut Context<Self>) {
        let Some((scene, placed)) = self.page() else { return };
        let ids = self.picked().to_vec();
        let mut ops = Vec::new();
        for cell in &mut self.hand.strip.cells {
            let text = cell.state.read(cx).value().to_string();
            if text != cell.wrote {
                cell.wrote = text.clone();
                ops.extend(typed(&scene, &placed, &ids, cell.part, &text).unwrap_or_default());
            }
        }
        if !ops.is_empty() {
            self.keep(ops, cx);
        }
    }

    /// Up and Down step the number a field holds.
    fn step_part(&mut self, part: Part, by: f64, window: &mut Window, cx: &mut Context<Self>) {
        let (Some((scene, placed)), ids) = (self.page(), self.picked().to_vec()) else { return };
        let Some(cell) = self.hand.strip.cells.iter_mut().find(|cell| cell.part == part) else { return };
        let Some(now) = eval(&cell.state.read(cx).value()) else { return };
        let least = if matches!(part, Part::X | Part::Y) { f64::NEG_INFINITY } else if matches!(part, Part::Radius | Part::Opacity) { 0. } else { 1. };
        let text = fmt((now + by).clamp(least, if part == Part::Opacity { 100. } else { f64::INFINITY }));
        let Some(ops) = typed(&scene, &placed, &ids, part, &text) else { return };
        cell.wrote = text.clone();
        cell.state.update(cx, |state, cx| state.set_value(text, window, cx));
        self.run(Run::Set(ops.clone()), ops, cx);
    }

    /// Gives what is picked a colour or a weight from a list.
    fn set_picked(&mut self, part: Option<Part>, text: &str, cx: &mut Context<Self>) {
        self.settle(cx);
        let Some((scene, placed)) = self.page() else { return };
        let ids = edit::unlocked(&scene, self.picked().to_vec());
        let ops = match part {
            Some(part) => typed(&scene, &placed, &ids, part, text).unwrap_or_default(),
            None => {
                let weight = text.parse::<u16>().ok().filter(|weight| *weight != 400).map_or(Value::Null, |weight| json!(weight));
                ids.iter().map(|id| NodeOp::Update { id: id.clone(), set: Map::from_iter([("font_weight".to_string(), weight.clone())]) }).collect()
            }
        };
        self.keep(ops, cx);
    }

    /// The design's own colours, to give one to what is picked.
    fn offer_colours(&mut self, event: &ClickEvent, window: &mut Window, cx: &mut Context<Self>) {
        self.settle(cx);
        let Some((scene, placed)) = self.page() else { return };
        let now = reads(&scene, &placed, self.picked(), Part::Colour);
        let colours: Vec<(String, String)> = scene.styles().colors.iter().map(|(name, value)| (name.clone(), value.clone())).collect();
        let me = cx.entity().downgrade();
        let menu = PopupMenu::build(window, cx, move |menu, _, _| {
            colours.into_iter().fold(menu.max_h(px(320.)).scrollable(true), |menu, (name, value)| {
                let (me, on, label) = (me.clone(), name == now, SharedString::from(name.clone()));
                menu.item(PopupMenuItem::element(move |_, _| div().min_w(px(130.)).flex().items_center().gap(px(8.)).child(swatch(&value)).child(label.clone())).checked(on)
                    .on_click(move |_, _, cx| { let _ = me.update(cx, |design, cx| design.set_picked(Some(Part::Colour), &name, cx)); }))
            })
        });
        self.open_menu(event.position(), menu, window, cx);
    }

    fn offer_weights(&mut self, now: Option<u16>, event: &ClickEvent, window: &mut Window, cx: &mut Context<Self>) {
        let me = cx.entity().downgrade();
        let menu = PopupMenu::build(window, cx, move |menu, _, _| WEIGHTS.into_iter().fold(menu, |menu, (weight, name)| {
            let me = me.clone();
            menu.item(PopupMenuItem::new(name).checked(now == Some(weight)).on_click(move |_, _, cx| { let _ = me.update(cx, |design, cx| design.set_picked(None, &weight.to_string(), cx)); }))
        }));
        self.open_menu(event.position(), menu, window, cx);
    }

    /// The strip itself, when something is picked that it can set.
    pub(super) fn strip(&self, window: &Window, cx: &mut Context<Self>) -> Option<Div> {
        let (scene, placed) = self.hand.preview.clone().or_else(|| self.page()).filter(|_| self.editable())?;
        let ids = self.picked();
        let card = div().occlude().flex().flex_wrap().items_center().justify_center().gap(px(2.)).p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).border_1().border_color(edge2())
            .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation());
        let parts = parts(&scene, ids);
        if parts.is_empty() {
            // Locked: the one thing to do with it.
            let locked = ids.iter().any(|id| scene.node(id).is_some_and(|node| node.is_locked()));
            return locked.then(|| card.child(over("unlock", "", false).gap(px(6.)).child(icon("lock", 12, INK3)).child("Unlock").on_click(cx.listener(|design, _, window, cx| design.act(super::edit::Act::Lock, window, cx)))));
        }
        let ids = ids.to_vec();
        let cells = parts.iter().filter_map(|part| {
            let part = *part;
            let cell = self.hand.strip.cells.iter().find(|cell| cell.part == part)?;
            let typed = cell.state.focus_handle(cx).is_focused(window);
            let head = div().id(("strip-of", part as usize)).flex_none().min_w(px(12.)).flex().justify_center().text_size(px(11.)).text_color(rgb(INK3))
                .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(part.tip()).build(window, cx));
            let head = match part {
                Part::X => head.child("X"),
                Part::Y => head.child("Y"),
                Part::W => head.child("W"),
                Part::H => head.child("H"),
                Part::Radius => head.child(icon("corner", 12, INK3)),
                Part::Opacity => head.child(icon("opacity", 12, INK3)),
                Part::Size => head.child("Aa"),
                Part::Colour => {
                    let now = reads(&scene, &placed, &ids, part);
                    let value = scene.styles().colors.get(&now).cloned().unwrap_or(now);
                    let head = head.child(swatch(&value));
                    if scene.styles().colors.is_empty() { head } else {
                        head.p(px(3.)).m(px(-3.)).rounded(px(6.)).cursor_pointer().hover(|key| key.bg(rgb(PRESSABLE))).tab_index(0).focus_visible(ring_in)
                            .on_click(cx.listener(|design, event: &ClickEvent, window, cx| design.offer_colours(event, window, cx)))
                    }
                }
            };
            Some(div().h(px(26.)).pl(px(6.)).flex().flex_none().items_center().rounded(px(7.)).when(typed, |cell| cell.bg(rgb(SELECTED))).when(!typed, |cell| cell.hover(|cell| cell.bg(rgb(HOVER))))
                .capture_key_down(cx.listener(move |design, event: &KeyDownEvent, window, cx| {
                    let by = if event.keystroke.modifiers.shift { 10. } else { 1. };
                    match event.keystroke.key.as_str() {
                        "up" if part != Part::Colour => design.step_part(part, by, window, cx),
                        "down" if part != Part::Colour => design.step_part(part, -by, window, cx),
                        // What was typed is left.
                        "escape" => {
                            design.leave_typed(part, window, cx);
                            design.focus.focus(window, cx);
                        }
                        _ => return,
                    }
                    cx.stop_propagation();
                }))
                .child(head)
                .child(div().w(px(part.wide())).font_family(MONO).child(Input::new(&cell.state).with_size(gpui_component::Size::XSmall).appearance(false).context_menu(crate::fields::menu(&cell.state)).text_size(px(11.5)))))
        }).collect::<Vec<_>>();
        let weight = weight(&scene, &ids).map(|now| {
            let name = now.map_or("\u{2013}".to_string(), |now| WEIGHTS.iter().find(|(weight, _)| *weight == now).map_or_else(|| now.to_string(), |(_, name)| (*name).to_string()));
            over("weight", name, false).gap(px(4.)).child(icon("chevron-down", 12, INK3)).on_click(cx.listener(move |design, event: &ClickEvent, window, cx| design.offer_weights(now, event, window, cx)))
        });
        let card = card.children(cells).children(weight).children(self.align_keys(&scene, cx));
        // The design's own colours stand over the strip while one is typed.
        let named = self.hand.strip.cells.iter().find(|cell| cell.part == Part::Colour && parts.contains(&Part::Colour) && cell.state.focus_handle(cx).is_focused(window)).and_then(|cell| {
            let text = cell.state.read(cx).value();
            let key = if text.as_ref() == cell.wrote { String::new() } else { name_key(text.trim().trim_start_matches('$')) };
            let named: Vec<_> = scene.styles().colors.iter().filter(|(name, _)| super::find::found(&key, [name.as_str()])).take(12).map(|(name, value)| (name.clone(), value.clone())).collect();
            (!named.is_empty()).then(|| div().occlude().max_w(px(420.)).flex().flex_wrap().items_center().justify_center().gap(px(2.)).p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).border_1().border_color(edge2())
                .children(named.into_iter().enumerate().map(|(at, (name, value))| over(("named", at), "", false).gap(px(6.)).child(swatch(&value)).child(SharedString::from(name.clone()))
                    // On the press: by its release the field has let the keyboard go, and this with it.
                    .on_mouse_down(MouseButton::Left, cx.listener(move |design, _, window, cx| {
                        cx.stop_propagation();
                        design.leave_typed(Part::Colour, window, cx);
                        design.set_picked(Some(Part::Colour), &name, cx);
                        design.focus.focus(window, cx);
                    })))))
        });
        Some(div().flex().flex_col().items_center().gap(px(6.)).children(named).child(card))
    }

    /// What is typed in a field and not kept is written over with what it was.
    fn leave_typed(&mut self, part: Part, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(cell) = self.hand.strip.cells.iter().find(|cell| cell.part == part) {
            let wrote = cell.wrote.clone();
            cell.state.update(cx, |state, cx| state.set_value(wrote, window, cx));
        }
    }
}

/// A colour as a small round, edged so that one like the card shows.
fn swatch(colour: &str) -> Div {
    div().size(px(12.)).flex_none().rounded_full().border_1().border_color(edge2()).bg(crate::canvas::ink(colour, 1.))
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_client::design::layout::{Measure, place};

    struct Fixed;
    impl Measure for Fixed {
        fn measure(&self, _: &Node, _: Option<f64>) -> (f64, f64) {
            (80., 20.)
        }
    }

    fn scene() -> (Scene, Placed) {
        let styles = serde_json::from_value(json!({"colors": {"sea": "#2F6FED"}})).unwrap();
        let scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 100, "y": 50, "w": 400, "h": 400},
            {"id": "card", "kind": "rect", "parent": "home", "x": 20, "y": 30, "w": 80, "h": 40, "fill": "$sea", "radius": 8},
            {"id": "side", "kind": "rect", "parent": "home", "x": 60, "y": 30, "w": 80, "h": 40, "gradient": {"stops": [{"at": 0, "color": "#111111"}, {"at": 1, "color": "#222222"}]}},
            {"id": "title", "kind": "text", "parent": "home", "x": 20, "y": 90, "text": "Trips", "font_weight": 600},
            {"id": "list", "kind": "frame", "parent": "home", "x": 0, "y": 200, "w": 200, "h": 100, "layout": "column"},
            {"id": "row", "kind": "rect", "parent": "list", "w": 100, "h": 20},
            {"id": "shut", "kind": "rect", "parent": "home", "w": 10, "h": 10, "locked": true},
            {"id": "all", "kind": "group", "parent": "home", "x": 0, "y": 320},
            {"id": "in", "kind": "rect", "parent": "all", "w": 10, "h": 10},
        ])).unwrap()).with_styles(styles);
        let placed = place(&scene, "page-1", &Fixed);
        (scene, placed)
    }

    fn ids(ids: &[&str]) -> Vec<String> {
        ids.iter().map(|id| id.to_string()).collect()
    }

    fn after(ops: Option<Vec<NodeOp>>) -> Scene {
        let mut next = scene().0;
        next.apply_all(&ops.unwrap()).unwrap();
        next
    }

    #[test]
    fn it_shows_what_every_layer_picked_has() {
        let (scene, placed) = scene();
        let all = |picked: &[&str]| parts(&scene, &ids(picked));
        assert_eq!(all(&["card"]), [Part::X, Part::Y, Part::W, Part::H, Part::Colour, Part::Radius, Part::Opacity]);
        assert!(all(&["title"]).contains(&Part::Size) && !all(&["title", "card"]).contains(&Part::Size));
        // Its frame places it; a group is as big as what is in it; a locked layer is not changed.
        assert!(!all(&["row"]).contains(&Part::X) && !all(&["all"]).contains(&Part::W) && all(&["card", "shut"]).is_empty() && all(&[]).is_empty());
        let read = |picked: &[&str], part| reads(&scene, &placed, &ids(picked), part);
        assert_eq!((read(&["card"], Part::X), read(&["card"], Part::Colour), read(&["card", "side"], Part::X), read(&["card", "side"], Part::Y)), ("20".into(), "sea".into(), String::new(), "30".into()));
        assert_eq!((weight(&scene, &ids(&["title"])), weight(&scene, &ids(&["card"]))), (Some(Some(600)), None));
    }

    #[test]
    fn what_is_typed_goes_to_all_of_them() {
        let (scene, placed) = scene();
        let set = |picked: &[&str], part, text: &str| typed(&scene, &placed, &ids(picked), part, text);
        let next = after(set(&["card", "side"], Part::X, "10+5"));
        assert_eq!((next.node("card").unwrap().x, next.node("side").unwrap().x), (15., 15.));
        let next = after(set(&["card"], Part::W, "120px"));
        assert_eq!(next.node("card").unwrap().w, 120.);
        // A gradient would cover the colour, so it goes; a name of the design's stays a name.
        let next = after(set(&["card", "side"], Part::Colour, "sea"));
        assert!(next.stored("side").is_some_and(|side| side.fill.as_deref() == Some("$sea") && side.gradient.is_none()));
        assert_eq!(after(set(&["title"], Part::Colour, "0af")).node("title").unwrap().color.as_deref(), Some("#0AF"));
        let next = after(set(&["card"], Part::Opacity, "40"));
        assert_eq!(next.node("card").unwrap().opacity, Some(0.4));
        assert_eq!(after(set(&["card"], Part::Opacity, "140")).node("card").unwrap().opacity, None);
        assert_eq!(reads(&after(set(&["card"], Part::Colour, "none")), &placed, &ids(&["card"]), Part::Colour), "none");
        assert!(set(&["card"], Part::Colour, "blueish").is_none() && set(&["card"], Part::X, "left").is_none());
    }
}
