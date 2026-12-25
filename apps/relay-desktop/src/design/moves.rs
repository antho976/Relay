//! What a hand on the canvas comes to, as edits: a layer dragged, a handle pulled, a line's end
//! moved, and what the keys walk to. Everything here is worked out from the page as it was when
//! the press began, so a drag that wanders ends as one that went straight there, and nothing here
//! needs a window. How each behaves is v4's canvas (`apps/relay-native/src/design/tools.rs`);
//! the edits themselves are the shared builders' (`relay_client::design::edit`).
use relay_bus::design::{Node, NodeKind, NodeOp, Sizing};
use relay_client::design::geom::Rect;
use relay_client::design::layout::{self, Placed};
use relay_client::design::snap::{Edges, snap};
use relay_client::design::{Scene, edit, hit, shapes};
use serde_json::{Map, Value, json};

/// How near two edges come, on the screen, before one takes the other's place.
pub const SNAP: f64 = 6.;

/// A resize handle: the sides it pulls.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Handle {
    pub left: bool,
    pub right: bool,
    pub top: bool,
    pub bottom: bool,
}

const fn handle(x: i8, y: i8) -> Handle {
    Handle { left: x < 0, right: x > 0, top: y < 0, bottom: y > 0 }
}

/// Clockwise from the top left corner.
pub const HANDLES: [Handle; 8] = [handle(-1, -1), handle(0, -1), handle(1, -1), handle(1, 0), handle(1, 1), handle(0, 1), handle(-1, 1), handle(-1, 0)];

impl Handle {
    fn corner(self) -> bool {
        (self.left || self.right) && (self.top || self.bottom)
    }

    /// Where it is on a box.
    pub fn on(self, r: &Rect) -> (f64, f64) {
        (if self.left { r.x } else if self.right { r.right() } else { r.cx() }, if self.top { r.y } else if self.bottom { r.bottom() } else { r.cy() })
    }

    /// The way it is pulled, in degrees from straight right, on a box turned by `turn`.
    fn way(self, turn: f64) -> f64 {
        let (x, y) = (f64::from(i8::from(self.right) - i8::from(self.left)), f64::from(i8::from(self.bottom) - i8::from(self.top)));
        y.atan2(x).to_degrees() + turn
    }

    /// The pointer over it.
    pub fn cursor(self, turn: f64) -> gpui::CursorStyle {
        use gpui::CursorStyle::*;
        [ResizeLeftRight, ResizeUpLeftDownRight, ResizeUpDown, ResizeUpRightDownLeft][((self.way(turn) / 45.).round() as i64).rem_euclid(4) as usize]
    }
}

/// The handles a box shows on the screen, `s` its place there: a small one has its corners only.
pub fn handles(s: &Rect) -> impl Iterator<Item = Handle> + use<> {
    let small = s.w.min(s.h) <= 24.;
    HANDLES.into_iter().filter(move |handle| handle.corner() || !small)
}

/// The handle of a box at `s`, drawn turned by `turn`, that the pointer at `(x, y)` is on; an edge
/// is one all along.
pub fn handle_at(s: &Rect, turn: f64, x: f64, y: f64) -> Option<Handle> {
    let (x, y) = if turn == 0. { (x, y) } else { shapes::rotate(x, y, s.cx(), s.cy(), -turn) };
    let near = |a: f64, b: f64, by: f64| (a - b).abs() <= by;
    handles(s).find(|handle| { let (hx, hy) = handle.on(s); near(x, hx, 6.) && near(y, hy, 6.) }).or_else(|| {
        let (beside, over) = (y > s.y + 6. && y < s.bottom() - 6., x > s.x + 6. && x < s.right() - 6.);
        if s.w < 16. || s.h < 16. {
            None
        } else if beside && near(x, s.x, 4.) {
            Some(HANDLES[7])
        } else if beside && near(x, s.right(), 4.) {
            Some(HANDLES[3])
        } else if over && near(y, s.y, 4.) {
            Some(HANDLES[1])
        } else if over && near(y, s.bottom(), 4.) {
            Some(HANDLES[5])
        } else {
            None
        }
    })
}

/// Whether a line is shaped by its ends: a connector, or a straight open line. A path, or a line
/// of more points, has the box's handles.
pub fn by_ends(node: &Node) -> bool {
    node.kind == NodeKind::Line && (node.from.is_some() || node.to.is_some() || (node.closed != Some(true) && node.points.as_ref().is_none_or(|points| points.len() <= 2)))
}

/// Where layer `id` shows on the page, as an upright box: its drawing, turned by its own turn and
/// by those of the frames it is in.
pub fn shown_box(scene: &Scene, placed: &Placed, id: &str) -> Option<Rect> {
    let r = shapes::shown_rect(scene, placed, id)?;
    Some(shapes::turned_ancestors(scene, placed, id).iter().rev().fold(r, |b, &(cx, cy, turn)| shapes::rotated_bounds_about(&b, turn, cx, cy)))
}

