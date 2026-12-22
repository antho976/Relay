//! Pictures of motion, for whoever paints them (v4's canvas, the engine's own renderer): the
//! page area that holds a mover at every time pictured, so the frames of one sheet line up,
//! and where a contact sheet's cells lie.

use super::layout::{Measure, Placed};
use super::motion::{self, Clocks};
use super::{bounds, boxes, edit, shapes, Rect, Scene};
use relay_bus::design::{NodeKind, Pose};
use std::collections::{HashMap, HashSet};

/// A contact sheet's space around and between its cells, and the band under each cell its
/// time is written in, in picture px; a cell's time is Geist Mono at `SHEET_LABEL_PX`.
pub const SHEET_GUTTER: u32 = 16;
pub const SHEET_LABEL: u32 = 22;
pub const SHEET_LABEL_PX: f64 = 12.0;

/// The page area a picture of `ids` (none: the page) covers at each of `times`: its area at
/// rest ([`area_of`]) and wherever its movers are taken then, so every frame of one sheet or
/// animation lines up and nothing moved is cut off. A mover's painted bounds are carried out
/// through itself and its ancestors, innermost first: each ancestor's clip and turn, and the
/// pose of each inside the picture (`motion::posed_bounds`); a selection is drawn inside its
/// ancestors at rest. `None` when nothing in it shows at any of them.
#[allow(clippy::too_many_arguments)]
pub fn posed_area(measure: &dyn Measure, scene: &Scene, placed: &Placed, page: &str, ids: &[String], clocks: &Clocks, times: &[f64]) -> Option<Rect> {
    let rest = boxes::area(scene, placed, measure, page, ids);
    let whole = ids.is_empty() || ids.iter().any(|id| id == page);
    let on_page: Vec<String> = ids.iter().filter(|id| scene.page_of(id) == Some(page)).cloned().collect();
    let outer: HashSet<String> = edit::outermost(scene, &on_page).into_iter().collect();
    // Each mover in the picture: its bounds at rest, itself and its ancestors below the page,
    // and how many of them are inside the picture (posed).
    let mut reach = Vec::new();
    for (id, _) in clocks.movers() {
        let chain: Vec<&str> = std::iter::once(id).chain(scene.ancestors(id)).filter(|a| *a != page).collect();
        let posed = if whole { Some(chain.len()) } else { chain.iter().position(|a| outer.contains(*a)).map(|at| at + 1) };
        let (Some(posed), Some(b)) = (posed, bounds::painted_bounds(scene, placed, measure, id)) else {
            continue;
        };
        reach.push((b, chain, posed));
    }
    let margin = if whole { boxes::PAGE_MARGIN } else { 0.0 };
    let mut poses = HashMap::new();
    let mut area = rest;
    for t in times {
        clocks.poses(scene, *t, &mut poses);
        for (b, chain, posed) in &reach {
            if let Some(b) = carried(scene, placed, *b, chain, *posed, &poses) {
                let b = b.inflate(margin);
                area = Some(area.map_or(b, |a| a.union(&b)));
            }
        }
    }
    area.map(|a| boxes::whole_px(&a))
}

/// `b`, what `chain[0]` paints, carried out through `chain` (it, then its ancestors): each
/// ancestor's clip and turn, and the pose of the first `posed`. `None` when a clip hides it.
fn carried(scene: &Scene, placed: &Placed, mut b: Rect, chain: &[&str], posed: usize, poses: &HashMap<String, Pose>) -> Option<Rect> {
    for (at, id) in chain.iter().enumerate() {
        let (n, r) = (scene.node(id)?, placed.rect(id)?);
        // Its own clip and turn are in what it paints.
        if at > 0 {
            if n.kind == NodeKind::Frame && n.clip != Some(false) {
                b = meet(&b, &r)?;
            }
            let turn = shapes::rotation(n);
            if turn != 0.0 {
                b = shapes::rotated_bounds_about(&b, turn, r.cx(), r.cy());
            }
        }
        if let Some(pose) = poses.get(*id).filter(|_| at < posed) {
            b = posed_reach(&b, &r, pose, n.blur.unwrap_or(0.0));
        }
    }
    Some(b)
}

