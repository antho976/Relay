//! The look of a layer given to others: copied from one and laid on what is picked, or one of the
//! design's own named styles. The edits are the shared builders' (`relay_client::design::flip`,
//! `styles`); the look copied stays in this window, for any design of it.
use super::Design;
use gpui::Context;
use relay_bus::design::{Node, NodeKind, NodeOp, takes};
use relay_client::design::{Scene, color, edit, flip, shapes, styles};
use serde_json::{Map, Value, json};
use std::sync::Mutex;

/// A look copied, as any design reads it: `kind` says what it was taken from.
struct Look {
    /// Of the design it is from, with the names of its colours and its style.
    design: i64,
    linked: Map<String, Value>,
    /// As it draws, for another design, which has other names or none.
    plain: Map<String, Value>,
    /// What shows where it sets nothing of its own: another kind has other defaults.
    fill: Option<String>,
    radius: f64,
}

static COPIED: Mutex<Option<Look>> = Mutex::new(None);

fn look(scene: &Scene, design: i64, id: &str) -> Option<Look> {
    let node = scene.node(id)?;
    // Alone on a page of its own, with its style and the names of its colours drawn out.
    let page = Node { id: "of the look".into(), ..Node::new(NodeKind::Page) };
    let alone = Node { parent: Some(page.id.clone()), from: None, to: None, ..edit::baked(scene, std::slice::from_ref(scene.stored(id)?)).pop()? };
    Some(Look { design, linked: flip::style_of(scene, id)?, plain: flip::style_of(&Scene::new(vec![page, alone]), id)?, fill: color::fill_of(node), radius: shapes::radius(node) })
}

/// The edits that give `ids` the look, as it is seen: where the layer it is from showed its
/// kind's own fill or corners, and another kind has others, those are written out.
fn laid(scene: &Scene, design: i64, ids: &[String], look: &Look) -> Vec<NodeOp> {
    let known = |look: &Map<String, Value>| {
        let mut node = look.clone();
        node.insert("id".into(), json!("look"));
        Node::read(Value::Object(node)).is_ok_and(|node| scene.styles().check(&node).is_ok())
    };
    let style = if look.design == design && known(&look.linked) { &look.linked } else { &look.plain };
    let mut ops = flip::paste_style(scene, ids, style);
    let from: Option<NodeKind> = style.get("kind").cloned().and_then(|kind| serde_json::from_value(kind).ok());
    let Some(from) = from.filter(|_| style.get("style").is_none_or(Value::is_null)) else { return ops };
    let bare = |kind| color::fill_of(&Node::new(kind));
    for op in &mut ops {
        let NodeOp::Update { id, set } = op else { continue };
        let Some(kind) = scene.node(id).map(|node| node.kind).filter(|kind| *kind != from) else { continue };
        if set.get("fill").is_some_and(Value::is_null) && bare(kind) != bare(from) && let Some(fill) = &look.fill {
            set.insert("fill".into(), json!(fill));
        }
        if set.get("radius").is_some_and(Value::is_null) && shapes::default_radius(kind) != shapes::default_radius(from) {
            set.insert("radius".into(), json!(look.radius));
        }
    }
    ops
}

/// The edits that give `ids` the design's style `name`: what each set over it goes, so it looks
/// as the style says; with no name, each lets go of the style it has and keeps its look.
fn styled(scene: &Scene, ids: &[String], name: Option<&str>) -> Vec<NodeOp> {
    let Some(name) = name else { return styles::detach(scene, ids) };
    let ids: Vec<String> = ids.iter().filter(|id| scene.node(id).is_some_and(|node| takes(node.kind, "style"))).cloned().collect();
    let mut ops: Vec<NodeOp> = ids.iter().filter(|id| scene.stored(id).is_some_and(|node| node.style.as_deref() != Some(name)))
        .map(|id| NodeOp::Update { id: id.clone(), set: Map::from_iter([("style".to_string(), json!(name))]) }).collect();
    let mut next = scene.clone();
    if next.apply_all(&ops).is_err() {
        return Vec::new();
    }
    ops.extend(styles::reset_to_style(&next, &ids));
    ops
}