/// The box round what is picked and how it is turned: one layer's own, else the upright one round all.
pub fn around(scene: &Scene, placed: &Placed, ids: &[String]) -> Option<(Rect, f64)> {
    if let [id] = ids && scene.node(id).is_some_and(|node| node.kind != NodeKind::Line) && let Some((r, turn)) = shapes::visual(scene, placed, id) && turn != 0. {
        return Some((r, turn));
    }
    let boxes: Vec<Rect> = ids.iter().filter_map(|id| shown_box(scene, placed, id)).collect();
    Some((Rect::bounds(boxes.iter())?, 0.))
}

/// Whether what is picked has handles: a layer that is not locked, and is no group (its box is
/// its children's) and no line (its ends are pulled).
pub fn sizes(scene: &Scene, ids: &[String]) -> bool {
    let open = |id: &String| scene.node(id).is_some_and(|node| !node.is_locked() && !matches!(node.kind, NodeKind::Group | NodeKind::Page));
    ids.iter().any(open) && !matches!(ids, [id] if scene.node(id).is_some_and(by_ends))
}

/// What a drag has come to.
#[derive(Default, Debug)]
pub struct Dragged {
    pub ops: Vec<NodeOp>,
    /// The lines it snapped to, on the page.
    pub guides: Vec<[(f64, f64); 2]>,
    /// The frame it would land in, when that is another than its own.
    pub onto: Option<String>,
    /// How far the pointer has carried layers their parent lays out, which show in their place.
    pub carried: Option<(f64, f64)>,
}

/// What the person holds while dragging: Shift keeps to one way, Alt lets go of the snapping.
#[derive(Clone, Copy, Default)]
pub struct Held {
    pub one: bool,
    pub alt: bool,
}

/// Where the page is looked at: only what is in view is snapped to.
#[derive(Clone, Copy)]
pub struct View {
    pub seen: Rect,
    pub zoom: f64,
}

/// The layers of a selection a drag moves: the outermost, not locked, not a page.
pub fn movable(scene: &Scene, ids: &[String]) -> Vec<String> {
    edit::unlocked(scene, edit::outermost(scene, ids)).into_iter().filter(|id| scene.parent(id).is_some()).collect()
}

/// `ids` dragged from `from` to `to`, points of the page. Layers their parent lays out change
/// their place in it while the pointer is inside it; any layer dropped on another frame goes into
/// it; the others move, snapping to their neighbours and their parent.
pub fn dragged(scene: &Scene, placed: &Placed, ids: &[String], from: (f64, f64), to: (f64, f64), held: Held, view: View) -> Dragged {
    let Some(parent) = ids.first().and_then(|id| scene.parent(id)).map(str::to_string) else { return Dragged::default() };
    let laid = ids.iter().filter(|id| layout::is_laid(scene, id)).count();
    // In a turned frame the layers move in its turned coordinates, and snap there.
    let turned = !shapes::turned_ancestors(scene, placed, &parent).is_empty() || scene.node(&parent).is_some_and(|node| shapes::rotation(node) != 0.);
    let local = |at: (f64, f64)| if turned { shapes::to_local(scene, placed, &parent, at.0, at.1) } else { at };
    let (start, end) = (local(from), local(to));
    let (mut dx, mut dy) = (end.0 - start.0, end.1 - start.1);
    let across = !held.one || dx.abs() > dy.abs();
    let down = !held.one || !across;
    (dx, dy) = (if across { dx } else { 0. }, if down { dy } else { 0. });
    let within = placed.rect(&parent);
    let carried = (laid > 0).then_some((to.0 - from.0, to.1 - from.1));
    let together = ids.iter().all(|id| scene.parent(id) == Some(parent.as_str()));
    if laid == ids.len() && together && within.is_some_and(|r| r.contains(end.0, end.1)) {
        let index = layout::drop_index(scene, placed, &parent, ids, end);
        return Dragged { ops: edit::reorder(scene, &parent, ids, index), carried, ..Dragged::default() };
    }
    let boxes: Vec<Rect> = ids.iter().filter_map(|id| shapes::shown_rect(scene, placed, id)).collect();
    let moving = Rect::bounds(boxes.iter()).unwrap_or_default().translate(dx, dy);
    let mut others: Vec<Rect> = scene.children(&parent).iter().filter(|id| !ids.contains(id) && scene.node(id).is_some_and(|node| !node.is_hidden()))
        .filter_map(|id| shapes::shown_rect(scene, placed, id)).filter(|r| turned || r.intersects(&view.seen)).collect();
    if let Some(r) = within.filter(|_| scene.node(&parent).is_some_and(|node| node.kind != NodeKind::Page)) {
        others.push(r);
    }
    let edges = Edges { left: across, center_x: across, right: across, top: down, center_y: down, bottom: down };
    let (sx, sy, guides) = if held.alt { (0., 0., Vec::new()) } else { snap(&moving, &others, edges, SNAP / view.zoom) };
    (dx, dy) = (if across { dx + sx } else { dx }, if down { dy + sy } else { dy });
    let page = ids.first().and_then(|id| scene.page_of(id)).unwrap_or_default();
    let landing = lands(scene, placed, page, to, ids);
    if landing != parent {
        let index = edit::lays_out(scene, &landing).then(|| {
            let at = shapes::to_local(scene, placed, &landing, to.0, to.1);
            layout::drop_index(scene, placed, &landing, ids, at)
        });
        let ops = ids.iter().enumerate().flat_map(|(at, id)| drop_into(scene, placed, id, &landing, index.map(|index| index + at as u32), (to.0 - from.0, to.1 - from.1), (dx, dy))).collect();
        return Dragged { ops, guides: Vec::new(), onto: Some(landing).filter(|id| id != page), carried: carried.filter(|_| index.is_some()) };
    }
    let fit = layout::fit_of(scene, placed, &parent);
    let ops = ids.iter().filter(|id| !layout::is_laid(scene, id)).filter_map(|id| {
        let node = scene.node(id)?;
        let (sx, sy) = layout::stored_shift(node, fit, dx, dy);
        let (x, y) = ((node.x + sx).round(), (node.y + sy).round());
        let mut set = Map::new();
        if across && (x - node.x).abs() >= 0.5 {
            set.insert("x".into(), json!(x));
        }
        if down && (y - node.y).abs() >= 0.5 {
            set.insert("y".into(), json!(y));
        }
        (!set.is_empty()).then(|| NodeOp::Update { id: id.clone(), set })
    }).collect();
    Dragged { ops, guides: lines(guides, |x, y| if turned { shapes::to_page_pt(scene, placed, &parent, x, y) } else { (x, y) }), onto: None, carried }
}