/// `b` once moved by `pose`, which turns and scales about its origin in the node's box `r`; a
/// blur past the node's own `blur` widens it.
fn posed_reach(b: &Rect, r: &Rect, pose: &Pose, blur: f64) -> Rect {
    let grow = pose.blur.map_or(0.0, |p| (p - blur.max(0.0)).max(0.0) * 2.0);
    if !pose.moves() {
        return b.inflate(grow);
    }
    // `posed_bounds` takes its origin as fractions of the box it moves: the box's origin, said
    // in `b`'s.
    let (w, h) = (b.w.max(1e-6), b.h.max(1e-6));
    let (ox, oy) = (r.x + pose.origin[0] * r.w, r.y + pose.origin[1] * r.h);
    let about = Pose { origin: [(ox - b.x) / w, (oy - b.y) / h], ..pose.clone() };
    motion::posed_bounds(&Rect::new(b.x, b.y, w, h), &about).inflate(grow)
}

/// Where `a` and `b` overlap, if they do.
fn meet(a: &Rect, b: &Rect) -> Option<Rect> {
    let (x0, y0) = (a.x.max(b.x), a.y.max(b.y));
    let (x1, y1) = (a.right().min(b.right()), a.bottom().min(b.bottom()));
    (x1 > x0 && y1 > y0).then(|| Rect::new(x0, y0, x1 - x0, y1 - y0))
}

/// Where a contact sheet's cells lie: `cols` across and `rows` down in reading order, each
/// `cell` px with a `label` px band under it for its time, `gutter` px around and between.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Sheet {
    pub cols: u32,
    pub rows: u32,
    pub cell: (u32, u32),
    pub gutter: u32,
    pub label: u32,
}

impl Sheet {
    /// `n` cells of `cell` px, ⌈√n⌉ across.
    pub fn new(n: usize, cell: (u32, u32), gutter: u32, label: u32) -> Sheet {
        let n = n.clamp(1, u32::MAX as usize) as u32;
        let cols = f64::from(n).sqrt().ceil() as u32;
        Sheet { cols, rows: n.div_ceil(cols), cell, gutter, label }
    }

    /// The whole sheet, in px; a side past `u32::MAX` is that, never one wrapped round to a
    /// small size that [`sheet_fit`] would take to fit.
    pub fn size(&self) -> (u32, u32) {
        let span = |count: u32, cell: u64| u64::from(count).saturating_mul(cell).saturating_add((u64::from(count) + 1).saturating_mul(u64::from(self.gutter)));
        (px(span(self.cols, u64::from(self.cell.0))), px(span(self.rows, u64::from(self.cell.1) + u64::from(self.label))))
    }

    /// Cell `i`'s top-left corner, in reading order.
    pub fn origin(&self, i: usize) -> (u32, u32) {
        let (col, row) = (i as u64 % u64::from(self.cols), i as u64 / u64::from(self.cols));
        let at = |n: u64, cell: u64| px(u64::from(self.gutter).saturating_add(n.saturating_mul(cell + u64::from(self.gutter))));
        (at(col, u64::from(self.cell.0)), at(row, u64::from(self.cell.1) + u64::from(self.label)))
    }
}

/// px as a sheet says them, at most `u32::MAX`.
fn px(n: u64) -> u32 {
    u32::try_from(n).unwrap_or(u32::MAX)
}

