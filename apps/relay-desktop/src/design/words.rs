//! A text written in its place on the canvas: a field over the layer, in its own type and colour,
//! while the page under it is laid out with what is typed, so everything beside it moves as it
//! will. Esc leaves the words as they were; Ctrl Enter, or a press anywhere else, keeps them.
use super::Design;
use gpui::{Context, Div, Entity, FontStyle, FontWeight, Hsla, KeyDownEvent, MouseButton, SharedString, Subscription, TextAlign, Window, canvas, div, prelude::*, px};
use gpui_component::Sizable as _;
use gpui_component::input::{InputEvent, Textarea, TextareaState};
use relay_bus::design::{MAX_TEXT, Node, NodeKind, NodeOp};
use relay_client::design::layout::{Measure as _, Placed, place_again, sticky_inner};
use relay_client::design::{Scene, color, edit, names, shapes, text};
use serde_json::{Map, Value, json};
use std::rc::Rc;

/// The field's own room at its left, and what it keeps free at its right besides.
const LEFT: f32 = 4.;
const RIGHT: f32 = 14.;

/// The smallest letters words are typed in: a page seen from farther is come nearer to first.
const LEAST: f64 = 11.;

/// A text being written.
pub(super) struct Typing {
    pub(super) id: String,
    field: Entity<TextareaState>,
    typed: String,
    /// The colour its words are in, which the page under the field does not show.
    ink: Hsla,
    /// A layer drawn by hand and not made yet, with its place among the others: it is made with
    /// its first words.
    made: Option<(Node, Option<u32>)>,
    _heard: Subscription,
}

impl Typing {
    /// The edits that keep what is typed: an emptied text goes, an emptied label is none, and the
    /// words that were set apart (bold, a colour) are still.
    pub(super) fn edits(&self, scene: &Scene, placed: &Placed) -> Vec<NodeOp> {
        match &self.made {
            Some((node, index)) => first_words(node, *index, &self.typed),
            None => edits(scene, placed, &self.id, &self.typed),
        }
    }
}

/// The edit that makes a drawn text or note with its words: none, when it has none.
fn first_words(node: &Node, index: Option<u32>, typed: &str) -> Vec<NodeOp> {
    let (words, _) = names::cut_text(typed, MAX_TEXT);
    if words.trim().is_empty() {
        return Vec::new();
    }
    vec![NodeOp::Add { node: Node { text: Some(words), ..node.clone() }, index }]
}

fn edits(scene: &Scene, placed: &Placed, id: &str, typed: &str) -> Vec<NodeOp> {
    let Some(node) = scene.stored(id) else { return Vec::new() };
    let (words, _) = names::cut_text(typed, MAX_TEXT);
    let was = node.text.clone().unwrap_or_default();
    if words == was {
        return Vec::new();
    }
    let empty = words.trim().is_empty();
    if empty && node.kind == NodeKind::Text {
        return edit::delete(scene, placed, &[id.to_string()]);
    }
    let mut set = Map::from_iter([("text".to_string(), if empty { Value::Null } else { json!(words) })]);
    if let Some(runs) = &node.runs {
        let runs = if empty { Vec::new() } else { text::remap_runs(&was, &words, runs) };
        set.insert("runs".into(), if runs.is_empty() { Value::Null } else { json!(runs) });
    }
    vec![NodeOp::Update { id: id.to_string(), set }]
}

/// Whether words are written in this layer: a text or a note, or a shape that has a label. Not
/// one that is locked or hidden, itself or with what holds it.
pub(super) fn takes_words(scene: &Scene, id: &str) -> bool {
    let shut = |id: &str| scene.node(id).is_some_and(|node| node.is_locked() || node.is_hidden());
    let kind = |node: &Node| match node.kind {
        NodeKind::Text | NodeKind::Sticky => true,
        NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon => node.text.as_deref().is_some_and(|text| !text.is_empty()),
        _ => false,
    };
    scene.node(id).is_some_and(kind) && !shut(id) && !scene.ancestors(id).into_iter().any(shut)
}

impl Design {
    pub(super) fn writes_in(&self, id: &str) -> bool {
        self.editable() && self.shown.as_ref().is_some_and(|shown| takes_words(&shown.scene, id))
    }

    /// Opens a field over a text, all of its words picked.
    pub(super) fn write_in(&mut self, id: &str, window: &mut Window, cx: &mut Context<Self>) {
        self.finish(true, window, cx);
        self.choose(vec![id.to_string()], cx);
        let Some((scene, placed)) = self.page().filter(|_| self.writes_in(id)) else { return };
        self.write(&scene, &placed, id, None, window, cx);
    }

    /// Opens a field over a text or a note just drawn, which is made when it is typed in.
    pub(super) fn write_new(&mut self, node: Node, index: Option<u32>, window: &mut Window, cx: &mut Context<Self>) {
        self.finish(true, window, cx);
        self.choose(Vec::new(), cx);
        let (Some((scene, placed)), Some(fonts), Some(shown)) = (self.page(), self.fonts.clone(), &self.shown) else { return };
        let mut next = (*scene).clone();
        if let Err(why) = next.apply_all(&[NodeOp::Add { node: node.clone(), index }]) {
            return self.say(why, cx);
        }
        let there = place_again(&next, &shown.page, &*fonts, &scene, &placed);
        let id = node.id.clone();
        self.write(&next, &there, &id, Some((node, index)), window, cx);
    }