/// Where something put at `at`, a point of the page, goes: the deepest open frame there that is
/// none of `not`, nor in one; else the page.
pub fn lands(scene: &Scene, placed: &Placed, page: &str, at: (f64, f64), not: &[String]) -> String {
    hit::chain(scene, placed, page, at.0, at.1, 0.).into_iter().rev()
        .find(|id| scene.node(id).is_some_and(|node| node.kind == NodeKind::Frame && !node.is_locked()) && !not.iter().any(|moved| moved == id || scene.is_inside(id, moved)))
        .unwrap_or_else(|| page.to_string())
}

pub fn lines(guides: Vec<relay_client::design::snap::Guide>, at: impl Fn(f64, f64) -> (f64, f64)) -> Vec<[(f64, f64); 2]> {
    guides.into_iter().map(|guide| if guide.vertical { [at(guide.at, guide.from), at(guide.at, guide.to)] } else { [at(guide.from, guide.at), at(guide.to, guide.at)] }).collect()
}

/// The edits that drop `id` into `target` at `index`: a free layer moved `shown` in its parent's
/// coordinates, a laid-out one `by` on the page. Its middle lands where it was dropped, through
/// the turns of the frames it leaves and enters, and its turn on the screen stays.
fn drop_into(scene: &Scene, placed: &Placed, id: &str, target: &str, index: Option<u32>, by: (f64, f64), shown: (f64, f64)) -> Vec<NodeOp> {
    let (Some(node), Some(r)) = (scene.node(id), placed.rect(id)) else { return edit::reparent(scene, placed, id, target, index, by) };
    let parent = scene.parent(id).unwrap_or_default();
    let middle = if layout::is_laid(scene, id) {
        let seen = shapes::visual(scene, placed, id).map_or(r, |(seen, _)| seen);
        (seen.cx() + by.0, seen.cy() + by.1)
    } else {
        shapes::to_page_pt(scene, placed, parent, r.cx() + shown.0, r.cy() + shown.1)
    };
    let (x, y) = shapes::to_local(scene, placed, target, middle.0, middle.1);
    let mut ops = edit::reparent(scene, placed, id, target, index, (x - r.w / 2., y - r.h / 2.));
    let turn_of = |frame: &str| shapes::turned_ancestors(scene, placed, frame).iter().map(|turned| turned.2).sum::<f64>() + scene.node(frame).map_or(0., shapes::rotation);
    let change = turn_of(parent) - turn_of(target);
    // A line's own turn is not drawn: its points are what show.
    if change.abs() > 1e-9 && node.kind != NodeKind::Line {
        let turn = (((shapes::rotation(node) + change + 180.).rem_euclid(360.) - 180.) * 10.).round() / 10.;
        ops.push(NodeOp::Update { id: id.to_string(), set: Map::from_iter([("rotation".to_string(), if turn.abs() < 0.05 { Value::Null } else { json!(turn) })]) });
    }
    ops
}

