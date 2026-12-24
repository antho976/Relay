//! The way round the nodes a connector joins, and the label in the middle of a line.

use super::super::geom::Rect;
use super::super::layout::{Measure, Placed};
use super::super::scene::Scene;
use super::{arrow_size, closed_shape, flatten_curve, heads_back, line_points, line_width, routed, stroke_outline};
use relay_bus::design::{Node, NodeKind};

type Point = (f64, f64);

/// Where a connector may meet a node (or its free end), and the way out of it there: no way for a
/// free end.
#[derive(Debug, Clone, Copy, PartialEq)]
pub(super) struct End {
    pub at: Point,
    pub out: Point,
}

/// What a turn costs, in px of a longer way: a line with fewer corners reads better.
const TURN: f64 = 60.0;

/// The shortest way in level and upright runs from one end to the other that leaves and arrives
/// square to the sides they are on and goes round the boxes of the nodes, `room` px off them, or
/// half of what is between them. An end with several places to meet its node takes the one with the
/// shortest way. Nodes that lie over each other have no way round, and get the shortest one.
pub(super) fn around(a: &(Vec<End>, Option<Rect>), b: &(Vec<End>, Option<Rect>), room: f64) -> Vec<Point> {
    let point = |ends: &[End]| ends.first().map_or(Rect::default(), |end| Rect::new(end.at.0, end.at.1, 0.0, 0.0));
    let (box_a, box_b) = (a.1.unwrap_or_else(|| point(&a.0)), b.1.unwrap_or_else(|| point(&b.0)));
    let apart = (box_b.x - box_a.right()).max(box_a.x - box_b.right()).max(box_b.y - box_a.bottom()).max(box_a.y - box_b.bottom());
    let room = if apart > 0.5 { room.min(apart / 2.0) } else { room };
    let found = |keep_off: &[Rect]| {
        let ways = a.0.iter().flat_map(|from| b.0.iter().map(move |to| (from, to)));
        ways.filter_map(|(from, to)| way(from, to, (&box_a, &box_b), room, keep_off)).min_by(|x, y| x.0.total_cmp(&y.0)).map(|(_, points)| points)
    };
    let boxes: Vec<Rect> = [a.1, b.1].into_iter().flatten().map(|r| r.inflate(room)).collect();
    found(&boxes).or_else(|| found(&[])).unwrap_or_else(|| vec![point(&a.0).corners()[0], point(&b.0).corners()[0]])
}

/// The nearest of the four ways to `out`; none for a free end.
fn square(out: Point) -> Option<usize> {
    (out != (0.0, 0.0)).then(|| match out {
        (x, y) if x.abs() >= y.abs() => if x > 0.0 { 0 } else { 2 },
        (_, y) => if y > 0.0 { 1 } else { 3 },
    })
}

/// Right, down, left, up.
const WAYS: [(isize, isize); 4] = [(1, 0), (0, 1), (-1, 0), (0, -1)];