    fn write(&mut self, scene: &Scene, placed: &Placed, id: &str, made: Option<(Node, Option<u32>)>, window: &mut Window, cx: &mut Context<Self>) {
        let (Some(node), Some(r)) = (scene.node(id), placed.rect(id)) else { return };
        let ink = crate::canvas::ink(&color::text_color(scene, node), 1.);
        let mut camera = self.camera.get();
        let size = node.font_size.unwrap_or(16.);
        if size * camera.zoom < LEAST {
            let (x, y) = camera.to_screen(r.cx(), r.cy());
            camera.zoom_at(x, y, LEAST / size);
            self.camera.set(camera);
        }
        let words = node.text.clone().unwrap_or_default();
        let wraps = node.kind != NodeKind::Text || placed.wrap_width(node, &r).is_some();
        let typed = words.clone();
        let field = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 400).soft_wrap(wraps));
        field.update(cx, |field, cx| {
            field.set_value(words, window, cx);
            field.focus(window, cx);
            field.select_all(window, cx);
        });
        let heard = cx.subscribe_in(&field, window, |design: &mut Design, field, event: &InputEvent, window, cx| match event {
            InputEvent::Change => {
                let typed = field.read(cx).value().to_string();
                if let Some(typing) = &mut design.hand.typing && typing.typed != typed {
                    typing.typed = typed;
                    design.lay_words(cx);
                }
            }
            InputEvent::PressEnter { secondary: true, .. } => {
                design.finish(true, window, cx);
                design.focus.focus(window, cx);
            }
            // The keyboard went elsewhere: a press outside, another field.
            InputEvent::Blur => design.finish(true, window, cx),
            _ => {}
        });
        self.hand.typing = Some(Typing { id: id.to_string(), field, typed, ink, made, _heard: heard });
        self.hand.hover = None;
        self.lay_words(cx);
    }

    /// Lays the page out with what is typed, the layer's own words not drawn: the field has them.
    fn lay_words(&mut self, cx: &mut Context<Self>) {
        let (Some(typing), Some((scene, placed)), Some(fonts), Some(shown)) = (&self.hand.typing, self.page(), self.fonts.clone(), &self.shown) else { return };
        let mut next = (*scene).clone();
        if let Some((node, index)) = &typing.made && next.apply_all(&[NodeOp::Add { node: node.clone(), index: *index }]).is_err() {
            return;
        }
        let Some(node) = next.node(&typing.id).cloned() else { return };
        if let Some(under) = next.node_mut(&typing.id) {
            // Empty, a field is still a line high.
            let typed = if typing.typed.is_empty() { " ".to_string() } else { typing.typed.clone() };
            under.runs = node.runs.as_ref().map(|runs| text::remap_runs(node.text.as_deref().unwrap_or_default(), &typed, runs)).filter(|runs| !runs.is_empty());
            under.text = Some(typed);
            under.color = Some("#00000000".into());
            for run in under.runs.iter_mut().flatten() {
                run.color = Some("#00000000".into());
            }
        }
        let there = place_again(&next, &shown.page, &*fonts, &scene, &placed);
        self.hand.preview = Some((Rc::new(next), Rc::new(there)));
        cx.notify();
    }

    /// The typing is over: what was typed is kept as one edit, or left.
    pub(super) fn finish(&mut self, keep: bool, _: &mut Window, cx: &mut Context<Self>) {
        let Some(typing) = self.hand.typing.take() else { return };
        self.hand.preview = None;
        if let Some((scene, placed)) = self.page().filter(|_| keep) {
            let cut = typing.typed.chars().count() > MAX_TEXT;
            let kept = self.keep(typing.edits(&scene, &placed), cx);
            if kept && typing.made.is_some() && let Some(shown) = self.shown.as_mut() {
                shown.selected = vec![typing.id.clone()];
            }
            if cut {
                self.say(format!("A text holds {MAX_TEXT} characters at most: the rest was left out."), cx);
            }
        }
        cx.notify();
    }

    /// The field, over the words it stands for.
    pub(super) fn words(&self, cx: &mut Context<Self>) -> Option<Div> {
        let typing = self.hand.typing.as_ref()?;
        let (scene, placed) = self.hand.preview.clone()?;
        let fonts = self.fonts.clone()?;
        let (node, camera) = (scene.node(&typing.id)?, self.camera.get());
        // A turned text is typed upright, where the painter draws it.
        let drawn = shapes::visual(&scene, &placed, &typing.id).map(|(r, _)| r)?;
        let own = placed.rect(&typing.id)?;
        let r = match node.kind {
            NodeKind::Sticky => sticky_inner(&drawn),
            NodeKind::Text => drawn,
            _ => shapes::label_box(node, &own, &*fonts)?.translate(drawn.x - own.x, drawn.y - own.y),
        };
        let wrap = if node.kind == NodeKind::Text { placed.wrap_width(node, &own) } else { Some(r.w) };
        // The field writes from its left side: words set to the middle or the right start where
        // the widest line of them does.
        let wide = fonts.measure(node, wrap).0.min(r.w);
        let label = !matches!(node.kind, NodeKind::Text | NodeKind::Sticky);
        let aside = match node.align {
            Some(relay_bus::design::TextAlign::Right) => r.w - wide,
            Some(relay_bus::design::TextAlign::Center) => (r.w - wide) / 2.,
            None if label => (r.w - wide) / 2.,
            _ => 0.,
        };
        let (x, y) = camera.to_screen(r.x + aside, r.y);
        let size = node.font_size.unwrap_or(16.);
        let zoom = camera.zoom as f32;
        let width = wrap.map_or(wide * camera.zoom + 80., |wrap| (wrap - aside) * camera.zoom + f64::from(RIGHT));
        let ink = typing.ink;
        let field = typing.field.clone();
        // The kit draws its caret in the window's ink, which a light design hides: it takes the
        // words' own colour, after the kit has set its own and before it is painted.
        let caret = canvas(move |_, _, cx| field.update(cx, |field, _| {
            field.set_editor_style(gpui_base::input::InputEditorStyle { foreground: ink, muted_foreground: ink, caret: ink, selection: ink.opacity(0.25), ..Default::default() });
        }), |_, _, _, _| {}).absolute().size_0();
        let family: SharedString = node.font.clone().unwrap_or_else(|| "Geist".into()).into();
        Some(div().absolute().left(px(x as f32 - LEFT)).top(px(y as f32)).w(px(width as f32 + LEFT))
            .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
            .on_mouse_down(MouseButton::Right, |_, _, cx| cx.stop_propagation())
            .capture_key_down(cx.listener(|design, event: &KeyDownEvent, window, cx| {
                if event.keystroke.key == "escape" {
                    design.finish(false, window, cx);
                    design.focus.focus(window, cx);
                    cx.stop_propagation();
                }
            }))
            .child(caret)
            .child(Textarea::new(&typing.field).with_size(gpui_component::Size::XSmall).appearance(false).context_menu(crate::fields::menu(&typing.field))
                .font_family(family).font_weight(FontWeight(f32::from(node.font_weight.unwrap_or(400)))).text_align(TextAlign::Left).text_color(ink)
                .when(node.italic == Some(true), |field| { let mut field = field; field.style().text.font_style = Some(FontStyle::Italic); field })
                .text_size(px(size as f32 * zoom)).line_height(px((node.line_height.unwrap_or(1.3) * size) as f32 * zoom))))
    }
}