/// `ids` sized by `handle` pulled to `to`, a point of the page: their edits and the lines the
/// edges pulled snapped to. Shift (and a picture alone) keeps the proportions, Alt the middle.
pub fn resized(scene: &Scene, placed: &Placed, ids: &[String], handle: Handle, to: (f64, f64), held: Held, view: View) -> Dragged {
    let was: Vec<(&Node, Rect)> = edit::unlocked(scene, ids.to_vec()).iter().filter_map(|id| Some((scene.node(id)?, placed.rect(id)?))).collect();
    let Some(parent) = was.first().and_then(|(node, _)| scene.parent(&node.id)) else { return Dragged::default() };
    // One layer drawn turned is sized in its own frame: the pointer is taken there, turned back
    // about its middle, the sides moved, and the new box turned into its place again.
    let turned = match ids {
        [id] if scene.node(id).is_some_and(|node| node.kind != NodeKind::Line) && shapes::visual(scene, placed, id).is_some_and(|(_, turn)| turn != 0.) => Some(shapes::rotation(was[0].0)),
        _ => None,
    };
    let bounds = match turned {
        Some(_) => was[0].1,
        None => match around(scene, placed, ids) { Some((r, _)) => r, None => return Dragged::default() },
    };
    let turn = turned.unwrap_or(0.);
    let to = if turned.is_some() { shapes::to_local(scene, placed, parent, to.0, to.1) } else { to };
    let to = if turn != 0. { shapes::rotate(to.0, to.1, bounds.cx(), bounds.cy(), -turn) } else { to };
    let ratio = held.one || matches!(was.as_slice(), [(node, _)] if node.kind == NodeKind::Image);
    let others: Vec<Rect> = scene.children(parent).iter().filter(|id| !was.iter().any(|(node, _)| node.id == **id) && scene.node(id).is_some_and(|node| !node.is_hidden()))
        .filter_map(|id| shapes::shown_rect(scene, placed, id)).filter(|r| r.intersects(&view.seen)).collect();
    let moving = resize_box(&bounds, handle, to, (0., 0.), held.alt, false);
    let edges = Edges { left: handle.left, center_x: false, right: handle.right, top: handle.top, center_y: false, bottom: handle.bottom };
    let (sx, sy, guides) = if turned.is_some() { (0., 0., Vec::new()) } else { snap(&moving, &others, edges, SNAP / view.zoom) };
    let mut new = resize_box(&bounds, handle, to, (sx, sy), held.alt, ratio);
    if turn != 0. {
        let (cx, cy) = shapes::rotate(new.cx(), new.cy(), bounds.cx(), bounds.cy(), turn);
        new = Rect::new(cx - new.w / 2., cy - new.h / 2., new.w, new.h);
    }
    let scale = (new.w / bounds.w.max(1e-9), new.h / bounds.h.max(1e-9));
    let ops = was.iter().filter_map(|(node, r)| {
        let at = Rect::new(new.x + (r.x - bounds.x) * scale.0, new.y + (r.y - bounds.y) * scale.1, (r.w * scale.0).max(1.), (r.h * scale.1).max(1.));
        differs(node, &resized_node(scene, placed, node, r, at, handle, held.alt, scale, ratio))
    }).collect();
    Dragged { ops, guides: lines(guides, |x, y| (x, y)), ..Dragged::default() }
}

/// Where `handle` pulls `bounds` with the pointer at `p`, the sides pulled snapped by `snap`. With
/// `centred` the other side goes as far the other way, so the middle stays. With `ratio` a corner
/// keeps the box's proportions, and an edge sizes the other way to match, about the middle.
fn resize_box(bounds: &Rect, handle: Handle, p: (f64, f64), snap: (f64, f64), centred: bool, ratio: bool) -> Rect {
    let (mut x0, mut y0, mut x1, mut y1) = (bounds.x, bounds.y, bounds.right(), bounds.bottom());
    if handle.left {
        x0 = p.0 + snap.0;
        x1 = if centred { bounds.right() + (bounds.x - x0) } else { x1 };
    }
    if handle.right {
        x1 = p.0 + snap.0;
        x0 = if centred { bounds.x - (x1 - bounds.right()) } else { x0 };
    }
    if handle.top {
        y0 = p.1 + snap.1;
        y1 = if centred { bounds.bottom() + (bounds.y - y0) } else { y1 };
    }
    if handle.bottom {
        y1 = p.1 + snap.1;
        y0 = if centred { bounds.y - (y1 - bounds.bottom()) } else { y0 };
    }
    let (across, down) = (handle.left || handle.right, handle.top || handle.bottom);
    if ratio && bounds.w > 0. && bounds.h > 0. {
        let (ratio, cx, cy) = (bounds.w / bounds.h, bounds.cx(), bounds.cy());
        let (w, h) = ((x1 - x0).abs(), (y1 - y0).abs());
        // Which way each side was pulled past the other.
        let (sw, sh) = (if x1 < x0 { -1. } else { 1. }, if y1 < y0 { -1. } else { 1. });
        let (nw, nh) = match (across, down) {
            (true, true) if w / ratio > h => (w, w / ratio),
            (true, true) | (false, true) => (h * ratio, h),
            (true, false) => (w, w / ratio),
            (false, false) => (w, h),
        };
        if nw != w {
            if centred || !across {
                (x0, x1) = (cx - nw / 2., cx + nw / 2.);
            } else if handle.left {
                x0 = x1 - nw * sw;
            } else {
                x1 = x0 + nw * sw;
            }
        }
        if nh != h {
            if centred || !down {
                (y0, y1) = (cy - nh / 2., cy + nh / 2.);
            } else if handle.top {
                y0 = y1 - nh * sh;
            } else {
                y1 = y0 + nh * sh;
            }
        }
    }
    Rect::new(x0.min(x1), y0.min(y1), (x1 - x0).abs().max(1.), (y1 - y0).abs().max(1.))
}