/// The cheapest way between two ends that keeps out of `keep_off`, and what it costs.
fn way(from: &End, to: &End, (box_a, box_b): (&Rect, &Rect), room: f64, keep_off: &[Rect]) -> Option<(f64, Vec<Point>)> {
    let (out_a, out_b) = (square(from.out), square(to.out));
    // Straight across, however little the two are out of line.
    if let (Some(oa), Some(ob)) = (out_a, out_b) {
        let (dx, dy) = (to.at.0 - from.at.0, to.at.1 - from.at.1);
        let (along, off) = if oa % 2 == 0 { (dx * WAYS[oa].0 as f64, dy) } else { (dy * WAYS[oa].1 as f64, dx) };
        if ob == (oa + 2) % 4 && along > 0.0 && off.abs() < 1.0 {
            return Some((along, vec![from.at, to.at]));
        }
    }
    // Each end goes straight out as far as its node's box and the room round it.
    let clear = |end: &End, out: Option<usize>, r: &Rect| match out {
        Some(0) => (r.right() + room, end.at.1),
        Some(1) => (end.at.0, r.bottom() + room),
        Some(2) => (r.x - room, end.at.1),
        Some(_) => (end.at.0, r.y - room),
        None => end.at,
    };
    let (start, stop) = (clear(from, out_a, box_a), clear(to, out_b, box_b));
    // Every line a run may lie on: the ends', those round each box, and the middle between them.
    let between = |a0: f64, a1: f64, b0: f64, b1: f64| if b0 > a1 { (a1 + b0) / 2.0 } else if a0 > b1 { (b1 + a0) / 2.0 } else { f64::NAN };
    let mid = (between(box_a.x, box_a.right(), box_b.x, box_b.right()), between(box_a.y, box_a.bottom(), box_b.y, box_b.bottom()));
    let lines = |of: [f64; 7]| {
        let mut of: Vec<f64> = of.into_iter().filter(|v| v.is_finite()).collect();
        of.sort_by(f64::total_cmp);
        of.dedup_by(|x, y| (*x - *y).abs() < 1e-6);
        of
    };
    let xs = lines([start.0, stop.0, box_a.x - room, box_a.right() + room, box_b.x - room, box_b.right() + room, mid.0]);
    let ys = lines([start.1, stop.1, box_a.y - room, box_a.bottom() + room, box_b.y - room, box_b.bottom() + room, mid.1]);
    let index = |list: &[f64], v: f64| list.iter().position(|x| (x - v).abs() < 1e-6);
    let ((sx, sy), (ex, ey)) = ((index(&xs, start.0)?, index(&ys, start.1)?), (index(&xs, stop.0)?, index(&ys, stop.1)?));
    let blocked = |p: Point, q: Point| {
        let run = Rect::around([p, q]).unwrap_or_default();
        keep_off.iter().any(|r| run.x < r.right() - 1e-6 && run.right() > r.x + 1e-6 && run.y < r.bottom() - 1e-6 && run.bottom() > r.y + 1e-6)
    };
    // Dijkstra over where it is and which way it runs; there are too few of them for a heap.
    let at = |x: usize, y: usize, way: usize| (y * xs.len() + x) * 4 + way;
    let mut cost = vec![(f64::INFINITY, usize::MAX); xs.len() * ys.len() * 4];
    let mut done = vec![false; cost.len()];
    for way in 0..4 {
        if out_a.is_none_or(|out| out == way) {
            cost[at(sx, sy, way)].0 = 0.0;
        }
    }
    let arrive = out_b.map(|out| (out + 2) % 4);
    let last = loop {
        let now = (0..cost.len()).filter(|i| !done[*i] && cost[*i].0.is_finite()).min_by(|a, b| cost[*a].0.total_cmp(&cost[*b].0))?;
        done[now] = true;
        let (x, y, way) = (now / 4 % xs.len(), now / 4 / xs.len(), now % 4);
        if (x, y) == (ex, ey) && arrive.is_none_or(|arrive| arrive == way) {
            break now;
        }
        for (next, step) in WAYS.iter().enumerate().filter(|(next, _)| *next != (way + 2) % 4) {
            if next != way {
                let turned = cost[now].0 + TURN;
                if turned < cost[at(x, y, next)].0 {
                    cost[at(x, y, next)] = (turned, now);
                }
                continue;
            }
            let (Some(nx), Some(ny)) = (x.checked_add_signed(step.0).filter(|x| *x < xs.len()), y.checked_add_signed(step.1).filter(|y| *y < ys.len())) else { continue };
            let (p, q) = ((xs[x], ys[y]), (xs[nx], ys[ny]));
            if blocked(p, q) {
                continue;
            }
            // The middle between the two is the better place for the same way.
            let long = (q.0 - p.0).abs() + (q.1 - p.1).abs();
            let middle = if step.0 == 0 { (p.0 - mid.0).abs() < 1e-6 } else { (p.1 - mid.1).abs() < 1e-6 };
            let further = cost[now].0 + if middle { long } else { long * 1.01 };
            if further < cost[at(nx, ny, next)].0 {
                cost[at(nx, ny, next)] = (further, now);
            }
        }
    };
    let mut points = vec![to.at];
    let mut step = last;
    while step != usize::MAX {
        points.push((xs[step / 4 % xs.len()], ys[step / 4 / xs.len()]));
        step = cost[step].1;
    }
    points.push(from.at);
    points.reverse();
    let stubs = |p: Point, q: Point| (p.0 - q.0).abs() + (p.1 - q.1).abs();
    Some((cost[last].0 + stubs(from.at, start) + stubs(to.at, stop), corners_of(points)))
}

