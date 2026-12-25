//! Layers lined up with each other, and one with the frame that holds it: the keys of it in the
//! strip, there while two layers or more are picked, and what each does. The edits are the shared
//! builder's (`relay_client::design::edit::align`).
use super::edit::Act;
use super::{Design, moves};
use crate::icons::icon;
use crate::theme::*;
use gpui::{Context, Div, div, prelude::*, px, rgb};
use relay_bus::design::{NodeKind, NodeOp};
use relay_client::design::Scene;
use relay_client::design::edit::{self, Align};
use relay_client::design::layout::{Placed, is_laid};

/// A way to line layers up: its icon, what it is called and the keys that do it too, v4's.
pub(super) struct Way {
    pub(super) how: Align,
    pub(super) glyph: &'static str,
    pub(super) name: &'static str,
    pub(super) keys: &'static str,
}

const fn way(how: Align, glyph: &'static str, name: &'static str, keys: &'static str) -> Way {
    Way { how, glyph, name, keys }
}

/// The last two share out the room between three layers or more.
pub(super) const WAYS: [Way; 8] = [
    way(Align::Left, "line-left", "Left", "Alt A"),
    way(Align::CenterX, "line-middle", "Centre", "Alt H"),
    way(Align::Right, "line-right", "Right", "Alt D"),
    way(Align::Top, "line-top", "Top", "Alt W"),
    way(Align::CenterY, "line-centre", "Middle", "Alt V"),
    way(Align::Bottom, "line-bottom", "Bottom", "Alt S"),
    way(Align::DistributeX, "share-across", "Equal gaps across", ""),
    way(Align::DistributeY, "share-down", "Equal gaps down", ""),
];

/// The layers of a selection that are lined up: not those that are locked, nor those their frame
/// lays out.
fn free(scene: &Scene, ids: &[String]) -> Vec<String> {
    moves::movable(scene, ids).into_iter().filter(|id| !is_laid(scene, id)).collect()
}

/// The nearest frame that holds `id`: a group is as big as what is in it, and says nothing of
/// where a layer goes.
fn framed<'a>(scene: &'a Scene, id: &str) -> Option<&'a str> {
    scene.ancestors(id).into_iter().find(|above| *above != id && scene.node(above).is_some_and(|node| node.kind == NodeKind::Frame))
}

/// The ways these layers can be lined up: none, when no two of them can move and the one that
/// can is in no frame.
pub(super) fn ways(scene: &Scene, ids: &[String]) -> &'static [Way] {
    match free(scene, ids).as_slice() {
        [] => &[],
        [id] if framed(scene, id).is_none() => &[],
        [_] | [_, _] => &WAYS[..6],
        _ => &WAYS,
    }
}

/// The edits that line `ids` up: with each other, or one with the frame it is in.
pub(super) fn aligned(scene: &Scene, placed: &Placed, ids: &[String], how: Align) -> Vec<NodeOp> {
    let ids = free(scene, ids);
    let [id] = ids.as_slice() else { return edit::align(scene, placed, &ids, how) };
    let (Some(r), Some(frame)) = (placed.rect(id), framed(scene, id).and_then(|frame| placed.rect(frame))) else { return Vec::new() };
    let (dx, dy) = match how {
        Align::Left => (frame.x - r.x, 0.),
        Align::CenterX => (frame.cx() - r.cx(), 0.),
        Align::Right => (frame.right() - r.right(), 0.),
        Align::Top => (0., frame.y - r.y),
        Align::CenterY => (0., frame.cy() - r.cy()),
        Align::Bottom => (0., frame.bottom() - r.bottom()),
        Align::DistributeX | Align::DistributeY => (0., 0.),
    };
    if (dx, dy) == (0., 0.) { Vec::new() } else { edit::nudge(scene, placed, &ids, dx, dy) }
}

