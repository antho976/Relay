//! Drawing by hand: a tool taken up, a layer drawn with it, and the row the tools stand in. The
//! row is there only while nothing is picked, where the strip of what is picked otherwise is. One
//! drawing and the pointer is back. A text or a note is typed into at once and made with its
//! first words, as one edit; left empty, it never was. What each makes, and its key, is v4's.
use super::moves::{self, Dragged, Held, SNAP, View};
use super::Design;
use crate::icons::icon;
use crate::theme::*;
use gpui::{Context, Div, MouseButton, Window, div, prelude::*, px, rgb};
use relay_bus::design::{Node, NodeKind, NodeOp, Sizing};
use relay_client::design::layout::{self, Placed};
use relay_client::design::snap::{Edges, snap};
use relay_client::design::{Rect, Scene, color, edit, shapes};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum Tool {
    Frame,
    Rect,
    Ellipse,
    Line,
    Text,
    Sticky,
}

/// The tools as they stand in the row: its icon, its name and its key.
const TOOLS: [(Tool, &str, &str, &str); 6] = [
    (Tool::Frame, "shape-frame", "Frame", "F"),
    (Tool::Rect, "shape-rect", "Rectangle", "R"),
    (Tool::Ellipse, "shape-ellipse", "Ellipse", "O"),
    (Tool::Line, "shape-line", "Line", "L"),
    (Tool::Text, "shape-text", "Text", "T"),
    (Tool::Sticky, "shape-sticky", "Note", "S"),
];

/// A text drawn no wider than this is as wide as its words.
const NARROW: f64 = 24.;

impl Tool {
    /// The tool whose key this is.
    pub(super) fn of(key: &str) -> Option<Tool> {
        TOOLS.iter().find(|tool| tool.3.eq_ignore_ascii_case(key)).map(|tool| tool.0)
    }

    /// Whether what it makes is typed into.
    pub(super) fn writes(self) -> bool {
        matches!(self, Tool::Text | Tool::Sticky)
    }

    fn kind(self) -> NodeKind {
        match self {
            Tool::Frame => NodeKind::Frame,
            Tool::Rect => NodeKind::Rect,
            Tool::Ellipse => NodeKind::Ellipse,
            Tool::Line => NodeKind::Line,
            Tool::Text => NodeKind::Text,
            Tool::Sticky => NodeKind::Sticky,
        }
    }

    /// How big one is that was put down with a press and no drag, and the share of it left of and
    /// above the press.
    fn own(self) -> ((f64, f64), (f64, f64)) {
        match self {
            Tool::Frame => ((390., 844.), (0., 0.)),
            Tool::Line => ((120., 0.), (0., 0.)),
            // The press is at the middle of the first line, as a caret would be.
            Tool::Text => ((0., 20.), (0., 0.5)),
            Tool::Sticky => ((200., 200.), (0.5, 0.5)),
            Tool::Rect | Tool::Ellipse => ((120., 120.), (0.5, 0.5)),
        }
    }
}

/// The page something is drawn on.
pub(super) struct Ground<'a> {
    pub(super) scene: &'a Scene,
    pub(super) placed: &'a Placed,
    pub(super) page: &'a str,
}