/// The sheet `n` frames of `area` are laid out on and the scale each is drawn at: `requested`,
/// lowered until the whole sheet, gutters and labels with it, is within `max_side` px a side
/// and `max_area_px` in all. When the gutters and labels would take more than a third of the
/// cells' size (24 frames in 256 px), they are left out (a 2 px gutter between the cells), and
/// the times are only in the answer.
pub fn sheet_fit(area: &Rect, n: usize, requested: f64, max_side: u32, max_area_px: f64) -> (Sheet, f64) {
    let fits = |s: &Sheet| {
        let (w, h) = s.size();
        w.max(h) <= max_side && f64::from(w) * f64::from(h) <= max_area_px
    };
    let at = |scale: f64, (gutter, label): (u32, u32)| Sheet::new(n, boxes::picture_size(area, scale), gutter, label);
    const TINY: f64 = 1e-9;
    // The largest scale up to `requested` a sheet with `chrome` fits at, if any.
    let best = |chrome: (u32, u32)| -> Option<f64> {
        if !fits(&at(TINY, chrome)) {
            return None;
        }
        if fits(&at(requested, chrome)) {
            return Some(requested);
        }
        // A bisection: the sheet grows with the scale.
        let (mut lo, mut hi) = (TINY, requested);
        for _ in 0..60 {
            let mid = (lo + hi) / 2.0;
            if fits(&at(mid, chrome)) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        Some(lo)
    };
    let (full, bare) = ((SHEET_GUTTER, SHEET_LABEL), (2, 0));
    match (best(full), best(bare)) {
        (Some(s), Some(b)) if s >= b * 2.0 / 3.0 => (at(s, full), s),
        (_, Some(b)) => (at(b, bare), b),
        (Some(s), None) => (at(s, full), s),
        (None, None) => (at(TINY, (0, 0)), TINY),
    }
}

/// A frame's time as a sheet's label and Ask's prompt say it: whole ms.
pub fn time_label(t_ms: f64) -> String {
    format!("{} ms", t_ms.round() as i64)
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_bus::design::Node;

    fn node(id: &str, parent: Option<&str>, kind: NodeKind, rect: [f64; 4]) -> Node {
        let mut n = Node::new(kind);
        n.id = id.into();
        n.parent = parent.map(Into::into);
        [n.x, n.y, n.w, n.h] = rect;
        n
    }

    fn ids(ids: &[&str]) -> Vec<String> {
        ids.iter().map(|id| id.to_string()).collect()
    }

    /// Words measured as a 10 px square: these tests draw no words.
    struct Square;

    impl Measure for Square {
        fn measure(&self, _: &Node, _: Option<f64>) -> (f64, f64) {
            (10.0, 10.0)
        }
    }

    fn moving(mut n: Node, keys: serde_json::Value) -> Node {
        n.motion = Some(serde_json::from_value(serde_json::json!({ "keys": keys })).unwrap());
        n
    }

    #[test]
    fn a_contact_sheet_reads_left_to_right_then_down() {
        // feature-motion §3: ceil(√n) across, a 16 px gutter, a band for each time.
        let sheet = Sheet::new(6, (100, 50), SHEET_GUTTER, SHEET_LABEL);
        assert_eq!((sheet.cols, sheet.rows), (3, 2));
        assert_eq!(sheet.size(), (3 * 100 + 4 * 16, 2 * (50 + 22) + 3 * 16));
        assert_eq!(sheet.origin(0), (16, 16));
        assert_eq!(sheet.origin(2), (16 + 2 * 116, 16));
        assert_eq!(sheet.origin(4), (16 + 116, 16 + 50 + 22 + 16));
        for (n, cols, rows) in [(2, 2, 1), (4, 2, 2), (5, 3, 2), (10, 4, 3), (24, 5, 5)] {
            let s = Sheet::new(n, (10, 10), 0, 0);
            assert_eq!((s.cols, s.rows), (cols, rows), "{n} frames");
            // The last cell is on the sheet.
            let (x, y) = s.origin(n - 1);
            assert!(x + 10 <= s.size().0 && y + 10 <= s.size().1);
        }
        assert_eq!(time_label(1199.6), "1200 ms");
    }

    #[test]
    fn a_contact_sheet_fits_its_limits_whole() {
        let fits = |s: &Sheet, side: u32, px: f64| {
            let (w, h) = s.size();
            w.max(h) <= side && f64::from(w) * f64::from(h) <= px
        };
        // Small enough: the scale asked for.
        let card = Rect::new(0.0, 0.0, 120.0, 80.0);
        assert_eq!(sheet_fit(&card, 6, 1.0, 1568, boxes::MAX_AREA_PX), (Sheet::new(6, (120, 80), SHEET_GUTTER, SHEET_LABEL), 1.0));
        // A page: lowered until the sheet, gutters and labels with it, fits, and no further.
        let page = Rect::new(-32.0, -32.0, 1504.0, 1064.0);
        for (n, side) in [(6usize, 1568u32), (24, 2560), (2, 64), (12, 1568)] {
            let (sheet, scale) = sheet_fit(&page, n, 2.0, side, boxes::MAX_AREA_PX);
            assert!(scale > 0.0 && scale < 2.0 && fits(&sheet, side, boxes::MAX_AREA_PX), "{n} at {side}: {sheet:?}");
            let bigger = Sheet::new(n, boxes::picture_size(&page, scale * 1.01), sheet.gutter, sheet.label);
            assert!(!fits(&bigger, side, boxes::MAX_AREA_PX), "{n} at {side}: {scale} could be larger");
        }
        // 4 megapixels bounds it too.
        let (sheet, _) = sheet_fit(&page, 6, 2.0, 8192, boxes::MAX_AREA_PX);
        assert!(fits(&sheet, 8192, boxes::MAX_AREA_PX) && sheet.label == SHEET_LABEL);
        // 24 frames in 256 px: the gutters and labels would leave cells 10 px tall, so they go.
        let (small, _) = sheet_fit(&page, 24, 1.0, 256, boxes::MAX_AREA_PX);
        assert!(fits(&small, 256, boxes::MAX_AREA_PX) && small.label == 0 && small.cell.0 >= 45, "{small:?}");
        let (tiny, scale) = sheet_fit(&page, 24, 1.0, 64, boxes::MAX_AREA_PX);
        assert!(fits(&tiny, 64, boxes::MAX_AREA_PX) && tiny.label == 0 && scale > 0.0, "{tiny:?}");
        // A mover scaled ten billion px tall: its cells are u32::MAX high, and a sheet of them is
        // not taken to fit because its size wrapped round to a small one.
        let tall = Rect::new(0.0, 0.0, 100.0, 1e10);
        assert_eq!(Sheet::new(4, (100, u32::MAX), SHEET_GUTTER, SHEET_LABEL).size(), (2 * 100 + 3 * SHEET_GUTTER, u32::MAX));
        let (sheet, scale) = sheet_fit(&tall, 4, 1.0, 2048, boxes::MAX_AREA_PX);
        assert!(fits(&sheet, 2048, boxes::MAX_AREA_PX) && scale < 1e-6, "{sheet:?} at {scale}");
    }

    #[test]
    fn a_moved_layer_is_inside_the_picture() {
        // The area holds every frame: a layer sliding 300 px right widens it; inside a clipping
        // frame, only as far as the frame.
        let slide = serde_json::json!([{"at_ms": 0, "dx": 0}, {"at_ms": 1000, "dx": 300}]);
        let scene = |clip: bool| {
            let mut card = node("card", Some("p"), NodeKind::Frame, [0.0, 0.0, 200.0, 100.0]);
            card.clip = Some(clip);
            Scene::new(vec![node("p", None, NodeKind::Page, [0.0; 4]), card, moving(node("dot", Some("card"), NodeKind::Rect, [10.0, 10.0, 20.0, 20.0]), slide.clone())])
        };
        for clip in [false, true] {
            let scene = scene(clip);
            let placed = super::super::layout::place(&scene, "p", &Square);
            let clocks = Clocks::new(&scene, "p");
            let rest = boxes::area(&scene, &placed, &Square, "p", &[]).unwrap();
            assert_eq!(posed_area(&Square, &scene, &placed, "p", &[], &clocks, &[0.0]), Some(rest), "at its start it is at rest");
            let wide = posed_area(&Square, &scene, &placed, "p", &[], &clocks, &[0.0, 500.0, 1000.0]).unwrap();
            if clip {
                assert_eq!(wide, rest, "the frame clips it");
            } else {
                // 10 + 300 + 20, and the page's 32 px margin.
                assert_eq!(wide.right(), 330.0 + boxes::PAGE_MARGIN, "{wide:?}");
                assert_eq!((wide.x, wide.y, wide.bottom()), (rest.x, rest.y, rest.bottom()));
            }
            // A selection of the dot alone: no margin; its sibling's picture does not move.
            let dot = posed_area(&Square, &scene, &placed, "p", &ids(&["dot"]), &clocks, &[1000.0]).unwrap();
            assert_eq!(dot, if clip { Rect::new(10.0, 10.0, 20.0, 20.0) } else { Rect::new(10.0, 10.0, 320.0, 20.0) });
        }
        // A moving frame carries what it holds; a selection inside it is drawn at rest within it.
        let mut scene = scene(false);
        *scene.node_mut("card").unwrap() = moving(scene.node("card").unwrap().clone(), serde_json::json!([{"at_ms": 0, "dy": 0}, {"at_ms": 400, "dy": 50}]));
        let placed = super::super::layout::place(&scene, "p", &Square);
        let clocks = Clocks::new(&scene, "p");
        let all = posed_area(&Square, &scene, &placed, "p", &[], &clocks, &[400.0]).unwrap();
        assert_eq!(all.bottom(), 100.0 + 50.0 + boxes::PAGE_MARGIN, "{all:?}");
        let dot = posed_area(&Square, &scene, &placed, "p", &ids(&["dot"]), &clocks, &[400.0]).unwrap();
        assert_eq!(dot.y, 10.0, "the frame's own move is outside a selection inside it");
    }

    #[test]
    fn a_pose_moves_what_is_painted_about_its_own_box() {
        let r = Rect::new(0.0, 0.0, 100.0, 100.0);
        let pose = |f: fn(&mut Pose)| {
            let mut p = Pose::default();
            f(&mut p);
            p
        };
        // A shadow reaches 10 px past the box; doubled about the box's corner, so does it.
        let painted = Rect::new(-10.0, -10.0, 120.0, 120.0);
        let double = pose(|p| {
            p.scale_x = 2.0;
            p.scale_y = 2.0;
            p.origin = [0.0, 0.0];
        });
        assert_eq!(posed_reach(&painted, &r, &double, 0.0), Rect::new(-20.0, -20.0, 240.0, 240.0));
        // A quarter turn about the centre keeps a square; a move and a blur past its own widen it.
        let turned = posed_reach(&r, &r, &pose(|p| p.rotate = 90.0), 0.0);
        assert!((turned.x).abs() < 1e-9 && (turned.w - 100.0).abs() < 1e-9, "{turned:?}");
        let moved = posed_reach(&r, &r, &pose(|p| {
            p.dx = 5.0;
            p.blur = Some(4.0);
        }), 1.0);
        assert_eq!(moved, Rect::new(5.0 - 6.0, -6.0, 112.0, 112.0));
        // A line has no height: still moved, never lost.
        let flat = posed_reach(&Rect::new(0.0, 50.0, 100.0, 0.0), &r, &pose(|p| p.dy = 10.0), 0.0);
        assert!((flat.y - 60.0).abs() < 1e-6 && flat.w == 100.0, "{flat:?}");
        assert_eq!(meet(&Rect::new(0.0, 0.0, 10.0, 10.0), &Rect::new(5.0, 5.0, 10.0, 10.0)), Some(Rect::new(5.0, 5.0, 5.0, 5.0)));
        assert_eq!(meet(&Rect::new(0.0, 0.0, 10.0, 10.0), &Rect::new(20.0, 0.0, 10.0, 10.0)), None);
    }
}
