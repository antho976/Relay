//! The checks of [`super::issues`] on a design at rest beyond how its boxes lie: words too small,
//! words their box breaks or cuts, filler left in, texts over each other in different frames,
//! layers nobody can see, connectors drawn through what they do not join, buttons too small to
//! press, and what is a pixel or two out of line. Each says what it saw and what to do.

use super::{fmt, Code, Found, Paint, SLACK};
use crate::design::geom::{segment_distance, Rect};
use crate::design::layout::is_laid;
use crate::design::shapes;
use relay_bus::design::{Layout, Node, NodeKind, Sizing};

/// Letters under this many px are hard to read on any screen.
const SMALLEST_TEXT: f64 = 10.0;
/// The least a button measures each way (WCAG 2.2's target size).
const SMALLEST_TARGET: f64 = 24.0;
/// A layer this much out of line with others was meant to be in it.
const NEARLY: std::ops::RangeInclusive<f64> = 0.75..=3.0;
/// Most children of one frame the checks of their lines compare.
const MOST_ALIGNED: usize = 200;

impl Paint<'_> {
    /// The issues of `inside`'s nodes one by one, and among `texts`: every text drawn, where its
    /// words are.
    pub(super) fn still(&self, inside: &[String], texts: &[(&Node, Rect)], found: &mut Vec<Found>) {
        let mut one = |code: Code, id: &str, message: String| found.push(Found { code, at: (self.at(id), 0), ids: vec![id.to_string()], message });
        for id in inside {
            let (Some(n), Some(r)) = (self.scene.node(id), self.placed.rect(id)) else { continue };
            if n.is_hidden() || made(n) {
                continue;
            }
            // The outermost clear layer is named; what is in it is clear with it.
            if self.clear(id) {
                let i = self.at(id);
                if self.opacity[i] <= 0.0 && self.seen[self.up[i]] > 0.0 && n.motion.is_none() {
                    one(Code::Unseen, id, format!("{id} is wholly see-through (opacity 0) and nothing moves it into sight: give it an opacity, a motion, or delete it"));
                }
                continue;
            }
            let shape = matches!(n.kind, NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon | NodeKind::Image | NodeKind::Frame);
            // An empty frame with no ground that fills its line is there for the room it takes: it
            // pushes what follows it to the far end.
            let spacer = n.kind == NodeKind::Frame && n.fill.as_deref() == Some("#00000000") && self.scene.children(id).is_empty() && is_laid(self.scene, id)
                && (n.w_rule() == Sizing::Fill || n.h_rule() == Sizing::Fill);
            if spacer {
                continue;
            }
            if shape && (r.w < 0.01 || r.h < 0.01) {
                one(Code::Unseen, id, format!("{id} is {} × {} px, so nothing of it shows: give it a size{}", fmt(r.w), fmt(r.h), if n.kind == NodeKind::Frame { ", or something inside to hug" } else { "" }));
                continue;
            }
            self.words(n, &r, &mut one);
            let named = |text: &str| text.to_lowercase().split(|c: char| !c.is_alphanumeric()).any(|word| matches!(word, "button" | "btn" | "cta"));
            if shape && r.w.min(r.h) < SMALLEST_TARGET && (named(id) || n.name.as_deref().is_some_and(named)) {
                one(Code::SmallTarget, id, format!("{id} is a button {} × {} px: a finger needs at least {SMALLEST_TARGET} px each way, and a phone's buttons are 44", fmt(r.w), fmt(r.h)));
            }
        }
        self.over_each_other(texts, found);
        self.through(inside, found);
        for parent in &self.order {
            self.out_of_line(parent, found);
        }
    }

    /// What is wrong with `n`'s words themselves, when it has any.
    fn words(&self, n: &Node, r: &Rect, one: &mut impl FnMut(Code, &str, String)) {
        let Some(text) = n.text.as_deref().filter(|text| !text.trim().is_empty()) else { return };
        let id = n.id.as_str();
        let size = n.font_size.unwrap_or(16.0);
        let smallest = n.runs.iter().flatten().filter_map(|run| run.font_size).fold(size, f64::min);
        if smallest < SMALLEST_TEXT {
            one(Code::SmallText, id, format!("{id}'s words are {} px: below {SMALLEST_TEXT} px few can read them", fmt(smallest)));
        }
        let lower = text.to_lowercase();
        if lower.contains("lorem ipsum") || lower.contains("dolor sit amet") {
            one(Code::Filler, id, format!("{id} still holds filler (\"lorem ipsum\"): write what the screen would really say"));
        }
        // How wide the words may be, and how deep, where something holds them to it.
        let (room, depth) = match n.kind {
            NodeKind::Text => (self.placed.wrap_width(n, r), (n.h_sizing == Some(Sizing::Fixed) && n.max_lines.is_none()).then_some(r.h)),
            NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon => {
                let [top, right, bottom, left] = n.label_inset(r.w);
                (Some((r.w - left - right).max(1.0)), Some(r.h - if n.padding.is_some() { top + bottom } else { 0.0 }))
            }
            _ => return,
        };
        let Some(room) = room else { return };
        // A word that alone is wider than the room is broken where no word ends. Only one long
        // enough to be is measured.
        let longest = text.split_whitespace().max_by_key(|word| word.chars().count()).unwrap_or_default();
        if longest.chars().count() > 1 && longest.chars().count() as f64 * size * 0.35 > room {
            let alone = Node { text: Some(longest.to_string()), runs: None, ..n.clone() };
            let (wide, _) = self.measure.measure(&alone, None);
            if wide > room + 1.0 {
                let word: String = longest.chars().take(24).collect();
                one(Code::WordsCut, id, format!("{id} is too narrow for {word:?}: the word is {} px wide and has {} px, so it breaks in the middle; make it wider or the words smaller", fmt(wide), fmt(room)));
                return;
            }
        }
        if let Some(depth) = depth {
            let (_, high) = self.measure.measure(n, Some(room));
            // Letters stand clear of their line's edges, so a little past them is unseen.
            if high > depth + size * 0.3 {
                one(Code::WordsCut, id, format!("{id}'s words take {} px down and have {} px, so they run out of it; make it taller (or let it hug), or the words fewer", fmt(high), fmt(depth)));
            }
        }
    }

    /// Texts of different parents drawn over each other, with nothing between them to hide the
    /// one below: a caption moved over a card's words. Siblings are `text_overlap`'s already.
    fn over_each_other(&self, texts: &[(&Node, Rect)], found: &mut Vec<Found>) {
        let shown: Vec<(&Node, Rect)> = texts.iter().filter(|(n, _)| !made(n) && !self.turned[self.at(&n.id)]).filter_map(|(n, r)| Some((*n, self.shown(n, *r)?))).collect();
        for (a, b, shared) in self.pairs(&shown) {
            if a.parent == b.parent || shared.w.min(shared.h) < 2.0 {
                continue;
            }
            // What the upper one is read on hides the lower when it is painted after it.
            let hidden = b.fill.is_some() || self.placed.rect(&b.id).and_then(|r| self.under_words(b, &r)).is_none_or(|(ground, ..)| ground > self.at(&a.id));
            if !hidden {
                let message = format!("{} and {} are drawn over each other ({} × {} px), each from its own frame: text over text is hard to read", a.id, b.id, fmt(shared.w), fmt(shared.h));
                found.push(self.found(Code::TextOverlap, &a.id, &b.id, message));
            }
        }
    }

    /// The part of `r`, drawn by `n`, that the frames around it let show.
    fn shown(&self, n: &Node, mut r: Rect) -> Option<Rect> {
        let mut at = self.up[self.at(&n.id)];
        while at != 0 {
            let id = &self.order[at];
            if let (Some(frame), Some(edge)) = (self.scene.node(id), self.placed.rect(id)) {
                if frame.kind == NodeKind::Frame && frame.clip != Some(false) {
                    let (from, to) = ((r.x.max(edge.x), r.y.max(edge.y)), (r.right().min(edge.right()), r.bottom().min(edge.bottom())));
                    if to.0 <= from.0 || to.1 <= from.1 {
                        return None;
                    }
                    r = Rect::spanning(from, to);
                }
            }
            at = self.up[at];
        }
        Some(r)
    }

    /// Connectors that run through a layer they do not join.
    fn through(&self, inside: &[String], found: &mut Vec<Found>) {
        let wires = inside.iter().filter_map(|id| self.scene.node(id)).filter(|n| n.kind == NodeKind::Line && !self.clear(&n.id) && !self.turned[self.at(&n.id)]);
        for n in wires {
            let (Some(from), Some(to)) = (n.from.as_deref(), n.to.as_deref()) else { continue };
            let (points, curved) = shapes::line_points(self.scene, self.placed, n);
            let points = if curved { shapes::flatten_curve(&points) } else { points };
            // What holds an end, or is in one, is the end's.
            let (ends, mine) = ([self.at(from), self.at(to)], self.at(&n.id));
            if ends.contains(&usize::MAX) {
                continue;
            }
            let chains = ends.map(|end| self.chain(end));
            let hit = self.order.iter().enumerate().skip(1).find(|(i, id)| {
                let Some(other) = self.scene.node(id) else { return false };
                let solid = matches!(other.kind, NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon | NodeKind::Sticky | NodeKind::Image | NodeKind::Text)
                    || (other.kind == NodeKind::Frame && crate::design::color::ground_of(other).is_some());
                if !solid || made(other) || *i == mine || self.turned[*i] || self.clear(id) || chains.iter().any(|chain| chain.contains(i)) {
                    return false;
                }
                let its = self.chain(*i);
                // Inside an end, or a layer the whole connector lies in.
                if ends.iter().any(|end| its.contains(end)) {
                    return false;
                }
                let Some(r) = self.placed.rect(id).filter(|r| r.w > 6.0 && r.h > 6.0) else { return false };
                let core = Rect::new(r.x + 3.0, r.y + 3.0, r.w - 6.0, r.h - 6.0);
                let within = |p: &(f64, f64)| core.contains(p.0, p.1);
                !points.iter().all(within) && points.windows(2).any(|w| crosses(w[0], w[1], &core))
            });
            if let Some((_, id)) = hit {
                let message = format!("{} runs through {id} on its way from {from} to {to}: move {id}, or lead it round with route elbow or curve, or from_side and to_side", n.id);
                found.push(self.found(Code::Crossing, &n.id, id, message));
            }
        }
    }

    /// Among the free children of `parent`, one a pixel or two off the line others share.
    fn out_of_line(&self, parent: &str, found: &mut Vec<Found>) {
        let Some(p) = self.scene.node(parent).filter(|p| p.layout_mode() == Layout::None && p.chart.is_none() && p.model.is_none()) else { return };
        let kids: Vec<(&Node, Rect)> = self.scene.children(&p.id).iter().filter(|id| !self.clear(id)).filter_map(|id| self.level(id))
            .filter(|(n, r)| matches!(n.kind, NodeKind::Text | NodeKind::Frame | NodeKind::Sticky | NodeKind::Image) && !made(n) && r.w >= 16.0 && r.h >= 12.0).collect();
        if !(3..=MOST_ALIGNED).contains(&kids.len()) {
            return;
        }
        // Each edge and the middle across, for those one above another; the same down.
        type Lines = fn(&Rect) -> [f64; 3];
        type Way = (Lines, fn(&Rect, &Rect) -> bool, [&'static str; 3], &'static str);
        let ways: [Way; 2] = [
            (|r| [r.x, r.cx(), r.right()], |a, b| a.bottom() <= b.y + SLACK || b.bottom() <= a.y + SLACK, ["left edge", "middle", "right edge"], "x"),
            (|r| [r.y, r.cy(), r.bottom()], |a, b| a.right() <= b.x + SLACK || b.right() <= a.x + SLACK, ["top", "middle", "bottom"], "y"),
        ];
        for (lines, beside, names, axis) in ways {
            for (n, r) in kids.iter().filter(|(n, _)| self.wanted.contains(&n.id)) {
                let own = lines(r);
                let others: Vec<(&Node, [f64; 3])> = kids.iter().filter(|(o, or)| o.id != n.id && beside(r, or)).map(|(o, or)| (*o, lines(or))).collect();
                // In line with any other already: where it stands was meant.
                if others.iter().any(|(_, line)| (0..3).any(|k| (line[k] - own[k]).abs() < SLACK)) {
                    continue;
                }
                let off = [0, 2, 1].into_iter().find_map(|k| others.iter().find_map(|(first, line)| {
                    let by = own[k] - line[k];
                    let shared = others.iter().filter(|(_, other)| (other[k] - line[k]).abs() < 0.01).count();
                    (shared >= 2 && NEARLY.contains(&by.abs())).then_some((k, *first, by))
                }));
                if let Some((k, first, by)) = off {
                    let message = format!("{}'s {} is {} px off the line {} and others share: move its {axis} by {}", n.id, names[k], fmt(by.abs()), first.id, fmt(-by));
                    found.push(self.found(Code::OutOfLine, &n.id, &first.id, message));
                    break;
                }
            }
        }
    }
}