impl Design {
    pub(super) fn copy_look(&mut self) {
        let (Some((scene, _)), Some(shown)) = (self.page(), &self.shown) else { return };
        if let Some(look) = shown.selected.last().and_then(|id| look(&scene, shown.id, id)) {
            *COPIED.lock().unwrap_or_else(std::sync::PoisonError::into_inner) = Some(look);
        }
    }

    /// Whether there is a look to paste.
    pub(super) fn has_look() -> bool {
        COPIED.lock().is_ok_and(|copied| copied.is_some())
    }

    pub(super) fn paste_look(&mut self, ids: &[String], cx: &mut Context<Self>) {
        let (Some((scene, _)), Some(design)) = (self.page(), self.shown.as_ref().map(|shown| shown.id)) else { return };
        let ops = COPIED.lock().ok().and_then(|copied| copied.as_ref().map(|look| laid(&scene, design, ids, look)));
        match ops {
            Some(ops) => { self.keep(ops, cx); }
            None => self.say("Copy the look of a layer first, with Ctrl Alt C.", cx),
        }
    }

    pub(super) fn set_style(&mut self, name: Option<&str>, cx: &mut Context<Self>) {
        self.settle(cx);
        let Some((scene, _)) = self.page() else { return };
        let ids = edit::unlocked(&scene, self.picked().to_vec());
        self.keep(styled(&scene, &ids, name), cx);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn scene() -> Scene {
        let styles = serde_json::from_value(json!({"colors": {"sea": "#2F6FED"}, "styles": {"key": {"fill": "$sea", "radius": 8}}})).unwrap();
        Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "a", "kind": "rect", "parent": "page-1", "w": 80, "h": 40, "fill": "$sea", "stroke": "#FF0000", "opacity": 0.5},
            {"id": "b", "kind": "rect", "parent": "page-1", "w": 80, "h": 40, "fill": "#FFFFFF", "radius": 3},
            {"id": "board", "kind": "frame", "parent": "page-1", "w": 80, "h": 40},
            {"id": "used", "kind": "rect", "parent": "page-1", "w": 80, "h": 40, "style": "key"},
        ])).unwrap()).with_styles(styles)
    }

    fn after(scene: &Scene, ops: Vec<NodeOp>, id: &str) -> Node {
        let mut next = scene.clone();
        next.apply_all(&ops).unwrap();
        next.stored(id).unwrap().clone()
    }

    #[test]
    fn a_look_goes_by_name_in_its_own_design_and_by_colour_in_another() {
        let scene = scene();
        let copied = look(&scene, 4, "a").unwrap();
        let ids = ["b".to_string()];
        let b = after(&scene, laid(&scene, 4, &ids, &copied), "b");
        assert_eq!((b.fill.as_deref(), b.stroke.as_deref(), b.opacity, b.radius.is_none()), (Some("$sea"), Some("#FF0000"), Some(0.5), true));
        assert_eq!(after(&scene, laid(&scene, 5, &ids, &copied), "b").fill.as_deref(), Some("#2F6FED"));
        // An artboard is white of itself, and a rectangle given its look is white too.
        let copied = look(&scene, 4, "board").unwrap();
        assert_eq!(after(&scene, laid(&scene, 4, &["a".into()], &copied), "a").fill, color::fill_of(&Node::new(NodeKind::Frame)));
    }

    #[test]
    fn a_style_is_seen_once_given_and_its_look_stays_when_it_is_let_go() {
        let scene = scene();
        let b = after(&scene, styled(&scene, &["b".into()], Some("key")), "b");
        assert_eq!((b.style.as_deref(), b.fill, b.radius.is_none()), (Some("key"), None, true));
        let used = after(&scene, styled(&scene, &["used".into()], None), "used");
        assert_eq!((used.style, used.fill.as_deref()), (None, Some("$sea")));
    }
}