/// The layer `tool` makes when it is pressed at `from` and dragged to `to`, or put down with no
/// drag, as the one edit that adds it: in the frame it is begun in, in its place among the others
/// when that lays them out, its sides on the lines of what is beside it. Shift draws a square, or
/// a line at a multiple of 45°. A line from one shape to another is joined to both.
pub(super) fn drawn(&Ground { scene, placed, page }: &Ground, tool: Tool, from: (f64, f64), to: Option<(f64, f64)>, held: Held, view: View) -> Dragged {
    let holder = moves::lands(scene, placed, page, from, &[]);
    let kind = tool.kind();
    let mut node = Node::new(kind);
    node.id = scene.clone().fresh_id(kind);
    let mut parent = holder.clone();
    if tool == Tool::Line && let Some(to) = to {
        let hold = |at| moves::holds(scene, placed, page, at, view.zoom);
        (node.from, node.to) = (hold(from), hold(to));
        // Within one shape, or from one to nothing, it is a line and stays where it was drawn:
        // joined at one end only, it would turn to that shape's middle.
        if node.from == node.to || node.from.is_none() || node.to.is_none() {
            (node.from, node.to) = (None, None);
        }
        // What starts on a shape may leave its frame.
        if node.from.is_some() {
            parent = page.to_string();
        }
    }
    let origin = placed.origin(&parent);
    let local = |at: (f64, f64)| shapes::to_local(scene, placed, &parent, at.0, at.1);
    let mut guides = Vec::new();
    let mut start = local(from);
    let end = match to.map(local) {
        None => {
            let (own, share) = tool.own();
            start = (start.0 - own.0 * share.0, start.1 - own.1 * share.1);
            (start.0 + own.0, start.1 + own.1)
        }
        Some(mut end) if tool == Tool::Line => {
            if held.one {
                let (dx, dy) = (end.0 - start.0, end.1 - start.1);
                let step = std::f64::consts::FRAC_PI_4;
                let way = (dy.atan2(dx) / step).round() * step;
                end = (start.0 + dx.hypot(dy) * way.cos(), start.1 + dx.hypot(dy) * way.sin());
            }
            end
        }
        Some(mut end) => {
            let beside: Vec<Rect> = scene.children(&parent).iter().filter(|id| scene.node(id).is_some_and(|node| !node.is_hidden())).filter_map(|id| shapes::shown_rect(scene, placed, id))
                .chain((parent != page).then(|| placed.rect(&parent)).flatten()).collect();
            let near = SNAP / view.zoom;
            if !held.alt {
                let at = Edges { left: true, center_x: false, right: false, top: true, center_y: false, bottom: false };
                let (dx, dy, _) = snap(&Rect::new(start.0, start.1, 0., 0.), &beside, at, near);
                start = (start.0 + dx, start.1 + dy);
                if !held.one {
                    let at = Edges { left: end.0 < start.0, right: end.0 >= start.0, top: end.1 < start.1, bottom: end.1 >= start.1, center_x: false, center_y: false };
                    let (dx, dy, lines) = snap(&Rect::spanning(start, end), &beside, at, near);
                    end = (end.0 + dx, end.1 + dy);
                    guides = moves::lines(lines, |x, y| shapes::to_page_pt(scene, placed, &parent, x, y));
                }
            }
            if held.one {
                let side = (end.0 - start.0).abs().max((end.1 - start.1).abs());
                end = (start.0 + side.copysign(end.0 - start.0), start.1 + side.copysign(end.1 - start.1));
            }
            end
        }
    };
    let r = Rect::spanning(start, end);
    (node.x, node.y) = ((r.x - origin.0).round(), (r.y - origin.1).round());
    match tool {
        Tool::Line => {
            (node.w, node.h) = (r.w.round(), r.h.round());
            node.points = Some(vec![[(start.0 - r.x).round(), (start.1 - r.y).round()], [(end.0 - r.x).round(), (end.1 - r.y).round()]]);
            // Joined to a shape it is the page's, and still drawn for where it starts.
            node.stroke = Some(color::text_on(scene, &holder).into());
            node.stroke_width = Some(2.);
        }
        Tool::Text => {
            node.text = Some(String::new());
            node.w_sizing = Some(Sizing::Hug);
            if to.is_some() && r.w * view.zoom > NARROW {
                (node.w, node.w_sizing) = (r.w.round(), Some(Sizing::Fixed));
            }
        }
        _ => (node.w, node.h) = (r.w.round().max(1.), r.h.round().max(1.)),
    }
    if tool == Tool::Sticky {
        (node.fill, node.text) = (Some(color::STICKY_FILL.into()), Some(String::new()));
    }
    if tool == Tool::Frame {
        let taken: Vec<&str> = scene.children(&parent).iter().filter_map(|id| scene.node(id)?.name.as_deref()).collect();
        node.name = (1..).map(|nth| format!("Frame {nth}")).find(|name| !taken.contains(&name.as_str()));
    }
    let index = edit::lays_out(scene, &parent).then(|| layout::drop_index(scene, placed, &parent, &[], start));
    node.parent = Some(parent.clone());
    Dragged { ops: vec![NodeOp::Add { node, index }], guides, onto: Some(parent).filter(|id| id != page), carried: None }
}