/// Whether the engine drew `n` from a chart or a model: its data is what an agent can put right.
fn made(n: &Node) -> bool {
    n.generated == Some(true)
}

/// Whether the line from `a` to `b` passes through `r`.
fn crosses(a: (f64, f64), b: (f64, f64), r: &Rect) -> bool {
    if r.contains(a.0, a.1) || r.contains(b.0, b.1) {
        return true;
    }
    // Clipped to the box by each of its edges (Liang and Barsky).
    let (dx, dy) = (b.0 - a.0, b.1 - a.1);
    let (mut from, mut to) = (0.0f64, 1.0f64);
    for (step, room) in [(-dx, a.0 - r.x), (dx, r.right() - a.0), (-dy, a.1 - r.y), (dy, r.bottom() - a.1)] {
        if step == 0.0 {
            if room < 0.0 {
                return false;
            }
        } else if step < 0.0 {
            from = from.max(room / step);
        } else {
            to = to.min(room / step);
        }
    }
    from < to && segment_distance(r.cx(), r.cy(), a, b).is_finite()
}

#[cfg(test)]
mod tests {
    use super::super::super::layout::{place, tests::Mono, Placed};
    use super::super::super::scene::{tests::node, Scene};
    use super::super::issues;
    use relay_bus::design::{Layout, Node, NodeKind as K, Sizing};