/// `node`, placed at `r`, as a resize that shows it at `at` stores it: its box through its
/// parent's pins, each size pulled held within its least and most with the other side staying
/// put, and fixed where it hugged or filled, so the size pulled to takes effect. One its parent
/// lays out keeps its `x` and `y`; a group only moves; a flat line keeps its flat side.
#[allow(clippy::too_many_arguments)]
fn resized_node(scene: &Scene, placed: &Placed, node: &Node, r: &Rect, mut at: Rect, handle: Handle, centred: bool, scale: (f64, f64), ratio: bool) -> Node {
    let mut out = node.clone();
    let parent = scene.parent(&node.id).unwrap_or_default();
    let laid = layout::is_laid(scene, &node.id);
    let fit = if laid { None } else { layout::fit_of(scene, placed, parent) };
    if node.kind == NodeKind::Group {
        let (dx, dy) = layout::stored_shift(node, fit, at.x - r.x, at.y - r.y);
        if !laid {
            (out.x, out.y) = ((node.x + dx).round(), (node.y + dy).round());
        }
        return out;
    }
    let flat = |axis: usize| matches!(node.kind, NodeKind::Line | NodeKind::Path) && node.points.as_ref().is_some_and(|points| points.iter().all(|point| (point[axis] - points[0][axis]).abs() < 1e-9));
    // With the proportions kept, an edge sizes both ways.
    let (across, down) = ((ratio || handle.left || handle.right) && !flat(0), (ratio || handle.top || handle.bottom) && !flat(1));
    let hold = |pos: f64, len: f64, most: f64, start: bool| if most == len { (pos, len) } else if centred { (pos + (len - most) / 2., most) } else if start { (pos + len - most, most) } else { (pos, most) };
    if across {
        (at.x, at.w) = hold(at.x, at.w, node.clamp_w(at.w), handle.left);
    }
    if down {
        (at.y, at.h) = hold(at.y, at.h, node.clamp_h(at.h), handle.top);
    }
    let (ox, oy) = placed.origin(parent);
    let stored = layout::unpinned(node, fit, Rect::new(at.x - ox, at.y - oy, at.w, at.h));
    if !laid {
        (out.x, out.y) = (stored.x.round(), stored.y.round());
    }
    if across {
        out.w = node.clamp_w(stored.w.round().max(1.));
        if node.kind == NodeKind::Text || layout::w_sizing(node) != Sizing::Fixed {
            out.w_sizing = Some(Sizing::Fixed);
        }
    }
    if down {
        out.h = node.clamp_h(stored.h.round().max(1.));
        if layout::h_sizing(node) != Sizing::Fixed {
            out.h_sizing = Some(Sizing::Fixed);
        }
    }
    if let (Some(points), true) = (&node.points, matches!(node.kind, NodeKind::Path | NodeKind::Line)) {
        out.points = Some(points.iter().map(|point| [point[0] * scale.0, point[1] * scale.1]).collect());
    }
    out
}

/// Where the ends of a line shaped by them are, on the page.
pub fn ends(scene: &Scene, placed: &Placed, id: &str) -> Vec<(f64, f64)> {
    let Some(node) = scene.node(id).filter(|node| by_ends(node) && !node.is_locked()) else { return Vec::new() };
    // A connector's are where it is drawn: on the shapes it joins.
    if node.from.is_some() || node.to.is_some() {
        let (points, _) = shapes::line_points(scene, placed, node);
        return [points.first(), points.last()].into_iter().flatten().copied().collect();
    }
    let (Some(r), Some(points)) = (placed.rect(id), node.points.as_ref()) else { return Vec::new() };
    let parent = scene.parent(id).unwrap_or_default();
    [points.first(), points.last()].into_iter().flatten().map(|point| shapes::to_page_pt(scene, placed, parent, r.x + point[0], r.y + point[1])).collect()
}