/// `points` less those a run passes straight through.
fn corners_of(points: Vec<Point>) -> Vec<Point> {
    let mut out: Vec<Point> = Vec::with_capacity(points.len());
    for p in points {
        if out.last().is_some_and(|q| (q.0 - p.0).abs() < 1e-6 && (q.1 - p.1).abs() < 1e-6) {
            continue;
        }
        if let [.., a, b] = out[..] {
            let level = |a: f64, b: f64, c: f64| (a - b).abs() < 1e-6 && (b - c).abs() < 1e-6;
            if level(a.0, b.0, p.0) || level(a.1, b.1, p.1) {
                out.pop();
            }
        }
        out.push(p);
    }
    out
}

/// Where a line's words are: their box, and the part of the page the line stops for, when it has
/// room for them in it.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct LineLabel {
    pub rect: Rect,
    pub gap: Option<Rect>,
}

/// The label of line `n` (placed at `r`), level in the middle of it: halfway along a curve, in the
/// middle of the straight run halfway along any other (or of the longest one that has room for it).
/// The line stops for it. One with no run long enough sits beside the line, above a level one, and
/// a closed shape's is in the middle of the shape. `None` without words.
pub fn line_label(scene: &Scene, placed: &Placed, n: &Node, r: &Rect, measure: &dyn Measure) -> Option<LineLabel> {
    if n.kind != NodeKind::Line || n.text.as_deref().is_none_or(str::is_empty) {
        return None;
    }
    let (w, h) = measure.measure(n, None);
    let on = |c: Point| Rect::new(c.0 - w / 2.0, c.1 - h / 2.0, w, h);
    let (points, curved) = drawn(scene, placed, n, r);
    if closed_shape(n) {
        let all = Rect::around(points)?;
        return Some(LineLabel { rect: on((all.cx(), all.cy())), gap: None });
    }
    let runs: Vec<(Point, Point, f64)> = points.windows(2).map(|p| (p[0], p[1], (p[1].0 - p[0].0).hypot(p[1].1 - p[0].1))).filter(|run| run.2 > 1e-9).collect();
    let long: f64 = runs.iter().map(|run| run.2).sum();
    let mut left = long / 2.0;
    let half = runs.iter().position(|run| {
        left -= run.2;
        left <= 1e-9
    })?;
    // How much of a run the words and the space round them take.
    let pad = 4.0 + line_width(n) / 2.0;
    let last = runs.len() - 1;
    let fits = |(i, run): (usize, &(Point, Point, f64)), room: f64| {
        let (ux, uy) = (((run.1 .0 - run.0 .0) / run.2).abs(), ((run.1 .1 - run.0 .1) / run.2).abs());
        let across = ((w + 2.0 * pad) / ux.max(1e-9)).min((h + 2.0 * pad) / uy.max(1e-9));
        let heads = [(0, n.arrow_start), (last, n.arrow_end)].iter().filter(|(at, head)| (curved || *at == i) && *head == Some(true)).count();
        room >= across + 12.0 + arrow_size(n) * heads as f64
    };
    let (run, at, fit) = if curved {
        // `left` is how far short of the run's end halfway is, below zero.
        let run = runs[half];
        let share = 1.0 + left / run.2;
        (run, (run.0 .0 + (run.1 .0 - run.0 .0) * share, run.0 .1 + (run.1 .1 - run.0 .1) * share), fits((half, &run), long))
    } else {
        let best = Some(half)
            .filter(|i| fits((*i, &runs[*i]), runs[*i].2))
            .or_else(|| (0..runs.len()).filter(|i| fits((*i, &runs[*i]), runs[*i].2)).max_by(|a, b| runs[*a].2.total_cmp(&runs[*b].2)));
        let run = runs[best.unwrap_or(half)];
        (run, ((run.0 .0 + run.1 .0) / 2.0, (run.0 .1 + run.1 .1) / 2.0), best.is_some())
    };
    if fit {
        let rect = on(at);
        return Some(LineLabel { rect, gap: Some(rect.inflate(pad)) });
    }
    // Off to the side that is up, or right of an upright run.
    let (ux, uy) = ((run.1 .0 - run.0 .0) / run.2, (run.1 .1 - run.0 .1) / run.2);
    let (nx, ny) = if ux > 1e-9 || (ux.abs() <= 1e-9 && uy < 0.0) { (uy, -ux) } else { (-uy, ux) };
    let (nx, ny) = if ux.abs() <= 1e-9 { (nx.abs(), 0.0) } else { (nx, ny) };
    let off = (nx * w / 2.0).abs() + (ny * h / 2.0).abs() + pad;
    Some(LineLabel { rect: on((at.0 + nx * off, at.1 + ny * off)), gap: None })
}