    fn found(nodes: Vec<Node>) -> Vec<(String, Vec<String>, String)> {
        let s: Scene = Scene::new(std::iter::once(Node { fill: Some("#FFFFFF".into()), ..node("p1", None, K::Page, [0.0; 4]) }).chain(nodes).collect());
        let p: Placed = place(&s, "p1", &Mono);
        issues(&s, &p, &Mono, "p1", &[]).0.into_iter().map(|i| (i.code, i.ids, i.message)).collect()
    }

    fn codes(nodes: Vec<Node>) -> Vec<(String, String)> {
        found(nodes).into_iter().map(|(code, ids, _)| (code, ids.join(" "))).collect()
    }

    fn text(id: &str, parent: &str, rect: [f64; 4], words: &str) -> Node {
        Node { text: Some(words.into()), ..node(id, Some(parent), K::Text, rect) }
    }

    fn one(code: &str, ids: &str) -> Vec<(String, String)> {
        vec![(code.into(), ids.into())]
    }

    #[test]
    fn words_too_small_too_long_or_left_as_filler_are_told() {
        let tiny = Node { font_size: Some(8.0), ..text("t", "p1", [0.0; 4], "Terms") };
        assert_eq!(codes(vec![tiny]), one("small_text", "t"));
        assert_eq!(codes(vec![text("t", "p1", [0.0; 4], "Lorem ipsum dolor")]), one("filler", "t"));
        // A word wider than its box breaks inside; one that fits, on more lines, does not.
        let narrow = |words: &str| Node { w_sizing: Some(Sizing::Fixed), ..text("t", "p1", [0.0, 0.0, 60.0, 0.0], words) };
        assert_eq!(codes(vec![narrow("Notifications")]), one("words_cut", "t"));
        assert!(codes(vec![narrow("One two four")]).is_empty());
        // A label past its shape.
        let label = |h: f64| Node { text: Some("Save all the changes".into()), padding: Some(vec![4.0]), ..node("b", Some("p1"), K::Rect, [0.0, 0.0, 80.0, h]) };
        assert_eq!(codes(vec![label(28.0)]), one("words_cut", "b"));
        assert!(codes(vec![label(120.0)]).is_empty());
    }