/// A line's end pulled to `to`: the first with `last` false. A connector's lets go of its shape
/// and takes hold of the one it is dropped on. Shift keeps the line to a multiple of 45°.
pub fn end_moved(scene: &Scene, placed: &Placed, id: &str, last: bool, to: (f64, f64), held: Held, view: View) -> Dragged {
    let (Some(node), Some(r)) = (scene.node(id), placed.rect(id)) else { return Dragged::default() };
    let parent = scene.parent(id).unwrap_or_default();
    let connector = node.from.is_some() || node.to.is_some();
    let mut points: Vec<[f64; 2]> = if connector {
        ends(scene, placed, id).into_iter().map(|at| shapes::to_local(scene, placed, parent, at.0, at.1)).map(|at| [at.0 - r.x, at.1 - r.y]).collect()
    } else {
        node.points.clone().unwrap_or_default()
    };
    let (this, that) = if last { (points.len().saturating_sub(1), 0) } else { (0, points.len().saturating_sub(1)) };
    let Some(other) = points.get(that).copied() else { return Dragged::default() };
    let mut at = shapes::to_local(scene, placed, parent, to.0, to.1);
    if held.one {
        let from = (r.x + other[0], r.y + other[1]);
        let (dx, dy) = (at.0 - from.0, at.1 - from.1);
        let step = std::f64::consts::FRAC_PI_4;
        let way = (dy.atan2(dx) / step).round() * step;
        at = (from.0 + dx.hypot(dy) * way.cos(), from.1 + dx.hypot(dy) * way.sin());
    }
    points[this] = [at.0 - r.x, at.1 - r.y];
    let mut out = node.clone();
    if connector {
        let far = if last { &node.from } else { &node.to };
        let onto = holds(scene, placed, scene.page_of(id).unwrap_or_default(), to, view.zoom).filter(|on| on != id && Some(on) != far.as_ref());
        *(if last { &mut out.to } else { &mut out.from }) = onto;
    }
    // Its points start at its own corner again, its box round them.
    let low = |axis: usize| points.iter().map(|point| point[axis]).fold(f64::INFINITY, f64::min);
    let high = |axis: usize| points.iter().map(|point| point[axis]).fold(f64::NEG_INFINITY, f64::max);
    let (x, y) = (low(0), low(1));
    let shift = layout::stored_shift(node, layout::fit_of(scene, placed, parent), x, y);
    (out.x, out.y) = ((node.x + shift.0).round(), (node.y + shift.1).round());
    (out.w, out.h) = ((high(0) - x).round(), (high(1) - y).round());
    out.points = Some(points.iter().map(|point| [(point[0] - x).round(), (point[1] - y).round()]).collect());
    let onto = if last { out.to.clone() } else { out.from.clone() }.filter(|_| connector);
    Dragged { ops: differs(node, &out).into_iter().collect(), onto, ..Dragged::default() }
}

/// The layer a connector's end at `at` takes hold of: any shape but a line, a path or a page; a
/// frame or a group only near its border.
pub fn holds(scene: &Scene, placed: &Placed, page: &str, at: (f64, f64), zoom: f64) -> Option<String> {
    let band = 6. / zoom;
    hit::chain(scene, placed, page, at.0, at.1, 2. / zoom).into_iter().rev().find(|id| {
        let (Some(node), Some(r)) = (scene.node(id), placed.rect(id)) else { return false };
        match node.kind {
            NodeKind::Line | NodeKind::Path | NodeKind::Page => false,
            NodeKind::Frame | NodeKind::Group => {
                let at = scene.parent(id).map_or(at, |parent| shapes::to_local(scene, placed, parent, at.0, at.1));
                let (x, y) = shapes::rotate(at.0, at.1, r.cx(), r.cy(), -shapes::rotation(node));
                let inner = r.inflate(-band);
                !(inner.w > 0. && inner.h > 0. && inner.contains(x, y))
            }
            _ => true,
        }
    })
}

/// What differs between two versions of a layer, as one edit.
fn differs(before: &Node, after: &Node) -> Option<NodeOp> {
    let (Ok(Value::Object(a)), Ok(Value::Object(z))) = (serde_json::to_value(before), serde_json::to_value(after)) else { return None };
    let own = |key: &str| !matches!(key, "id" | "parent" | "kind");
    let mut set: Map<String, Value> = z.iter().filter(|(key, value)| own(key) && a.get(*key) != Some(value)).map(|(key, value)| (key.clone(), value.clone())).collect();
    set.extend(a.keys().filter(|key| own(key) && !z.contains_key(*key)).map(|key| (key.clone(), Value::Null)));
    (!set.is_empty()).then(|| NodeOp::Update { id: before.id.clone(), set })
}

/// `id` picked as well, or no more: a layer and one that holds it are not picked together.
pub fn toggled(scene: &Scene, mut ids: Vec<String>, id: &str) -> Vec<String> {
    if let Some(at) = ids.iter().position(|picked| picked == id) {
        ids.remove(at);
    } else {
        ids.retain(|picked| !scene.is_inside(id, picked) && !scene.is_inside(picked, id));
        ids.push(id.to_string());
    }
    ids
}

/// The layer that holds what is picked, when it is no page.
pub fn holder(scene: &Scene, ids: &[String]) -> Option<String> {
    ids.iter().filter_map(|id| scene.parent(id)).find(|id| scene.node(id).is_some_and(|node| node.kind != NodeKind::Page)).map(str::to_string)
}

/// Whether a layer can be stepped to: it shows, and is not locked.
fn open(scene: &Scene, id: &str) -> bool {
    scene.node(id).is_some_and(|node| !node.is_hidden() && !node.is_locked())
}

/// The first layer in what is picked.
pub fn first_child(scene: &Scene, ids: &[String]) -> Option<String> {
    ids.iter().flat_map(|id| scene.children(id)).find(|id| open(scene, id)).cloned()
}