impl Design {
    /// Takes up a tool, or goes back to the pointer. What was picked is let go: a drawing is
    /// begun wherever the press is.
    pub(super) fn take_up(&mut self, tool: Option<Tool>, cx: &mut Context<Self>) {
        if tool.is_some() {
            self.choose(Vec::new(), cx);
        }
        (self.hand.tool, self.hand.hover, self.hand.over) = (tool, None, None);
        cx.notify();
    }

    /// Makes what was drawn: a shape is picked, a text or a note opens to be typed in.
    pub(super) fn add(&mut self, tool: Tool, op: Option<NodeOp>, window: &mut Window, cx: &mut Context<Self>) {
        self.hand.tool = None;
        cx.notify();
        let Some(NodeOp::Add { node, index }) = op else { return };
        if tool.writes() {
            return self.write_new(node, index, window, cx);
        }
        let id = node.id.clone();
        if self.keep(vec![NodeOp::Add { node, index }], cx) {
            self.choose(vec![id], cx);
        }
    }

    /// The row of tools, when nothing is picked and nothing is typed.
    pub(super) fn tools(&self, cx: &mut Context<Self>) -> Option<Div> {
        (self.editable() && self.picked().is_empty() && self.hand.typing.is_none()).then(|| {
            div().flex().items_center().gap(px(2.)).p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).border_1().border_color(edge2())
                .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
                .on_mouse_down(MouseButton::Right, |_, _, cx| cx.stop_propagation())
                .children(TOOLS.iter().map(|&(tool, glyph, name, key)| {
                    let on = self.hand.tool == Some(tool);
                    div().id(glyph).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer().tab_index(0).focus_visible(ring)
                        .when(on, |key| key.bg(rgb(HOVER))).hover(|key| key.bg(rgb(HOVER))).child(icon(glyph, 15, if on { INK } else { INK2 }))
                        .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(format!("{name} ({key})")).build(window, cx))
                        .on_click(cx.listener(move |design, _, window, cx| {
                            design.take_up((design.hand.tool != Some(tool)).then_some(tool), cx);
                            // Esc and the other tools' keys are the canvas's.
                            design.focus.focus(window, cx);
                        }))
                }))
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_client::design::layout::{Measure, place};
    use serde_json::json;

    struct Fixed;
    impl Measure for Fixed {
        fn measure(&self, _: &Node, _: Option<f64>) -> (f64, f64) {
            (80., 20.)
        }
    }

    const VIEW: View = View { seen: Rect { x: -1000., y: -1000., w: 5000., h: 5000. }, zoom: 1. };

    /// What was drawn, put on the page.
    fn draw(tool: Tool, from: (f64, f64), to: Option<(f64, f64)>, held: Held) -> (Scene, Node, Option<u32>) {
        let mut scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 100, "y": 50, "w": 400, "h": 300, "fill": "#FFFFFF", "name": "Frame 1"},
            {"id": "a", "kind": "rect", "parent": "home", "x": 20, "y": 30, "w": 80, "h": 40},
            {"id": "b", "kind": "rect", "parent": "home", "x": 300, "y": 30, "w": 80, "h": 40},
            {"id": "list", "kind": "frame", "parent": "home", "x": 0, "y": 200, "w": 100, "h": 100, "layout": "column"},
            {"id": "one", "kind": "rect", "parent": "list", "w": 50, "h": 20},
            {"id": "two", "kind": "rect", "parent": "list", "w": 50, "h": 20},
        ])).unwrap());
        let placed = place(&scene, "page-1", &Fixed);
        let mut drawn = drawn(&Ground { scene: &scene, placed: &placed, page: "page-1" }, tool, from, to, held, VIEW);
        scene.apply_all(&drawn.ops).unwrap();
        let Some(NodeOp::Add { node, index }) = drawn.ops.pop() else { panic!("one layer is added") };
        (scene, node, index)
    }

    fn at(node: &Node) -> (&str, f64, f64, f64, f64) {
        (node.parent.as_deref().unwrap(), node.x, node.y, node.w, node.h)
    }

    #[test]
    fn a_drag_draws_a_layer_in_the_frame_it_begins_in() {
        let free = Held { one: false, alt: true };
        // Up and to the left is as good as down and to the right.
        assert_eq!(at(&draw(Tool::Rect, (300., 250.), Some((260., 200.)), free).1), ("home", 160., 150., 40., 50.));
        assert_eq!(at(&draw(Tool::Ellipse, (300., 200.), Some((340., 210.)), Held { one: true, alt: false }).1), ("home", 200., 150., 40., 40.));
        // The right side of `a` is at 200, and what ends 3 px from it ends on it.
        assert_eq!(at(&draw(Tool::Rect, (140., 180.), Some((203., 230.)), Held::default()).1), ("home", 40., 130., 60., 50.));
        let (scene, frame, _) = draw(Tool::Frame, (700., 60.), Some((900., 260.)), free);
        assert_eq!((at(&frame), frame.name.as_deref()), (("page-1", 700., 60., 200., 200.), Some("Frame 2")));
        assert!(scene.node(&frame.id).is_some());
        // Between the two of a list.
        assert_eq!(draw(Tool::Rect, (110., 265.), Some((150., 280.)), free).2, Some(1));
    }

    #[test]
    fn a_press_puts_one_down_at_its_own_size() {
        assert_eq!(at(&draw(Tool::Rect, (300., 200.), None, Held::default()).1), ("home", 140., 90., 120., 120.));
        assert_eq!(at(&draw(Tool::Frame, (900., 60.), None, Held::default()).1), ("page-1", 900., 60., 390., 844.));
        let text = draw(Tool::Text, (300., 200.), None, Held::default()).1;
        assert_eq!((text.x, text.y, text.w_sizing, text.text.as_deref()), (200., 140., Some(Sizing::Hug), Some("")));
        let text = draw(Tool::Text, (300., 200.), Some((420., 210.)), Held { one: false, alt: true }).1;
        assert_eq!((text.w, text.w_sizing), (120., Some(Sizing::Fixed)));
    }

    #[test]
    fn a_line_joins_the_shapes_it_runs_between_and_no_others() {
        let line = draw(Tool::Line, (180., 100.), Some((440., 100.)), Held::default()).1;
        assert_eq!((line.from.as_deref(), line.to.as_deref(), line.parent.as_deref()), (Some("a"), Some("b"), Some("page-1")));
        assert_eq!((line.stroke.as_deref(), line.points), (Some(color::DARK_TEXT), Some(vec![[0., 0.], [260., 0.]])));
        let line = draw(Tool::Line, (130., 90.), Some((190., 92.)), Held { one: true, alt: false }).1;
        assert_eq!((line.from.as_deref(), line.to.as_deref(), at(&line)), (None, None, ("home", 30., 40., 60., 0.)));
        let line = draw(Tool::Line, (180., 100.), Some((300., 160.)), Held::default()).1;
        assert_eq!((line.from, line.to, line.points), (None, None, Some(vec![[0., 0.], [120., 60.]])));
        assert_eq!(draw(Tool::Line, (300., 200.), None, Held::default()).1.w, 120.);
    }

    #[test]
    fn each_tool_has_v4s_key() {
        assert_eq!(["f", "r", "o", "l", "t", "s", "v"].map(Tool::of), [Some(Tool::Frame), Some(Tool::Rect), Some(Tool::Ellipse), Some(Tool::Line), Some(Tool::Text), Some(Tool::Sticky), None]);
    }
}