    #[test]
    fn layers_nobody_sees_and_buttons_nobody_hits_are_told() {
        let clear = Node { opacity: Some(0.0), ..node("ghost", Some("p1"), K::Frame, [0.0, 0.0, 100.0, 100.0]) };
        assert_eq!(codes(vec![clear, text("in", "ghost", [0.0; 4], "Hi")]), one("unseen", "ghost"));
        assert_eq!(codes(vec![node("flat", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 0.0])]), one("unseen", "flat"));
        // Room kept in a row is not a layer that fails to show.
        let row = Node { layout: Some(Layout::Row), ..node("nav", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 40.0]) };
        let push = |fill: &str| Node { fill: Some(fill.into()), w_sizing: Some(Sizing::Fill), ..node("push", Some("nav"), K::Frame, [0.0; 4]) };
        assert!(codes(vec![row.clone(), push("#00000000")]).is_empty());
        assert_eq!(codes(vec![row, push("#fff")]), one("unseen", "push"));
        assert_eq!(codes(vec![node("close-btn", Some("p1"), K::Rect, [0.0, 0.0, 60.0, 16.0])]), one("small_target", "close-btn"));
        assert!(codes(vec![node("buttons", Some("p1"), K::Rect, [0.0, 0.0, 60.0, 16.0])]).is_empty());
    }

    #[test]
    fn texts_of_two_frames_over_each_other_are_told_unless_one_is_hidden() {
        let frames = |fill: Option<&str>| vec![
            node("card", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 100.0]), text("under", "card", [10.0, 10.0, 0.0, 0.0], "Balance"),
            Node { fill: fill.map(str::to_string), ..node("over", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 100.0]) }, text("top", "over", [12.0, 14.0, 0.0, 0.0], "Total"),
        ];
        assert_eq!(codes(frames(Some("#FFFFFF00"))), one("text_overlap", "under top"));
        assert!(codes(frames(Some("#FFFFFF"))).is_empty(), "a sheet over a page hides it");
    }

    #[test]
    fn a_connector_through_a_box_is_told_and_one_past_it_is_not() {
        let wired = |y: f64| vec![
            node("a", Some("p1"), K::Rect, [0.0, 0.0, 40.0, 40.0]), node("b", Some("p1"), K::Rect, [300.0, 0.0, 40.0, 40.0]), node("mid", Some("p1"), K::Rect, [150.0, y, 40.0, 40.0]),
            Node { from: Some("a".into()), to: Some("b".into()), ..node("wire", Some("p1"), K::Line, [0.0; 4]) },
        ];
        assert_eq!(codes(wired(0.0)), one("crossing", "wire mid"));
        assert!(codes(wired(80.0)).is_empty());
    }

    #[test]
    fn a_layer_two_px_off_the_line_others_share_is_told() {
        let cards = |x: f64| vec![
            node("one", Some("p1"), K::Frame, [40.0, 0.0, 200.0, 40.0]), node("two", Some("p1"), K::Frame, [40.0, 60.0, 180.0, 40.0]), node("three", Some("p1"), K::Frame, [x, 120.0, 150.0, 40.0]),
        ];
        let told = found(cards(42.0));
        assert_eq!((told.len(), told[0].0.as_str(), told[0].2.as_str()), (1, "out_of_line", "three's left edge is 2 px off the line one and others share: move its x by -2"));
        assert!(codes(cards(40.0)).is_empty() && codes(cards(56.0)).is_empty());
    }
}