impl Design {
    /// The keys that line up what is picked, in the strip, when it is several layers.
    pub(super) fn align_keys(&self, scene: &Scene, cx: &mut Context<Self>) -> Option<Div> {
        let ids = self.picked();
        let ways = if ids.len() > 1 { ways(scene, ids) } else { &[] };
        (!ways.is_empty() && free(scene, ids).len() > 1).then(|| div().flex().flex_none().items_center().children(ways.iter().enumerate().map(|(at, way)| {
            let (how, keys) = (way.how, way.keys);
            let tip = if keys.is_empty() { way.name.to_string() } else { format!("Align {} ({keys})", way.name.to_lowercase()) };
            // A little room between those for across, those for down, and the gaps.
            div().id(("align", at)).size(px(26.)).when(at > 0 && at % 3 == 0, |key| key.ml(px(6.))).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer()
                .hover(|key| key.bg(rgb(HOVER))).child(icon(way.glyph, 14, INK2))
                .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(tip.clone()).build(window, cx))
                .on_click(cx.listener(move |design, _, window, cx| design.act(Act::Align(how), window, cx)))
        })))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_bus::design::Node;
    use relay_client::design::layout::{Measure, place};
    use serde_json::json;

    struct Fixed;
    impl Measure for Fixed {
        fn measure(&self, _: &Node, _: Option<f64>) -> (f64, f64) {
            (80., 20.)
        }
    }

    fn scene() -> (Scene, Placed) {
        let scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 100, "y": 50, "w": 400, "h": 300},
            {"id": "a", "kind": "rect", "parent": "home", "x": 20, "y": 30, "w": 80, "h": 40},
            {"id": "b", "kind": "rect", "parent": "home", "x": 60, "y": 100, "w": 100, "h": 40},
            {"id": "c", "kind": "rect", "parent": "home", "x": 300, "y": 90, "w": 20, "h": 40},
            {"id": "shut", "kind": "rect", "parent": "home", "w": 10, "h": 10, "locked": true},
            {"id": "all", "kind": "group", "parent": "home", "x": 200, "y": 200},
            {"id": "in", "kind": "rect", "parent": "all", "w": 40, "h": 10},
            {"id": "list", "kind": "frame", "parent": "home", "x": 0, "y": 200, "w": 100, "h": 60, "layout": "column"},
            {"id": "row", "kind": "rect", "parent": "list", "w": 50, "h": 20},
        ])).unwrap());
        let placed = place(&scene, "page-1", &Fixed);
        (scene, placed)
    }

    fn after(picked: &[&str], how: Align) -> Scene {
        let (mut scene, placed) = scene();
        let ids: Vec<String> = picked.iter().map(|id| id.to_string()).collect();
        let ops = aligned(&scene, &placed, &ids, how);
        scene.apply_all(&ops).unwrap();
        scene
    }

    #[test]
    fn several_line_up_with_each_other_and_one_with_its_frame() {
        let at = |scene: &Scene, id: &str| scene.node(id).map(|node| (node.x, node.y)).unwrap();
        let next = after(&["a", "b"], Align::Left);
        assert_eq!((at(&next, "a"), at(&next, "b")), ((20., 30.), (20., 100.)));
        assert_eq!(at(&after(&["a"], Align::Right), "a"), (320., 30.));
        assert_eq!(at(&after(&["a"], Align::CenterY), "a"), (20., 130.));
        // In a group it is the frame round that counts: 500 is its right side.
        let next = after(&["in"], Align::Right);
        assert_eq!(at(&next, "in").0 + at(&next, "all").0, 360.);
        // The room left between 20 and 320 is shared: 100 of 300, in two.
        assert_eq!(at(&after(&["a", "b", "c"], Align::DistributeX), "b").0, 150.);
    }

    #[test]
    fn a_way_is_offered_only_to_what_can_move() {
        let (scene, _) = scene();
        let count = |picked: &[&str]| ways(&scene, &picked.iter().map(|id| id.to_string()).collect::<Vec<_>>()).len();
        assert_eq!((count(&["a", "b", "c"]), count(&["a", "b"]), count(&["a"])), (8, 6, 6));
        assert_eq!((count(&["a", "shut"]), count(&["shut"]), count(&["row"]), count(&["home"])), (6, 0, 0, 0));
    }
}