/// A line's points as it is drawn, a curve flattened, and whether it is one.
fn drawn(scene: &Scene, placed: &Placed, n: &Node, r: &Rect) -> (Vec<Point>, bool) {
    if routed(n) {
        let (points, curved) = line_points(scene, placed, n);
        return if curved && points.len() == 4 { (flatten_curve(&points), true) } else { (points, false) };
    }
    (stroke_outline(n, r), n.smooth == Some(true))
}

/// What is stroked of a line that stops for its label: runs of points, less what is inside `gap`,
/// each end short of its head, and no more than `trim` of its length from its start (all of it
/// when `None`), when only the gap is left out.
pub fn line_runs(scene: &Scene, placed: &Placed, n: &Node, r: &Rect, gap: &Rect, trim: Option<f64>) -> Vec<Vec<Point>> {
    let (points, _) = drawn(scene, placed, n, r);
    let long: f64 = points.windows(2).map(|p| (p[1].0 - p[0].0).hypot(p[1].1 - p[0].1)).sum();
    let (first, last) = heads_back(n);
    let (from, to) = match trim {
        Some(trim) => (0.0, long * trim.clamp(0.0, 1.0)),
        None if long > first + last => (first, long - last),
        None => (0.0, long),
    };
    let mut out: Vec<Vec<Point>> = vec![Vec::new()];
    let mut walked = 0.0;
    for pair in points.windows(2) {
        let (p, d) = (pair[0], (pair[1].0 - pair[0].0, pair[1].1 - pair[0].1));
        let run = d.0.hypot(d.1);
        let (start, stop) = (((from - walked) / run).max(0.0), ((to - walked) / run).min(1.0));
        walked += run;
        if run <= 1e-9 || start >= stop {
            continue;
        }
        let at = |t: f64| (p.0 + d.0 * t, p.1 + d.1 * t);
        // Where along it the gap is.
        let (mut near, mut far) = (start, stop);
        for (o, d, lo, hi) in [(p.0, d.0, gap.x, gap.right()), (p.1, d.1, gap.y, gap.bottom())] {
            if d.abs() < 1e-12 {
                if o <= lo || o >= hi {
                    far = f64::NEG_INFINITY;
                }
                continue;
            }
            let (a, b) = ((lo - o) / d, (hi - o) / d);
            (near, far) = (near.max(a.min(b)), far.min(a.max(b)));
        }
        let mut add = |t0: f64, t1: f64| {
            let line = out.last_mut().expect("there is always a run");
            if line.is_empty() {
                line.push(at(t0));
            }
            line.push(at(t1));
        };
        if near >= far {
            add(start, stop);
            continue;
        }
        if near > start {
            add(start, near);
        }
        if out.last().is_some_and(|line| !line.is_empty()) {
            out.push(Vec::new());
        }
        if far < stop {
            let line = out.last_mut().expect("there is always a run");
            line.extend([at(far), at(stop)]);
        }
    }
    out.retain(|line| line.len() > 1);
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::design::layout::{place, tests::Mono};
    use crate::design::scene::tests::node;
    use crate::design::shapes::{arrowheads, node_polygon, picture_box};
    use relay_bus::design::{ArrowHead, NodeKind as K, Route, Side};

    fn page(nodes: Vec<Node>) -> (Scene, Placed) {
        let s = Scene::new(std::iter::once(node("p1", None, K::Page, [0.0; 4])).chain(nodes).collect());
        let p = place(&s, "p1", &Mono);
        (s, p)
    }

    /// The points of an elbow from `a`'s side to `b`'s, two 100 px boxes.
    fn elbow(a: [f64; 2], b: [f64; 2], from: Option<Side>, to: Option<Side>) -> Vec<Point> {
        let mut c = node("c", Some("p1"), K::Line, [0.0; 4]);
        (c.from, c.to, c.route, c.from_side, c.to_side) = (Some("a".into()), Some("b".into()), Some(Route::Elbow), from, to);
        let (s, p) = page(vec![node("a", Some("p1"), K::Rect, [a[0], a[1], 100.0, 100.0]), node("b", Some("p1"), K::Rect, [b[0], b[1], 100.0, 100.0]), c]);
        let points = line_points(&s, &p, s.node("c").unwrap()).0;
        for run in points.windows(2) {
            assert!((run[0].0 - run[1].0).abs() < 1e-9 || (run[0].1 - run[1].1).abs() < 1e-9, "square: {points:?}");
            let over = Rect::around([run[0], run[1]]).unwrap();
            for id in ["a", "b"] {
                let r = p.rect(id).unwrap().inflate(-0.01);
                assert!(!(over.x < r.right() && over.right() > r.x && over.y < r.bottom() && over.bottom() > r.y), "{points:?} goes through {id}");
            }
        }
        points
    }

    #[test]
    fn an_elbow_with_sides_goes_round_its_nodes() {
        use Side::*;
        // Facing sides: out, across in the middle, in.
        assert_eq!(elbow([0.0, 0.0], [300.0, 200.0], Some(Right), Some(Left)), [(100.0, 50.0), (200.0, 50.0), (200.0, 250.0), (300.0, 250.0)]);
        // In line, one run.
        assert_eq!(elbow([0.0, 0.0], [300.0, 0.0], Some(Right), Some(Left)), [(100.0, 50.0), (300.0, 50.0)]);
        // One corner.
        assert_eq!(elbow([0.0, 0.0], [300.0, 200.0], Some(Right), Some(Top)), [(100.0, 50.0), (350.0, 50.0), (350.0, 200.0)]);
        // Back round to the sides that look away from each other.
        let back = elbow([0.0, 0.0], [300.0, 0.0], Some(Left), Some(Right));
        assert_eq!((back[0], back[back.len() - 1]), ((0.0, 50.0), (400.0, 50.0)));
        assert_eq!(back.len(), 6, "{back:?}");
        // Over the top of both, clear of them.
        assert_eq!(elbow([0.0, 0.0], [300.0, 0.0], Some(Top), Some(Top)), [(50.0, 0.0), (50.0, -20.0), (350.0, -20.0), (350.0, 0.0)]);
        // One side named: the other end takes the side with the shortest way.
        assert_eq!(elbow([0.0, 0.0], [0.0, 300.0], Some(Bottom), None), [(50.0, 100.0), (50.0, 300.0)]);
        // Close together, half of what is between them.
        assert_eq!(elbow([0.0, 0.0], [110.0, 40.0], Some(Right), Some(Left)), [(100.0, 50.0), (105.0, 50.0), (105.0, 90.0), (110.0, 90.0)]);
        // Every pair of sides, wherever the other is.
        for b in [[300.0, 0.0], [0.0, 300.0], [-250.0, 180.0], [130.0, -90.0], [40.0, 130.0]] {
            for from in Side::ALL {
                for to in Side::ALL {
                    elbow([0.0, 0.0], b, Some(from), Some(to));
                }
            }
        }
    }

    #[test]
    fn a_named_side_holds_for_every_route() {
        let mut c = node("c", Some("p1"), K::Line, [0.0; 4]);
        (c.from, c.to, c.from_side) = (Some("a".into()), Some("b".into()), Some(Side::Bottom));
        let nodes = |c: &Node| vec![node("a", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 100.0]), node("b", Some("p1"), K::Rect, [300.0, 0.0, 100.0, 100.0]), c.clone()];
        let (s, p) = page(nodes(&c));
        let (straight, _) = line_points(&s, &p, &c);
        assert_eq!(straight[0], (50.0, 100.0));
        assert!((straight[1].0 - 300.0).abs() < 1e-9, "towards where it comes from: {straight:?}");
        c.route = Some(Route::Curve);
        (c.to_side,) = (Some(Side::Left),);
        let (s, p) = page(nodes(&c));
        let (curve, curved) = line_points(&s, &p, &c);
        assert!(curved && curve[1].0 == 50.0 && curve[1].1 > 100.0 && curve[2].1 == 50.0 && curve[2].0 < 300.0, "square to both: {curve:?}");
        // Turned with its node.
        let mut turned = node("a", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 100.0]);
        turned.rotation = Some(90.0);
        c.route = None;
        let (s, p) = page(vec![turned, node("b", Some("p1"), K::Rect, [300.0, 0.0, 100.0, 100.0]), c.clone()]);
        let at = line_points(&s, &p, &c).0[0];
        assert!(at.0.abs() < 1e-9 && (at.1 - 50.0).abs() < 1e-9, "its bottom faces left: {at:?}");
    }

    /// Ten px a letter, 20 px a line (`Mono`), on a line from (0, 0).
    fn labelled(points: Vec<[f64; 2]>, text: &str) -> (Scene, Placed, Node) {
        let mut l = node("l", Some("p1"), K::Line, [0.0; 4]);
        (l.points, l.text) = (Some(points), Some(text.into()));
        let (s, p) = page(vec![l.clone()]);
        (s, p, l)
    }

    #[test]
    fn a_line_stops_for_its_label() {
        let (s, p, mut l) = labelled(vec![[0.0, 0.0], [200.0, 0.0]], "yes");
        let r = p.rect("l").unwrap();
        let (w, h) = Mono.measure(&l, None);
        let label = line_label(&s, &p, &l, &r, &Mono).unwrap();
        assert_eq!(label.rect, Rect::new(100.0 - w / 2.0, -h / 2.0, w, h));
        let gap = label.gap.unwrap();
        assert_eq!(line_runs(&s, &p, &l, &r, &gap, None), [vec![(0.0, 0.0), (gap.x, 0.0)], vec![(gap.right(), 0.0), (200.0, 0.0)]]);
        // Drawn on, up to where it has got; with a head, short of it.
        assert_eq!(line_runs(&s, &p, &l, &r, &gap, Some(0.25)), [vec![(0.0, 0.0), (50.0, 0.0)]]);
        l.arrow_end = Some(true);
        let runs = line_runs(&s, &p, &l, &r, &gap, None);
        assert!((runs[1][1].0 - (200.0 - 8.0 * 0.6)).abs() < 1e-9, "{runs:?}");
        // No room in it: above it, and the line is whole.
        let (s, p, l) = labelled(vec![[0.0, 0.0], [30.0, 0.0]], "far too long");
        let label = line_label(&s, &p, &l, &p.rect("l").unwrap(), &Mono).unwrap();
        assert!(label.gap.is_none() && label.rect.bottom() < 0.0 && (label.rect.cx() - 15.0).abs() < 1e-9, "{label:?}");
        // On the run in the middle of an elbow, not on its corner.
        let (s, p, l) = labelled(vec![[0.0, 0.0], [100.0, 0.0], [100.0, 200.0], [200.0, 200.0]], "no");
        let label = line_label(&s, &p, &l, &p.rect("l").unwrap(), &Mono).unwrap();
        assert_eq!((label.rect.cx(), label.rect.cy()), (100.0, 100.0));
        assert!(line_label(&s, &p, &node("l", Some("p1"), K::Line, [0.0; 4]), &Rect::default(), &Mono).is_none());
    }

    #[test]
    fn heads_have_their_shapes_at_the_lines_end() {
        let (s, p, mut l) = labelled(vec![[0.0, 0.0], [200.0, 0.0]], "");
        let r = p.rect("l").unwrap();
        l.arrow_end = Some(true);
        let plain = arrowheads(&s, &p, &l, &r);
        assert_eq!((plain[0].tip, plain[0].outline.len(), heads_back(&l)), ((200.0, 0.0), 3, (0.0, 8.0 * 0.6)));
        for (kind, corners) in [(ArrowHead::Triangle, 3), (ArrowHead::Open, 6), (ArrowHead::Circle, 32), (ArrowHead::Diamond, 4), (ArrowHead::Bar, 4)] {
            l.arrow_end_kind = Some(kind);
            let head = &arrowheads(&s, &p, &l, &r)[0];
            let b = Rect::around(head.outline.iter().copied()).unwrap();
            assert_eq!(head.outline.len(), corners, "{kind:?}");
            assert!((b.right() - 200.0).abs() < 1e-9 && b.cy().abs() < 1e-6 && b.x > 200.0 - 14.0, "{kind:?} ends where the line does: {b:?}");
        }
    }

    #[test]
    fn a_polygons_corners_are_cut_round_and_a_picture_is_placed() {
        let r = Rect::new(0.0, 0.0, 100.0, 100.0);
        let mut n = node("s", Some("p1"), K::Polygon, [0.0, 0.0, 100.0, 100.0]);
        n.sides = Some(4);
        (n.radius,) = (Some(10.0),);
        let points = node_polygon(&n, &r);
        let top = points.iter().map(|p| p.1).fold(f64::INFINITY, f64::min);
        // A right angle's arc is (√2 − 1) of its radius in from the corner.
        assert!((top - 10.0 * (2f64.sqrt() - 1.0)).abs() < 0.03, "{top}");
        assert!(points.len() > 20 && points.iter().all(|p| r.contains(p.0, p.1)));
        // No larger than its sides hold, and a star's inner corners turn the other way.
        n.radius = Some(1000.0);
        assert!(node_polygon(&n, &r).iter().all(|p| ((p.0 - 50.0).hypot(p.1 - 50.0) - 50.0 / 2f64.sqrt()).abs() < 0.03), "a circle");
        (n.sides, n.star, n.radius) = (Some(5), Some(0.4), Some(4.0));
        assert!(node_polygon(&n, &r).iter().all(|p| p.0.is_finite() && r.inflate(1e-6).contains(p.0, p.1)));

        let mut pic = node("i", Some("p1"), K::Image, [0.0, 0.0, 100.0, 100.0]);
        assert_eq!(picture_box(&pic, &r, 100.0, 300.0), Rect::new(0.0, -100.0, 100.0, 300.0));
        pic.position = Some([0.5, 0.0]);
        assert_eq!(picture_box(&pic, &r, 100.0, 300.0), Rect::new(0.0, 0.0, 100.0, 300.0));
    }
}