/// The next layer beside the first one picked, or the one before (`by` -1), round and round; with
/// none picked, the page's first.
pub fn sibling(scene: &Scene, page: &str, ids: &[String], by: i64) -> Option<String> {
    let Some(id) = ids.first() else { return scene.children(page).iter().find(|id| open(scene, id)).cloned() };
    let beside = scene.children(scene.parent(id)?);
    let (at, count) = (scene.index(id)? as i64, beside.len() as i64);
    (1..=count).map(|step| &beside[(at + by * step).rem_euclid(count) as usize]).find(|id| open(scene, id)).cloned()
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

    const VIEW: View = View { seen: Rect { x: -1000., y: -1000., w: 5000., h: 5000. }, zoom: 1. };
    const FREE: Held = Held { one: false, alt: true };

    fn page(nodes: Value) -> (Scene, Placed) {
        let scene = Scene::new(serde_json::from_value(nodes).unwrap());
        let placed = place(&scene, "page-1", &Fixed);
        (scene, placed)
    }

    fn ids(names: &[&str]) -> Vec<String> {
        names.iter().map(|name| name.to_string()).collect()
    }

    /// Two artboards: one with free layers, one that lays its own out in a column.
    fn boards() -> (Scene, Placed) {
        page(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 400, "h": 300},
            {"id": "box", "kind": "rect", "parent": "home", "x": 20, "y": 20, "w": 100, "h": 50},
            {"id": "far", "kind": "rect", "parent": "home", "x": 200, "y": 203, "w": 100, "h": 50},
            {"id": "shut", "kind": "rect", "parent": "home", "x": 300, "y": 20, "w": 40, "h": 40, "locked": true},
            {"id": "list", "kind": "frame", "parent": "page-1", "x": 500, "y": 0, "w": 200, "h": 300, "layout": "column", "gap": 10},
            {"id": "a", "kind": "rect", "parent": "list", "w": 200, "h": 40},
            {"id": "b", "kind": "rect", "parent": "list", "w": 200, "h": 40},
            {"id": "c", "kind": "rect", "parent": "list", "w": 200, "h": 40},
        ]))
    }

    /// Where a layer is once `ops` have run.
    fn after(scene: &Scene, ops: &[NodeOp], id: &str) -> Rect {
        let mut scene = scene.clone();
        scene.apply_all(ops).unwrap();
        place(&scene, "page-1", &Fixed).rect(id).unwrap()
    }

    #[test]
    fn a_free_layer_goes_where_it_is_dragged_and_snaps_to_what_is_near() {
        let (scene, placed) = boards();
        let free = dragged(&scene, &placed, &ids(&["box"]), (50., 40.), (81., 57.), FREE, VIEW);
        assert_eq!(after(&scene, &free.ops, "box"), Rect::new(51., 37., 100., 50.));
        // 178 is 2 px short of the left side of "far".
        let snapped = dragged(&scene, &placed, &ids(&["box"]), (50., 40.), (228., 120.), Held::default(), VIEW);
        assert_eq!(after(&scene, &snapped.ops, "box").x, 200.);
        assert!(snapped.guides.iter().any(|[from, to]| from.0 == 200. && to.0 == 200.), "{:?}", snapped.guides);
        let straight = dragged(&scene, &placed, &ids(&["box"]), (50., 40.), (92., 50.), Held { one: true, alt: true }, VIEW);
        assert_eq!(after(&scene, &straight.ops, "box"), Rect::new(62., 20., 100., 50.));
    }

    #[test]
    fn a_layer_its_parent_lays_out_changes_its_place_there_and_a_locked_one_stays() {
        let (scene, placed) = boards();
        let down = dragged(&scene, &placed, &ids(&["a"]), (600., 20.), (600., 130.), Held::default(), VIEW);
        assert_eq!((after(&scene, &down.ops, "a").y, after(&scene, &down.ops, "b").y), (100., 0.));
        assert_eq!(down.carried, Some((0., 110.)));
        assert!(dragged(&scene, &placed, &ids(&["a"]), (600., 20.), (602., 22.), Held::default(), VIEW).ops.is_empty(), "in its place still");
        assert_eq!(movable(&scene, &ids(&["shut", "box", "home"])), ids(&["home"]), "the artboard takes its layers with it");
        assert_eq!(movable(&scene, &ids(&["shut", "box"])), ids(&["box"]));
    }

    #[test]
    fn a_layer_dropped_on_another_frame_goes_into_it() {
        let (scene, placed) = boards();
        let into = dragged(&scene, &placed, &ids(&["box"]), (50., 40.), (600., 70.), FREE, VIEW);
        assert_eq!(into.onto.as_deref(), Some("list"));
        let mut moved = scene.clone();
        moved.apply_all(&into.ops).unwrap();
        assert_eq!((moved.parent("box"), moved.index("box")), (Some("list"), Some(2)));
        let out = dragged(&scene, &placed, &ids(&["b"]), (600., 70.), (100., 150.), FREE, VIEW);
        assert_eq!(out.onto.as_deref(), Some("home"));
        assert_eq!(after(&scene, &out.ops, "b"), Rect::new(0., 130., 200., 40.));
    }

    #[test]
    fn a_handle_moves_its_sides_and_keeps_what_shift_and_alt_say() {
        let (scene, placed) = boards();
        let pull = |handle: usize, to: (f64, f64), held: Held| after(&scene, &resized(&scene, &placed, &ids(&["box"]), HANDLES[handle], to, held, VIEW).ops, "box");
        assert_eq!(pull(4, (150., 95.), Held::default()), Rect::new(20., 20., 130., 75.));
        assert_eq!(pull(0, (40., 30.), Held::default()), Rect::new(40., 30., 80., 40.));
        assert_eq!(pull(4, (220., 80.), Held { one: true, alt: false }), Rect::new(20., 20., 200., 100.));
        assert_eq!(pull(3, (130., 0.), Held { one: false, alt: true }), Rect::new(10., 20., 120., 50.));
        // An edge with the proportions kept sizes both ways, about the middle.
        assert_eq!(pull(3, (220., 0.), Held { one: true, alt: false }), Rect::new(20., -5., 200., 100.));
        // Pulled past the other side, it turns over; never less than a pixel.
        assert_eq!(pull(3, (15., 0.), Held::default()).w, 5.);
        // One a column lays out takes the size and leaves its place to the column.
        let laid = resized(&scene, &placed, &ids(&["a"]), HANDLES[5], (600., 80.), Held::default(), VIEW);
        assert_eq!((after(&scene, &laid.ops, "a").h, after(&scene, &laid.ops, "b").y), (80., 90.));
    }

    #[test]
    fn a_turned_layer_is_sized_along_its_own_sides() {
        let (scene, placed) = page(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "bar", "kind": "rect", "parent": "page-1", "x": 100, "y": 100, "w": 100, "h": 40, "rotation": 90},
        ]));
        assert_eq!(around(&scene, &placed, &ids(&["bar"])), Some((Rect::new(100., 100., 100., 40.), 90.)));
        // Its right side is drawn at its foot: 170 on the page.
        let long = resized(&scene, &placed, &ids(&["bar"]), HANDLES[3], (150., 190.), Held::default(), VIEW);
        let r = after(&scene, &long.ops, "bar");
        assert_eq!((r.w, r.h, r.cx(), r.cy()), (120., 40., 150., 130.));
    }

    #[test]
    fn a_line_is_shaped_by_its_ends() {
        let (scene, placed) = page(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "one", "kind": "rect", "parent": "page-1", "x": 0, "y": 0, "w": 100, "h": 100},
            {"id": "two", "kind": "rect", "parent": "page-1", "x": 300, "y": 0, "w": 100, "h": 100},
            {"id": "line", "kind": "line", "parent": "page-1", "x": 10, "y": 200, "w": 100, "h": 0, "points": [[0, 0], [100, 0]]},
            {"id": "wire", "kind": "line", "parent": "page-1", "from": "one", "points": [[100, 50], [200, 50]]},
        ]));
        assert!(!sizes(&scene, &ids(&["line"])) && sizes(&scene, &ids(&["one"])));
        assert_eq!(ends(&scene, &placed, "line"), vec![(10., 200.), (110., 200.)]);
        let mut moved = scene.clone();
        moved.apply_all(&end_moved(&scene, &placed, "line", false, (30., 180.), Held::default(), VIEW).ops).unwrap();
        let line = moved.node("line").unwrap();
        assert_eq!((line.x, line.y, line.points.clone().unwrap()), (30., 180., vec![[0., 0.], [80., 20.]]));
        let onto = end_moved(&scene, &placed, "wire", true, (350., 50.), Held::default(), VIEW);
        moved.apply_all(&onto.ops).unwrap();
        assert_eq!((onto.onto.as_deref(), moved.node("wire").unwrap().to.as_deref()), (Some("two"), Some("two")));
    }

    #[test]
    fn the_pointer_finds_a_handle_and_an_edge_all_along() {
        let s = Rect::new(100., 100., 200., 80.);
        assert_eq!(handle_at(&s, 0., 103., 97.), Some(HANDLES[0]));
        assert_eq!(handle_at(&s, 0., 298., 120.), Some(HANDLES[3]));
        assert_eq!(handle_at(&s, 0., 200., 140.), None);
        assert_eq!(handle_at(&s, 90., 200., 240.), Some(HANDLES[3]), "its right side, drawn at its foot");
        assert_eq!(handles(&Rect::new(0., 0., 20., 90.)).count(), 4);
    }

    #[test]
    fn the_keys_walk_the_tree() {
        let (scene, _) = boards();
        assert_eq!(sibling(&scene, "page-1", &[], 1).as_deref(), Some("home"));
        assert_eq!(sibling(&scene, "page-1", &ids(&["far"]), 1).as_deref(), Some("box"), "past the locked one, round to the first");
        assert_eq!(sibling(&scene, "page-1", &ids(&["b"]), -1).as_deref(), Some("a"));
        assert_eq!((holder(&scene, &ids(&["a"])).as_deref(), holder(&scene, &ids(&["home"]))), (Some("list"), None));
        assert_eq!(first_child(&scene, &ids(&["home"])).as_deref(), Some("box"));
        assert_eq!(toggled(&scene, ids(&["a", "box"]), "home"), ids(&["a", "home"]), "a layer goes when its holder is picked");
        assert_eq!(toggled(&scene, ids(&["a", "box"]), "a"), ids(&["box"]));
    }
}