/// The text under a double click, when words are written in it: `under` is what is there,
/// outermost first.
pub(super) fn under<'a>(scene: &Scene, under: &'a [String]) -> Option<&'a String> {
    under.last().filter(|id| takes_words(scene, id))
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
        let scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "title", "kind": "text", "parent": "page-1", "text": "Plan today", "runs": [{"start": 5, "end": 10, "font_weight": 700}]},
            {"id": "key", "kind": "rect", "parent": "page-1", "w": 80, "h": 30, "text": "Save"},
            {"id": "plain", "kind": "rect", "parent": "page-1", "w": 80, "h": 30},
            {"id": "shut", "kind": "frame", "parent": "page-1", "w": 80, "h": 30, "locked": true},
            {"id": "in", "kind": "text", "parent": "shut", "text": "Kept"},
        ])).unwrap());
        let placed = place(&scene, "page-1", &Fixed);
        (scene, placed)
    }

    #[test]
    fn what_is_typed_keeps_what_was_set_apart_and_an_emptied_text_goes() {
        let (scene, placed) = scene();
        assert!(edits(&scene, &placed, "title", "Plan today").is_empty());
        let mut next = scene.clone();
        next.apply_all(&edits(&scene, &placed, "title", "Plan for today")).unwrap();
        let title = next.node("title").unwrap();
        let bold = &title.runs.as_ref().unwrap()[0];
        assert_eq!((title.text.as_deref(), bold.start, bold.end), (Some("Plan for today"), 9, 14));
        assert_eq!(edits(&scene, &placed, "title", " "), vec![NodeOp::Delete { id: "title".into() }]);
        next.apply_all(&edits(&scene, &placed, "key", "")).unwrap();
        assert!(next.node("key").is_some_and(|key| key.text.is_none()));
    }

    #[test]
    fn a_drawn_text_is_made_with_its_first_words_or_not_at_all() {
        let node = Node { id: "text-1".into(), ..Node::new(NodeKind::Text) };
        assert!(first_words(&node, None, " \n").is_empty());
        assert!(matches!(first_words(&node, Some(2), "Trips").as_slice(), [NodeOp::Add { node, index: Some(2) }] if node.text.as_deref() == Some("Trips")));
    }

    #[test]
    fn words_are_written_in_texts_and_labels_that_are_open() {
        let (scene, _) = scene();
        assert_eq!(["title", "key", "plain", "in", "shut"].map(|id| takes_words(&scene, id)), [true, true, false, false, false]);
    }
}
